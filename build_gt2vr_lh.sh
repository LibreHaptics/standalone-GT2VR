#!/usr/bin/env bash
# =============================================================================
# Build & Verification Script for GT2VR + LibreHaptics (Meta Quest arm64-v8a)
# Gran Turismo 2 VR (dubrovskiy-yevhen-stakelogic/gt-2-pc v1.1.1 fork)
# =============================================================================
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_TYPE="${1:-Release}" # Release or Debug
VERSION_NAME="1.1.1.1"
VERSION_CODE="63"
NDK_VERSION="27.2.12479018"

export JAVA_HOME="${JAVA_HOME:-${HOME}/Android/Jdk21}"
export ANDROID_HOME="${ANDROID_HOME:-${HOME}/Android/Sdk}"
export ANDROID_SDK_ROOT="${ANDROID_HOME}"

# Resolve glslc (PATH, pinned NDK shader-tools, or newest installed NDK shader-tools)
GLSLC_BIN="$(command -v glslc || true)"
if [[ -z "${GLSLC_BIN}" && -x "${ANDROID_HOME}/ndk/${NDK_VERSION}/shader-tools/linux-x86_64/glslc" ]]; then
    GLSLC_BIN="${ANDROID_HOME}/ndk/${NDK_VERSION}/shader-tools/linux-x86_64/glslc"
