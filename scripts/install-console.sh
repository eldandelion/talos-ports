#!/usr/bin/env bash
# Install a Talos game port onto an Anbernic (ArkOS + PortMaster) console over SSH,
# or into a local directory (e.g. a mounted SD card's roms/ports).
#
# Usage: scripts/install-console.sh --port <name> [options]
#
# Options:
#   --port <name>       Port directory under ports/ (required)
#   --host <ssh-host>   SSH destination (default: $CONSOLE_HOST or "console")
#   --proxy <cmd>       SSH ProxyCommand (default: $CONSOLE_PROXY)
#   --dest <ports-dir>  Install locally into this directory instead of SSH
#                       (the directory that corresponds to /roms/ports)
#   --remote-ports <d>  Remote ports directory (default: /roms/ports)
#   --loader <path>     Loader binary override (default: auto-detected)
#   --skip-game-files   Do not upload APK/OBB/runtime payloads already on the device
#   --dry-run           Print what would be uploaded without transferring
#   -h, --help          Show this help
#
# Environment: CONSOLE_HOST, CONSOLE_PROXY, CONSOLE_SSH_OPTS, TALOS_DIR, SKIP_APK=1
#
# Per-port payload layout is declared in ports/<name>/port.conf.
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TALOS_DIR="${TALOS_DIR:-${REPO_DIR}/../android-to-arm-linux}"

PORT=""
CONSOLE_HOST="${CONSOLE_HOST:-console}"
CONSOLE_PROXY="${CONSOLE_PROXY:-}"
DEST=""
REMOTE_PORTS="${REMOTE_PORTS:-/roms/ports}"
LOADER_OVERRIDE=""
SKIP_GAME_FILES=0
DRY_RUN=0

usage() {
  awk 'NR>1 && /^#/ {sub(/^# ?/, ""); print; next} NR>1 {exit}' "${BASH_SOURCE[0]}"
}
die() { echo "install-console: ERROR: $*" >&2; exit 2; }
note() { echo "==> $*"; }

while [ "$#" -gt 0 ]; do
  case "$1" in
    --port)            [ "$#" -ge 2 ] || die "--port requires a name"; PORT="$2"; shift 2 ;;
    --host)            [ "$#" -ge 2 ] || die "--host requires a value"; CONSOLE_HOST="$2"; shift 2 ;;
    --proxy)           [ "$#" -ge 2 ] || die "--proxy requires a value"; CONSOLE_PROXY="$2"; shift 2 ;;
    --dest)            [ "$#" -ge 2 ] || die "--dest requires a directory"; DEST="$2"; shift 2 ;;
    --remote-ports)    [ "$#" -ge 2 ] || die "--remote-ports requires a value"; REMOTE_PORTS="$2"; shift 2 ;;
    --loader)          [ "$#" -ge 2 ] || die "--loader requires a path"; LOADER_OVERRIDE="$2"; shift 2 ;;
    --skip-game-files) SKIP_GAME_FILES=1; shift ;;
    --dry-run)         DRY_RUN=1; shift ;;
    -h|--help)         usage; exit 0 ;;
    *)                 die "unknown option '$1' (see --help)" ;;
  esac
done

[ -n "${PORT}" ] || die "--port is required (one of: $(cd "${REPO_DIR}/ports" && ls -d */ 2>/dev/null | tr -d '/' | tr '\n' ' '))"
PORT_DIR="${REPO_DIR}/ports/${PORT}"
[ -f "${PORT_DIR}/port.conf" ] || die "no port.conf for '${PORT}'"

# shellcheck disable=SC1091
. "${PORT_DIR}/port.conf"

: "${PORT_TITLE:?port.conf must set PORT_TITLE}"
: "${REMOTE_DIR_NAME:?port.conf must set REMOTE_DIR_NAME}"
: "${LOADER_BIN:?port.conf must set LOADER_BIN}"
: "${LAUNCHER_SRC:?port.conf must set LAUNCHER_SRC}"
: "${LAUNCHER_NAME:?port.conf must set LAUNCHER_NAME}"

