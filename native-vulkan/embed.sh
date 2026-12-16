#!/bin/sh
# Writes a C file that embeds each module in spv/ as an array of 32-bit
# words, for spirv_module() in src/spirv.c.
# Usage: embed.sh <spv dir> <out.c>
# od prints bytes, which awk joins into words in little-endian order, as
# SPIR-V files are written. Every target of this program is little-endian.
set -e
spv=$1 out=$2
{
  echo "/* Written by embed.sh from the modules in spv/. */"
  echo '#include "spirv.h"'
  i=0
  for f in "$spv"/*/*.spv; do
    echo "static const uint32_t m$i[] = {"
    od -An -v -tx1 "$f" | awk '{
      for (i = 1; i <= NF; i += 4) printf "0x%s%s%s%s,", $(i + 3), $(i + 2), $(i + 1), $i
      print ""
    }'
    echo "};"
    i=$((i + 1))
  done
  echo "const SpvModule spvModules[] = {"
  i=0
  for f in "$spv"/*/*.spv; do
    echo "    {\"$(basename "$(dirname "$f")")/$(basename "$f" .spv)\", m$i, sizeof m$i / 4},"
    i=$((i + 1))
  done
  echo "};"
  echo "const int spvModuleCount = $i;"
} > "$out"
