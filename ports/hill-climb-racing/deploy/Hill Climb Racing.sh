#!/usr/bin/env bash
set -euo pipefail

# PortMaster-style launcher for Hill Climb Racing (talos-hillclimb wrapper on Talos).
# Installed as /roms/ports/Hill Climb Racing.sh with the port payload in
# /roms/ports/hill-climb-racing/ (hcr-loader, HCR.apk, game.ini, savedata/).
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -d "${SCRIPT_DIR}/hill-climb-racing" ]; then
  GAMEDIR="${SCRIPT_DIR}/hill-climb-racing"
elif [ -x "${SCRIPT_DIR}/hcr-loader" ] || [ -f "${SCRIPT_DIR}/HCR.apk" ]; then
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
export LD_LIBRARY_PATH="/usr/local/lib/arm-linux-gnueabihf:/usr/lib/arm-linux-gnueabihf${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"

LOADER_BIN="${GAMEDIR}/hcr-loader"
if [ ! -x "${LOADER_BIN}" ]; then
  for cand in "${GAMEDIR}/build-armhf/hcr-loader" \
              "${GAMEDIR}/../../build-armhf/bin/hcr-loader"; do
    if [ -x "${cand}" ]; then LOADER_BIN="${cand}"; break; fi
  done
fi
if [ ! -x "${LOADER_BIN}" ]; then
  echo "Hill Climb Racing: missing loader ${LOADER_BIN}" >&2
  exit 1
fi

APK_PATH="${GAMEDIR}/HCR.apk"
CONFIG_INI="${GAMEDIR}/game.ini"

CONTROLLER_DB=""
if [ -f "${GAMEDIR}/gamecontrollerdb.txt" ]; then
  CONTROLLER_DB="${GAMEDIR}/gamecontrollerdb.txt"
elif [ -n "${controlfolder:-}" ] && [ -f "${controlfolder}/gamecontrollerdb.txt" ]; then
  CONTROLLER_DB="${controlfolder}/gamecontrollerdb.txt"
fi

mkdir -p "${GAMEDIR}/savedata"
LOG_FILE="${GAMEDIR}/log.txt"
: > "${LOG_FILE}"

if [ -n "${ESUDO:-}" ]; then
  set +e
  ${ESUDO} chmod 666 /dev/tty0 2>/dev/null || true
  set -e
fi

ARGS=(
  --m5
  --fullscreen
  --frames 0
  --data-dir "${GAMEDIR}/savedata"
)
if [ -f "${CONFIG_INI}" ]; then
  ARGS+=(--apk "${APK_PATH}" --config "${CONFIG_INI}")
else
  ARGS+=("${APK_PATH}")
fi
if [ -n "${CONTROLLER_DB}" ]; then
  ARGS+=(--controller-db "${CONTROLLER_DB}")
fi

rc=0
"${LOADER_BIN}" "${ARGS[@]}" "$@" >> "${LOG_FILE}" 2>&1 || rc=$?

set +eu
if declare -F pm_finish >/dev/null 2>&1; then
  pm_finish
elif [ -n "${ESUDO:-}" ]; then
  ${ESUDO} chmod 660 /dev/tty0 2>/dev/null || true
fi

exit "${rc}"
