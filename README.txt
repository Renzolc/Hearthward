Hearthward - summoned lairs for Skyrim Special Edition / Anniversary Edition (SE 1.5.97, AE 1.6.640+, 1.7.x)
Version 0.53.14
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
  The complete corresponding source of this release is available, free of charge:
  - as the optional file "Hearthward 0.42.0 Source (GPL-3.0)" on the same Nexus page
    (Hearthward-0.42.0-source.zip: text source only, no binaries, no archives), and
  - in the source repository: https://github.com/Renzolc/Hearthward (tag 0.42.0).
  It contains the CMake project (CMakeLists.txt, vcpkg.json manifest), src/, tests/,
  third_party/, the plugin and layout build scripts (esp/build_esp.py, tools/layouts.py,
  tools/iddb_check.py, tools/iddb_multi.py, tools/verify_ids.py) and the CommonLibSSE-NG source under external/.
  This download itself holds only the game files and the license documents (to keep it free
  of anything but what the game loads); written offer: the same source is available on request
  from the author for at least three years, see SOURCE.txt.

BUILDING
  See BUILDING.txt (next to this file) for the exact commands.

REQUIREMENTS
  One DLL for Skyrim Special Edition 1.5.97, Anniversary Edition 1.6.640 and later (1.6.640, 1.6.659, 1.6.1130, 1.6.1170 and the GOG 1.6.1179) and 1.7.x (1.7.104).
  SKSE64 built for your game version (SE 1.5.97: SKSE64 2.0.20; AE and 1.7: the matching SKSE64 build,
  the GOG build on GOG) and Address Library for SKSE Plugins (the SE file on 1.5.97, the AE / All in One
  file on 1.6 and 1.7). Not for Skyrim VR or Legendary Edition. Optional: Predator Vision (Cat's Eye toggle), Campfire, SKSE Menu Framework and
  the other integrations listed on the mod page. Tentapalooza is NOT needed.

INSTALLING
  Install the main file with Vortex or Mod Organizer 2 as usual. The game uses
  Hearthward.esp, SKSE/Plugins/Hearthward.dll + .ini, meshes/ and textures/.
  Everything under SKSE/Plugins/Hearthward-licenses/ is documentation only; the game ignores it.

UNINSTALLING
  Empty Lair Storage and any site chests, set bPrepareUninstall=1 in SKSE/Plugins/Hearthward.ini and load
  your save: standing lairs and camps are packed up and everything they cleared is put back.
  Wait a few seconds, save, then remove the mod.

ELSA WOLFSONG (optional component of the installer)
  Hearthward - Quests.esp is an ESL plugin (master: Skyrim.esm only) with Elsa Wolfsong, the Hunter's Apprentice: a follower and, after her
  lessons, a wife (wear the Amulet of Mara, then ask "Interested in me, are you?"). It changes no vanilla record. Skip the component and the
  apprentice stays an unnamed hunter. Her voice is "Malin" (Malin - Professional Commercial), a stock voice from the ElevenLabs Voice
  Library, generated on a paid ElevenLabs plan. Her look uses vanilla assets only; mods for a different look are optional (see README.md).
