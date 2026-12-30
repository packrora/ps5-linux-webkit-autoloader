#!/usr/bin/env bash
# Build and run the host-side test for src/linux_config.c in a temp tree.
set -euo pipefail
cd "$(dirname "$0")/.."
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
${CC_HOST:-cc} -Wall -Wextra -Werror -Isrc \
  -DLINUX_PAYLOAD_SRC_DIR="\"$T/pldmgr/payloads\"" \
  -DLINUX_AUTOLOAD_DIR="\"$T/data/ps5_autoloader_linux\"" \
  -o "$T/t" tools/test_linux_config.c src/linux_config.c -lpthread
mkdir -p "$T/pldmgr"
"$T/t"
