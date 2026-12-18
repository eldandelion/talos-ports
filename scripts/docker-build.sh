#!/usr/bin/env bash
# Container-side half of scripts/build-armhf.sh: configure, build, test, copy back.
# Runs inside the armhf image with the repo at /work and Talos core at /talos.
set -euo pipefail

BUILD_DIR="${BUILD_DIR:-/build/armhf}"
BUILD_MODE="${BUILD_MODE:-aggregate}"
STANDALONE_PORT="${STANDALONE_PORT:-}"
PORTS_SPEC="${TALOS_PORTS_SPEC:-}"
RUN_TESTS="${RUN_TESTS:-0}"
CLEAN_BUILD="${CLEAN_BUILD:-0}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
JOBS_OVERRIDE="${JOBS_OVERRIDE:-}"
COPY_BACK="${COPY_BACK:-/work/build-armhf}"

log() { echo "build-armhf: $*"; }
die() { echo "build-armhf: ERROR: $*" >&2; exit 2; }

# Parallelism: QEMU-emulated compiles are memory hungry, so clamp by available RAM.
cpus="$(nproc)"
mem_avail="$(free -m | awk '/^Mem:/ {print $7}')"
if [ -n "${JOBS_OVERRIDE}" ]; then
  jobs="${JOBS_OVERRIDE}"
else
  jobs=$((mem_avail / 450))
  if [ "${jobs}" -lt 1 ]; then jobs=1; fi
  if [ "${jobs}" -gt 4 ]; then jobs=4; fi
  if [ "${jobs}" -gt "${cpus}" ]; then jobs="${cpus}"; fi
fi
log "JOBS=${jobs} (cpus=${cpus}, mem_available=${mem_avail}MB, mode=${BUILD_MODE})"

if [ "${CLEAN_BUILD}" = "1" ]; then
  log "cleaning ${BUILD_DIR}"
  rm -rf "${BUILD_DIR}"
fi
mkdir -p "${BUILD_DIR}"

if [ "${BUILD_MODE}" = "standalone" ]; then
  [ -n "${STANDALONE_PORT}" ] || die "standalone mode requires STANDALONE_PORT"
  cmake_src="/work/ports/${STANDALONE_PORT}"
  cmake_extra=()
else
  cmake_src="/work"
  cmake_extra=("-DTALOS_PORTS=${PORTS_SPEC}")
fi

start="$(date +%s)"
cmake -S "${cmake_src}" -B "${BUILD_DIR}" \
  -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" -DTALOS_DIR=/talos "${cmake_extra[@]}"
log "configure took $(( $(date +%s) - start ))s"

start="$(date +%s)"
cmake --build "${BUILD_DIR}" --parallel "${jobs}"
log "build took $(( $(date +%s) - start ))s"

if [ "${RUN_TESTS}" = "1" ]; then
  # enable_testing() inside a CMake function is silently ignored, which yields an
  # empty suite and a zero ctest exit code; fail loudly instead.
  if [ ! -f "${BUILD_DIR}/CTestTestfile.cmake" ]; then
    die "no CTestTestfile.cmake in ${BUILD_DIR} (enable_testing() missing at directory scope)"
  fi
  (cd "${BUILD_DIR}" && ctest -N) > /tmp/ctest-list.txt
  cat /tmp/ctest-list.txt
  total="$(grep -oE 'Total Tests: [0-9]+' /tmp/ctest-list.txt | grep -oE '[0-9]+$' || true)"
  if [ -z "${total}" ] || [ "${total}" -eq 0 ]; then
    die "ctest discovered no tests"
  fi
  log "running ${total} test(s)"
  start="$(date +%s)"
  (cd "${BUILD_DIR}" && ctest --output-on-failure)
  log "tests took $(( $(date +%s) - start ))s"
fi

# Copy artifacts/logs to the host-visible bind mount so deploy scripts can use them.
if [ -d "${BUILD_DIR}/bin" ]; then
  mkdir -p "${COPY_BACK}/bin"
  cp -a "${BUILD_DIR}/bin/." "${COPY_BACK}/bin/"
  log "artifacts copied to ${COPY_BACK}/bin"
fi
if [ -d "${BUILD_DIR}/Testing" ]; then
  mkdir -p "${COPY_BACK}/Testing"
  cp -a "${BUILD_DIR}/Testing/." "${COPY_BACK}/Testing/" || true
fi

if command -v ccache >/dev/null 2>&1 && [ "${TALOS_CCACHE:-}" != "OFF" ]; then
  echo "--- ccache stats ---"
  ccache -s | sed -n '1,8p'
fi
