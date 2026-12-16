// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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

// 0.53.13: one row of the debug quest stage stepper (Hearthward page > Advanced and Debug, behind "Enable debug tools").
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace HW
{
    struct DebugQuestRow
    {
        std::string              key;    // "hl1".."hl5" Hunter's Ledger, "road", "raid", "site:<i>:<q>"
        std::string              name;   // the quest's name
        std::string              stage;  // its current stage, as text (with the journal's own stage)
        std::string              ask;    // what this stage asks for
        std::string              next;   // what "Complete this stage" runs ("" = nothing to complete now)
        std::vector<std::string> alts;   // other branches of the same one-stage step (alt 1, 2, ...)
    };
}
