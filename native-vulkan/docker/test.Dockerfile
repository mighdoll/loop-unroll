# Runs the program on Mesa's lavapipe, a Vulkan driver that runs on the CPU,
# for the architecture of the machine that builds the image.
FROM debian:trixie
RUN apt-get update && apt-get install -y --no-install-recommends \
      gcc libc6-dev libvulkan-dev libvulkan1 mesa-vulkan-drivers vulkan-tools \
    && rm -rf /var/lib/apt/lists/*
