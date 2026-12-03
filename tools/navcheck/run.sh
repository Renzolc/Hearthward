#!/bin/bash
# Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
# Copyright (C) 2026 Renzo
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
#
# SPDX-License-Identifier: GPL-3.0-or-later
# 0.16.4 offline navmesh check. Builds tools/navcheck/navcheck.cpp natively against the vendored
# SkyBuild generation code (src/skybuild/navmesh/generation: the same Build/GenerateRecast/
# AssignConnectedOwners the DLL runs on its worker thread) and Recast (third_party/recast), feeds it
# each lair's real havok collision over a flat stand-in for the cell's own navmesh, and checks that
# the cast spot, the top of the stairs, the platform and every piece of furniture are connected,
# and that without the stairs the platform is NOT reachable.
# usage: HW_ASSETS=<extracted meshes> CXX=<host clang++> PY=<python3 with numpy> tools/navcheck/run.sh <outdir>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; OUT="${1:-/tmp/hw-navcheck}"; mkdir -p "$OUT/obj"
CXX="${CXX:-clang++}"; PY="${PY:-python3}"; SB="$ROOT/src/skybuild"; RC="$ROOT/third_party/recast"
printf '#pragma once\n#include <cstdint>\n#include <cstddef>\n#include <vector>\n#include <array>\n#include <map>\n#include <set>\n#include <memory>\n#include <string>\n#include <optional>\n#include <functional>\n#include <format>\n#include <algorithm>\n#include <atomic>\n#include <span>\n#include <stdexcept>\n#include <unordered_map>\n#include <unordered_set>\n#include <cmath>\n#include <numbers>\n#include <limits>\n#include <mutex>\nusing namespace std::literals;\n' > "$OUT/pch.h"
SRCS="$SB/navmesh/generation/MeshBuilder.cpp $SB/navmesh/generation/MeshPartition.cpp $SB/navmesh/generation/SpatialIndex.cpp $SB/navmesh/generation/SurfaceOwnership.cpp $SB/navmesh/generation/AuthoredTopology.cpp $SB/navmesh/generation/recast/RecastBuilder.cpp $SB/navmesh/generation/recast/SceneGeometry.cpp $RC/Source/*.cpp"
for f in $SRCS; do "$CXX" -std=c++23 -O2 -include "$OUT/pch.h" -I"$SB" -I"$RC/Include" -c "$f" -o "$OUT/obj/$(basename "$f" .cpp).o" 2>/dev/null & done; wait
"$CXX" -std=c++23 -O2 -include "$OUT/pch.h" -I"$SB" -I"$RC/Include" "$ROOT/tools/navcheck/navcheck.cpp" "$OUT"/obj/*.o -o "$OUT/navcheck" 2>/dev/null
"$PY" "$ROOT/tools/navcheck/dump.py" "$OUT" | grep -v "no mesh" ; "$PY" "$ROOT/tools/navcheck/dump.py" "$OUT" --no-stairs | grep -v "no mesh" >/dev/null
ok=1
for L in Restoration Alteration Conjuration Dwemer Destruction Illusion; do
  echo "== $L"
  "$OUT/navcheck" "$OUT/$L.tri" -70 "$OUT/$L.chk" "$OUT/$L.obj" || ok=0
  if "$OUT/navcheck" "$OUT/$L-nostairs.tri" -70 "$OUT/$L-nostairs.chk" > "$OUT/$L-nostairs.txt"; then ok=0; echo "   without stairs: platform reachable (unexpected)"; else echo "   without stairs: $(grep stair_landing "$OUT/$L-nostairs.txt" | sed 's/ \+/ /g')"; fi
  [ -n "${PNG:-}" ] && "$PY" "$ROOT/tools/navcheck/render.py" "$OUT/$L" "$PNG/$L.png" "$(grep RESULT "$OUT/$L.txt" 2>/dev/null || true)" || true
done
# 0.21.0: permanent-base compounds (the palisade's gate, the tents' doors, every bed and the chest)
"$PY" "$ROOT/tools/navcheck/compound_dump.py" "$OUT"; "$PY" "$ROOT/tools/navcheck/compound_dump.py" "$OUT" --closed
for C in $("$PY" -c "import json,sys; print(' '.join(json.load(open(sys.argv[1]))))" "$OUT/compound.json"); do
  read -r H S < <("$PY" -c "import json,sys; d=json.load(open(sys.argv[1]))[sys.argv[2]]; print(d['half'], d['start_y'])" "$OUT/compound.json" "$C")
  echo "== compound $C"
  HALF=$H START_Y=$S MAXQ=1048576 "$OUT/navcheck" "$OUT/$C.tri" 0 "$OUT/$C.chk" > "$OUT/$C.txt" || ok=0
  grep -E "RESULT|island|no navmesh|FAIL" "$OUT/$C.txt" | sed 's/^/   /'
done
for C in $("$PY" -c "import json,sys; print(' '.join(json.load(open(sys.argv[1]))))" "$OUT/compound-closed.json"); do
  read -r H S < <("$PY" -c "import json,sys; d=json.load(open(sys.argv[1]))[sys.argv[2]]; print(d['half'], d['start_y'])" "$OUT/compound-closed.json" "$C")
  if HALF=$H START_Y=$S MAXQ=1048576 "$OUT/navcheck" "$OUT/$C.tri" 0 "$OUT/$C.chk" > "$OUT/$C.txt"; then ok=0; echo "== compound $C: yard reachable with the gate shut (unexpected)"; else echo "== compound $C: gate shut, yard $(grep yard_inside "$OUT/$C.txt" | sed 's/.*: //')"; fi
done
[ $ok = 1 ] && echo NAVCHECK_OK || echo NAVCHECK_FAIL
