#!/bin/bash
# Vortex-ready archive: Data-relative layout (SKSE/Plugins/..., Hearthward.esp at the root).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
# 0.35.1: the version defaults to the project version in CMakeLists.txt (it was a stale 0.7.2)
VER="${1:-$(sed -n 's/^project([^)]*VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt" | head -n1)}"
[ -n "$VER" ] || { echo "package.sh: no version in CMakeLists.txt" >&2; exit 1; }
STAGE="$(mktemp -d)"
mkdir -p "$STAGE/SKSE/Plugins"
# DLL=<path> packages a specific, already-shipped DLL (doc-only re-releases keep the binary byte-identical).
cp "${DLL:-$ROOT/build/Hearthward.dll}" "$STAGE/SKSE/Plugins/Hearthward.dll"
cp "$ROOT/Hearthward.ini" "$STAGE/SKSE/Plugins/"
cp "$ROOT/esp/Hearthward.esp" "$STAGE/"
cp "$ROOT/esp/Hearthward - Quests.esp" "$STAGE/"  # 0.52.0: Elsa Wolfsong (ESL, master Skyrim.esm only); the FOMOD makes it optional
# 0.5.0: GPL-3.0-or-later (SkyBuild terrain port): licenses and where the source is
LIC="$STAGE/SKSE/Plugins/Hearthward-licenses"
mkdir -p "$LIC"
cp "$ROOT/LICENSE" "$LIC/LICENSE-GPL-3.0.txt"
cp "$ROOT/COPYRIGHT.md" "$ROOT/THIRD_PARTY_NOTICES.md" "$ROOT/CREDITS.md" "$LIC/"
cp "$ROOT/third_party/mc33/LICENSE.txt" "$LIC/LICENSE-MC33.txt"
cp "$ROOT/third_party/minhook/LICENSE.txt" "$LIC/LICENSE-MinHook.txt"
cp "$ROOT/third_party/recast/License.txt" "$LIC/LICENSE-Recast.txt"  # 0.16.4: Recast (zlib), used by the navmesh port
cp "$ROOT/third_party/skse-menu-framework/LICENSE" "$LIC/LICENSE-SKSEMenuFramework-header-LGPL-2.1.txt"
cp "$ROOT/SOURCE.txt" "$LIC/SOURCE.txt"
# Nexus/GPL: the license text, a README with the copyright notice, and the complete source at the zip root.
cp "$ROOT/LICENSE.txt" "$ROOT/README.txt" "$STAGE/"
bash "$ROOT/tools/source_tree.sh" "$STAGE/Source"
# 0.16.1: own meshes and textures (the ward / lair dome: tools/art/ward.py since 0.49.0) ship from assets/
if [ -d "$ROOT/assets" ]; then cp -r "$ROOT/assets/." "$STAGE/"; fi
mkdir -p "$ROOT/dist"
OUT="$ROOT/dist/Hearthward-$VER.zip"
rm -f "$OUT"
python3 -c "import shutil,sys; shutil.make_archive(sys.argv[1][:-4], 'zip', sys.argv[2])" "$OUT" "$STAGE"
# 0.7.0: a deploy copy for the scripted test install (game files and the licenses folder only: no Source/, and no
# LICENSE.txt/README.txt at the Data root, where they would collide with other mods' files).
DEP="$ROOT/dist/Hearthward-$VER-deploy.zip"
rm -f "$DEP"
python3 - "$OUT" "$DEP" <<'PY'
import sys, zipfile
src, dst = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(src) as zi, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zo:
    for i in zi.infolist():
        if i.filename.startswith('Source/') or i.filename in ('LICENSE.txt', 'README.txt'):
            continue
        zo.writestr(i, zi.read(i.filename))
PY
rm -rf "$STAGE"
python3 -c "import zipfile,sys; [print(i.file_size, i.filename) for i in zipfile.ZipFile(sys.argv[1]).infolist()]" "$OUT"
sha256sum "$OUT"
