#!/bin/sh
# Writes the HLSL that naga generates with wgpu's options for each WGSL file.
# Usage: naga.sh <wgpu checkout> <out dir> [--no-loop-bounding] wgsl/*.wgsl
# Builds naga-hlsl against <checkout>/naga, in $CARGO_TARGET_DIR if it's set.
set -e
cd "$(dirname "$0")"
checkout=$1 outDir=$2
shift 2
flag=
if [ "$1" = --no-loop-bounding ]; then flag=$1; shift; fi
cargo build -q --release --manifest-path naga-hlsl/Cargo.toml \
  --config "patch.crates-io.naga.path=\"$checkout/naga\""
bin=${CARGO_TARGET_DIR:-naga-hlsl/target}/release/naga-hlsl
mkdir -p "$outDir"
for f in "$@"; do
  "$bin" $flag "$f" "$outDir/$(basename "$f" .wgsl).hlsl"
done
