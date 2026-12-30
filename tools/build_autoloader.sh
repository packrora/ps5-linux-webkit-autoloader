#!/usr/bin/env bash
# Build the patched ps5-unified-autoloader (it reads /data/ps5_autoloader_linux
# first) and place it at build/deps/autoload.elf, where the page build embeds it.
#
# The submodule is never modified: it is copied to build/unified-autoloader,
# patches/unified-autoloader-linux-config.patch is applied to the copy, and the
# copy is built in the submodule's own Docker SDK image.
#
#   PLDMGR_TAG=<tag>   pin the Payload Manager release embedded as the fallback
#                      (default: latest release of itsPLK/ps5-payload-manager)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SUB="$ROOT/third_party/ps5-unified-autoloader"
WORK="$ROOT/build/unified-autoloader"
DEPS="$ROOT/build/deps"
PATCH="$ROOT/patches/unified-autoloader-linux-config.patch"
IMAGE="ps5-unified-autoloader-sdk"

[ -e "$SUB/.git" ] || { echo "Error: submodules missing. Run: git submodule update --init --recursive" >&2; exit 1; }
command -v docker >/dev/null || { echo "Error: docker is required." >&2; exit 1; }
mkdir -p "$DEPS"

# 1. Payload Manager, embedded by the autoloader as its no-config fallback.
PLDMGR="$DEPS/pldmgr.elf"
python3 - "${PLDMGR_TAG:-latest}" "$PLDMGR" <<'PY'
import gzip, hashlib, json, os, sys, time, urllib.request

tag, dest = sys.argv[1], sys.argv[2]
repo = "itsPLK/ps5-payload-manager"
api = f"https://api.github.com/repos/{repo}/releases/" + ("latest" if tag == "latest" else f"tags/{tag}")

def fetch(url):
    last = None
    for i in range(5):
        req = urllib.request.Request(url, headers={"User-Agent": "ps5-linux-autoloader-build", "Accept-Encoding": "gzip"})
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                data = r.read()
                return gzip.decompress(data) if r.headers.get("Content-Encoding", "").lower() == "gzip" else data
        except Exception as exc:
            last = exc
            time.sleep(1 + i)
    raise last

try:
    release = json.loads(fetch(api))
except Exception as exc:
    if os.path.isfile(dest):
        print(f"Warning: could not reach GitHub ({exc}); using cached {dest}")
        sys.exit(0)
    sys.exit(f"Error: could not fetch release info ({exc}).")

asset = next((a for a in release.get("assets", []) if a["name"].startswith("pldmgr") and a["name"].endswith(".elf")), None)
if not asset:
    sys.exit("Error: no pldmgr .elf asset in the release.")
digest = asset.get("digest", "").split(":", 1)[-1]
sidecar = dest + ".sha256"
if os.path.isfile(dest) and digest and hashlib.sha256(open(dest, "rb").read()).hexdigest() == digest:
    print(f"pldmgr.elf already present and verified ({release['tag_name']}).")
    sys.exit(0)
data = fetch(asset["browser_download_url"])
if digest and hashlib.sha256(data).hexdigest() != digest:
    sys.exit("Error: pldmgr sha256 mismatch.")
os.makedirs(os.path.dirname(dest), exist_ok=True)
with open(dest + ".tmp", "wb") as f:
    f.write(data)
os.replace(dest + ".tmp", dest)
print(f"pldmgr.elf ready ({release['tag_name']}, {len(data)} bytes).")
PY

# 2. Patched copy of the submodule (without its own nested submodules/.git).
rm -rf "$WORK"
mkdir -p "$WORK"
cp -r "$SUB/src" "$SUB/include" "$SUB/Makefile" "$SUB/Dockerfile.sdk" "$WORK/"
cp "$PLDMGR" "$WORK/pldmgr.elf"
patch -d "$WORK" -p1 --forward < "$PATCH"

# 3. Build in the SDK image.
if [ -z "$(docker images -q "$IMAGE")" ]; then
    docker build -t "$IMAGE" -f "$WORK/Dockerfile.sdk" "$WORK"
fi
docker run --rm -u "$(id -u):$(id -g)" -v "$WORK":/src -w /src "$IMAGE" make clean all

cp "$WORK/autoloader.elf" "$DEPS/autoload.elf"
echo "Built patched autoloader: $DEPS/autoload.elf ($(stat -c %s "$DEPS/autoload.elf") bytes)"
