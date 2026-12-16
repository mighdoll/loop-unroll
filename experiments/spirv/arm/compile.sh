#!/bin/sh
# Compiles modules in gen/spv with the Mali Offline Compiler, which reports
# register use, stack use, and cycle estimates rather than machine code. Runs
# in an Ubuntu 24.04 x86_64 container, with the compiler's directory
# (mali_offline_compiler in Arm Performance Studio) mounted at /malioc,
# gen/spv at /spv, and an output directory at /out.
# Usage: compile.sh <core>... -- <generator>...
# A core is a name from `malioc --list`, such as Mali-G715.
# Writes /out/<core>/<generator>/<kernel>-<variant>.json, and the compiler's
# messages beside each in a .txt file.
set -e
cores= gens= seen=
for arg in "$@"; do
  if [ "$arg" = -- ]; then seen=1
  elif [ -z "$seen" ]; then cores="$cores|$arg"
  else gens="$gens $arg"
  fi
done
# Core names can contain spaces, such as "Mali G1", so they're split on "|".
echo "${cores#|}" | tr '|' '\n' | while IFS= read -r core; do
  dir=$(echo "$core" | tr ' ' '_')
  for gen in $gens; do
    mkdir -p "/out/$dir/$gen"
    for spv in /spv/$gen/*.spv; do
      echo "$spv"
    done | xargs -P 6 -I % sh -c '
      name=$(basename "%" .spv)
      /malioc/malioc --vulkan --compute --spirv --format json -d -c "$0" "%" \
        > "$1/$name.json" 2> "$1/$name.txt" ||
        echo "failed: % on $0"' "$core" "/out/$dir/$gen"
  done
  echo "compiled for $core"
done
