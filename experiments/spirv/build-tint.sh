#!/bin/sh
# Builds tint-spv against a Dawn checkout, out of tree.
# Usage: build-tint.sh <dawn checkout> <deps dir> <build dir>
# <deps dir> holds abseil/src, spirv-headers/src, and spirv-tools/src at the
# revisions in the checkout's DEPS, because a checkout without gclient sync
# has none of them. The build writes nothing into the checkout.
set -e
dawn=$1 deps=$2 build=$3
here=$(cd "$(dirname "$0")" && pwd)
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
# The tint tool links every library that tint-spv needs.
ninja -C "$build" tint
libs=$(cd "$build" && ninja -t commands tint | tail -n 1 | tr ' ' '\n' \
  | grep '\.a$' | sed "s|^|$build/|")
os=$(uname -s)
isMac=0 isLinux=0
[ "$os" = Darwin ] && isMac=1
[ "$os" = Linux ] && isLinux=1
# shellcheck disable=SC2086
c++ -std=c++20 -O2 -fno-exceptions -fno-rtti -DNDEBUG \
  -DTINT_BUILD_SPV_WRITER=1 -DTINT_BUILD_WGSL_READER=1 -DTINT_BUILD_WGSL_WRITER=1 \
  -DTINT_BUILD_SPV_READER=0 -DTINT_BUILD_MSL_WRITER=0 -DTINT_BUILD_HLSL_WRITER=0 \
  -DTINT_BUILD_GLSL_WRITER=0 -DTINT_BUILD_NULL_WRITER=0 -DTINT_BUILD_IR_BINARY=0 \
  -DTINT_BUILD_IS_MAC=$isMac -DTINT_BUILD_IS_LINUX=$isLinux -DTINT_BUILD_IS_WIN=0 \
  -DTINT_ENABLE_IR_DUMPING=1 -DTINT_ENABLE_IR_VALIDATION_ASSERTS=1 \
  -I"$dawn" -I"$dawn/include" "$here/tint-spv/main.cc" $libs \
  -o "$build/tint-spv"
echo "$build/tint-spv"
