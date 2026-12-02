// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// 0.8.0 DEV ONLY test harness. Off unless Renzo-Hearthward.ini [Dev] bDevAutoShots=1. From the main menu it loads the
// most recent save through the game's own save-load manager, sets up the Hunter's Camp, steps tiers 0-V, moves the
// player to two vantage points per tier, and writes request files next to the Hearthward log for a host-side script to
// capture. No console commands, no input injection. The shipped INI keeps it at 0.
namespace HW::Dev
{
    void Start();       // kDataLoaded, only when the flag is on
    void OnPostLoad();  // kPostLoadGame
}
