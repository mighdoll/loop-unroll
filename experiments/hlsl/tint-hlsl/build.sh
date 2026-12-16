#!/bin/sh
# Builds tint-hlsl against a Dawn checkout, out of tree. The checkout needs no
# submodules, because Tint's HLSL writer depends only on Abseil, and the build
# reads SPIR-V-Headers only to configure. Both come as arguments, at the
# commits that the checkout's DEPS file pins, along with the include directory
# of a DXC release, for the header that Tint's validator includes.
#
# Usage: tint-hlsl/build.sh <dawn> <abseil-cpp> <SPIRV-Headers> <dxc include> <build dir>
# Writes <build dir>/tint-hlsl.
set -e
dawn=$1 abseil=$2 spirvHeaders=$3 dxcInclude=$4 build=$5
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$build"
cd "$build"
cmake -G Ninja -S "$dawn" -B . -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS="-isystem $dxcInclude" \
  -DDAWN_ABSEIL_DIR="$abseil" -DDAWN_SPIRV_HEADERS_DIR="$spirvHeaders" \
  -DDAWN_ENABLE_METAL=OFF -DDAWN_ENABLE_VULKAN=OFF -DDAWN_ENABLE_NULL=OFF \
  -DDAWN_ENABLE_DESKTOP_GL=OFF -DDAWN_ENABLE_OPENGLES=OFF \
  -DDAWN_ENABLE_D3D11=OFF -DDAWN_ENABLE_D3D12=OFF \
  -DDAWN_ENABLE_WEBGPU_ON_WEBGPU=OFF -DDAWN_USE_GLFW=OFF \
  -DDAWN_BUILD_SAMPLES=OFF -DDAWN_BUILD_TESTS=OFF -DTINT_BUILD_TESTS=OFF \
  -DDAWN_BUILD_PROTOBUF=OFF -DTINT_BUILD_IR_BINARY=OFF \
  -DTINT_BUILD_SPV_READER=OFF -DTINT_BUILD_SPV_WRITER=OFF \
  -DTINT_BUILD_GLSL_WRITER=OFF -DTINT_BUILD_GLSL_VALIDATOR=OFF \
  -DTINT_BUILD_MSL_WRITER=OFF -DTINT_BUILD_NULL_WRITER=OFF \
  -DTINT_BUILD_HLSL_WRITER=ON -DTINT_BUILD_CMD_TOOLS=ON >/dev/null
ninja tint

# Compile tint-hlsl.cc with the flags of the tint tool's main.cc, and link it
# with the tint tool's libraries.
main=src/tint/CMakeFiles/tint_cmd_tint_cmd.dir/cmd/tint/main.cc.o
compile=$(ninja -t commands "$main" | tail -1)
compile=$(echo "$compile" | sed -e "s| -MD .*||")
$compile -Wno-everything -c "$here/tint-hlsl.cc" -o tint-hlsl.o
link=$(ninja -t commands tint | tail -1 | sed -e 's|^: && ||' -e 's| && :$||')
link=$(echo "$link" | sed -e "s|$main|tint-hlsl.o|" -e 's|-o tint |-o tint-hlsl |')
$link
