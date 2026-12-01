// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
// Hearthward's own files are also available under the MIT license (LICENSE-MIT).

#pragma once
// 0.7.1: Campfire Camping experience for sleeping in a Hearthward shelter (a lair or a camp bundle).
// Same award as sleeping in a Campfire tent: Campfire's own CampfireTentSystem.AdvanceCampingSkill(), once per
// game day, sharing Campfire's _Camp_LastSleptDay gate, so a tent and a shelter on the same day count once.

// 0.7.2: also Tentapalooza's old Conjure Lair and Memory of Spring. Campfire's own tent system skips every
// conjured shelter (CampTent.Setting_IsConjured), so those never gave Camping XP; Hearthward now awards it when
// you sleep inside one of their conjured shelters (found by its shelter activator next to you).

namespace HW::CampingXP
{
    void Install();                             // kDataLoaded: own sleep sinks for the Tentapalooza conjured shelters
    void OnSleepStart();                        // TESSleepStartEvent: remember the game day the sleep began
    void OnShelterSleepStop(std::string_view);  // TESSleepStopEvent, only when the player slept in a shelter
}
