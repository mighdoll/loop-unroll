#!/bin/sh
# Runs both sweeps on the local GPU. Needs Xcode, but not the Metal Toolchain.
# GuardSweep variants are main loop : init and sum loops : loop guard.
set -e
cd "$(dirname "$0")"
mkdir -p out/hint out/guard
for s in Hint Guard; do
  dir=out/$(echo $s | tr A-Z a-z)
  swiftc -O ${s}Sweep.swift -o out/${s}Sweep
  ./out/${s}Sweep > $dir/times.txt
  python3 -I report.py $dir/times.txt $dir | tee results-$s.txt
done
