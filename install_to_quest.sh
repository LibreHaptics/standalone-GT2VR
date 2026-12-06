#!/usr/bin/env bash
# =============================================================================
# Quest Sideloading Helper for GT2VR + LibreHaptics (Gran Turismo 2 VR)
# Installs the built APK as io.github.gt2pc.quest.
# =============================================================================
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VERSION_NAME="1.1.1.1"
APK_STAGED="${ROOT_DIR}/GT2VR-${VERSION_NAME}-arm64.apk"
APK_RELEASE="${ROOT_DIR}/android/app/build/outputs/apk/release/app-release.apk"
APK_DEBUG="${ROOT_DIR}/android/app/build/outputs/apk/debug/app-debug.apk"
APK_PATH=""

for arg in "$@"; do
    case "$arg" in
        --debug) APK_PATH="${APK_DEBUG}" ;;
        --release)
            if [[ -f "${APK_STAGED}" ]]; then
                APK_PATH="${APK_STAGED}"
            else
                APK_PATH="${APK_RELEASE}"
            fi
            ;;
        -h|--help)
            echo "Usage: $0 [--release|--debug]"
            echo ""
            echo "Installs GT2VR (${VERSION_NAME}, io.github.gt2pc.quest) via ADB."
            echo "IMPORTANT: If switching from upstream GT2 VR with a different signing key,"
            echo "back up saves (TRANSFER_QUEST_SAVES_TO_PC.bat) and disc files BEFORE uninstalling."
            exit 0
            ;;
        *)
            echo "Unknown option: $arg" >&2
            exit 1
            ;;
    esac
done

if [[ -z "${APK_PATH}" ]]; then
    if [[ -f "${APK_STAGED}" ]]; then
        APK_PATH="${APK_STAGED}"
    elif [[ -f "${APK_RELEASE}" ]]; then
        APK_PATH="${APK_RELEASE}"
    elif [[ -f "${APK_DEBUG}" ]]; then
        APK_PATH="${APK_DEBUG}"
    else
        echo "ERROR: No built APK found. Run ./build_gt2vr_lh.sh first." >&2
        exit 1
    fi
fi

echo "Checking connected ADB device..."
if ! adb get-state >/dev/null 2>&1; then
    echo "ERROR: No Meta Quest detected over ADB. Connect USB and accept the RSA prompt." >&2
    exit 1
fi

echo "Installing ${APK_PATH} ..."
if ! adb install -r "${APK_PATH}"; then
    echo "" >&2
    echo "===========================================================================" >&2
    echo "WARNING: Installation failed (likely signing key mismatch with upstream)." >&2
    echo "Uninstalling io.github.gt2pc.quest DELETES Android app-private storage:" >&2
    echo "  - /data/data/io.github.gt2pc.quest/files/saves (career & settings)" >&2
    echo "  - /sdcard/Android/data/io.github.gt2pc.quest/files (imported disc data)" >&2
    echo "" >&2
    echo "Back up your saves first (see TRANSFER_QUEST_SAVES_TO_PC.bat) and save a" >&2
    echo "copy of your disc files, then uninstall and install:" >&2
    echo "  adb uninstall io.github.gt2pc.quest && adb install \"${APK_PATH}\"" >&2
    echo "===========================================================================" >&2
    exit 1
fi

echo "[OK] Done! Start LibreHaptics Player Lite first, then launch GT2 VR on your Quest."
