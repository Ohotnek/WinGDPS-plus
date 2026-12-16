#!/usr/bin/env bash
set -euo pipefail

if ! command -v geode >/dev/null 2>&1; then
    echo "ERROR: Geode CLI was not found in PATH." >&2
    exit 1
fi
if [[ -z "${GEODE_SDK:-}" || ! -d "${GEODE_SDK:-}" ]]; then
    echo "ERROR: GEODE_SDK must point to the Geode 1.8.0 SDK directory." >&2
    exit 1
fi
if [[ -z "${ANDROID_NDK_ROOT:-}" || ! -d "${ANDROID_NDK_ROOT:-}" ]]; then
    echo "ERROR: ANDROID_NDK_ROOT must point to the Android NDK directory." >&2
    exit 1
fi

geode sdk install-binaries -p android64
geode build -p android64
