# Builds the Linux and Windows x86_64 binaries. Ubuntu 20.04 has glibc 2.31,
# so the Linux binary runs on Ubuntu 20.04, Debian 11, and anything newer.
FROM --platform=linux/amd64 ubuntu:20.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      gcc libc6-dev libvulkan-dev gcc-mingw-w64-x86-64 binutils-mingw-w64-x86-64 zip \
    && rm -rf /var/lib/apt/lists/*
# MinGW's headers don't include Vulkan's, and Ubuntu's are in /usr/include
# beside glibc's, so MinGW gets a copy of its own.
RUN mkdir /mingw-vulkan && cp -r /usr/include/vulkan /mingw-vulkan/
