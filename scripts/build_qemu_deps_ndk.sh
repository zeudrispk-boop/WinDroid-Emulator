#!/usr/bin/env bash
set -euo pipefail

ANDROID_API="${ANDROID_API:-28}"
NDK_PATH="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"

if [ -z "$NDK_PATH" ] || [ ! -d "$NDK_PATH" ]; then
    echo "ERROR: Set ANDROID_NDK_HOME to your Android NDK r26+ directory."
    exit 1
fi

PREFIX="${QEMU_DEPS_PREFIX:-/tmp/windroid-qemu-deps-arm64}"
BUILD_ROOT="/tmp/windroid-deps-build"
mkdir -p "$PREFIX" "$BUILD_ROOT"

HOST_TAG="linux-x86_64"
TOOLCHAIN="${NDK_PATH}/toolchains/llvm/prebuilt/${HOST_TAG}"
export CC="${TOOLCHAIN}/bin/aarch64-linux-android${ANDROID_API}-clang"
export CXX="${TOOLCHAIN}/bin/aarch64-linux-android${ANDROID_API}-clang++"
export AR="${TOOLCHAIN}/bin/llvm-ar"
export RANLIB="${TOOLCHAIN}/bin/llvm-ranlib"
export STRIP="${TOOLCHAIN}/bin/llvm-strip"
export PKG_CONFIG_LIBDIR="${PREFIX}/lib/pkgconfig:${PREFIX}/lib64/pkgconfig"
export PKG_CONFIG_PATH="${PKG_CONFIG_LIBDIR}"

CROSS_FILE="${BUILD_ROOT}/android-arm64-meson.ini"
cat > "$CROSS_FILE" <<MESON
[binaries]
c = '${CC}'
cpp = '${CXX}'
ar = '${AR}'
strip = '${STRIP}'
pkg-config = 'pkg-config'

[host_machine]
system = 'android'
cpu_family = 'aarch64'
cpu = 'armv8-a'
endian = 'little'

[built-in options]
c_args = ['-I${PREFIX}/include', '-fPIC']
cpp_args = ['-I${PREFIX}/include', '-fPIC']
c_link_args = ['-L${PREFIX}/lib']
cpp_link_args = ['-L${PREFIX}/lib']
MESON

JOBS="$(nproc)"

cd "$BUILD_ROOT"
if [ ! -f "${PREFIX}/lib/libz.a" ]; then
    curl -fLO https://zlib.net/zlib-1.3.1.tar.gz
    rm -rf zlib-1.3.1 && tar -xf zlib-1.3.1.tar.gz
    cd zlib-1.3.1
    CFLAGS="-fPIC" CHOST=aarch64-linux-android ./configure --prefix="$PREFIX" --static
    make -j"$JOBS" && make install
fi

cd "$BUILD_ROOT"
if [ ! -f "${PREFIX}/lib/libffi.a" ]; then
    curl -fLO https://github.com/libffi/libffi/releases/download/v3.4.6/libffi-3.4.6.tar.gz
    rm -rf libffi-3.4.6 && tar -xf libffi-3.4.6.tar.gz
    cd libffi-3.4.6
    CFLAGS="-fPIC" ./configure --host=aarch64-linux-android --prefix="$PREFIX" --enable-static --disable-shared --disable-docs
    make -j"$JOBS" && make install
fi

cd "$BUILD_ROOT"
if [ ! -f "${PREFIX}/lib/libpcre2-8.a" ]; then
    curl -fLO https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.43/pcre2-10.43.tar.gz
    rm -rf pcre2-10.43 && tar -xf pcre2-10.43.tar.gz
    cd pcre2-10.43
    CFLAGS="-fPIC" ./configure --host=aarch64-linux-android --prefix="$PREFIX" --enable-static --disable-shared --disable-jit
    make -j"$JOBS" && make install
fi

cd "$BUILD_ROOT"
if [ ! -f "${PREFIX}/lib/libglib-2.0.a" ]; then
    curl -fLO https://download.gnome.org/sources/glib/2.80/glib-2.80.5.tar.xz
    rm -rf glib-2.80.5 && tar -xf glib-2.80.5.tar.xz
    cd glib-2.80.5
    meson setup build \
        --cross-file "$CROSS_FILE" \
        --prefix="$PREFIX" \
        --libdir=lib \
        --default-library=static \
        -Dtests=false \
        -Dnls=disabled \
        -Dselinux=disabled \
        -Dxattr=false \
        -Dlibelf=disabled
    ninja -C build -j"$JOBS"
    ninja -C build install
fi

cd "$BUILD_ROOT"
if [ ! -f "${PREFIX}/lib/libpixman-1.a" ]; then
    curl -fLO https://www.cairographics.org/releases/pixman-0.43.4.tar.gz
    rm -rf pixman-0.43.4 && tar -xf pixman-0.43.4.tar.gz
    cd pixman-0.43.4
    meson setup build \
        --cross-file "$CROSS_FILE" \
        --prefix="$PREFIX" \
        --libdir=lib \
        --default-library=static \
        -Dtests=disabled \
        -Ddemos=disabled
    ninja -C build -j"$JOBS"
    ninja -C build install
fi
