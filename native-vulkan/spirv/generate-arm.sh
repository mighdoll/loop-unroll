#!/bin/sh
# Writes the two sets of SPIR-V from Chrome 160's Tint, as Dawn generates it
# for an Arm GPU: spv/tint-arm, with Dawn's control-flow guards, and
# spv/tint-arm-noguard, the same without them. Each has the variants that
# spirv/generate.sh writes for the other sets.
#
# Usage: spirv/generate-arm.sh <dawn checkout> <deps dir> <build dir> \
#          <dir with spirv-val and spirv-dis>
# <dawn checkout> is Dawn at 483bcc46f0740c10c5285ed68e0ddcab7b899f5d, the
# revision in Chrome 160.0.8195.60, from https://dawn.googlesource.com/dawn.
# <deps dir> holds abseil/src, spirv-headers/src, and spirv-tools/src at the
# revisions in its DEPS. <build dir> gets Tint's libraries and tint-arm-spv.
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
experiments=$(cd "$root/../experiments/spirv" && pwd)
dawn=$1 deps=$2 build=$3 tools=$4
cd "$root"

kernels="array-8 array-16 array-32 filter-8 kuwahara noise-8 array-64"

countedLoops() {
  case $1 in
    array-*|filter-8) echo 2 ;;
    kuwahara) echo 4 ;;
    noise-8) echo 1 ;;
    *) echo "unknown kernel $1" >&2; exit 1 ;;
  esac
}

node "$experiments/wgsl.ts"

# Tint's libraries, configured as experiments/spirv/build-tint.sh configures
# them, and tint-arm-spv.cc linked against them.
if [ ! -f "$build/build.ninja" ]; then
  cmake -G Ninja -S "$dawn" -B "$build" -DCMAKE_BUILD_TYPE=Release \
    -DDAWN_ABSEIL_DIR="$deps/abseil/src" \
    -DDAWN_SPIRV_HEADERS_DIR="$deps/spirv-headers/src" \
    -DDAWN_SPIRV_TOOLS_DIR="$deps/spirv-tools/src" \
    -DDAWN_BUILD_PROTOBUF=OFF -DDAWN_BUILD_SAMPLES=OFF -DDAWN_BUILD_TESTS=OFF \
    -DDAWN_ENABLE_METAL=OFF -DDAWN_ENABLE_VULKAN=OFF -DDAWN_ENABLE_NULL=OFF \
    -DDAWN_ENABLE_DESKTOP_GL=OFF -DDAWN_ENABLE_OPENGLES=OFF -DDAWN_USE_GLFW=OFF \
    -DDAWN_ENABLE_SPIRV_VALIDATION=OFF \
    -DTINT_BUILD_CMD_TOOLS=ON -DTINT_BUILD_SPV_WRITER=ON \
    -DTINT_BUILD_SPV_READER=OFF -DTINT_BUILD_WGSL_READER=ON \
    -DTINT_BUILD_WGSL_WRITER=ON -DTINT_BUILD_GLSL_WRITER=OFF \
    -DTINT_BUILD_GLSL_VALIDATOR=OFF -DTINT_BUILD_HLSL_WRITER=OFF \
    -DTINT_BUILD_MSL_WRITER=OFF -DTINT_BUILD_NULL_WRITER=OFF \
    -DTINT_BUILD_IR_BINARY=OFF -DTINT_BUILD_TESTS=OFF \
    -DTINT_BUILD_BENCHMARKS=OFF -DTINT_BUILD_FUZZERS=OFF
fi
ninja -C "$build" tint
libs=$(cd "$build" && ninja -t commands tint | tail -n 1 | tr ' ' '\n' \
  | grep '\.a$' | awk '!seen[$0]++' | sed "s|^|$build/|")
os=$(uname -s)
isMac=0 isLinux=0
[ "$os" = Darwin ] && isMac=1
[ "$os" = Linux ] && isLinux=1
tintSpv=$build/tint-arm-spv
# shellcheck disable=SC2086
c++ -std=c++20 -O2 -fno-exceptions -fno-rtti -DNDEBUG -DDAWN_HAVE_UTILS_BUILD_CONFIG \
  -DTINT_BUILD_SPV_WRITER=1 -DTINT_BUILD_WGSL_READER=1 -DTINT_BUILD_WGSL_WRITER=1 \
  -DTINT_BUILD_SPV_READER=0 -DTINT_BUILD_MSL_WRITER=0 -DTINT_BUILD_HLSL_WRITER=0 \
  -DTINT_BUILD_GLSL_WRITER=0 -DTINT_BUILD_NULL_WRITER=0 -DTINT_BUILD_IR_BINARY=0 \
  -DTINT_BUILD_IS_MAC=$isMac -DTINT_BUILD_IS_LINUX=$isLinux -DTINT_BUILD_IS_WIN=0 \
  -DTINT_ENABLE_IR_DUMPING=1 -DTINT_ENABLE_IR_VALIDATION_ASSERTS=1 \
  -I"$dawn" -I"$dawn/include" "$here/tint-arm-spv.cc" $libs -o "$tintSpv"

for set in tint-arm tint-arm-noguard; do
  out=spv/$set
  rm -rf "$out" "gen/spvasm/$set"
  mkdir -p "$out" "gen/spvasm/$set"
  flag=
  [ $set = tint-arm-noguard ] && flag=--no-guards
  for kernel in $kernels; do
    for style in loop let; do
      wgsl=gen/wgsl/$kernel-$style.wgsl
      # array-64 has no unrolled version.
      [ -f "$wgsl" ] || continue
      # shellcheck disable=SC2086
      "$tintSpv" $flag "$wgsl" "$out/$kernel-$style.spv"
    done
    n=$(countedLoops "$kernel")
    loop=$out/$kernel-loop.spv
    python3 -I "$here/hint.py" unroll "$n" "$loop" "$out/$kernel-unroll.spv"
    python3 -I "$here/hint.py" dont-unroll "$n" "$loop" "$out/$kernel-dontunroll.spv"
  done
  for spv in "$out"/*.spv; do
    "$tools/spirv-val" --target-env vulkan1.1 "$spv"
    "$tools/spirv-dis" --raw-id "$spv" -o "gen/spvasm/$set/$(basename "$spv" .spv).spvasm"
  done
done

# Each guarded module must be its control with guards added, and nothing else.
for spv in spv/tint-arm/*.spv; do
  python3 -I "$here/guards.py" "$spv" "spv/tint-arm-noguard/$(basename "$spv")"
done
echo "validated $(ls spv/tint-arm*/*.spv | wc -l | tr -d ' ') modules"
