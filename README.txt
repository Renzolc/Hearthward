Renzo-Hearthward - summoned lairs for Skyrim Special Edition / Anniversary Edition (1.7.104)
Version 0.8.0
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
  Hearthward's own source files are also available under the MIT license (LICENSE-MIT).

USES
  - CommonLibSSE-NG (https://github.com/alandtse/CommonLibSSE-NG), GPL-3.0-or-later with
    its modding exception. The exact copy the plugin was built against is included as
    Source/external/CommonLibSSE-NG.
  - SkyBuild terrain code by Sokco (https://github.com/Sokco/SkyBuild), GPL-3.0-or-later
    (src/skybuild/, ported and modified).
  - MinHook (BSD-2-Clause) and MC33 (MIT), see THIRD_PARTY_NOTICES.md.
  - The SKSE Menu Framework 3 API header (LGPL-2.1, third_party/skse-menu-framework).

SOURCE CODE
  The complete corresponding source of this release is included:
  - in the Source/ folder of the main download,
  - in the optional file Renzo-Hearthward-<version>-source.zip on the mod page's Files tab, and
  - in the source repository: https://github.com/Renzolc/Renzo-Hearthward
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

INSTALLING
  Install the main file with Vortex or Mod Organizer 2 as usual. The game uses
  Renzo-Hearthward.esp, SKSE/Plugins/Renzo-Hearthward.dll + .ini and textures/.
  LICENSE.txt, README.txt and Source/ are documentation only; the game ignores them.
