Renzo-Hearthward - summoned lairs for Skyrim Special Edition / Anniversary Edition (1.7.104)
Version 0.29.0
Copyright (C) 2026 Renzo

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.

LICENSE
  GPL-3.0-or-later. The full, unmodified GNU General Public License v3 text is in
  LICENSE.txt (official page: https://www.gnu.org/licenses/gpl-3.0.html).

USES
  - CommonLibSSE-NG (https://github.com/alandtse/CommonLibSSE-NG), GPL-3.0-or-later with
    its modding exception. The exact copy the plugin was built against is included as
    Source/external/CommonLibSSE-NG.
  - SkyBuild terrain and runtime navmesh code by Sokco (https://github.com/Sokco/SkyBuild),
    GPL-3.0-or-later (src/skybuild/, ported and modified).
  - Recast 1.6.0 (zlib license, third_party/recast), used by the navmesh code.
  - MinHook (BSD-2-Clause) and MC33 (MIT), third-party components with their own licenses;
    see THIRD_PARTY_NOTICES.md. Hearthward itself is GPL-3.0-or-later only.
  - The SKSE Menu Framework 3 API header (LGPL-2.1, third_party/skse-menu-framework).

SOURCE CODE
  The complete corresponding source of this release is included:
  - in the Source/ folder of the main download,
  - in the source repository: https://github.com/Renzolc/Renzo-Hearthward (tag <version>)
  It contains the CMake project (CMakeLists.txt, vcpkg.json manifest, build.sh), src/,
  tests/, third_party/, the plugin and layout build scripts (esp/build_esp.py,
  tools/layouts.py, tools/package.sh, tools/iddb_check.py, tools/verify_ids.py) and the
  CommonLibSSE-NG source under external/.

BUILDING
  ./build.sh  (clang-cl + lld-link with an xwin MSVC sysroot and the vcpkg packages listed
  in vcpkg.json; set COMMONLIB_PATH, XWIN_SYSROOT and VCPKG_INSTALLED_DIR as needed - the
  bundled external/CommonLibSSE-NG is used automatically). On Windows, configure the same
  CMakeLists.txt with MSVC or clang-cl and -DCOMMONLIB_PATH=external/CommonLibSSE-NG.
  See README.md, section "Build", for the plugin (.esp) and layout scripts.

REQUIREMENTS
  Skyrim Special Edition / Anniversary Edition 1.7.104, SKSE64, Address Library for SKSE
  Plugins. Optional: Predator Vision (Cat's Eye toggle), Campfire, SKSE Menu Framework and
  the other integrations listed on the mod page. Tentapalooza is NOT needed.

INSTALLING
  Install the main file with Vortex or Mod Organizer 2 as usual. The game uses
  Renzo-Hearthward.esp, SKSE/Plugins/Renzo-Hearthward.dll + .ini, meshes/ and textures/.
  LICENSE.txt, README.txt and Source/ are documentation only; the game ignores them.

UNINSTALLING
  Empty Lair Storage and any site chests, set bPrepareUninstall=1 in SKSE/Plugins/Renzo-Hearthward.ini and load
  your save: standing lairs and camps are packed up and everything they cleared is put back.
  Wait a few seconds, save, then remove the mod.
