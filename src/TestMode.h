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
// 0.24.2 built-in test mode. [Test] bAutoTest=1 (default 0): from the main menu it loads a save with the game's own save-load call
// (BGSSaveLoadManager::Load: no key presses or mouse input are sent), waits for the save to settle, runs the in-save checks of
// Sites.h (TestChain, TestCounts, TestCustomize, TestRefs, TestDome) and writes PASS / FAIL / WARN / SKIP / INFO lines plus a
// RESULT line to Renzo-Hearthward-Test.log next to the Hearthward log. Optionally it saves and reloads to round-trip the Customize
// choices (bAutoTestRoundTrip) and quits the game to the desktop afterwards (bAutoTestQuit). With bAutoTest=0 every entry point
// below returns at once: no thread, no files, no calls into the game.
namespace HW::Test
{
    void Start();       // kDataLoaded
    void OnPreLoad();   // kPreLoadGame
    void OnPostLoad();  // kPostLoadGame
}
