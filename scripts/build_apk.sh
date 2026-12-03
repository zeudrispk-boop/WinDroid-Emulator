#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "$SCRIPT_DIR")"
cd "$ROOT_DIR"

MODE="${1:-debug}"

if [ ! -x "./gradlew" ]; then
    if command -v gradle >/dev/null 2>&1; then
        gradle wrapper --gradle-version 8.7
    else
        echo "ERROR: Neither ./gradlew nor system 'gradle' was found."
        exit 1
    fi
fi

if [ "$MODE" = "release" ]; then
    ./gradlew :android-app:assembleRelease
    echo "Release APK: android-app/build/outputs/apk/release/"
else
    ./gradlew :android-app:assembleDebug
    echo "Debug APK: android-app/build/outputs/apk/debug/android-app-debug.apk"
fi
