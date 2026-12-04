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

// 0.25.0 objectives: co-save part (included by Sites.cpp after the HWS1 helpers). See Objectives.inl.

// ---- co-save ----
void ObjSave(SKSE::SerializationInterface* a_intfc)
{
    W(a_intfc, static_cast<std::uint32_t>(kPools));
    for (std::int32_t k = 0; k < kPools; ++k) {
        W(a_intfc, g_obj.bank[k]), W(a_intfc, g_obj.total[k]);
    }
    W(a_intfc, static_cast<std::uint32_t>(kFoes));
    for (const auto v : g_obj.foe) {
        W(a_intfc, v);
    }
    WIds(a_intfc, g_obj.places);
    W(a_intfc, g_obj.nights), W(a_intfc, g_obj.nightDay), W(a_intfc, g_obj.petEarned), W(a_intfc, g_obj.huntFloor);
}
void ObjLoad(SKSE::SerializationInterface* a_intfc)
{
    std::uint32_t n = 0;
    R(a_intfc, n);
    for (std::uint32_t k = 0; k < n; ++k) {
        std::int32_t b = 0, t = 0;
        R(a_intfc, b), R(a_intfc, t);
        if (k < kPools) {
            g_obj.bank[k] = b, g_obj.total[k] = t;
        }
    }
    R(a_intfc, n);
    for (std::uint32_t k = 0; k < n; ++k) {
        std::int32_t v = 0;
        R(a_intfc, v);
        if (k < kFoes) {
            g_obj.foe[k] = v;
        }
    }
    RIds(a_intfc, g_obj.places);
    R(a_intfc, g_obj.nights), R(a_intfc, g_obj.nightDay), R(a_intfc, g_obj.petEarned), R(a_intfc, g_obj.huntFloor);
    logger::info("Co-save: HWS1 objectives: {} places, {} nights, pets earned {:X}, Hunter floor {}", g_obj.places.size(), g_obj.nights, g_obj.petEarned, g_obj.huntFloor);
}
// v9 and older: everything earned is kept (ranks, pets); the counts start at 0
void ObjMigrate(std::uint32_t a_version)
{
    if (a_version >= 10) {
        return;
    }
    auto keep = [](State& s, std::int32_t a_type) {
        s.rankFloor = static_cast<std::uint8_t>(RankOf(s.points));
        if (a_type >= 0 && a_type < kTypes && s.petKind != 255) {
            g_obj.petEarned |= 1u << a_type;  // its own pet
        }
    };
    for (std::size_t i = 0; i < kN; ++i) {
        std::int32_t type = -1;
        for (std::int32_t t = 0; t < kTypes; ++t) {
            if (kTypeSite[t] == static_cast<std::int32_t>(i)) {
                type = t;
            }
        }
        keep(g_s[i], type);
    }
    for (auto& in : g_inst) {
        if (in.hasState) {
            keep(in.st, in.type);
        }
    }
    for (std::size_t i = 0; i < kN; ++i) {  // chosen kinds (petKind 1..7) stay earned too
        if (const auto k = g_s[i].petKind; k >= 1 && k <= 7) {
            static constexpr std::int32_t kChoice[7] = { 3, 5, 6, 7, 8, 9, 10 };
            g_obj.petEarned |= 1u << kChoice[k - 1];
        }
    }
    g_obj.huntFloor = -1;
    logger::info("Objectives: migrated a v{} save (ranks kept, pets earned {:X})", a_version, g_obj.petEarned);
}
void ObjRevert()
{
    g_obj = ObjState{};
    g_tierCap.fill(5);
    std::scoped_lock l(g_hitLock);
    g_hits.clear();
}
