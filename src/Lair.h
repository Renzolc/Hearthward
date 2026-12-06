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
#include "Arrange.h"
#include "BaseTypes.h"

namespace HW::Lair
{
    bool Install();          // kDataLoaded: forms, event sinks, per-frame hook
    void OnGameReady(bool a_newGame);  // kPostLoadGame / kNewGame: test powers, unlocks, retire the M0 power, clean up old test domes
    void InstallSerialization();

    std::string_view StandingLair();
    void SetBubbleShelter(bool a_inside);  // 0.36.5: the player is inside a standing ward bubble (Slots.inl, every tick); keeps rain and snow out  // id of the standing lair ("Restoration", ...), empty when none
    RE::SpellItem*   PowerFor(std::string_view a_lairId, std::string* a_name = nullptr);

    // 0.7.0 (camp bundles): where the standing lair is, and taking back its blessing when a camp buff replaces it.
    bool StandingCenter(RE::NiPoint3& a_center, RE::FormID& a_worldspace, float& a_radius);
    void CurrentSleepBuff(RE::FormID& a_spell, float& a_until);  // 0.26.0
    void ClearSleepBuff();

    // 0.10.0 Site Ledgers: the standing lair's frame (pieces are placed relative to it, into the dome's cell).
    struct Frame
    {
        RE::NiPoint3       center{};
        float              heading{ 0.0f };
        float              zOrigin{ 0.0f };  // floor origin: layout z is relative to this
        float              radius{ 0.0f };   // cleared footprint
        RE::FormID         worldspace{ 0 };
        RE::TESObjectREFR* anchor{ nullptr };  // the dome
    };
    bool StandingFrame(Frame& a_out);

    // 0.17.0 customization: the dome colour of one lair (a_use false = the lair's own colour). Cosmetic, not saved here
    // (Sites keeps the choice in its co-save and sets it again after a load).
    void SetDomeColour(std::string_view a_lairId, bool a_use, float a_r, float a_g, float a_b);

    // 0.21.0 permanent bases: hand the standing lair's refs to a base (the dome folds away, Lair Storage is stowed,
    // the ground edit stays) and forget them; the lair can be raised again elsewhere. False when no lair stands.
    bool DetachForBase(HW::DetachedHost& a_out);
    void RunOnMain(std::function<void()> a_fn);  // 0.24.3: runs a_fn on the game's main thread, inside the player update (where Tick runs); not before a player exists
    bool DebugSummon(std::int32_t a_idx);  // 0.24.3 test mode: raise lair a_idx in front of the player (true if it stands)
    bool DebugDismiss();                   // 0.26.0 test mode: fold the standing lair away quietly (no re-summon wait)
    void GrantBlessing(std::string_view a_lairId);  // the lair's after-sleep blessing (one Hearthward sleep buff at a time)
    void ForEachArrangeable(const Arrange::Visit& a_fn);  // 0.27.0 arrange mode (main thread)
}
