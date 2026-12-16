#!/bin/sh
# Compiles HLSL files with DXC for Linux in an x86_64 container, with the
# arguments that Dawn or wgpu pass. For each file it writes the DXIL
# disassembly to <out dir>/<name>.ll and DXC's messages to <out dir>/<name>.log.
#
# Usage: dxc.sh <dxc dir> <dawn|dawn-fast|wgpu> <out dir> file.hlsl...
#   <dxc dir> is the unpacked linux_dxc_*.tar.gz release, with bin/ and lib/.
#   Extra DXC arguments can come in $DXC_EXTRA, such as "-Odump".
#
# Dawn's arguments come from GetDXCArguments in
# src/dawn/native/d3d/ShaderUtils.cpp, with the compile flags that
# ComputePipeline::InitializeImpl in src/dawn/native/d3d12/ComputePipelineD3D12.cpp
# sets by default: -Gis (IEEE strictness), -O3, and -Zpr. HLSL 2021 is
# Chrome's default. dawn-fast leaves out -Gis, as Dawn does with the
# d3d_disable_ieee_strictness toggle, so DXC may use fast math. wgpu's
# arguments come from compile_dxc in wgpu-hal/src/dx12/shader_compilation.rs.
# Both use the highest shader model that the device and DXC support, and 6.6
# stands in for that here.
set -e
dxcDir=$(cd "$1" && pwd) flags=$2 outDir=$3
shift 3
dawn="-T cs_6_6 -E main -opt-disable structurize-loop-exits-for-unroll"
case $flags in
  dawn) args="$dawn -Gis -O3 -Zpr -HV 2021" ;;
  dawn-fast) args="$dawn -O3 -Zpr -HV 2021" ;;
  wgpu) args="-E main -T cs_6_6 -HV 2018 -no-warnings -Ges" ;;
  *) echo "unknown flag set $flags" >&2; exit 1 ;;
esac
mkdir -p "$outDir"
outDir=$(cd "$outDir" && pwd)
# Mount each input's directory by its absolute path, so paths work unchanged.
inputs=
mounts="-v $dxcDir:/dxc:ro -v $outDir:$outDir"
for f in "$@"; do
  abs=$(cd "$(dirname "$f")" && pwd)/$(basename "$f")
  inputs="$inputs $abs"
  case " $mounts " in *" $(dirname "$abs"):"*) ;; *) mounts="$mounts -v $(dirname "$abs"):$(dirname "$abs"):ro" ;; esac
done
docker run --rm --platform linux/amd64 -e DXC_EXTRA="$DXC_EXTRA" $mounts debian:stable-slim sh -c '
  export LD_LIBRARY_PATH=/dxc/lib
  out=$1 args=$2; shift 2
  for f in "$@"; do
    name=$(basename "$f" .hlsl)
    rm -f "$out/$name.ll"
    /dxc/bin/dxc $args $DXC_EXTRA "$f" -Fc "$out/$name.ll" > "$out/$name.log" 2>&1 ||
      echo "exit $?" >> "$out/$name.log"
  done' sh "$outDir" "$args" $inputs