if [ "${SKIP_APK:-0}" = "1" ]; then SKIP_GAME_FILES=1; fi

# Loader: explicit override -> release layout (next to port files) -> repo build output.
LOADER="${LOADER_OVERRIDE}"
if [ -z "${LOADER}" ]; then
  for cand in "${PORT_DIR}/${LOADER_BIN}" "${REPO_DIR}/build-armhf/bin/${LOADER_BIN}"; do
    if [ -f "${cand}" ]; then LOADER="${cand}"; break; fi
  done
fi
[ -n "${LOADER}" ] && [ -f "${LOADER}" ] || die "loader '${LOADER_BIN}' not found; build it with scripts/build-armhf.sh ${PORT} or download a release tarball"
[ -f "${PORT_DIR}/${LAUNCHER_SRC}" ] || die "missing launcher ${PORT_DIR}/${LAUNCHER_SRC}"

CONFIG_ABS=""
if [ -n "${CONFIG_SRC:-}" ]; then
  CONFIG_ABS="${PORT_DIR}/${CONFIG_SRC}"
  [ -f "${CONFIG_ABS}" ] || die "missing config ${CONFIG_ABS}"
fi

# Resolve the upload map: "<remote dest>=<candidate 1>|<candidate 2>|..."
# Candidates are relative to the port dir (absolute paths allowed); first existing wins.
UPLOAD_SRCS=()
UPLOAD_DESTS=()
if [ "${SKIP_GAME_FILES}" -eq 0 ]; then
  for entry in ${UPLOAD_MAP[@]+"${UPLOAD_MAP[@]}"}; do
    dest="${entry%%=*}"
    srcs="${entry#*=}"
    found=""
    old_ifs="${IFS}"; IFS='|'
    for cand in ${srcs}; do
      IFS="${old_ifs}"
      if [ -z "${cand}" ]; then IFS='|'; continue; fi
      case "${cand}" in
        /*) abs="${cand}" ;;
        *)  abs="${PORT_DIR}/${cand}" ;;
      esac
      if [ -e "${abs}" ]; then found="${abs}"; break; fi
      IFS='|'
    done
    IFS="${old_ifs}"
    if [ -z "${found}" ]; then
      die "missing game payload '${dest}' for ${PORT_TITLE}. ${PREPARE_HINT:-Supply the game files and re-run.}"
    fi
    UPLOAD_SRCS+=("${found}")
    UPLOAD_DESTS+=("${dest}")
  done
fi

SSH_OPTS=(-o BatchMode=yes -o ConnectTimeout=15)
if [ -n "${CONSOLE_PROXY}" ]; then SSH_OPTS+=(-o "ProxyCommand=${CONSOLE_PROXY}"); fi
if [ -n "${CONSOLE_SSH_OPTS:-}" ]; then
  read -r -a _extra <<< "${CONSOLE_SSH_OPTS}"
  SSH_OPTS+=("${_extra[@]}")
fi

if [ -n "${DEST}" ]; then
  mkdir -p "${DEST}" || die "cannot create ${DEST}"
  DEST="$(cd "${DEST}" && pwd)"
  PAYLOAD_DIR="${DEST}/${REMOTE_DIR_NAME}"
  LAUNCHER_DEST="${DEST}/${LAUNCHER_NAME}"
  note "Installing ${PORT_TITLE} locally into ${PAYLOAD_DIR}"
  run_remote() { mkdir -p "$1"; }
  send() { # send <local> <remote-abs>
    if [ "${DRY_RUN}" -eq 1 ]; then echo "    [dry-run] cp -a $1 -> $2"; return 0; fi
    mkdir -p "$(dirname "$2")"
    cp -a "$1" "$2"
  }
  send_dir() {
    if [ "${DRY_RUN}" -eq 1 ]; then echo "    [dry-run] cp -a $1 -> $2"; return 0; fi
    mkdir -p "$2"
    cp -a "$1/." "$2/"
  }
  finish() { chmod +x "${LAUNCHER_DEST}" "${PAYLOAD_DIR}/${LOADER_BIN}" 2>/dev/null || true; }
else
  PAYLOAD_DIR="${REMOTE_PORTS}/${REMOTE_DIR_NAME}"
  LAUNCHER_DEST="${REMOTE_PORTS}/${LAUNCHER_NAME}"
  note "Installing ${PORT_TITLE} to ${CONSOLE_HOST}:${PAYLOAD_DIR}"
  run_remote() { ssh "${SSH_OPTS[@]}" "${CONSOLE_HOST}" "$@"; }
  send() {
    if [ "${DRY_RUN}" -eq 1 ]; then echo "    [dry-run] scp $1 -> ${CONSOLE_HOST}:$2"; return 0; fi
    scp "${SSH_OPTS[@]}" -q "$1" "${CONSOLE_HOST}:$2"
  }
  send_dir() {
    if [ "${DRY_RUN}" -eq 1 ]; then echo "    [dry-run] scp -r $1 -> ${CONSOLE_HOST}:$2"; return 0; fi
    scp "${SSH_OPTS[@]}" -q -r "$1" "${CONSOLE_HOST}:$(dirname "$2")/"
  }
  finish() {
    run_remote "chmod +x '${LAUNCHER_DEST}' '${PAYLOAD_DIR}/${LOADER_BIN}'"
  }
fi

if [ "${DRY_RUN}" -eq 0 ]; then
  run_remote "mkdir -p '${PAYLOAD_DIR}'" || die "cannot reach ${CONSOLE_HOST} over SSH (or create ${PAYLOAD_DIR})"
fi

note "Uploading loader and launcher"
send "${LOADER}" "${PAYLOAD_DIR}/${LOADER_BIN}"
send "${PORT_DIR}/${LAUNCHER_SRC}" "${LAUNCHER_DEST}.tmp"
if [ "${DRY_RUN}" -eq 0 ]; then
  if [ -n "${DEST}" ]; then mv -f "${LAUNCHER_DEST}.tmp" "${LAUNCHER_DEST}"
  else run_remote "mv -f '${LAUNCHER_DEST}.tmp' '${LAUNCHER_DEST}'"; fi
fi
if [ -n "${CONFIG_ABS}" ]; then
  send "${CONFIG_ABS}" "${PAYLOAD_DIR}/game.ini"
fi

if [ "${#UPLOAD_SRCS[@]}" -gt 0 ]; then
  note "Uploading game payloads (${#UPLOAD_SRCS[@]} item(s))"
  i=0
  while [ "${i}" -lt "${#UPLOAD_SRCS[@]}" ]; do
    src="${UPLOAD_SRCS[${i}]}"
    dest="${UPLOAD_DESTS[${i}]}"
    if [ -d "${src}" ]; then
      echo "    ${src}/ -> ${PAYLOAD_DIR}/${dest}/"
      send_dir "${src}" "${PAYLOAD_DIR}/${dest}"
    else
      echo "    ${src} -> ${PAYLOAD_DIR}/${dest}"
      send "${src}" "${PAYLOAD_DIR}/${dest}"
    fi
    i=$((i + 1))
  done
fi

if [ "${DRY_RUN}" -eq 0 ]; then
  finish
else
  note "Dry run complete (nothing transferred)"
fi

note "Installed ${PORT_TITLE}"
echo "    launcher: ${LAUNCHER_DEST}"
echo "    payload:  ${PAYLOAD_DIR}"
if [ -n "${DEST}" ]; then
  echo "    Launch it from the device's Ports menu (or run the launcher on the device)."
else
  echo "    On the console: EmulationStation -> Ports -> ${PORT_TITLE}"
  echo "    Log: ${PAYLOAD_DIR}/log.txt"
fi
