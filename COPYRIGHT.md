# Copyright and license

Renzo-Hearthward - portable lairs for Skyrim Special Edition.
Copyright (C) 2026 Renzo

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program (`LICENSE`). If not, see <https://www.gnu.org/licenses/>.

## Why GPL

Since 0.5.0 Hearthward includes and links code from **SkyBuild** by Sokco
(https://github.com/Sokco/SkyBuild, Nexus 196275), which is GPL-3.0-or-later.
The combined work (the DLL and the repository as a whole) is therefore
distributed under GPL-3.0-or-later. MIT is GPL-compatible, so nothing had to be
relicensed: Hearthward's own files (everything outside `src/skybuild/` and
`third_party/`) remain available under the MIT license as well (`LICENSE-MIT`),
as they were up to 0.4.0.

The ported SkyBuild code lives in `src/skybuild/` (see `src/skybuild/README.md`
for what came from where and what was changed). Third-party components and
their licenses are listed in `THIRD_PARTY_NOTICES.md`.
