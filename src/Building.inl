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

// Camp options (0.36.0; the 0.28.0 building menu before). Building itself is camp crafting at the Builder Workbench:
// a crafted piece builds into its own spot (src/Slots.inl), so there is nothing to place, store or scrap by hand.
// What is left here is the little that is not a piece: founding your camp as a base and home defense. Reached from the
// camp fire and the Camp Kit ("Camp options") and a site's Site care. Included in Sites.cpp's private namespace after
// Bench.inl.

std::size_t g_buildCatPage{ 0 }, g_buildPiecePage{ 0 }, g_placePage{ 0 };
RE::FormID  g_buildBench{ 0 };

// Camp rank (0.29.0): the merged camp ledger (Migration.inl): the best rank any of your ledgers reached, never lowered.
// A founded base counts as rank III, its Hall as IV and its Wings or more as V.
std::int32_t CampRank();
void         OpenStyles();  // Migration.inl
void         OpenFound();   // BaseBuild.inl (0.30.0)
std::string  BaseLine(RE::PlayerCharacter* a_player);
bool         C2BFoundOffer();
void         OpenHomeDefense();  // HomeRaid.inl (0.31.0)
std::string  HomeDefenseLabel();
std::size_t  g_buildMenuPage{ 0 };
std::size_t  g_stylePage{ 0 };
std::string RankWord(std::int32_t a_r) { return a_r <= 0 ? std::string("the camp") : std::format("camp rank {}", Roman(a_r)); }

RE::TESBoundObject* CatForm(std::uint32_t a_id)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? AsBound(dh->LookupForm(Arrange::Catalog::LocalOf(a_id), Arrange::Catalog::PluginOf(a_id))) : nullptr;
}
std::string CostText(const Arrange::Catalog::Piece& a_p)
{
    std::string out;
    for (const auto& c : a_p.cost) {
        if (!c.n) {
            continue;
        }
        auto*       f = CatForm(c.id);
        const char* n = f ? f->GetName() : nullptr;
        out += std::format("{}{} {}", out.empty() ? "" : ", ", c.n, n && *n ? n : "?");
    }
    return out;
}
// a_spend false: can you afford it; a_missing gets what is short (test mode and home defense repairs)
bool PayPiece(const Arrange::Catalog::Piece& a_p, bool a_spend, std::string& a_missing)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player) {
        return false;
    }
    if (Arrange::Debug().freeCost) {
        return true;
    }
    bool ok = true;
    for (const auto& c : a_p.cost) {
        if (!c.n) {
            continue;
        }
        auto*      f = CatForm(c.id);
        const auto have = CountItem(player, f);
        if (!f || have < c.n) {
            ok = false;
            const char* n = f ? f->GetName() : nullptr;
            a_missing += std::format("{}{} {} (you have {})", a_missing.empty() ? "" : ", ", c.n, n && *n ? n : "?", have);
        }
    }
    if (ok && a_spend) {
        for (const auto& c : a_p.cost) {
            if (c.n) {
                Take(player, CatForm(c.id), c.n);
            }
        }
    }
    return ok;
}
void OpenBuilding2()
{
    Sounds::Play(Sounds::Cue::MenuOpen);
    std::vector<std::string> labels;
    g_acts.clear();
    auto add = [&](std::string a_label, std::function<void()> a_fn) {
        labels.push_back(std::move(a_label));
        g_acts.push_back(std::move(a_fn));
    };
    add("Camp crafting", [] { Arrange::OpenCampCrafting(); });
    if (C2BFoundOffer()) {
        add("Found your camp as a permanent base", [] { OpenFound(); });
    }
    if (C2B()) {
        add(HomeDefenseLabel(), [] { OpenHomeDefense(); });  // 0.31.0
    }
    add("Close", [] { Sounds::Play(Sounds::Cue::MenuClose); });
    ShowButtons(std::format("Your camp ({}). {} piece{} built.{}", RankWord(CampRank()), Arrange::FreeCount(), Arrange::FreeCount() == 1 ? "" : "s",
                    BaseLine(RE::PlayerCharacter::GetSingleton())),
        labels);
}
