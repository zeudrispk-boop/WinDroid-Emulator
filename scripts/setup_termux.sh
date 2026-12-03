#!/data/data/com.termux/files/usr/bin/bash
set -euo pipefail

echo "=== WinDroid Emulator: Termux Setup & Native Engine Build ==="
pkg update -y
pkg install -y clang cmake ninja pkg-config qemu-system-x86-64-headless qemu-utils

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$ROOT_DIR/build-termux"

mkdir -p "$BUILD_DIR"
cmake -S "$ROOT_DIR/emulator-core" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j2

echo ""
echo "=== Running Host Diagnostic ==="
"$BUILD_DIR/windroid_cli_test"
