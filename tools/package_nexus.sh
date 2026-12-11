#!/bin/bash
# 0.37.4: the two Nexus archives, built to pass Nexus's automated checks (help.nexusmods.com article 117):
#   Hearthward-<ver>.zip         game files + license documents + fomod/ installer only (no scripts, no nested archives, no source tree)
#   Hearthward-<ver>-source.zip  text source only: no shell/batch/PowerShell scripts, no binaries, no archives, no pictures
# usage: tools/package_nexus.sh <outdir>   (needs build/Hearthward.dll, esp/Hearthward.esp and a clean git HEAD)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:?outdir}"; mkdir -p "$OUT"
VER="$(sed -n 's/^project([^)]*VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt" | head -n1)"
W="$(mktemp -d)"; G="$W/game"; S="$W/Source"
CL="${COMMONLIB_PATH:-${AW_TOOLCHAIN:-/workspace/autowheel-tc}/external/CommonLibSSE-NG}"
# ---- game files
mkdir -p "$G/SKSE/Plugins/Hearthward-licenses"
cp "$ROOT/build/Hearthward.dll" "$ROOT/Hearthward.ini" "$G/SKSE/Plugins/"
cp "$ROOT/esp/Hearthward.esp" "$G/"
cp "$ROOT/esp/Hearthward - Quests.esp" "$G/"  # 0.52.0: Elsa Wolfsong (ESL, master Skyrim.esm only)
cp -r "$ROOT/assets/." "$G/"
L="$G/SKSE/Plugins/Hearthward-licenses"
cp "$ROOT/LICENSE" "$L/LICENSE-GPL-3.0.txt"
cp "$ROOT/COPYRIGHT.md" "$ROOT/THIRD_PARTY_NOTICES.md" "$ROOT/CREDITS.md" "$ROOT/SOURCE.txt" "$ROOT/README.txt" "$ROOT/BUILDING.txt" "$L/"
cp "$ROOT/third_party/mc33/LICENSE.txt" "$L/LICENSE-MC33.txt"
cp "$ROOT/third_party/minhook/LICENSE.txt" "$L/LICENSE-MinHook.txt"
cp "$ROOT/third_party/recast/License.txt" "$L/LICENSE-Recast.txt"
cp "$ROOT/third_party/skse-menu-framework/LICENSE" "$L/LICENSE-SKSEMenuFramework-header-LGPL-2.1.txt"
# 0.39.0: a FOMOD (Vortex / MO2 installer: shows the supported game versions, installs the same files; manual installs are unchanged)
mkdir -p "$G/fomod"
for f in info.xml ModuleConfig.xml; do sed "s/@VERSION@/$VER/g" "$ROOT/tools/fomod/$f" > "$G/fomod/$f"; done
# ---- source (text only)
mkdir -p "$S/external"
git -C "$ROOT" archive --format=tar HEAD | tar -x -C "$S"
tar -C "$(dirname "$CL")" -cf - --exclude='.git' --exclude='.claude' --exclude='.factory' --exclude='AGENTS.md' --exclude='CLAUDE.md' --exclude='COPILOT.md' \
  --exclude='build' --exclude='__pycache__' --exclude='Flash' --exclude='.github' "$(basename "$CL")" | tar -x -C "$S/external"
[ "$(basename "$CL")" = CommonLibSSE-NG ] || mv "$S/external/$(basename "$CL")" "$S/external/CommonLibSSE-NG"
find "$S" -type l -delete   # assistant-notes symlinks of the upstream tree
find "$S" -name '.*' -type f ! -name '.gitignore' ! -name '.clang-format' -delete
[ -f "$S/tools/piece_geometry.json.gz" ] && gunzip "$S/tools/piece_geometry.json.gz"
find "$S" -type f \( -iname '*.sh' -o -iname '*.ps1' -o -iname '*.cmd' -o -iname '*.bat' -o -iname '*.bin' -o -iname '*.exe' -o -iname '*.dll' -o -iname '*.lib' \
  -o -iname '*.so' -o -iname '*.a' -o -iname '*.gz' -o -iname '*.zip' -o -iname '*.7z' -o -iname '*.rar' -o -iname '*.tar' -o -iname '*.png' -o -iname '*.jpg' \
  -o -iname '*.jpeg' -o -iname '*.dds' -o -iname '*.nif' -o -iname '*.lua' -o -iname '*.yml' -o -iname '*.yaml' -o -iname '*.patch' -o -iname '*.pyc' \) -delete
rm -rf "$S/assets" "$S/dist" "$S/build"   # the dome mesh and textures are in the game download; the generators are in tools/art
find "$S" -type d -empty -delete
cp "$ROOT/BUILDING.txt" "$S/"
mk() { python3 - "$1" "$2" <<'PY'
import sys, zipfile, os
src, dst = sys.argv[1], sys.argv[2]
if os.path.exists(dst): os.remove(dst)
with zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for dp, ds, fs in os.walk(src):
        ds.sort()
        for f in sorted(fs):
            p = os.path.join(dp, f); z.write(p, os.path.relpath(p, src))
PY
}
mk "$G" "$OUT/Hearthward-$VER.zip"
( cd "$W" && mkdir -p srcpkg && rm -rf srcpkg/* && mv Source srcpkg/Source && mk "$W/srcpkg" "$OUT/Hearthward-$VER-source.zip" )
rm -rf "$W"
sha256sum "$OUT"/Hearthward-"$VER"*.zip
