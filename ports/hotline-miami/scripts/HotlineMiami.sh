#!/usr/bin/env bash
set -euo pipefail

# Standalone PortMaster launcher for Anbernic RG351P (ArkOS armhf KMSDRM + Mali-G31 GBM)
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -d "${SCRIPT_DIR}/hotline-miami" ]; then
  GAMEDIR="${SCRIPT_DIR}/hotline-miami"
elif [ -x "${SCRIPT_DIR}/hotline-miami-loader" ] || [ -d "${SCRIPT_DIR}/runtime" ]; then
  GAMEDIR="${SCRIPT_DIR}"
else
  GAMEDIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
fi
cd "${GAMEDIR}"

export PORT_32BIT="Y"

PM_CONTROL=""
for pm_dir in \
  "${PORTMASTER_DIR:-}" \
  "/opt/system/Tools/PortMaster" \
  "/opt/tools/PortMaster" \
  "/roms/ports/PortMaster" \
  "/roms2/ports/PortMaster"; do
  if [ -n "${pm_dir}" ] && [ -f "${pm_dir}/control.txt" ]; then
    export controlfolder="${pm_dir}"
    PM_CONTROL="${pm_dir}/control.txt"
    break
  fi
done

if [ -n "${PM_CONTROL}" ]; then
  set +eu
  # shellcheck disable=SC1090
  source "${PM_CONTROL}"
  if [ -f "${controlfolder}/device_info.txt" ]; then
    # shellcheck disable=SC1090
    source "${controlfolder}/device_info.txt"
  fi
  if declare -F get_controls >/dev/null 2>&1; then
    get_controls
  fi
  set -eu
fi

export SDL_GAMECONTROLLERCONFIG="${SDL_GAMECONTROLLERCONFIG:-${sdl_controllerconfig:-}}"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-alsa}"
export LD_LIBRARY_PATH="/usr/local/lib/arm-linux-gnueabihf:/usr/lib/arm-linux-gnueabihf:${GAMEDIR}/libs.armhf${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"

LOADER_BIN="${GAMEDIR}/hotline-miami-loader"
if [ ! -x "${LOADER_BIN}" ]; then
  for cand in "${GAMEDIR}/build-armhf/hotline-miami-loader" \
              "${GAMEDIR}/../../build-armhf/bin/hotline-miami-loader"; do
    if [ -x "${cand}" ]; then LOADER_BIN="${cand}"; break; fi
  done
fi

LIBDIR="${GAMEDIR}/runtime/lib"
if [ ! -d "${LIBDIR}" ] && [ -d "${GAMEDIR}/lib" ]; then
  LIBDIR="${GAMEDIR}/lib"
fi

ASSETS_DIR="${GAMEDIR}/runtime/assets"
if [ ! -d "${ASSETS_DIR}" ] && [ -d "${GAMEDIR}/assets" ]; then
  ASSETS_DIR="${GAMEDIR}/assets"
fi

OBB_PATH="${GAMEDIR}/runtime/obb/main.1.com.devolver.hlm1.obb"
if [ ! -f "${OBB_PATH}" ] && [ -f "${GAMEDIR}/main.1.com.devolver.hlm1.obb" ]; then
  OBB_PATH="${GAMEDIR}/main.1.com.devolver.hlm1.obb"
fi

if [ ! -x "${LOADER_BIN}" ]; then
  echo "[HotlineMiami.sh] ERROR: Missing executable loader binary: ${LOADER_BIN}" >&2
  exit 1
fi
if [ ! -d "${LIBDIR}" ]; then
  echo "[HotlineMiami.sh] ERROR: Missing Android ARMv7 library dir: ${LIBDIR}" >&2
  exit 1
fi
if [ ! -f "${OBB_PATH}" ]; then
  echo "[HotlineMiami.sh] ERROR: Missing OBB: ${OBB_PATH}" >&2
  exit 1
fi

EXTRA_ARGS=()
if [ -d "${ASSETS_DIR}" ]; then
  EXTRA_ARGS+=(--assets-dir "${ASSETS_DIR}")
fi
if [ -f "${GAMEDIR}/gamecontrollerdb.txt" ]; then
  EXTRA_ARGS+=(--controller-db "${GAMEDIR}/gamecontrollerdb.txt")
elif [ -n "${controlfolder:-}" ] && [ -f "${controlfolder}/gamecontrollerdb.txt" ]; then
  EXTRA_ARGS+=(--controller-db "${controlfolder}/gamecontrollerdb.txt")
fi

mkdir -p "${GAMEDIR}/savedata"
LOG_FILE="${GAMEDIR}/log.txt"
: > "${LOG_FILE}"

if [ -n "${ESUDO:-}" ]; then
  set +e
  ${ESUDO} chmod 666 /dev/tty0 2>/dev/null || true
  set -e
fi

rc=0
"${LOADER_BIN}" \
  --m5 \
  --fullscreen \
  --frames 0 \
  --obb "${OBB_PATH}" \
  --data-dir "${GAMEDIR}/savedata" \
  "${EXTRA_ARGS[@]}" \
  "$@" \
  "${LIBDIR}" >> "${LOG_FILE}" 2>&1 || rc=$?

set +eu
if declare -F pm_finish >/dev/null 2>&1; then
  pm_finish
elif [ -n "${ESUDO:-}" ]; then
  ${ESUDO} chmod 660 /dev/tty0 2>/dev/null || true
fi

exit "${rc}"
