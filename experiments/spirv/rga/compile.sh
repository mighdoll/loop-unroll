#!/bin/sh
# Compiles every module in gen/spv with Radeon GPU Analyzer's offline Vulkan
# mode, which runs AMD's LLVM-based pipeline compiler (amdllpc). Runs in an
# Ubuntu 24.04 x86_64 container with the experiment directory mounted at /e
# and the extracted RGA release at /rga.
# Usage: compile.sh <target>...   (such as gfx1100 or gfx1201)
# Writes gen/rga/<target>/<generator>/<kernel>-<variant>/, with the ISA and
# RGA's statistics.
set -e
cd /e
for target in "$@"; do
  for spv in gen/spv/*/*.spv; do
    gen=$(basename "$(dirname "$spv")") name=$(basename "$spv" .spv)
    echo "$target $spv gen/rga/$target/$gen/$name"
  done | xargs -P 6 -L 1 sh -c '
    rm -rf "$2" && mkdir -p "$2"
    # RGA keeps logs and a temporary file in $HOME/.rga, so each job gets its own.
    export HOME=$(mktemp -d)
    /rga/rga -s vk-spv-offline -c "$0" --isa "$2/isa.txt" -a "$2/stats.csv" \
      --comp "$1" > "$2/log.txt" 2>&1
    [ -f "$2/$0_isa_comp.txt" ] || { echo "failed: $1 for $0"; tail -3 "$2/log.txt"; }
    rm -rf "$HOME"'
  echo "compiled for $target"
done
