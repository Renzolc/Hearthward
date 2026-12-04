#!/usr/bin/env bash
# Host unit tests (no game needed).
set -euo pipefail
cd "$(dirname "$0")"
CXX=${CXX:-$(command -v clang++ || command -v g++ || ls /usr/bin/clang++-* | head -1)}
"$CXX" -std=c++20 -O1 -Wall -o /tmp/hw_test_clear_guard test_clear_guard.cpp
/tmp/hw_test_clear_guard
"$CXX" -std=c++20 -O1 -Wall -I../src/skybuild -o /tmp/hw_test_navrepair test_navmesh_repair.cpp ../src/skybuild/navmesh/generation/AuthoredTopology.cpp
/tmp/hw_test_navrepair
