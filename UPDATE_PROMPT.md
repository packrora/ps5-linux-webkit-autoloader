# Update prompt for Claude (paste everything below the line into a new session)

---

You are working in my fork of itsPLK/ps5-webkit-autoloader at
/home/shaurya/ps5-webkit-autoloader (Arch Linux). My fork has been customised into the
"Linux Webkit Autoloader". Upstream has released a new version and I want to bring it in
WITHOUT losing my customisations. Read this whole brief first, then inspect the repo, tell
me your plan, and only then edit. Do not commit or push unless I ask.

## 1. What the fork does (the goal)

A standalone PS5 installer `.elf` that:
1. Installs an independent homescreen app, "Linux Webkit Autoloader", Title ID `LINX93104`,
   with my own icon, so it coexists with the stock WKAL00001 app.
2. At install time, scans `/data/pldmgr/payloads/` (depth 2: the folder itself, folders
   inside it, and folders inside those) for `.elf` files and shows a gamepad-friendly
   picker in the installer's browser page.
3. On selection it creates `/data/ps5_autoloader_linux/`, copies the chosen ELF there
   (flat, under its bare file name), writes that file name to
   `/data/ps5_autoloader_linux/autoload.txt`, then registers the shortcut and exits.
4. On later launches from the tile, the (patched) unified autoloader reads
   `/data/ps5_autoloader_linux/autoload.txt` FIRST, and otherwise falls back to its normal
   search (USB, then /data/ps5_autoloader, then Payload Manager).

## 2. Architecture you must understand (upstream, unchanged concepts)

- `src/main.c` + `src/http_server.c`: native installer. libmicrohttpd on 127.0.0.1:<port>,
  opens the PS5 browser, serves files from a generated registry
  (`tools/gen_file_registry.py` -> `include/file_registry.{c,h}` + `cache.appcache`),
  `/install` registers the app, then the process exits.
- `frontend/installer-page/index.html`: the page. AppCache caches `/app/<version>/...`
  (the modular autoloader page), then the page calls the install flow.
- `frontend/pointer/index.html`: stable `/app/index.html` that the tile opens; checks the
  `__complete__` marker then navigates to `/app/<version>/index.html`.
- `payloads/autoloader.js` (exploit orchestrator: Wobkot Relapse only since upstream v0.9.0) and
  `payloads/autoload.js` (stages the target ELF with bulk `writeBytes` writes, then streams it to
  elfldr on port 9021). The target ELF is
  `build/deps/autoload.elf` = the unified autoloader, which contains the `autoload.txt`
  logic in native C (`third_party/ps5-unified-autoloader/src/main.c`,
  `find_autoload_config()`).
- Submodules: `third_party/ps5-webkit-remote-loader` (WebKit/Wobkot exploits, and the shared
  native installer helpers in `installer/common/`: app_installer.c, notification.c,
  installer_support.h, common.mk, ...), `third_party/ps5-elfldr`,
  `third_party/ps5-unified-autoloader` (itself containing ps5-payload-manager).
- AppCache is keyed by origin + manifest URL. That is why my fork MUST use a different port
  from stock (18181); sharing it would overwrite the stock app's cache.

## 3. Everything I changed versus upstream (the customisation inventory)

Identity
- `include/wkali.h`: `WKALI_PORT 18183`, `WKAL_TITLE_ID "LINX93104"`,
  `WKALI_THREAD_NAME "lnxwkali.elf"`, routes `ROUTE_PAYLOADS "/api/payloads"` and
  `ROUTE_SELECT "/select"`. `WKAL_VERSION` is upstream's base version: take upstream's value
  when merging.
- `include/installer_config.h`: `INSTALLER_APP_NAME "Linux Webkit Autoloader"`,
  `INSTALLER_LOG_PREFIX "[LNXWKALI]"`.
- `assets/param.json.template`: titleId LINX93104, deeplink `http://127.0.0.1:18183/app/index.html`,
  titleName "Linux Webkit Autoloader" (no version suffix).
- Branding strings ("Linux Webkit Autoloader", "by PLK" removed from titles, PLK credit kept in
  footers/manifest comment) in: `src/main.c`, `frontend/autoloader/app.js`,
  `frontend/autoloader/index.html`, `frontend/pointer/index.html`,
  `frontend/installer-page/index.html`, `tools/gen_version.py` (`--title`),
  `tools/gen_file_registry.py` (manifest comment), and `README.md` (fork docs + custom icon;
  Title ID `LINX93104`, firmware range 3.00–13.60, Relapse only).
