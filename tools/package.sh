#!/bin/bash
# Vortex-ready archive: Data-relative layout (SKSE/Plugins/..., Renzo-Hearthward.esp at the root).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VER="${1:-0.5.1}"
STAGE="$(mktemp -d)"
mkdir -p "$STAGE/SKSE/Plugins"
cp "$ROOT/build/Renzo-Hearthward.dll" "$ROOT/Renzo-Hearthward.ini" "$STAGE/SKSE/Plugins/"
cp "$ROOT/esp/Renzo-Hearthward.esp" "$STAGE/"
# 0.5.0: GPL-3.0-or-later (SkyBuild terrain port): licenses and where the source is
LIC="$STAGE/SKSE/Plugins/Renzo-Hearthward-licenses"
mkdir -p "$LIC"
cp "$ROOT/LICENSE" "$LIC/LICENSE-GPL-3.0.txt"
cp "$ROOT/LICENSE-MIT" "$LIC/LICENSE-MIT-Hearthward-own-code.txt"
cp "$ROOT/COPYRIGHT.md" "$ROOT/THIRD_PARTY_NOTICES.md" "$ROOT/CREDITS.md" "$LIC/"
cp "$ROOT/third_party/mc33/LICENSE.txt" "$LIC/LICENSE-MC33.txt"
cp "$ROOT/third_party/minhook/LICENSE.txt" "$LIC/LICENSE-MinHook.txt"
cp "$ROOT/SOURCE.txt" "$LIC/SOURCE.txt"
# 0.3.0: no own meshes or textures (the force-field dome uses Tentapalooza's Ruse\necrosphere.nif by path)
if [ -d "$ROOT/assets" ]; then cp -r "$ROOT/assets/." "$STAGE/"; fi
mkdir -p "$ROOT/dist"
OUT="$ROOT/dist/Renzo-Hearthward-$VER.zip"
rm -f "$OUT"
python3 -c "import shutil,sys; shutil.make_archive(sys.argv[1][:-4], 'zip', sys.argv[2])" "$OUT" "$STAGE"
rm -rf "$STAGE"
python3 -c "import zipfile,sys; [print(i.file_size, i.filename) for i in zipfile.ZipFile(sys.argv[1]).infolist()]" "$OUT"
sha256sum "$OUT"
