#!/bin/sh
# Regenerates everything in gen/ and writes the tables to results/.
# Usage: run.sh <wgpu checkout> <tint-hlsl binary> <dxc dir> [report name]
#   <tint-hlsl binary> comes from tint-hlsl/build.sh.
#   <dxc dir> is the unpacked linux_dxc_*.tar.gz release, with bin/ and lib/.
#   The tables go to results/<report name>.md, results/dxil.md by default,
#   with DXC's version at the top.
set -e
cd "$(dirname "$0")"
wgpu=$1 tintHlsl=$2 dxc=$3 report=results/${4:-dxil}.md
rm -rf gen
node wgsl.ts gen/wgsl

mkdir -p gen/hlsl/tint
for f in gen/wgsl/*.wgsl; do
  "$tintHlsl" "$f" "gen/hlsl/tint/$(basename "$f" .wgsl).hlsl"
done
./naga.sh "$wgpu" gen/hlsl/naga gen/wgsl/*.wgsl
./naga.sh "$wgpu" gen/hlsl/naga-nobound --no-loop-bounding gen/wgsl/*.wgsl

# The generators drop comments, so this copies the license notice in the
# Kuwahara WGSL to each file made from it, with $1 before each line.
notice() {
  prefix=$1
  shift
  for f in "$@"; do
    { sed -n "/SPDX-FileCopyrightText/,/\*\//s|^|$prefix|p" gen/wgsl/kuwahara-loop.wgsl
      cat "$f"; } > "$f.tmp"
    mv "$f.tmp" "$f"
  done
}
notice "" gen/hlsl/*/kuwahara-*.hlsl

for base in naga naga-nobound; do
  node forms.ts "gen/hlsl/$base" "gen/hlsl/$base-fold" fold
  node forms.ts "gen/hlsl/$base" "gen/hlsl/$base-nogate" nogate
  node forms.ts "gen/hlsl/$base" "gen/hlsl/$base-fold-nogate" fold nogate
done
for dir in gen/hlsl/*; do node variants.ts "$dir"; done

./dxc.sh "$dxc" dawn gen/dxil/tint gen/hlsl/tint/*.hlsl
./dxc.sh "$dxc" dawn-fast gen/dxil/tint-fast gen/hlsl/tint/*.hlsl
for dir in gen/hlsl/naga*; do
  ./dxc.sh "$dxc" wgpu "gen/dxil/$(basename "$dir")" "$dir"/*.hlsl
done
notice "; " gen/dxil/*/kuwahara-*.ll
version=$(docker run --rm --platform linux/amd64 -v "$(cd "$dxc" && pwd)":/dxc:ro \
  -e LD_LIBRARY_PATH=/dxc/lib debian:stable-slim /dxc/bin/dxc --version)
{ echo "DXC: \`$version\`"; echo; node report.ts gen; } > "$report"
