#!/data/data/com.termux/files/usr/bin/bash
set -euo pipefail

# Compiles QEMU 8.2.7 LTS from source in Termux with low-RAM (-j2) and x86_64-only target
# to fit comfortably inside devices with ~15-19 GB free storage and 3.6-4 GB RAM.

QEMU_VERSION="8.2.7"
WORK_DIR="${HOME}/windroid-qemu-build"
PREFIX_DIR="${HOME}/windroid-qemu-out"

pkg update -y
pkg install -y clang cmake ninja meson pkg-config python glib pixman zlib libslirp curl tar xz-utils

mkdir -p "$WORK_DIR" "$PREFIX_DIR"
cd "$WORK_DIR"

if [ ! -f "qemu-${QEMU_VERSION}.tar.xz" ]; then
    curl -fLO "https://download.qemu.org/qemu-${QEMU_VERSION}.tar.xz"
fi

rm -rf "qemu-${QEMU_VERSION}"
tar -xf "qemu-${QEMU_VERSION}.tar.xz"
cd "qemu-${QEMU_VERSION}"

mkdir -p build && cd build
../configure \
    --prefix="$PREFIX_DIR" \
    --target-list=x86_64-softmmu \
    --enable-tcg \
    --enable-slirp \
    --enable-vnc \
    --disable-gtk \
    --disable-sdl \
    --disable-spice \
    --disable-docs \
    --disable-werror

# Use -j2 to avoid OOM on 3.6-4 GB RAM devices
ninja -j2
ninja install

echo "QEMU ${QEMU_VERSION} installed to ${PREFIX_DIR}"
echo "Cleaning temporary build files to reclaim disk space..."
cd "$WORK_DIR"
rm -rf "qemu-${QEMU_VERSION}" "qemu-${QEMU_VERSION}.tar.xz"
echo "Done!"
