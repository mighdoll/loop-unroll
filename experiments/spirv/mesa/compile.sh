#!/bin/sh
# Compiles every module in gen/spv with Mesa's RADV and ANV drivers, through
# drm-shim, so that no GPU is needed. Runs in the image that the Dockerfile
# here builds, with the experiment directory mounted at /e and Mesa's built
# Intel stub at $INTEL_SHIM.
# Usage: compile.sh <device>...
# A device is radv:<AMDGPU_GPU_ID>, such as radv:navi31, or
# anv:<INTEL_STUB_GPU_PLATFORM>, such as anv:tgl.
# Writes gen/mesa/<device>/<generator>/<kernel>-<variant>/, with the driver's
# statistics in stats.txt and its representations beside them.
set -e
cd /e
gcc -O2 -Wall -o /tmp/vkpipe mesa/vkpipe.c -lvulkan
export MESA_SHADER_CACHE_DISABLE=true

for device in "$@"; do
  driver=${device%%:*} gpu=${device#*:}
  if [ "$driver" = radv ]; then
    export LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libamdgpu_noop_drm_shim.so AMDGPU_GPU_ID=$gpu
  else
    export LD_PRELOAD=$INTEL_SHIM INTEL_STUB_GPU_PLATFORM=$gpu
  fi
  for spv in gen/spv/*/*.spv; do
    gen=$(basename "$(dirname "$spv")") name=$(basename "$spv" .spv)
    layout=buffers
    case $name in kuwahara-*) layout=kuwahara ;; esac
    echo "$layout $spv gen/mesa/$driver-$gpu/$gen/$name"
  done | xargs -P 8 -L 1 sh -c 'mkdir -p "$2" && /tmp/vkpipe "$0" "$1" "$2" > "$2/stats.txt" 2> "$2/stderr.txt" || { echo "failed: $1 on $2"; cat "$2/stderr.txt"; }'
  echo "compiled for $device"
done
