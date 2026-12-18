#!/usr/bin/env bash
# Compatibility wrapper: installs this port through the shared repository installer.
# Environment (HCR_APK, SKIP_APK, CONSOLE_HOST, CONSOLE_PROXY, CONSOLE_SSH_OPTS,
# REMOTE_PORTS, TALOS_DIR) and extra options are forwarded unchanged.
set -euo pipefail

PORT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$(cd "${PORT_DIR}/../.." && pwd)"

exec "${REPO_DIR}/scripts/install-console.sh" --port hill-climb-racing "$@"
