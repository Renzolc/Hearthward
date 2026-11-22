#!/bin/bash
# Vortex-ready archive: Data-relative layout (SKSE/Plugins/..., Renzo-Hearthward.esp at the root).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VER="${1:-0.2.1}"
STAGE="$(mktemp -d)"
mkdir -p "$STAGE/SKSE/Plugins"
cp "$ROOT/build/Renzo-Hearthward.dll" "$ROOT/Renzo-Hearthward.ini" "$STAGE/SKSE/Plugins/"
cp "$ROOT/esp/Renzo-Hearthward.esp" "$STAGE/"
cp -r "$ROOT/assets/meshes" "$ROOT/assets/textures" "$STAGE/"   # our own dome meshes and texture
mkdir -p "$ROOT/dist"
OUT="$ROOT/dist/Renzo-Hearthward-$VER.zip"
rm -f "$OUT"
python3 -c "import shutil,sys; shutil.make_archive(sys.argv[1][:-4], 'zip', sys.argv[2])" "$OUT" "$STAGE"
rm -rf "$STAGE"
python3 -c "import zipfile,sys; [print(i.file_size, i.filename) for i in zipfile.ZipFile(sys.argv[1]).infolist()]" "$OUT"
sha256sum "$OUT"
