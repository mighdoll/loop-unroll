#!/bin/sh
# Regenerates the WGSL, the MSL from Tint, naga, and the system's WebKit, and
# the variants, then checks native code and times every variant in the harness.
# Results go to results/.
# Usage: [U32=1] run.sh <wgpu checkout> <wgpu checkout with naga-counted-loop.patch>
# U32=1 also records the compiler crash with the hinted u32 counter.
# Builds naga-msl in $CARGO_TARGET_DIR if it's set.
set -e
cd "$(dirname "$0")"
base=$1 fix=$2
harness=../../harness/build/harness
mkdir -p results

node wgsl.ts
node tint.ts wgsl/*.wgsl
node tint.ts --renamed wgsl/*.wgsl
./naga.sh "$base" gen/naga wgsl/*.wgsl
./naga.sh "$base" gen/naga-nobound --no-loop-bounding wgsl/*.wgsl
./naga.sh "$fix" gen/naga-fix wgsl/*.wgsl
swiftc -O -o gen/webkit-msl WebKitMsl.swift
gen/webkit-msl gen/webkit wgsl/*.wgsl
node variants.ts

# preserveInvariance, which wgpu sets and the harness can't. The hinted u32
# kernels are left out, because they crash Metal's compiler service.
swiftc -O -parse-as-library -o gen/code-hash CodeHash.swift ../../harness/Sources/NativeCode.swift
gen/code-hash --lang 4.0 k $(ls gen/naga*/n*.metal | grep -v 'naga-u32/.*hinted') > results/invariance.txt

for n in 8 16 24 32; do
  $harness --code-only gen/n$n-renamed.json > results/renamed-n$n.txt
  # Expected to fail: the hinted u32 kernel crashes the compiler service,
  # after it grows to about 12 GB, and Metal retries for minutes.
  if [ -n "$U32" ]; then
    $harness --code-only gen/n$n-u32.json > results/u32-n$n.txt 2>&1 || true
  fi
  $harness gen/n$n.json > results/n$n.txt
  $harness gen/n$n-webkit.json > results/webkit-n$n.txt
done
