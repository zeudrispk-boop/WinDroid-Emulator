#!/usr/bin/env bash
set -euo pipefail

QEMU_VERSION="8.2.7"
ANDROID_API="${ANDROID_API:-28}"
NDK_PATH="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"

if [ -z "$NDK_PATH" ] || [ ! -d "$NDK_PATH" ]; then
    echo "ERROR: Set ANDROID_NDK_HOME to your Android NDK r26+ directory."
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "$SCRIPT_DIR")"
JNILIBS_DIR="$ROOT_DIR/android-app/src/main/jniLibs/arm64-v8a"
WORK_DIR="${ROOT_DIR}/build-qemu-ndk"

HOST_TAG="linux-x86_64"
TOOLCHAIN="${NDK_PATH}/toolchains/llvm/prebuilt/${HOST_TAG}"
CC="${TOOLCHAIN}/bin/aarch64-linux-android${ANDROID_API}-clang"
CXX="${TOOLCHAIN}/bin/aarch64-linux-android${ANDROID_API}-clang++"
AR="${TOOLCHAIN}/bin/llvm-ar"
STRIP="${TOOLCHAIN}/bin/llvm-strip"

mkdir -p "$WORK_DIR" "$JNILIBS_DIR"
cd "$WORK_DIR"

if [ ! -f "qemu-${QEMU_VERSION}.tar.xz" ]; then
    curl -fLO "https://download.qemu.org/qemu-${QEMU_VERSION}.tar.xz"
fi

rm -rf "qemu-${QEMU_VERSION}"
tar -xf "qemu-${QEMU_VERSION}.tar.xz"
cd "qemu-${QEMU_VERSION}"

DEPS_PREFIX="${QEMU_DEPS_PREFIX:-/tmp/windroid-qemu-deps-arm64}"
EXTRA_CFLAGS=""
EXTRA_LDFLAGS=""
if [ -d "$DEPS_PREFIX/lib/pkgconfig" ]; then
    export PKG_CONFIG_LIBDIR="${DEPS_PREFIX}/lib/pkgconfig:${DEPS_PREFIX}/lib64/pkgconfig"
    export PKG_CONFIG_PATH="${PKG_CONFIG_LIBDIR}"
    EXTRA_CFLAGS="-I${DEPS_PREFIX}/include"
    EXTRA_LDFLAGS="-L${DEPS_PREFIX}/lib"
fi

mkdir -p build && cd build
CC="$CC" CXX="$CXX" AR="$AR" ../configure \
    --cross-prefix=aarch64-linux-android- \
    --host=aarch64-linux-android \
    --target-list=x86_64-softmmu \
    --enable-tcg \
    --enable-vnc \
    --disable-gtk \
    --disable-sdl \
    --disable-spice \
    --disable-docs \
    --disable-werror \
    --extra-cflags="$EXTRA_CFLAGS" \
    --extra-ldflags="$EXTRA_LDFLAGS"

ninja -j"$(nproc)" qemu-system-x86_64 qemu-img

cp qemu-system-x86_64 "$JNILIBS_DIR/libqemu_system_x86_64.so"
cp qemu-img "$JNILIBS_DIR/libqemu_img.so"
"$STRIP" "$JNILIBS_DIR/libqemu_system_x86_64.so" "$JNILIBS_DIR/libqemu_img.so"
