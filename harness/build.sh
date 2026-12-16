#!/bin/sh
# Builds the harness into build/harness. Needs Xcode's swiftc, and no packages.
set -e
cd "$(dirname "$0")"
mkdir -p build
swiftc -O -o build/harness Sources/*.swift
