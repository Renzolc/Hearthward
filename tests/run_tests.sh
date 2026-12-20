#!/usr/bin/env bash
# Host unit tests (no game needed).
set -euo pipefail
cd "$(dirname "$0")"
CXX=${CXX:-$(command -v clang++ || command -v g++ || ls /usr/bin/clang++-* | head -1)}
CXXFLAGS=${HW_CXXFLAGS:-}   # e.g. -stdlib=libc++ -I<llvm>/include/c++/v1 -L<llvm>/lib/<triple> -Wl,-rpath,... when the host has no libstdc++ headers
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_clear_guard test_clear_guard.cpp
/tmp/hw_test_clear_guard
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -I../src/skybuild -o /tmp/hw_test_navrepair test_navmesh_repair.cpp ../src/skybuild/navmesh/generation/AuthoredTopology.cpp
/tmp/hw_test_navrepair
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_placement test_placement_math.cpp
/tmp/hw_test_placement
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_live_place test_live_place.cpp
/tmp/hw_test_live_place
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_foundation test_foundation.cpp
/tmp/hw_test_foundation
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_plinth test_plinth.cpp
/tmp/hw_test_plinth
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_borrow test_borrow.cpp
/tmp/hw_test_borrow
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_furntiers test_furntiers.cpp
/tmp/hw_test_furntiers
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_keymap test_keymap.cpp
/tmp/hw_test_keymap
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -I../src -o /tmp/hw_test_horse test_horse.cpp
/tmp/hw_test_horse
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_quota test_quota.cpp
/tmp/hw_test_quota
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_benchguard test_benchguard.cpp
/tmp/hw_test_benchguard
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_campwell test_campwell.cpp
/tmp/hw_test_campwell
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_camprules test_camprules.cpp
/tmp/hw_test_camprules
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -I../src/skybuild -o /tmp/hw_test_terrain_restore test_terrain_restore.cpp
/tmp/hw_test_terrain_restore
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_ward_math test_ward_math.cpp
/tmp/hw_test_ward_math
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_well_math test_well_math.cpp
/tmp/hw_test_well_math
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_missives_math test_missives_math.cpp
/tmp/hw_test_missives_math
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_totem_slot test_totem_slot.cpp
/tmp/hw_test_totem_slot
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_totem_dais test_totem_dais.cpp
/tmp/hw_test_totem_dais
# 0.53.3 the camp's outer ring (src/RingSlotMath.h; tools/ring_diagram.py writes ring_fixed.inc from src/Slots.inl first)
CXX="$CXX" python3 ../tools/ring_diagram.py > /dev/null
python3 ../tools/check_records.py
python3 test_guide.py
python3 test_preset_overlap.py
python3 test_esp_0460.py
python3 test_esp_0470.py
python3 test_esp_0480.py
python3 test_esp_0481.py
python3 test_esp_0482.py
python3 test_esp_0490.py
python3 test_esp_0491.py
python3 test_esp_0500.py
python3 test_esp_0510.py
python3 test_esp_0520.py
python3 test_esp_0530.py
python3 test_esp_0534.py
python3 test_esp_0535.py
python3 test_esp_0536.py
python3 test_esp_0537.py
python3 test_esp_0538.py
python3 test_esp_0539.py
python3 test_esp_05310.py
python3 test_esp_05311.py
python3 test_esp_05312.py
python3 test_esp_05313.py
python3 test_esp_05314.py
python3 test_esp_05315.py  # path relative to tests/, like every other line ($ROOT is not set here)
python3 test_esp_05316.py
python3 test_breakdown_power.py
python3 test_prayer_mat.py
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_freecraft test_freecraft.cpp
/tmp/hw_test_freecraft
python3 test_freecraft_coverage.py  # 0.53.17 shrines + prayer mat covered by debug free crafting
python3 test_esp_05317.py
python3 test_esp_05318.py
python3 test_custom_camp_models.py
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_wayshrine_centre test_wayshrine_centre.cpp
/tmp/hw_test_wayshrine_centre
python3 test_layered_totems.py
python3 test_spinning_wheel.py
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_campfire_state test_campfire_state.cpp
/tmp/hw_test_campfire_state
python3 test_0558.py
"$CXX" $CXXFLAGS -std=c++20 -O1 -Wall -o /tmp/hw_test_0559 test_0559.cpp
/tmp/hw_test_0559
python3 test_0559.py
