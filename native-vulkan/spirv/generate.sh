#!/bin/sh
# Writes the SPIR-V modules that the program embeds, to
# spv/<set>/<kernel>-<variant>.spv, and validates them. The sets are Tint's
# SPIR-V (tint), the same with maximal reconvergence (tint-reconv), and naga's
# (naga), with the options that Dawn and wgpu use for a Vulkan 1.1 device. The
# variants are the counted loops as written (loop), hinted Unroll (unroll) and
# DontUnroll (dontunroll), and unrolled in WGSL with `let` (let).
#
# Usage: spirv/generate.sh <dawn checkout> <deps dir> <tint build dir> \
#          <wgpu checkout> <dir with spirv-val and spirv-dis>
# <deps dir> and <tint build dir> are as for experiments/spirv/build-tint.sh,
# which builds Tint's libraries. naga builds in $CARGO_TARGET_DIR if it's set.
# The WGSL comes from experiments/spirv/wgsl.ts, and the hints from its
# hint.py. Disassembly and the WGSL go to gen/, which git ignores.
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
experiments=$(cd "$root/../experiments/spirv" && pwd)
dawn=$1 deps=$2 tintBuild=$3 wgpu=$4 tools=$5
cd "$root"

kernels="array-8 array-16 array-32 filter-8 kuwahara noise-8 array-64"

# The number of counted loops in each kernel's loop version.
countedLoops() {
  case $1 in
    array-*|filter-8) echo 2 ;;
    kuwahara) echo 4 ;;
    noise-8) echo 1 ;;
    *) echo "unknown kernel $1" >&2; exit 1 ;;
  esac
}

# experiments/spirv/wgsl.ts writes gen/wgsl under the current directory.
node "$experiments/wgsl.ts"

# Tint's libraries, then tint-spv.cc linked against them as build-tint.sh
# links experiments/spirv/tint-spv/main.cc.
"$experiments/build-tint.sh" "$dawn" "$deps" "$tintBuild" > /dev/null
libs=$(cd "$tintBuild" && ninja -t commands tint | tail -n 1 | tr ' ' '\n' \
  | grep '\.a$' | awk '!seen[$0]++' | sed "s|^|$tintBuild/|")
os=$(uname -s)
isMac=0 isLinux=0
[ "$os" = Darwin ] && isMac=1
[ "$os" = Linux ] && isLinux=1
tintSpv=$tintBuild/tint-spv-vulkan11
# shellcheck disable=SC2086
c++ -std=c++20 -O2 -fno-exceptions -fno-rtti -DNDEBUG \
  -DTINT_BUILD_SPV_WRITER=1 -DTINT_BUILD_WGSL_READER=1 -DTINT_BUILD_WGSL_WRITER=1 \
  -DTINT_BUILD_SPV_READER=0 -DTINT_BUILD_MSL_WRITER=0 -DTINT_BUILD_HLSL_WRITER=0 \
  -DTINT_BUILD_GLSL_WRITER=0 -DTINT_BUILD_NULL_WRITER=0 -DTINT_BUILD_IR_BINARY=0 \
  -DTINT_BUILD_IS_MAC=$isMac -DTINT_BUILD_IS_LINUX=$isLinux -DTINT_BUILD_IS_WIN=0 \
  -DTINT_ENABLE_IR_DUMPING=1 -DTINT_ENABLE_IR_VALIDATION_ASSERTS=1 \
  -I"$dawn" -I"$dawn/include" "$here/tint-spv.cc" $libs -o "$tintSpv"

cargo build -q --release --manifest-path "$here/naga-spv/Cargo.toml" \
  --config "patch.crates-io.naga.path=\"$wgpu/naga\""
nagaSpv=${CARGO_TARGET_DIR:-$here/naga-spv/target}/release/naga-spv

# naga decorates the array types of function variables with ArrayStride,
# which spirv-val's Vulkan rules reject (VUID-StandaloneSpirv-None-10684).
# Drivers accept it, so naga's modules are checked against the rest of the
# Vulkan rules and then against SPIR-V 1.3.
validate() { # set spv
  if [ "$1" != naga ]; then
    "$tools/spirv-val" --target-env vulkan1.1 "$2"
    return
  fi
  errors=$("$tools/spirv-val" --target-env vulkan1.1 "$2" 2>&1) || {
    if [ "$(echo "$errors" | grep -c 'error:')" != 1 ] ||
      ! echo "$errors" | grep -q 'VUID-StandaloneSpirv-None-10684'; then
      echo "$errors" >&2; exit 1
    fi
  }
  "$tools/spirv-val" --target-env spv1.3 "$2"
}

generate() { # set wgsl out
  case $1 in
    tint) "$tintSpv" "$2" "$3" ;;
    tint-reconv) "$tintSpv" --reconvergence "$2" "$3" ;;
    naga) "$nagaSpv" "$2" "$3" ;;
  esac
}

for set in tint tint-reconv naga; do
  out=spv/$set
  rm -rf "$out" "gen/spvasm/$set"
  mkdir -p "$out" "gen/spvasm/$set"
  for kernel in $kernels; do
    for style in loop let; do
      wgsl=gen/wgsl/$kernel-$style.wgsl
      # array-64 has no unrolled version.
      [ -f "$wgsl" ] || continue
      generate $set "$wgsl" "$out/$kernel-$style.spv"
    done
    n=$(countedLoops "$kernel")
    loop=$out/$kernel-loop.spv
    python3 -I "$experiments/hint.py" unroll "$n" "$loop" "$out/$kernel-unroll.spv"
    python3 -I "$experiments/hint.py" dont-unroll "$n" "$loop" "$out/$kernel-dontunroll.spv"
  done
  for spv in "$out"/*.spv; do
    validate $set "$spv"
    "$tools/spirv-dis" --raw-id "$spv" -o "gen/spvasm/$set/$(basename "$spv" .spv).spvasm"
  done
done

# Each module with maximal reconvergence must differ from the one without it
# only by the extension and the execution mode.
for asm in gen/spvasm/tint/*.spvasm; do
  name=$(basename "$asm")
  extra=$(diff "$asm" "gen/spvasm/tint-reconv/$name" | grep '^[<>]' | tr -s ' ' || true)
  expected=$(printf '%s\n' '> OpExtension "SPV_KHR_maximal_reconvergence"' \
    "> OpExecutionMode %$(grep -o 'OpEntryPoint GLCompute %[0-9]*' "$asm" | cut -d% -f2) MaximallyReconvergesKHR")
  if [ "$extra" != "$expected" ]; then
    echo "tint-reconv/$name differs from tint/$name in more than reconvergence:" >&2
    echo "$extra" >&2
    exit 1
  fi
done
echo "validated $(ls spv/*/*.spv | wc -l | tr -d ' ') modules"
