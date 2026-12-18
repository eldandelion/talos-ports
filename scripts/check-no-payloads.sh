#!/usr/bin/env bash
# Fail if game payloads or other large/binary assets are tracked in git.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

status=0

if git ls-files | grep -iE '\.(apk|obb|so|dll|zip|wad|a|o|png|ppm|ttf|ogg|mp3)$'; then
  echo "check-no-payloads: tracked game/binary asset(s) found (see above)" >&2
  status=1
fi

while IFS= read -r f; do
  [ -f "${f}" ] || continue
  size=$(wc -c < "${f}" | tr -d ' ')
  if [ "${size}" -gt 2097152 ]; then
    echo "check-no-payloads: tracked file larger than 2 MiB: ${f} (${size} bytes)" >&2
    status=1
  fi
done < <(git ls-files)

if [ "${status}" -ne 0 ]; then
  echo "check-no-payloads: FAILED — game assets must never be committed (see CONTRIBUTING.md)" >&2
  exit 1
fi
echo "check-no-payloads: OK (no tracked game payloads)"