- Icon: `assets/custom/icon0.png` (512x512, mine) is copied verbatim to `assets/icon0.png`
  by the Makefile (`CUSTOM_ICON` rule; the `assets/icon.ico` rule backs up/restores icon0.png
  because `tools/gen_icons.py` would overwrite it). `assets/custom/icon0.dds` is unused.
  Do not delete `assets/custom/`.

Picker and selection (new code)
- `src/linux_config.{c,h}` (new): `linux_cfg_list_json()` (depth-2 scan via
  `LINUX_SCAN_DEPTH`, sorted, max 512 entries, strict path-safety rules),
  `linux_cfg_select()` (validates, ELF-magic check, copies via temp file + rename, writes
  `autoload.txt` atomically, flat copy under bare file name), `linux_cfg_ready()`.
  Paths are overridable by `-D` for host tests.
- `src/http_server.c`: new routes `/api/payloads` (JSON, 256 KB buffer) and
  `/select?name=<relative path>`; `/install` returns 409 unless `linux_cfg_ready()`;
  log prefix `[LNXWKALI]`; `#include "linux_config.h"`.
- `frontend/installer-page/index.html`: after the cache completes and the `__complete__`
  marker is verified, it shows the picker (`#picker`, `#payloadList`, `#rescan`,
  `#keepCurrent`, ES5 only, D-pad friendly buttons with visible focus) and only calls
  `/install` after `/select` succeeds (or "Keep current"). Marker mismatch offers WebKit-data
  repair; scan/select/install failures do not.
- `tools/gen_file_registry.py`: `/api/payloads` and `/select` added to the manifest's
  `NETWORK:` section. CRITICAL: any new server route must be listed there or AppCache
  blocks it.
- `Makefile`: `src/linux_config.c` added to `SRCS`; `./tools/test_linux_config.sh` added to
  `make test`; custom-icon rules; `AUTOLOAD_PAYLOAD_VIRTUAL ?= ps5-linux-autoloader-$(PAYLOAD_TAG).elf`;
  comment on `payload-deps`.

Patched unified autoloader
- `patches/unified-autoloader-linux-config.patch`: adds `LINUX_CONFIG_PATH
  "/data/ps5_autoloader_linux/autoload.txt"` to `include/autoloader.h` and a first check in
  `find_autoload_config()` in `src/main.c`. The submodule itself is NEVER edited.
- `tools/build_autoloader.sh` (new): downloads the latest (or `PLDMGR_TAG`) pldmgr release
  from itsPLK/ps5-payload-manager into `build/deps/pldmgr.elf` (sha256-verified), copies the
  submodule's `src/ include/ Makefile Dockerfile.sdk` to `build/unified-autoloader`, applies
  the patch, builds in Docker image `ps5-unified-autoloader-sdk`, and writes
  `build/deps/autoload.elf`.
- `tools/download_deps.sh`: now downloads only elfldr and checks that
  `build/deps/autoload.elf` exists (it no longer downloads the prebuilt autoloader).
