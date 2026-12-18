#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
  echo "Usage: $0 <path-to-Hotline+Miami.apk> [out-dir]" >&2
  exit 1
fi

APK_PATH="$1"
OUT_DIR="${2:-./runtime}"

if [ ! -f "${APK_PATH}" ]; then
  echo "ERROR: APK not found: ${APK_PATH}" >&2
  exit 1
fi

mkdir -p "${OUT_DIR}/lib" "${OUT_DIR}/assets" "${OUT_DIR}/obb"

echo "[prepare_runtime] Extracting armeabi-v7a shared libraries..."
unzip -oj "${APK_PATH}" \
  "lib/armeabi-v7a/libfmodex.so" \
  "lib/armeabi-v7a/libAmazonGamesJni.so" \
  "lib/armeabi-v7a/libTestSuite.so" \
  -d "${OUT_DIR}/lib"

echo "[prepare_runtime] Extracting bundled APK assets..."
unzip -oj "${APK_PATH}" \
  "assets/loading.png" \
  "assets/circle.png" \
  "assets/circle2.png" \
  "assets/circleshader.fsh" \
  -d "${OUT_DIR}/assets"

echo "[prepare_runtime] Extracting main.1.com.devolver.hlm1.obb from assets/o..."
TMP_OBB_ZIP="$(mktemp "${TMPDIR:-/tmp}/hlm_assets_o_XXXXXX.zip")"
trap 'rm -f "${TMP_OBB_ZIP}"' EXIT
unzip -p "${APK_PATH}" "assets/o" > "${TMP_OBB_ZIP}"
unzip -oj "${TMP_OBB_ZIP}" "main.1.com.devolver.hlm1.obb" -d "${OUT_DIR}/obb"

for lib in libfmodex.so libAmazonGamesJni.so libTestSuite.so; do
  if [ ! -s "${OUT_DIR}/lib/${lib}" ]; then
    echo "ERROR: Missing extracted library ${OUT_DIR}/lib/${lib}" >&2
    exit 1
  fi
done

if [ ! -s "${OUT_DIR}/assets/loading.png" ]; then
  echo "ERROR: Missing extracted asset ${OUT_DIR}/assets/loading.png" >&2
  exit 1
fi

OBB_FILE="${OUT_DIR}/obb/main.1.com.devolver.hlm1.obb"
if [ ! -f "${OBB_FILE}" ]; then
  echo "ERROR: Missing extracted OBB ${OBB_FILE}" >&2
  exit 1
fi

OBB_BYTES=$(wc -c < "${OBB_FILE}" | tr -d ' ')
if [ "${OBB_BYTES}" -le 100000000 ]; then
  echo "ERROR: Unexpected OBB size (${OBB_BYTES} bytes) for ${OBB_FILE}" >&2
  exit 1
fi

echo "[prepare_runtime] Ready under ${OUT_DIR} (OBB=${OBB_BYTES} bytes)"
