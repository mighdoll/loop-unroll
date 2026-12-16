# Mesa's Vulkan drivers from Debian sid, with what it takes to build
# vkpipe.c and Mesa's Intel stub driver.
FROM --platform=linux/amd64 debian:sid
RUN apt-get update && apt-get install -y --no-install-recommends \
      mesa-vulkan-drivers mesa-drm-shim libvulkan1 libvulkan-dev gcc libc6-dev \
      meson ninja-build pkg-config python3-mako python3-yaml python3-packaging \
      libdrm-dev flex bison libexpat1-dev zlib1g-dev libzstd-dev g++ \
      ca-certificates git \
    && rm -rf /var/lib/apt/lists/*
