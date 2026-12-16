#!/bin/sh
# Builds loop-unroll-vulkan into build/.
# Usage: ./build.sh <target>...
#   linux    Linux x86_64, in Docker
#   windows  Windows x86_64, in Docker with MinGW
#   android  Android arm64 and 32-bit arm, with the NDK in $ANDROID_NDK_HOME
#   test     the conclusion tests, and a short run on Mesa's lavapipe, in
#            Docker for this machine's architecture
#   dist     build/loop-unroll-vulkan.zip, with the binaries that are in
#            build/, README.md, the license, and the source
set -e
cd "$(dirname "$0")"
cflags="-std=c11 -O2 -Wall -Wextra -Isrc"
if [ $# = 0 ]; then
  sed -n '2,12p' "$0" >&2
  exit 2
fi

# Runs a command in a container of the image that docker/<name>.Dockerfile
# describes, with this directory as the working directory.
in_docker() { # platform name command
  docker build -q --platform "$1" -t "loop-unroll-vulkan-$2" -f "docker/$2.Dockerfile" docker \
    > /dev/null
  docker run --rm --platform "$1" --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD":/src -w /src \
    "loop-unroll-vulkan-$2" sh -c "$3"
}

for target in "$@"; do
  case $target in
    compile) # compile <cc> <out> [flags], as the targets below run it
      shift
      cc=$1 out=$2
      shift 2
      mkdir -p "$(dirname "$out")"
      ./embed.sh spv build/spv_data.c
      # shellcheck disable=SC2086
      $cc $cflags src/*.c build/spv_data.c -o "$out" "$@"
      echo "$out"
      exit ;;
    linux)
      in_docker linux/amd64 build \
        "./build.sh compile gcc build/loop-unroll-linux-x86_64 -s -ldl -lm" ;;
    windows)
      in_docker linux/amd64 build "./build.sh compile \
        'x86_64-w64-mingw32-gcc -I/mingw-vulkan -D__USE_MINGW_ANSI_STDIO=1' \
        build/loop-unroll-windows-x86_64.exe -s -static" ;;
    android)
      ndk=${ANDROID_NDK_HOME:-$ANDROID_NDK_ROOT}
      bin=$(echo "$ndk"/toolchains/llvm/prebuilt/*/bin)
      if [ ! -x "$bin/clang" ]; then
        echo "Set ANDROID_NDK_HOME to the Android NDK's directory." >&2
        exit 1
      fi
      # API level 24 is Android 7. The program checks for Vulkan 1.1 when
      # it runs.
      ./build.sh compile "$bin/aarch64-linux-android24-clang" \
        build/loop-unroll-android-arm64 -s -ldl -lm
      ./build.sh compile "$bin/armv7a-linux-androideabi24-clang" \
        build/loop-unroll-android-arm -s -ldl -lm ;;
    test)
      arch=$(docker version --format '{{.Server.Arch}}')
      in_docker "linux/$arch" test "
        ./build.sh compile gcc build/test/loop-unroll -ldl -lm &&
        gcc $cflags test/verdict_test.c src/verdict.c -o build/test/verdict_test &&
        build/test/verdict_test &&
        build/test/loop-unroll --kernels array-8,noise-8 --rounds 4 \
          --out build/test/lavapipe.txt" ;;
    dist)
      rm -rf build/dist
      mkdir -p build/dist
      for f in build/loop-unroll-linux-* build/loop-unroll-windows-* build/loop-unroll-android-*; do
        if [ -f "$f" ]; then cp "$f" build/dist/; fi
      done
      cp README.md build/dist/
      cp ../LICENSES/GPL-2.0-or-later.txt build/dist/LICENSE-GPL-2.0-or-later.txt
      # The source of the program and of the SPIR-V that it embeds.
      (cd .. && git ls-files -co --exclude-standard native-vulkan LICENSES \
        web/src/Kernels.ts web/src/Kuwahara.ts web/src/Loops.ts web/src/TestImage.ts \
        experiments/spirv/wgsl.ts experiments/spirv/hint.py experiments/spirv/build-tint.sh \
        | tar -czf native-vulkan/build/dist/source.tar.gz -T -)
      rm -f build/loop-unroll-vulkan.zip
      (cd build/dist && zip -q ../loop-unroll-vulkan.zip ./*)
      echo build/loop-unroll-vulkan.zip ;;
    *)
      sed -n '2,12p' "$0" >&2
      exit 2 ;;
  esac
done
