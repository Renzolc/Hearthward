#!/bin/bash
# Build Renzo-Hearthward.dll on a Linux host: clang-cl + lld-link + xwin MSVC sysroot,
# prebuilt vcpkg deps (x64-windows-clangcl). Same toolchain family as other Renzo 1.7.104 plugins.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
TC="${AW_TOOLCHAIN:-/workspace/autowheel-tc}"
# CommonLibSSE-NG: $COMMONLIB_PATH, else the copy bundled in the source download (external/), else the toolchain's.
if [ -z "${COMMONLIB_PATH:-}" ] && [ -f "$ROOT/external/CommonLibSSE-NG/CMakeLists.txt" ]; then COMMONLIB_PATH="$ROOT/external/CommonLibSSE-NG"; fi
CL="${COMMONLIB_PATH:-$TC/external/CommonLibSSE-NG}"
XWIN_SYSROOT="${XWIN_SYSROOT:-$TC/sysroot}"
DEPS="${VCPKG_INSTALLED_DIR:-$TC/build/vcpkg_installed}/x64-windows-clangcl"
BUILD="$ROOT/build"
cmake -S "$ROOT" -B "$BUILD" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release \
  -DCOMMONLIB_PATH="$CL" \
  -DCMAKE_TOOLCHAIN_FILE="$CL/cmake/toolchain-linux-clangcl.cmake" \
  -DXWIN_SYSROOT="$XWIN_SYSROOT" \
  -DCMAKE_PREFIX_PATH="$DEPS;$DEPS/share" \
  -DBUILD_TESTS=OFF -DCOMMONLIB_ENABLE_IPO=OFF
cmake --build "$BUILD" --parallel "${JOBS:-6}"
echo BUILD_OK
find "$BUILD" -maxdepth 2 -name 'Renzo-Hearthward.dll'
