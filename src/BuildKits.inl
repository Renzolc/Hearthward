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


// Camp crafting, Hearthfire style (0.33.0; 0.36.0 builds into fixed spots): E on a Builder Workbench opens the game's
// own crafting menu listing every camp piece as a recipe (esp/build_menu_records.py): materials in the Requires line,
// the piece on the bench as the preview, unaffordable ones greyed by the game, categories from Crafting Categories. A
// recipe creates a kit token; the DLL takes it back at once and the piece builds itself into its own spot in the camp
// or base layout (Slots.inl). The basic camp has its own builder bench (0.36.2: no Camp Kit bag, no temporary bench, no fire menu).
// Included in Arrange.cpp's private namespace after ArrangeLive.inl.
#include "BuildKitDefs.inl"
static_assert(kKitTokens.size() == Catalog::kPieces.size(), "rebuild the esp: esp/build_menu_records.py makes a kit per catalog piece");

std::unordered_map<RE::FormID, std::uint16_t> g_kitOf;  // kit token -> catalog piece
std::unordered_map<RE::FormID, const char*>   g_takeOf; // 0.36.3: "Take down" token -> the spot group it takes down
std::atomic<bool>                             g_kitDirty{ true };
clock::time_point                             g_kitScanAt{}, g_kitGlobsAt{};
bool                                          g_kitLogged{ false };

RE::TESGlobal* KitGlob(std::uint32_t a_local)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? dh->LookupForm<RE::TESGlobal>(a_local, "Renzo-Hearthward.esp") : nullptr;
}
// the recipes' conditions: HW_BuildRank (categories above the camp rank are hidden) and HW_BuildFree (debug free crafting)
void SyncKitGlobals()
{
    const auto& d = Debug();
    const float rank = d.freeRank ? 99.0f : static_cast<float>(Sites::CampRankNow());
    const float free = d.freeCost ? 1.0f : 0.0f;
    auto*       g = KitGlob(kKitRankGlob);
    auto*       f = KitGlob(kKitFreeGlob);
    if (g && f && (g->value != rank || f->value != free || !g_kitLogged)) {
        logger::info("Building menu: HW_BuildRank {} HW_BuildFree {}{}", rank, free, d.freeCost || d.freeRank ? " (debug)" : "");
        g_kitLogged = true;
    }
    if (g) {
        g->value = rank;
    }
    if (f) {
        f->value = free;
    }
}
struct KitSink : RE::BSTEventSink<RE::TESContainerChangedEvent>
{
    static KitSink* Get()
    {
        static KitSink s;
        return &s;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
    {
        if (a_e && a_e->newContainer == 0x14 && a_e->itemCount > 0 && (g_kitOf.contains(a_e->baseObj) || g_takeOf.contains(a_e->baseObj))) {
            g_kitDirty = true;
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
void InstallKits()
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    if (!dh) {
        return;
    }
    for (std::size_t i = 0; i < kKitTokens.size() && i < Catalog::kPieces.size(); ++i) {
        if (const auto id = dh->LookupFormID(kKitTokens[i], "Renzo-Hearthward.esp")) {
            g_kitOf[id] = static_cast<std::uint16_t>(i);
        }
    }
    for (std::size_t i = 0; i < kTakeTokens.size(); ++i) {
        if (const auto id = dh->LookupFormID(kTakeTokens[i], "Renzo-Hearthward.esp")) {
            g_takeOf[id] = kTakeGroups[i];
        }
    }
    if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
        holder->AddEventSink<RE::TESContainerChangedEvent>(KitSink::Get());
    }
    logger::info("Building menu: {} of {} take-down recipes found", g_takeOf.size(), kTakeTokens.size());
    logger::info("Building menu: {} of {} kit recipes found in Renzo-Hearthward.esp{}", g_kitOf.size(), kKitTokens.size(),
        g_kitOf.empty() ? " (the esp is older than the DLL: the workbench shows no camp pieces)" : "");
}
std::string SlotText(std::uint16_t a_piece);  // Slots.inl
std::string KitDescText(RE::FormID a_kit)
{
    if (const auto t = g_takeOf.find(a_kit); t != g_takeOf.end()) {
        return std::format("Takes down what stands in the {} spot of your camp or base (the last one built, if it has several). Its materials come back to you, and what it holds goes into your pack. Craft the piece again to build it anew.", t->second);
    }
    const auto it = g_kitOf.find(a_kit);
    if (it == g_kitOf.end() || it->second >= Catalog::kPieces.size()) {
        return {};
    }
    const auto spot = SlotText(it->second);
    return std::format("{}{}{}", Catalog::DescOf(Catalog::kPieces[it->second]), spot.empty() ? "" : "\n\n", spot);
}
bool SlotBuild(std::uint16_t a_piece, bool a_crafted);  // Slots.inl
bool SlotRemove(std::string_view a_group);             // Slots.inl
// kit tokens you carry become pieces in their spots (Slots.inl)
void TakeKits(RE::PlayerCharacter* a_p)
{
    for (const auto& [tok, group] : g_takeOf) {
        auto* f = RE::TESForm::LookupByID<RE::TESBoundObject>(tok);
        const auto n = f ? a_p->GetItemCount(f) : 0;
        if (n <= 0) {
            continue;
        }
        a_p->RemoveItem(f, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        for (std::int32_t i = 0; i < n; ++i) {
            SlotRemove(group);
        }
    }
    for (const auto& [tok, piece] : g_kitOf) {
        auto* f = RE::TESForm::LookupByID<RE::TESBoundObject>(tok);
        const auto n = f ? a_p->GetItemCount(f) : 0;
        if (n <= 0) {
            continue;
        }
        a_p->RemoveItem(f, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        logger::info("Camp crafting: {} x{} crafted", LabelOf(piece, 0), n);
        for (std::int32_t i = 0; i < n; ++i) {
            SlotBuild(piece, true);
        }
    }
}
void KitTick(RE::PlayerCharacter* a_p)
{
    const auto now = clock::now();
    auto*      ui = RE::UI::GetSingleton();
    if (!ui) {
        return;
    }
    if (now - g_kitGlobsAt > 2s) {
        g_kitGlobsAt = now;
        SyncKitGlobals();
    }
    if (g_kitDirty.exchange(false) || now - g_kitScanAt > 2s) {
        g_kitScanAt = now;
        TakeKits(a_p);
    }
}
