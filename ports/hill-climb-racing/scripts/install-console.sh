#!/usr/bin/env bash
# Install or update the Hill Climb Racing port on an Anbernic (ArkOS + PortMaster) console.
#
# Environment overrides:
#   CONSOLE_HOST      SSH destination (default: console)
#   CONSOLE_PROXY     Optional ProxyCommand, e.g.
#                     "ssh -o BatchMode=yes router nc 192.0.2.10 22"
#   CONSOLE_SSH_OPTS  Extra ssh/scp options
#   REMOTE_PORTS      Remote ports directory (default: /roms/ports)
#   HCR_APK           Local APK path (default: $TALOS_DIR/Testing/hcr/HCR.apk, then ./HCR.apk)
#   SKIP_APK          1 to leave the console's HCR.apk untouched
set -euo pipefail

die() { echo "install-console: $*" >&2; exit 1; }

PORT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$(cd "${PORT_DIR}/../.." && pwd)"
TALOS_DIR="${TALOS_DIR:-${REPO_DIR}/../android-to-arm-linux}"

LOADER="${REPO_DIR}/build-armhf/bin/hcr-loader"
INI="${PORT_DIR}/config/game.ini"
LAUNCHER="${PORT_DIR}/deploy/Hill Climb Racing.sh"

[ -f "${LOADER}" ] || die "missing ${LOADER}; run scripts/build-armhf.sh hill-climb-racing first"
[ -f "${INI}" ] || die "missing ${INI}"
[ -f "${LAUNCHER}" ] || die "missing ${LAUNCHER}"

APK="${HCR_APK:-}"
if [ -z "${APK}" ]; then
  for cand in "${TALOS_DIR}/Testing/hcr/HCR.apk" "${PORT_DIR}/HCR.apk"; do
    if [ -f "${cand}" ]; then APK="${cand}"; break; fi
  done
fi
if [ "${SKIP_APK:-0}" != "1" ]; then
  [ -n "${APK}" ] && [ -f "${APK}" ] || die "HCR.apk not found (set HCR_APK=/path/to/HCR.apk)"
fi

CONSOLE_HOST="${CONSOLE_HOST:-console}"
SSH_OPTS=(-o BatchMode=yes -o ConnectTimeout=15)
if [ -n "${CONSOLE_PROXY:-}" ]; then
  SSH_OPTS+=(-o "ProxyCommand=${CONSOLE_PROXY}")
fi
if [ -n "${CONSOLE_SSH_OPTS:-}" ]; then
  read -r -a _extra <<< "${CONSOLE_SSH_OPTS}"
  SSH_OPTS+=("${_extra[@]}")
fi

REMOTE_PORTS="${REMOTE_PORTS:-/roms/ports}"
REMOTE_DIR="${REMOTE_PORTS}/hill-climb-racing"
REMOTE_LAUNCHER="${REMOTE_PORTS}/Hill Climb Racing.sh"

remote() { ssh "${SSH_OPTS[@]}" "${CONSOLE_HOST}" "$@"; }
copy() { scp "${SSH_OPTS[@]}" -q "$@"; }

echo "==> Preparing ${CONSOLE_HOST}:${REMOTE_DIR}"
remote "mkdir -p '${REMOTE_DIR}'" || die "cannot reach ${CONSOLE_HOST} over SSH"

echo "==> Uploading hcr-loader and game.ini"
copy "${LOADER}" "${INI}" "${CONSOLE_HOST}:${REMOTE_DIR}/"

if [ "${SKIP_APK:-0}" != "1" ]; then
  local_size=$(wc -c < "${APK}" | tr -d ' ')
  remote_size=$(remote "stat -c %s '${REMOTE_DIR}/HCR.apk' 2>/dev/null || echo 0")
  if [ "${local_size}" = "${remote_size}" ]; then
    echo "==> HCR.apk already up to date (${local_size} bytes)"
  else
    echo "==> Uploading HCR.apk ($((local_size / 1024 / 1024)) MB)"
    copy "${APK}" "${CONSOLE_HOST}:${REMOTE_DIR}/HCR.apk.part"
    remote "mv -f '${REMOTE_DIR}/HCR.apk.part' '${REMOTE_DIR}/HCR.apk'"
  fi
fi

echo "==> Installing launcher"
copy "${LAUNCHER}" "${CONSOLE_HOST}:${REMOTE_DIR}/.launcher.tmp"
remote "mv -f '${REMOTE_DIR}/.launcher.tmp' '${REMOTE_LAUNCHER}' && \
        chmod +x '${REMOTE_LAUNCHER}' '${REMOTE_DIR}/hcr-loader'"

echo "==> Installed:"
remote "ls -la '${REMOTE_DIR}' '${REMOTE_LAUNCHER}'"
