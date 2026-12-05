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


#pragma once

// 0.33.1: one-shot sounds for camp actions (vanilla SNDR, with optional Campfire.esm forms when that plugin is loaded).
namespace HW::Sounds
{
    enum class Cue
    {
        Setup,    // pitching the camp
        Pack,     // packing the camp up
        Place,    // setting a piece down
        Move,     // picking a piece up
        Store,    // storing a piece in the stash
        Scrap,    // taking a piece apart
        Craft,    // crafting a piece at camp
        Unlock,   // an add-on or the Set up Camp power is learned
        Buff,     // a camp buff starts
        Ledger,   // a Hearthward Road step
        RankUp,   // camp or hunt rank goes up
        MenuOpen,
        MenuClose,
        Fail      // a refused set-up or similar
    };

    void Play(Cue a_cue);  // main thread; no-op when bCampSounds=0; at most once per cue every 250 ms
}
