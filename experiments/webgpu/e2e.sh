#!/bin/sh
# Times the rolled and manual WGSL through Dawn, wgpu, and the system's WebKit,
# then the same MSL in the harness, and prints the comparison. Run after run.sh.
# Usage: e2e.sh <wgpu checkout>
# Builds wgpu-time against <checkout>/wgpu, in $CARGO_TARGET_DIR if it's set.
set -e
cd "$(dirname "$0")"
checkout=$1
lock="lockf -k /tmp/gpu-timing.lock"
cargo build -q --release --manifest-path wgpu-time/Cargo.toml \
  --config "patch.crates-io.wgpu.path=\"$checkout/wgpu\""
wgsl=$(for n in 8 16 24 32; do echo wgsl/n$n-rolled.wgsl wgsl/n$n-manual.wgsl; done)
$lock node dawn-time.ts gen/e2e-dawn $wgsl
$lock "${CARGO_TARGET_DIR:-wgpu-time/target}/release/wgpu-time" gen/e2e-wgpu $wgsl
swiftc -O -o gen/webkit-time WebKitTime.swift
$lock gen/webkit-time gen/e2e-webkit $wgsl
# The harness takes the GPU lock itself, so it must not run under lockf.
for n in 8 16 24 32; do
  ../../harness/build/harness --output-dir gen/e2e-harness gen/e2e-n$n.json > results/e2e-n$n.txt
done
node e2e-report.ts | tee results/e2e.txt
