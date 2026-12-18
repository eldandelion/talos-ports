#!/usr/bin/env bash
# Build (and optionally test) Talos game port wrappers for armhf inside Docker.
#
# Usage: scripts/build-armhf.sh [options] [port ...]
#   With no port names, every directory under ports/ is built from ONE aggregate
#   CMake project, so Talos core is compiled once for all ports.
#
# Options:
#   --test             Run ctest after building (fails if no tests are discovered)
#   --standalone PORT  Configure ports/PORT directly instead of the aggregate root
#   --clean            Wipe the build directory before configuring
#   --host-build       Build into the host bind mount instead of a container volume
#   --no-ccache        Disable the compiler cache
#   -h, --help         Show this help
#
# Environment overrides:
#   TALOS_DIR        Talos core checkout (default: sibling ../android-to-arm-linux)
#   TALOS_IMAGE      armhf build image (default: talos-armhf-buster)
#   BUILD_TYPE       CMake build type (default: Release)
#   JOBS             Parallel jobs (default: derived from container memory, max 4)
#   BUILD_VOLUME     Named volume for build objects (default: talos-ports-build)
#   CCACHE_VOLUME    Named volume for ccache (default: talos-ports-ccache)
#   CCACHE_HOST_DIR  Bind-mount this host dir as ccache dir instead of a volume
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TALOS_DIR="${TALOS_DIR:-${REPO_DIR}/../android-to-arm-linux}"
TALOS_IMAGE="${TALOS_IMAGE:-talos-armhf-buster}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_VOLUME="${BUILD_VOLUME:-talos-ports-build}"
CCACHE_VOLUME="${CCACHE_VOLUME:-talos-ports-ccache}"
RUN_TESTS=0
CLEAN=0
HOST_BUILD=0
NO_CCACHE=0
STANDALONE=""
PORTS=()

usage() {
  awk 'NR>1 && /^#/ {sub(/^# ?/, ""); print; next} NR>1 {exit}' "${BASH_SOURCE[0]}"
}

die() { echo "build-armhf: ERROR: $*" >&2; exit 2; }

while [ "$#" -gt 0 ]; do
  case "$1" in
    --test)       RUN_TESTS=1; shift ;;
    --clean)      CLEAN=1; shift ;;
    --host-build) HOST_BUILD=1; shift ;;
    --no-ccache)  NO_CCACHE=1; shift ;;
    --standalone)
      [ "$#" -ge 2 ] || die "--standalone requires a port name"
      STANDALONE="$2"; shift 2 ;;
    -h|--help)    usage; exit 0 ;;
    -*)           die "unknown option '$1' (see --help)" ;;
    *)            PORTS+=("$1"); shift ;;
  esac
done

if [ ! -d "${TALOS_DIR}" ]; then
  die "TALOS_DIR not found: ${TALOS_DIR}"
fi
TALOS_DIR="$(cd "${TALOS_DIR}" && pwd)"

if [ -n "${STANDALONE}" ]; then
  [ -f "${REPO_DIR}/ports/${STANDALONE}/CMakeLists.txt" ] \
    || die "unknown port '${STANDALONE}' (expected ports/${STANDALONE}/CMakeLists.txt)"
  PORTS=("${STANDALONE}")
elif [ "${#PORTS[@]}" -eq 0 ]; then
  for d in "${REPO_DIR}"/ports/*/; do
    if [ -f "${d}CMakeLists.txt" ]; then PORTS+=("$(basename "${d}")"); fi
  done
fi
if [ "${#PORTS[@]}" -eq 0 ]; then
  die "no ports found under ${REPO_DIR}/ports"
fi
for p in "${PORTS[@]}"; do
  [ -f "${REPO_DIR}/ports/${p}/CMakeLists.txt" ] \
    || die "unknown port '${p}' (expected ports/${p}/CMakeLists.txt)"
done

PORTS_SPEC="$(IFS=';'; echo "${PORTS[*]}")"

# Warn about contention: leftover build containers starve the Docker VM.
stale="$(docker ps --filter "ancestor=${TALOS_IMAGE}" --format '{{.ID}} {{.RunningFor}} {{.Command}}' || true)"
if [ -n "${stale}" ]; then
  echo "build-armhf: WARN other ${TALOS_IMAGE} containers are running:" >&2
  echo "${stale}" >&2
fi

MOUNTS=(-v "${TALOS_DIR}:/talos:ro" -v "${REPO_DIR}:/work")
ENVS=(-e "BUILD_TYPE=${BUILD_TYPE}" -e "RUN_TESTS=${RUN_TESTS}"
      -e "CLEAN_BUILD=${CLEAN}" -e "JOBS_OVERRIDE=${JOBS:-}"
      -e "TALOS_PORTS_SPEC=${PORTS_SPEC}")

if [ "${HOST_BUILD}" -eq 1 ]; then
  BUILD_DIR="/work/build-armhf"
else
  docker volume create "${BUILD_VOLUME}" >/dev/null
  MOUNTS+=(-v "${BUILD_VOLUME}:/build")
  BUILD_DIR="/build/armhf"
fi
ENVS+=(-e "BUILD_DIR=${BUILD_DIR}" -e "COPY_BACK=/work/build-armhf")

if [ "${NO_CCACHE}" -eq 1 ]; then
  ENVS+=(-e "TALOS_CCACHE=OFF")
elif [ -n "${CCACHE_HOST_DIR:-}" ]; then
  mkdir -p "${CCACHE_HOST_DIR}"
  MOUNTS+=(-v "$(cd "${CCACHE_HOST_DIR}" && pwd):/ccache")
  ENVS+=(-e "CCACHE_DIR=/ccache" -e "CCACHE_MAXSIZE=1G")
else
  docker volume create "${CCACHE_VOLUME}" >/dev/null
  MOUNTS+=(-v "${CCACHE_VOLUME}:/ccache")
  ENVS+=(-e "CCACHE_DIR=/ccache" -e "CCACHE_MAXSIZE=1G")
fi

if [ -n "${STANDALONE}" ]; then
  ENVS+=(-e "BUILD_MODE=standalone" -e "STANDALONE_PORT=${STANDALONE}")
  echo "==> Building ${STANDALONE} standalone (${BUILD_TYPE}, image=${TALOS_IMAGE})"
else
  ENVS+=(-e "BUILD_MODE=aggregate")
  echo "==> Building ports [${PORTS_SPEC}] (${BUILD_TYPE}, image=${TALOS_IMAGE})"
fi

docker run --rm "${MOUNTS[@]}" "${ENVS[@]}" -w /work "${TALOS_IMAGE}" \
  bash /work/scripts/docker-build.sh
