#!/bin/sh
# Writes SPIR-V for each kernel in gen/wgsl from naga and Tint, with the
# counted loops left as they are, hinted Unroll, and hinted DontUnroll, and
# validates it all.
# Usage: spirv.sh <wgpu checkout> <tint-spv> <dir with spirv-val and spirv-dis>
#          [generator...]
# Builds naga-spv against <checkout>/naga, in $CARGO_TARGET_DIR if it's set.
# Writes gen/spv/<generator>/<kernel>-<variant>.spv and a .spvasm beside each,
# for the generators named, or for all of them. SPIRV_KERNELS limits it to
# the kernels whose names match a shell pattern, such as '*-u32'.
set -e
cd "$(dirname "$0")"
checkout=$1 tintSpv=$2 tools=$3
shift 3
generators=${*:-naga naga-nobound tint tint-noreconv tint-arm tint-arm-noreconv}
kernels=${SPIRV_KERNELS:-*}
cargo build -q --release --manifest-path naga-spv/Cargo.toml \
  --config "patch.crates-io.naga.path=\"$checkout/naga\""
nagaSpv=${CARGO_TARGET_DIR:-naga-spv/target}/release/naga-spv

# naga: as wgpu writes it. naga-nobound: without naga's loop counter, which
# wgpu adds by default. tint: as Dawn writes it. tint-noreconv: without
# maximal reconvergence, as the Dawn in the webgpu npm package writes it.
# tint-arm: as Dawn writes it for Arm's driver on Android. tint-arm-noreconv:
# the same without maximal reconvergence.
generate() { # generator wgsl out
  case $1 in
    naga) "$nagaSpv" "$2" "$3" ;;
    naga-nobound) "$nagaSpv" --no-loop-bounding "$2" "$3" ;;
    tint) "$tintSpv" "$2" "$3" ;;
    tint-noreconv) "$tintSpv" --no-reconvergence "$2" "$3" ;;
    tint-arm) "$tintSpv" --android-arm "$2" "$3" ;;
    tint-arm-noreconv) "$tintSpv" --android-arm --no-reconvergence "$2" "$3" ;;
  esac
}

# The number of counted loops in each kernel's loop version.
countedLoops() {
  case $1 in
    array-*|filter-8|filter-8-u32) echo 2 ;;
    kuwahara|kuwahara-u32) echo 4 ;;
    noise-8|noise-8-u32) echo 1 ;;
    *) echo "unknown kernel $1" >&2; exit 1 ;;
  esac
}

# naga writes SPIR-V 1.6 for Vulkan 1.3, and Dawn writes SPIR-V 1.4, or 1.3
# on Android with Arm GPUs.
# naga decorates every array type with ArrayStride, including the types of
# function variables, which spirv-val's Vulkan rules reject
# (VUID-StandaloneSpirv-None-10684). Drivers accept it, so naga's modules are
# checked against the rest of the Vulkan rules and then against SPIR-V 1.6.
validate() { # generator spv
  case $1 in
    tint-arm*) "$tools/spirv-val" --target-env vulkan1.1 "$2"; return ;;
    tint*) "$tools/spirv-val" --target-env vulkan1.1spv1.4 "$2"; return ;;
  esac
  errors=$("$tools/spirv-val" --target-env vulkan1.3 "$2" 2>&1) || {
    if [ "$(echo "$errors" | grep -c 'error:')" != 1 ] ||
      ! echo "$errors" | grep -q 'VUID-StandaloneSpirv-None-10684'; then
      echo "$errors" >&2; exit 1
    fi
  }
  "$tools/spirv-val" --target-env spv1.6 "$2"
}

for gen in $generators; do
  out=gen/spv/$gen
  mkdir -p "$out"
  for wgsl in gen/wgsl/$kernels-loop.wgsl; do
    kernel=$(basename "$wgsl" -loop.wgsl)
    n=$(countedLoops "$kernel")
    generate $gen "$wgsl" "$out/$kernel-loop.spv"
    python3 -I hint.py unroll "$n" "$out/$kernel-loop.spv" "$out/$kernel-unroll.spv"
    python3 -I hint.py dont-unroll "$n" "$out/$kernel-loop.spv" "$out/$kernel-dontunroll.spv"
    for style in let const; do
      # array-64 and array-256 have no unrolled versions.
      [ -f "gen/wgsl/$kernel-$style.wgsl" ] || continue
      generate $gen "gen/wgsl/$kernel-$style.wgsl" "$out/$kernel-$style.spv"
    done
  done
  for spv in "$out"/$kernels-*.spv; do
    validate $gen "$spv"
    asm=${spv%.spv}.spvasm
    "$tools/spirv-dis" --raw-id "$spv" -o "$asm"
    # The Kuwahara kernel is a port of Blender's shader, under its license.
    case $(basename "$spv") in
      kuwahara-*)
        printf '%s\n' '; SPDX-FileCopyrightText: 2023 Blender Authors' \
          '; SPDX-License-Identifier: GPL-2.0-or-later' \
          '; Ported to WGSL and modified in 2026.' | cat - "$asm" > "$asm.tmp"
        mv "$asm.tmp" "$asm" ;;
    esac
  done
done
echo "validated $(ls gen/spv/*/*.spv | wc -l | tr -d ' ') modules"
