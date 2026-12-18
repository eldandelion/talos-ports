#!/usr/bin/env bash
# Package playable release tarballs for one or all ports.
#
# Each tarball is a minimal slice of this repository so the shared installer works
# unchanged: scripts/install-console.sh + ports/<port>/{port.conf,loader,launcher,config}.
# Game assets are never included; users supply their own APK/OBB.
#
# Usage: scripts/package-release.sh [--version <v>] [--out <dir>] [port ...]
#
# Environment:
#   BUILD_BIN_DIR  Directory holding the built loaders (default: build-armhf/bin)
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_BIN_DIR="${BUILD_BIN_DIR:-${REPO_DIR}/build-armhf/bin}"
OUT_DIR="${REPO_DIR}/dist"
VERSION=""
PORTS=()

usage() {
  awk 'NR>1 && /^#/ {sub(/^# ?/, ""); print; next} NR>1 {exit}' "${BASH_SOURCE[0]}"
}
die() { echo "package-release: ERROR: $*" >&2; exit 2; }
note() { echo "==> $*"; }

while [ "$#" -gt 0 ]; do
  case "$1" in
    --version) [ "$#" -ge 2 ] || die "--version requires a value"; VERSION="$2"; shift 2 ;;
    --out)     [ "$#" -ge 2 ] || die "--out requires a directory"; OUT_DIR="$2"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    -*)        die "unknown option '$1'" ;;
    *)         PORTS+=("$1"); shift ;;
  esac
done

if [ -z "${VERSION}" ]; then
  VERSION="$(git -C "${REPO_DIR}" describe --tags --always 2>/dev/null || echo dev)"
fi

if [ "${#PORTS[@]}" -eq 0 ]; then
  for d in "${REPO_DIR}"/ports/*/; do
    if [ -f "${d}port.conf" ]; then PORTS+=("$(basename "${d}")"); fi
  done
fi
[ "${#PORTS[@]}" -gt 0 ] || die "no ports with a port.conf found"

mkdir -p "${OUT_DIR}"
OUT_DIR="$(cd "${OUT_DIR}" && pwd)"
STAGE_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/talos-ports-release.XXXXXX")"
trap 'rm -rf "${STAGE_ROOT}"' EXIT

for port in "${PORTS[@]}"; do
  PORT_DIR="${REPO_DIR}/ports/${port}"
  [ -f "${PORT_DIR}/port.conf" ] || die "unknown port '${port}' (no port.conf)"
  # shellcheck disable=SC1090
  ( . "${PORT_DIR}/port.conf"
    [ -n "${LOADER_BIN:-}" ] || die "port.conf for ${port} must set LOADER_BIN"
    [ -f "${BUILD_BIN_DIR}/${LOADER_BIN}" ] \
      || die "missing ${BUILD_BIN_DIR}/${LOADER_BIN}; run scripts/build-armhf.sh ${port} first"

    name="${port}-armhf-${VERSION}"
    stage="${STAGE_ROOT}/${name}"
    mkdir -p "${stage}/scripts" "${stage}/ports/${port}"

    cp "${REPO_DIR}/scripts/install-console.sh" "${stage}/scripts/"
    cp "${PORT_DIR}/port.conf" "${stage}/ports/${port}/"
    cp "${BUILD_BIN_DIR}/${LOADER_BIN}" "${stage}/ports/${port}/"
    chmod +x "${stage}/scripts/install-console.sh" "${stage}/ports/${port}/${LOADER_BIN}"

    # Launcher keeps its relative path so port.conf stays valid.
    mkdir -p "$(dirname "${stage}/ports/${port}/${LAUNCHER_SRC}")"
    cp "${PORT_DIR}/${LAUNCHER_SRC}" "${stage}/ports/${port}/${LAUNCHER_SRC}"
    chmod +x "${stage}/ports/${port}/${LAUNCHER_SRC}"

    if [ -n "${CONFIG_SRC:-}" ]; then
      mkdir -p "$(dirname "${stage}/ports/${port}/${CONFIG_SRC}")"
      cp "${PORT_DIR}/${CONFIG_SRC}" "${stage}/ports/${port}/${CONFIG_SRC}"
    fi
    if [ -f "${PORT_DIR}/scripts/prepare_runtime.sh" ]; then
      mkdir -p "${stage}/ports/${port}/scripts"
      cp "${PORT_DIR}/scripts/prepare_runtime.sh" "${stage}/ports/${port}/scripts/"
      chmod +x "${stage}/ports/${port}/scripts/prepare_runtime.sh"
    fi
    if [ -f "${PORT_DIR}/README.md" ]; then
      cp "${PORT_DIR}/README.md" "${stage}/ports/${port}/README.md"
    fi

    cat > "${stage}/README.md" <<EOF
# ${PORT_TITLE} — Talos port (armhf binary release ${VERSION})

Playable build for 32-bit ARM Linux handhelds (Anbernic RG351P / ArkOS + PortMaster
class devices). No compiler, Docker or Talos checkout needed.

**No game assets are included.** You must supply your own legal copy of the game.

## Install over SSH

    ./scripts/install-console.sh --port ${port} --host <console-ssh-host>

Add \`--proxy "<ssh ProxyCommand>"\` if the console is only reachable through a jump host,
or \`--dry-run\` to preview. Use \`--skip-game-files\` when the game data is already on the
device.

## Install to a mounted SD card

    ./scripts/install-console.sh --port ${port} --dest /path/to/sd/roms/ports

## Game files

$(if [ -f "${PORT_DIR}/scripts/prepare_runtime.sh" ]; then
  echo "This port boots from extracted libraries/assets/OBB. Prepare them first:"
  echo
  echo "    ./ports/${port}/scripts/prepare_runtime.sh <path-to-game.apk> ./ports/${port}/runtime"
  echo
  echo "See ports/${port}/README.md for the exact files expected."
else
  echo "Place your APK where port.conf expects it (or pass its path via the environment"
  echo "variable named in ports/${port}/port.conf). Talos extracts the native libraries itself."
fi)

## Layout

    scripts/install-console.sh      shared installer (SSH or local directory)
    ports/${port}/port.conf         payload description
    ports/${port}/${LOADER_BIN}     armhf loader binary
    ports/${port}/...               launcher, config, prepare script, port README

Source, build instructions and other ports: https://github.com/eldandelion/talos-ports
EOF

    tar -czf "${OUT_DIR}/${name}.tar.gz" -C "${STAGE_ROOT}" "${name}"
    note "packaged ${OUT_DIR}/${name}.tar.gz"
  ) || exit $?
done

( cd "${OUT_DIR}"
  if command -v sha256sum >/dev/null 2>&1; then sha256sum ./*.tar.gz > SHA256SUMS
  else shasum -a 256 ./*.tar.gz > SHA256SUMS; fi )
note "wrote ${OUT_DIR}/SHA256SUMS"
ls -la "${OUT_DIR}"
