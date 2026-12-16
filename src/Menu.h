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

#pragma once
#include <string>
// 0.7.0: the "Hearthward" section in SKSE Menu Framework (Lairs, Camp Bundles, Status). It edits the live
// settings and saves them to Hearthward.ini, which is what loads at start-up. No hotkey of its own.
// 0.7.2: a Debug page (off until ticked each session) adds/removes the powers, camp bundles, items and buffs.

namespace HW::Menu
{
    void Register();  // kDataLoaded; does nothing without SKSE Menu Framework
    bool OpenWolfName(const std::string& a_current);  // 0.53.12: the "Name your wolf" window; false without SKSE Menu Framework
}