fi
if [[ -z "${GLSLC_BIN}" ]]; then
    GLSLC_BIN="$(find "${ANDROID_HOME}/ndk" -path "*/shader-tools/*/glslc" 2>/dev/null | sort -V | tail -n 1 || true)"
fi
if [[ -z "${GLSLC_BIN}" || ! -x "${GLSLC_BIN}" ]]; then
    echo "ERROR: 'glslc' (Vulkan shader compiler) was not found." >&2
    echo "Install it via 'sudo apt-get install glslc' (or Vulkan SDK / Android NDK shader-tools) and re-run." >&2
    exit 1
fi
export PATH="$(dirname "${GLSLC_BIN}"):${JAVA_HOME}/bin:${PATH}"

echo "=== [1/4] Compiling & running native C++20 unit + UDP loopback tests ==="
TEST_BIN="${ROOT_DIR}/build_test_lh_gt2vr"
g++ -std=c++20 -Wall -Wextra -Werror -O2 \
    -I"${ROOT_DIR}/tools/gt2game" \
    "${ROOT_DIR}/test_lh_gt2vr.cpp" \
    "${ROOT_DIR}/tools/gt2game/VrLibreHaptics.cpp" \
    -lm -o "${TEST_BIN}"
"${TEST_BIN}"
rm -f "${TEST_BIN}"

echo ""
echo "=== [2/4] Building GT2VR APK (${BUILD_TYPE}, arm64-v8a) using glslc=${GLSLC_BIN} ==="
pushd "${ROOT_DIR}/android" >/dev/null
if [[ -x "./gradlew" ]]; then
    ./gradlew "assemble${BUILD_TYPE}" --no-daemon "${@:2}"
elif command -v gradle >/dev/null 2>&1; then
    gradle "assemble${BUILD_TYPE}" --no-daemon "${@:2}"
else
    echo "ERROR: Neither android/gradlew nor system 'gradle' was found." >&2
    exit 1
fi
popd >/dev/null

APK_LOWER="$(echo "${BUILD_TYPE}" | tr '[:upper:]' '[:lower:]')"
BUILT_APK="${ROOT_DIR}/android/app/build/outputs/apk/${APK_LOWER}/app-${APK_LOWER}.apk"
if [[ ! -f "${BUILT_APK}" ]]; then
    BUILT_APK="$(find "${ROOT_DIR}/android/app/build/outputs/apk/${APK_LOWER}" -maxdepth 1 -name "*.apk" ! -name "*unsigned*" | head -n 1 || true)"
fi
if [[ -z "${BUILT_APK}" || ! -f "${BUILT_APK}" ]]; then
    echo "ERROR: Expected signed APK not found under ${ROOT_DIR}/android/app/build/outputs/apk/${APK_LOWER}" >&2
    find "${ROOT_DIR}/android/app/build/outputs/apk" -name "*.apk" 2>/dev/null || true
    exit 1
fi

echo ""
echo "=== [3/4] Staging release artifact ==="
FINAL_APK="${BUILT_APK}"
if [[ "${APK_LOWER}" == "release" ]]; then
    RELEASE_COPY="${ROOT_DIR}/GT2VR-${VERSION_NAME}-arm64.apk"
    cp -f "${BUILT_APK}" "${RELEASE_COPY}"
    FINAL_APK="${RELEASE_COPY}"
    echo "Copied release APK to: ${RELEASE_COPY}"
fi

echo ""
echo "=== [4/4] Verifying APK contents, metadata, signature & LibreHaptics symbols ==="
ls -lh "${FINAL_APK}"

APK_LISTING="$(unzip -l "${FINAL_APK}")"
echo "Native arm64-v8a libraries:"
grep -E "lib/arm64-v8a/.*\.so$" <<< "${APK_LISTING}"
grep -q "lib/arm64-v8a/libgt2game.so" <<< "${APK_LISTING}" || {
    echo "ERROR: Missing lib/arm64-v8a/libgt2game.so in APK!" >&2
    exit 1
}

APKSIGNER_BIN="${ANDROID_HOME}/build-tools/35.0.0/apksigner"
if [[ ! -x "${APKSIGNER_BIN}" ]]; then
    APKSIGNER_BIN="$(find "${ANDROID_HOME}/build-tools" -name apksigner | sort -V | tail -n 1)"
fi
echo "Verifying APK signature with ${APKSIGNER_BIN}:"
"${APKSIGNER_BIN}" verify --verbose --print-certs "${FINAL_APK}"

AAPT2_BIN="${ANDROID_HOME}/build-tools/35.0.0/aapt2"
if [[ ! -x "${AAPT2_BIN}" ]]; then
    AAPT2_BIN="$(find "${ANDROID_HOME}/build-tools" -name aapt2 | sort -V | tail -n 1)"
fi
echo "APK manifest metadata:"
AAPT2_BADGING="$("${AAPT2_BIN}" dump badging "${FINAL_APK}")"
BADGING_LINE="$(printf '%s\n' "${AAPT2_BADGING}" | head -n 1)"
printf '%s\n' "${BADGING_LINE}"
grep -q "name='io.github.gt2pc.quest'" <<< "${BADGING_LINE}" || {
    echo "ERROR: Unexpected package name in APK badging!" >&2
    exit 1
}
grep -q "versionCode='${VERSION_CODE}'" <<< "${BADGING_LINE}" || {
    echo "ERROR: Expected versionCode='${VERSION_CODE}' in APK badging!" >&2
    exit 1
}
grep -q "versionName='${VERSION_NAME}'" <<< "${BADGING_LINE}" || {
    echo "ERROR: Expected versionName='${VERSION_NAME}' in APK badging!" >&2
    exit 1
}

TMP_SO_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_SO_DIR}"' EXIT
unzip -q -j "${FINAL_APK}" "lib/arm64-v8a/libgt2game.so" -d "${TMP_SO_DIR}"

NM_BIN="${ANDROID_HOME}/ndk/${NDK_VERSION}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm"
if [[ ! -x "${NM_BIN}" ]]; then
    NM_BIN="$(find "${ANDROID_HOME}/ndk" -path "*/toolchains/llvm/prebuilt/*/bin/llvm-nm" | sort -V | tail -n 1)"
fi
echo "Checking LibreHaptics symbols in libgt2game.so (${NM_BIN}):"
LH_SYMS="$("${NM_BIN}" -D "${TMP_SO_DIR}/libgt2game.so" 2>/dev/null | grep -E "LH_GT2_|lh_udp_" || true)"
if [[ -z "${LH_SYMS}" ]]; then
    LH_SYMS="$("${NM_BIN}" "${TMP_SO_DIR}/libgt2game.so" 2>/dev/null | grep -E "LH_GT2_|lh_udp_" || true)"
fi
grep -q "LH_GT2_" <<< "${LH_SYMS}" || {
    echo "ERROR: No LH_GT2_* symbols found in libgt2game.so!" >&2
    exit 1
}
grep -q "lh_udp_" <<< "${LH_SYMS}" || {
    echo "ERROR: No lh_udp_* symbols found in libgt2game.so!" >&2
    exit 1
}
printf '%s\n' "${LH_SYMS}" | awk 'NR<=30'
echo "Total matching LibreHaptics symbols in libgt2game.so: $(printf '%s\n' "${LH_SYMS}" | wc -l)"

echo ""
echo "[OK] GT2VR + LibreHaptics APK ready at:"
echo "     ${FINAL_APK}"
