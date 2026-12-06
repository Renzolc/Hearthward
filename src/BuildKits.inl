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
// or base layout (Slots.inl). The camp fire and the Camp Kit open the same menu at the nearest workbench, or lay out a
// temporary one in front of you that is folded away when you stand up.
// Included in Arrange.cpp's private namespace after ArrangeLive.inl.
#include "BuildKitDefs.inl"
static_assert(kKitTokens.size() == Catalog::kPieces.size(), "rebuild the esp: esp/build_menu_records.py makes a kit per catalog piece");

std::unordered_map<RE::FormID, std::uint16_t> g_kitOf;  // kit token -> catalog piece
std::atomic<bool>                             g_kitDirty{ true };
clock::time_point                             g_kitScanAt{}, g_kitGlobsAt{}, g_tempBenchAt{};
RE::FormID                                    g_tempBench{ 0 }, g_tempBenchActivate{ 0 };
bool                                          g_tempBenchUsed{ false };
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
        if (a_e && a_e->newContainer == 0x14 && a_e->itemCount > 0 && g_kitOf.contains(a_e->baseObj)) {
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
    if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
        holder->AddEventSink<RE::TESContainerChangedEvent>(KitSink::Get());
    }
    logger::info("Building menu: {} of {} kit recipes found in Renzo-Hearthward.esp{}", g_kitOf.size(), kKitTokens.size(),
        g_kitOf.empty() ? " (the esp is older than the DLL: the workbench shows no camp pieces)" : "");
}
std::string SlotText(std::uint16_t a_piece);  // Slots.inl
std::string KitDescText(RE::FormID a_kit)
{
    const auto it = g_kitOf.find(a_kit);
    if (it == g_kitOf.end() || it->second >= Catalog::kPieces.size()) {
        return {};
    }
    const auto spot = SlotText(it->second);
    return std::format("{}{}{}", Catalog::DescOf(Catalog::kPieces[it->second]), spot.empty() ? "" : "\n\n", spot);
}
bool SlotBuild(std::uint16_t a_piece, bool a_crafted);  // Slots.inl
bool Seated(RE::PlayerCharacter* a_p) { return a_p->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal; }
// kit tokens you carry become pieces in their spots (Slots.inl)
void TakeKits(RE::PlayerCharacter* a_p)
{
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
    if (g_tempBenchActivate) {  // a temporary workbench: use it once its 3D is in
        auto* r = Ref(g_tempBenchActivate);
        if (!r) {
            g_tempBenchActivate = 0;
        } else if (r->Is3DLoaded()) {
            g_tempBenchActivate = 0;
            g_tempBenchUsed = true;
            SyncKitGlobals();
            r->ActivateRef(a_p, 0, nullptr, 1, false);
        } else if (now - g_tempBenchAt > 5s) {
            logger::warn("Building menu: the temporary workbench {:08X} never loaded", g_tempBenchActivate);
            g_tempBenchActivate = 0;
            g_tempBenchUsed = true;
        }
        return;
    }
    if (g_kitDirty.exchange(false) || now - g_kitScanAt > 2s) {
        g_kitScanAt = now;
        TakeKits(a_p);
    }
    if (ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME)) {
        return;
    }
    if (Seated(a_p) || ui->GameIsPaused()) {
        return;
    }
    if (g_tempBench && g_tempBenchUsed && now - g_tempBenchAt > 2s) {  // you stood up: fold the temporary workbench away
        if (auto* r = Ref(g_tempBench)) {
            r->Disable();
            r->SetDelete(true);
        }
        logger::info("Building menu: temporary workbench {:08X} folded away", g_tempBench);
        g_tempBench = 0;
        g_tempBenchUsed = false;
    }
}
// the camp fire's and the Camp Kit's "Camp crafting": the nearest workbench, or a temporary one in front of you
bool OpenCampCraftingNow()
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* tes = RE::TES::GetSingleton();
    auto* dh = RE::TESDataHandler::GetSingleton();
    if (!p || !tes || !dh) {
        return false;
    }
    RE::TESObjectREFR* best = nullptr;
    float              bestD = 2500.0f;
    tes->ForEachReferenceInRange(p, 2500.0f, [&](RE::TESObjectREFR* a_ref) {
        auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
        if (base && !a_ref->IsDisabled() && !a_ref->IsDeleted() && a_ref->Is3DLoaded() && std::ranges::find(g_benches, base->GetFormID()) != g_benches.end()) {
            const float d = a_ref->GetPosition().GetDistance(p->GetPosition());
            if (d < bestD) {
                bestD = d, best = a_ref;
            }
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
    if (best) {
        logger::info("Building menu: camp crafting at workbench {:08X} ({:.0f} units away)", best->GetFormID(), bestD);
        SyncKitGlobals();
        best->ActivateRef(p, 0, nullptr, 1, false);
        return true;
    }
    auto* base = dh->LookupForm<RE::TESBoundObject>(0x874, "Renzo-Hearthward.esp");
    auto  ref = base ? p->PlaceObjectAtMe(base, false) : RE::NiPointer<RE::TESObjectREFR>{};
    if (!ref) {
        Notify("No room to lay out your tools here.");
        return false;
    }
    const float h = p->GetAngleZ();
    const auto  pp = p->GetPosition();
    ref->SetPosition(RE::NiPoint3{ pp.x + std::sin(h) * 140.0f, pp.y + std::cos(h) * 140.0f, pp.z });
    ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, h + kPi });
    Sync3D(ref.get());
    g_tempBench = g_tempBenchActivate = ref->GetFormID();
    g_tempBenchAt = clock::now();
    g_tempBenchUsed = false;
    logger::info("Building menu: no workbench near; temporary workbench {:08X} laid out", g_tempBench);
    return true;
}