- `build_release.sh`: runs `./tools/build_autoloader.sh` on the host BEFORE the SDK container
  (the container can't run Docker itself).

Tests (all run by `make test`)
- `tools/installer_mock.js` (new, shared picker DOM/fetch mock), edits to
  `tools/test_installer.js` and `tools/test_selection_flow.js` (selection must precede
  install; nested paths are URL-encoded; scan/select/install failure paths),
  `tools/test_linux_config.c` + `tools/test_linux_config.sh` (host-side C test: listing,
  depth, traversal rejection, flat copy, atomic files).

Baseline as of 2026-12-31: merged upstream v0.9.1 (Wobkot Relapse only, firmware 3.00–13.60,
elfldr v0.28.1, unified-autoloader v0.1.9 / Payload Manager v0.6.7, ELFLDR_TAG derived from
`tag --points-at HEAD --list 'v[0-9]*'` with a `v0.28.1-8e1af35` fallback).

## 4. How to do the update (follow in order)

1. `git status` must be clean (stash/commit mine if not). Show me `git remote -v`; if there
   is no upstream remote add `https://github.com/itsPLK/ps5-webkit-autoloader.git` as
   `upstream`. `git fetch upstream --tags` and show me what changed
   (`git log --oneline HEAD..upstream/main`, `git diff --stat HEAD...upstream/main`, read
   CHANGELOG.md). Summarise the changes that matter (new firmware, new exploits, installer
   or build changes) before merging.
2. Merge on a new branch (`git switch -c update-<version>`; `git merge upstream/main`).
   Expect conflicts in the files from section 3 that I edited upstream-owned code in:
   `src/http_server.c`, `src/main.c`, `frontend/installer-page/index.html`, `Makefile`,
   `tools/gen_file_registry.py`, `tools/download_deps.sh`, `build_release.sh`,
   `include/wkali.h`, `README.md`, `tools/test_installer.js`, branding strings. Resolve by taking upstream's logic and
   re-applying my customisation from the inventory above; never just take "ours" or
   "theirs" wholesale. Take upstream's `WKAL_VERSION`.
3. `git submodule update --init --recursive` (the merge moves the submodule pins). Confirm the
   three submodules match upstream's pins.
4. Re-check the integration points that upstream may have changed, by reading them:
   - `third_party/ps5-webkit-remote-loader/installer/common/` (`installer_support.h`,
     `app_installer.c`, `common.mk`): are any new `INSTALLER_*` macros required in
     `include/installer_config.h`? Did signatures like `installer_install_app_if_needed()`
     change?
   - `payloads/autoloader.js`, `payloads/autoload.js`, `tools/build_modular_page.py`: did
     the orchestration or staging change?
   - `tools/download_deps.sh` / `Makefile` upstream: did they change how deps or tags work?
     Keep my "autoload.elf is built locally" behaviour.
   - `frontend/installer-page/index.html` upstream: did the cache/install flow change? My
     picker hooks in at the "cache complete -> verify marker" step and delays `/install`.
5. Patch check: `cd third_party/ps5-unified-autoloader && patch -p1 --dry-run <
   ../../patches/unified-autoloader-linux-config.patch`. If it fails, look at the new
   `find_autoload_config()` and regenerate the patch against a scratch copy (copy `src` and
   `include` to two dirs, edit one, `diff -ruN a b`). Keep the semantics: Linux config path
   checked first, existing search unchanged afterwards. Do NOT edit the submodule in place.
6. Run `make test`. All five JS/Python suites and `linux_config: ok` must pass. Fix my
   tests/mocks if upstream's changes legitimately altered behaviour; do not weaken
   assertions to get green. If upstream added new server routes, add them to the manifest
   `NETWORK:` list only if they are non-cached endpoints.
7. Build: Docker needs the `docker` group. If the session shows
   `permission denied ... docker.sock`, run builds as `newgrp docker <<< "./build_release.sh"`.
   `docker-buildx` should be installed. Run `./build_release.sh` (use
   `BUILD_TYPE=stable` for a clean version string). It produces
   `webkit-autoloader-installer_v<version>.elf` (the file to send to the PS5) and a PC-host
   `.py` I don't use.
8. Verify the artefacts (not just "build succeeded"):
   - `assets/icon0.png` is byte-identical to `assets/custom/icon0.png` (`cmp`).
   - `strings -a <installer.elf>` contains `LINX93104`, `/api/payloads`,
     `/data/ps5_autoloader_linux`; `frontend/dist/cache.appcache` has `/api/payloads` and
     `/select` under `NETWORK:` and uses the new version in `/app/<version>/`.
   - `strings -a build/deps/autoload.elf | grep /data/ps5_autoloader_linux/autoload.txt`
     returns a hit.
   - `assets/param.json` has titleId LINX93104 and port 18183.
9. Report to me: what upstream changed, how each conflict was resolved, what you verified,
   and what you could NOT verify. State plainly that nothing was tested on PS5 hardware
   (you have no way to), and list what I should check on the console: picker lists my loader
   (including from subfolders), install completes, tile launches, the Linux loader runs.
10. Do not commit, push, or tag unless I ask. Leave the update on its branch.

## 5. Rules

- Never edit files inside `third_party/` in place; changes go in `patches/` or this repo's
  own files.
- Keep the port (18183), Title ID (LINX93104) and process name (`lnxwkali.elf`) different from
  stock. If upstream changes its own port to 18183 or a conflicting value, tell me.
- `.gitignore` already hides build outputs (`*.elf`, `build/`, `frontend/dist/`, generated
  headers). Don't commit those.
- Be honest about failures and skipped steps; show real command output for test and build
  results.
- If something in this brief contradicts the repo state, trust the repo, tell me, and
  update this brief (`UPDATE_PROMPT.md`) at the end so it stays accurate.
