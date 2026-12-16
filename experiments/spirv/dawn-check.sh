#!/bin/sh
# Compares Dawn's SPIR-V, from dawn-spv.ts, with tint-spv's for the same
# kernel, and prints one line per kernel and device.
# Usage: dawn-check.sh <dir with spirv-as, spirv-val, and spirv-dis>
# The Dawn in the webgpu npm package predates maximal reconvergence, so this
# compares with gen/spv/tint-noreconv. Dawn numbers the Kuwahara kernel's
# bindings with buffers before textures, where tint-spv keeps the WGSL
# numbers, so lines that set a Binding decoration are left out. Dawn's log
# sometimes repeats or cuts parts of a long disassembly, and a dump that
# doesn't assemble to a valid module is reported as garbled.
set -e
cd "$(dirname "$0")"
tools=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for dump in gen/dawn/*/*.spvasm; do
  device=$(basename "$(dirname "$dump")") name=$(basename "$dump" .spvasm)
  label="$device $name:"
  if ! "$tools/spirv-as" --target-env vulkan1.1spv1.4 "$dump" -o "$tmp/dawn.spv" 2>/dev/null ||
    ! "$tools/spirv-val" --target-env vulkan1.1spv1.4 "$tmp/dawn.spv" 2>/dev/null; then
    echo "$label garbled"
    continue
  fi
  "$tools/spirv-dis" "gen/spv/tint-noreconv/$name.spv" -o "$tmp/tint.spvasm"
  sed 's/^ *//' "$dump" | grep -v ' Binding ' > "$tmp/a"
  sed 's/^ *//' "$tmp/tint.spvasm" | grep -v ' Binding ' > "$tmp/b"
  if cmp -s "$tmp/a" "$tmp/b"; then
    echo "$label identical"
  else
    echo "$label differs in $(diff "$tmp/a" "$tmp/b" | grep -c '^[<>]') lines"
  fi
done
