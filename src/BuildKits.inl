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


// Camp crafting, Hearthfire style (0.33.0; 0.36.0 builds into fixed spots): E on a Builder Workbench opens the game's
// own crafting menu listing every camp piece as a recipe (esp/build_menu_records.py): materials in the Requires line,
// the piece on the bench as the preview, unaffordable ones greyed by the game, categories from Crafting Categories. A
// recipe creates a kit token; the DLL takes it back at once and the piece builds itself into its own spot in the camp
// or base layout (Slots.inl). The basic camp has its own builder bench (0.36.2: no Camp Kit bag, no temporary bench, no fire menu).
// Included in Arrange.cpp's private namespace after ArrangeLive.inl.
#include "BuildKitDefs.inl"
#include "FurnTiers.h"
static_assert(kKitTokens.size() == Catalog::kPieces.size(), "rebuild the esp: esp/build_menu_records.py makes a kit per catalog piece");

std::unordered_map<RE::FormID, std::uint16_t> g_kitOf;  // kit token -> catalog piece
std::unordered_map<RE::FormID, const char*>   g_takeOf; // 0.36.3: "Take down" token -> the spot group it takes down
std::atomic<bool>                             g_kitDirty{ true };
clock::time_point                             g_kitScanAt{}, g_kitGlobsAt{};
bool                                          g_kitLogged{ false };

RE::TESGlobal* KitGlob(std::uint32_t a_local)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, a_local, "Hearthward.esp") : nullptr;
}
void SyncBenchGlobs(RE::PlayerCharacter* a_p);  // 0.37.0 Foundation.inl
// 0.37.1 quest gates (esp/build_menu_records.py GATES): a piece of a faction or a story shows in the list once the player's quest
// stage is done. The DLL reads the quest's executed stages (a quest of a DLC master is looked up by name at run time, so no DLC
// is a master), keeps one GLOB a gate, and says what opened. Existing pieces are never taken back: a gate only hides the recipe.
bool QuestStageDone(const char* a_plugin, std::uint32_t a_quest, std::uint16_t a_stage)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* q = dh ? ::HW::Integrations::LookupForm<RE::TESQuest>(dh, a_quest, a_plugin) : nullptr;
    if (!q || !q->executedStages) {
        return false;
    }
    for (const auto& st : *q->executedStages) {
        if (st.data.index == a_stage) {
            return true;
        }
    }
    return false;
}
// 0.37.2 the Noble tier's gate (a GateDef with quest 0): the player owns a house once a house key is in the pack. Latched in the gate's own GLOB
// (saved with the game), so selling or losing a key never takes the Noble tier back.
bool OwnsAHouse()
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p) {
        return false;
    }
    auto inv = p->GetInventory([](RE::TESBoundObject& a_o) { return std::ranges::find(FurnTiers::kHouseKeys, a_o.GetFormID()) != FurnTiers::kHouseKeys.end(); });
    return !inv.empty();
}
std::atomic<bool> g_guideWanted{ false };
void GateTick()
{
    static std::array<bool, kGates.size()> s_open{};
    static bool                            s_first = true;  // the first look after a load opens nothing new: no message for what you already earned
    std::string                            opened;
    for (std::size_t i = 0; i < kGates.size(); ++i) {
        const auto& g = kGates[i];
        auto*       latch = KitGlob(g.glob);
        const bool  now = g.quest == 0 ? ((latch && latch->value >= 1.0f) || OwnsAHouse()) : QuestStageDone(g.plugin, g.quest, g.stage);
        if (auto* gl = KitGlob(g.glob)) {
            gl->value = now ? 1.0f : 0.0f;
        }
        if (now && !s_open[i] && !s_first) {
            std::string names;
            for (std::size_t k = 0; k < kKitGateOf.size(); ++k) {
                if (kKitGateOf[k] == static_cast<std::int8_t>(i)) {
                    names += std::format("{}{}", names.empty() ? "" : ", ", LabelOf(static_cast<std::uint16_t>(k), 0));
                }
            }
            opened += std::format("{}You {}: the Builder Workbench can now make {}.", opened.empty() ? "" : "\n", g.did, names);
            logger::info("Gate opened: {} ({} stage {}): {}", g.edid, g.plugin, g.stage, names);
            if (g.quest != 0) {
                Sites::CampGateOpened(static_cast<std::uint16_t>(i), g.did);  // 0.37.2: +5 camp points, once per gate
            }
        }
        s_open[i] = now;
    }
    s_first = false;
    if (!opened.empty()) {
        Notify(opened);
    }
}
// 0.46.0 (bug 6) recipes listed while locked (esp/build_menu_records.py LOCK_LISTED: the Ward bubble and the Ward totem). Their
// material recipe has no rank condition, so the bench always lists them. While the camp rank is below the category's, the kit
// is named "<piece> (locked: camp rank II, you are I)" in the list, and crafting it builds nothing and gives the materials back.
std::unordered_map<RE::FormID, std::string> g_kitPlainName;  // listed-locked kit token -> its own name
const char* RankRoman(std::int32_t a_r)
{
    static constexpr const char* kR[] = { "0", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X" };
    return a_r >= 0 && a_r <= 10 ? kR[a_r] : "?";
}
std::int32_t KitRankNeeded(std::uint16_t a_piece)
{
    return a_piece < Catalog::kPieces.size() && Catalog::kPieces[a_piece].cat < Catalog::kCats.size() ? Catalog::kCats[Catalog::kPieces[a_piece].cat].rank : 0;
}
std::int32_t KitRankNow() { return Debug().freeRank ? 99 : Sites::CampRankNow(); }
bool KitListedLocked(std::uint16_t a_piece) { return a_piece < kKitListedLocked.size() && kKitListedLocked[a_piece] && KitRankNow() < KitRankNeeded(a_piece); }
std::string KitLockReason(std::uint16_t a_piece)
{
    return std::format("needs camp rank {} (you are {})", RankRoman(KitRankNeeded(a_piece)), RankRoman(std::min(KitRankNow(), 10)));
}
void SyncKitLockNames()
{
    static std::string s_last;
    std::string        state;
    for (const auto& [tok, plain] : g_kitPlainName) {
        const auto it = g_kitOf.find(tok);
        auto*      f = RE::TESForm::LookupByID(tok);
        auto*      named = f ? f->As<RE::TESFullName>() : nullptr;
        if (it == g_kitOf.end() || !named) {
            continue;
        }
        const bool locked = KitListedLocked(it->second);
        const auto want = locked ? std::format("{} (locked: {})", plain, KitLockReason(it->second)) : plain;
        if (std::string_view(named->fullName.c_str()) != want) {
            named->fullName = want;
        }
        state += std::format("{}{}: {}", state.empty() ? "" : ", ", plain, locked ? KitLockReason(it->second) : "open");
    }
    if (state != s_last) {
        s_last = state;
        logger::info("Building menu: listed-locked recipes: {}", state.empty() ? "none" : state);
    }
}
// a listed-locked kit crafted while locked: nothing is built, the materials of its recipe come back
bool RefundLockedKit(RE::PlayerCharacter* a_p, std::uint16_t a_piece, std::int32_t a_n)
{
    if (!KitListedLocked(a_piece) || a_n <= 0) {
        return false;
    }
    auto*      dh = RE::TESDataHandler::GetSingleton();
    const bool free = Debug().freeCost;
    for (const auto& c : Catalog::kPieces[a_piece].cost) {
        auto* m = dh && c.id && c.n && !free ? AsBound(::HW::Integrations::LookupForm(dh, c.id, "Skyrim.esm")) : nullptr;
        if (m) {
            a_p->AddObjectToContainer(m, nullptr, c.n * a_n, nullptr);
        }
    }
    const auto label = LabelOf(a_piece, 0);
    logger::info("Camp crafting: {} x{} crafted while locked ({}): nothing built, materials given back", label, a_n, KitLockReason(a_piece));
    Notify(std::format("{} is locked: it {}. Your materials are back in your pack.", label, KitLockReason(a_piece)));
    return true;
}
// 0.50.0 the Wintersun camp shrines and the prayer mat: a recipe is listed while Wintersun is on (HW_HasWintersun) and its deity is unlocked
// (HW_Shrine_<deity>, HW_PrayerMatUnlocked; Shrines.cpp keeps who is unlocked, in the co-save)
bool ShrinePieceUnlocked(std::uint16_t a_piece)
{
    if (!IsCat(a_piece) || a_piece >= kKitUnlockGlob.size() || !kKitUnlockGlob[a_piece]) {
        return true;  // not a shrine piece
    }
    if (std::string_view(Catalog::kPieces[a_piece].label) == "Prayer mat") {
        return Shrines::MatOn() && Shrines::MatUnlocked();
    }
    if (std::string_view(Catalog::kPieces[a_piece].label) == "Missive board") {
        return Missives::Active();  // 0.51.0: HW_HasMissives (Missives loaded, switched on, its board found)
    }
    if (std::string_view(Catalog::kPieces[a_piece].label) == "Camp wayshrine") {  // 0.53.4: HW_HasWayshrines (Wayshrines of the Holds loaded, switched on)
        return ::HW::Integrations::On(::HW::Integrations::Mod::kWayshrines);
    }
    if (std::string_view(Catalog::kPieces[a_piece].label) == "Spinning wheel") {  // 0.55.6: HW_HasCloaks (Cloaks of Skyrim loaded, switched on)
        return ::HW::Integrations::On(::HW::Integrations::Mod::kCloaks);
    }
    auto* base = BaseOf(a_piece, 0);
    const auto d = base ? Shrines::DeityOfBase(base->GetFormID()) : -1;
    return Shrines::ShrinesOn() && d >= 0 && Shrines::ShrineUnlocked(static_cast<std::size_t>(d));
}
// 0.55.6 Cloaks of Skyrim Spinning Wheel: relax the GetItemCount(BookCloaksofSkyrim) >= 1 condition on Spinning Wheel
// recipes (bench keyword CoSWheelCrafting, 0x017855) so Fryssa's Guide does not need to sit in the player's inventory.
// Modifies comparisonValue/opCode in place (reversible when Mod Support -> Cloaks of Skyrim is toggled off).
struct CloaksCondSlot
{
    RE::TESConditionItem*           item{ nullptr };
    RE::CONDITION_ITEM_DATA::OpCode origOp{ RE::CONDITION_ITEM_DATA::OpCode::kGreaterThanOrEqualTo };
    float                           origVal{ 1.0f };
};
std::vector<CloaksCondSlot> g_cloaksConds;
bool                        g_cloaksScanned{ false };
bool                        g_cloaksRelaxed{ false };
void SyncCloaksRecipes()
{
    const bool want = ::HW::Integrations::On(::HW::Integrations::Mod::kCloaks);
    if (!g_cloaksScanned && want) {
        g_cloaksScanned = true;
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (dh) {
            constexpr RE::FormID kWheelKw = 0x017855u;   // CoSWheelCrafting (KYWD)
            constexpr RE::FormID kGuideBook = 0x01682Au; // BookCloaksofSkyrim (BOOK, Fryssa's Guide)
            RE::BGSKeyword* wheelKw = nullptr;
            RE::TESForm*    guideBook = nullptr;
            for (const char* plug : { "Cloaks - No Imperial.esp", "Cloaks.esp" }) {
                if (::HW::Integrations::LookupModByName(dh, plug)) {
                    wheelKw = ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, kWheelKw, plug);
                    guideBook = ::HW::Integrations::LookupForm(dh, kGuideBook, plug);
                    if (wheelKw && guideBook) {
                        break;
                    }
                }
            }
            if (wheelKw && guideBook) {
                for (auto* c : dh->GetFormArray<RE::BGSConstructibleObject>()) {
                    if (!c || c->benchKeyword != wheelKw) {
                        continue;
                    }
                    for (auto* k = c->conditions.head; k; k = k->next) {
                        if (k->data.functionData.function.get() == RE::FUNCTION_DATA::FunctionID::kGetItemCount &&
                            static_cast<RE::TESForm*>(k->data.functionData.params[0]) == guideBook && !k->data.flags.global) {
                            g_cloaksConds.push_back({ k, k->data.flags.opCode, k->data.comparisonValue.f });
                        }
                    }
                }
            }
        }
    }
    if (want == g_cloaksRelaxed || g_cloaksConds.empty()) {
        return;
    }
    for (auto& s : g_cloaksConds) {
        if (!s.item) {
            continue;
        }
        if (want) {
            s.item->data.flags.opCode = RE::CONDITION_ITEM_DATA::OpCode::kGreaterThanOrEqualTo;
            s.item->data.comparisonValue.f = 0.0f;
        } else {
            s.item->data.flags.opCode = s.origOp;
            s.item->data.comparisonValue.f = s.origVal;
        }
    }
    g_cloaksRelaxed = want;
    logger::info("Cloaks of Skyrim: {} Fryssa's Guide inventory requirement on {} Spinning Wheel recipe condition(s)",
        want ? "relaxed" : "restored", g_cloaksConds.size());
}
void SyncShrineGlobs()
{
    Shrines::Tick();
    Missives::Tick();  // 0.51.0 the camp Missive Board's walk-up refresh
    SyncCloaksRecipes();  // 0.55.6 Cloaks of Skyrim Spinning Wheel
    if (auto* g = KitGlob(kHasWintersunGlob)) {
        g->value = Shrines::Active() ? 1.0f : 0.0f;
    }
    for (std::uint16_t i = 0; i < kKitUnlockGlob.size(); ++i) {
        if (kKitUnlockGlob[i]) {
            if (auto* g = KitGlob(kKitUnlockGlob[i])) {
                g->value = ShrinePieceUnlocked(i) ? 1.0f : 0.0f;
            }
        }
    }
}
// a shrine piece crafted while locked (Wintersun switched off with the menu open): nothing is built, the materials come back
bool RefundLockedShrine(RE::PlayerCharacter* a_p, std::uint16_t a_piece, std::int32_t a_n)
{
    if (ShrinePieceUnlocked(a_piece) || a_n <= 0) {
        return false;
    }
    if (Debug().freeCost) {  // 0.53.2: a free twin (the Missive Board's) cost nothing, so nothing is given back
        logger::info("Camp crafting: {} x{} crafted for free while locked: nothing built, nothing to give back", LabelOf(a_piece, 0), a_n);
        Notify(std::format("{} is locked, so nothing was built.", LabelOf(a_piece, 0)));
        return true;
    }
    auto* dh = RE::TESDataHandler::GetSingleton();
    for (const auto& c : Catalog::kPieces[a_piece].cost) {
        if (auto* m = dh && c.id && c.n ? AsBound(::HW::Integrations::LookupForm(dh, c.id, "Skyrim.esm")) : nullptr) {
            a_p->AddObjectToContainer(m, nullptr, c.n * a_n, nullptr);
        }
    }
    const auto label = LabelOf(a_piece, 0);
    logger::info("Camp crafting: {} x{} crafted while locked (Wintersun off or not unlocked): nothing built, materials given back", label, a_n);
    Notify(label == "Missive board" ? std::format("{} needs Missives (installed and switched on in Mod Support). Your materials are back in your pack.", label)
           : label == "Camp wayshrine" ? std::format("{} needs Wayshrines of the Holds (installed and switched on in Mod Support). Your materials are back in your pack.", label)
           : label == "Spinning wheel" ? std::format("{} needs Cloaks of Skyrim (installed and switched on in Mod Support). Your materials are back in your pack.", label)
                                    : std::format("{} is locked (it needs Wintersun and a prayer at that shrine). Your materials are back in your pack.", label));
    return true;
}
// 0.53.17: debug free crafting covers the recipes with no free twin too (the shrines and the prayer mat): see FreeCraftMath.h
std::vector<::HW::FreeCraft::Slot> g_freeSlots;
std::vector<RE::BGSConstructibleObject*> g_freeSlotRecipes;
bool g_freeSlotsBuilt{ false };
void BuildFreeSlots()
{
    if (g_freeSlotsBuilt) {
        return;
    }
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* freeGlob = KitGlob(kKitFreeGlob);
    if (!dh || !freeGlob || g_kitOf.empty()) {
        return;
    }
    g_freeSlotsBuilt = true;
    std::size_t twins = 0;
    for (auto* c : dh->GetFormArray<RE::BGSConstructibleObject>()) {
        auto* made = c ? c->createdItem : nullptr;
        if (!made || !g_kitOf.contains(made->GetFormID()) || c->requiredItems.numContainerObjects == 0) {
            continue;  // not a camp piece recipe, or already free (a free twin)
        }
        bool hasTwin = false;
        for (auto* k = c->conditions.head; k; k = k->next) {
            if (k->data.functionData.function.get() == RE::FUNCTION_DATA::FunctionID::kGetGlobalValue &&
                static_cast<RE::TESForm*>(k->data.functionData.params[0]) == freeGlob) {
                hasTwin = true;
                break;
            }
        }
        if (hasTwin) {
            ++twins;
            continue;
        }
        g_freeSlotRecipes.push_back(c);
        g_freeSlots.push_back({ &c->requiredItems.numContainerObjects, c->requiredItems.numContainerObjects, false });
    }
    logger::info("Building menu: free crafting: {} recipe(s) with a free twin, {} without (made free in place while it is on)", twins, g_freeSlots.size());
}
void SyncFreeSlots(bool a_free)
{
    BuildFreeSlots();
    std::size_t n = 0;
    for (auto& s : g_freeSlots) {
        n += ::HW::FreeCraft::Apply(s, a_free) ? 1 : 0;
    }
    if (n) {
        logger::info("Building menu: free crafting {}: {} twin-less recipe(s) (shrines, prayer mat) {}", a_free ? "on" : "off", n, a_free ? "need no materials" : "need their materials again");
    }
}
// the recipes' conditions: HW_BuildRank (categories above the camp rank are hidden) and HW_BuildFree (debug free crafting)
void SyncKitGlobals()
{
    SyncShrineGlobs();  // 0.50.0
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
    SyncFreeSlots(d.freeCost);  // 0.53.17: the shrines and the prayer mat (no free twin)
    GateTick();
    SyncBenchGlobs(RE::PlayerCharacter::GetSingleton());  // 0.37.0: take-down entries for what is built, the foundation tier, the ward colour
    SyncKitLockNames();  // 0.46.0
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
        if (a_e && a_e->newContainer == 0x14 && a_e->itemCount > 0 && (g_kitOf.contains(a_e->baseObj) || g_takeOf.contains(a_e->baseObj) || g_foundOf.contains(a_e->baseObj) ||
                                                                      g_colourOf.contains(a_e->baseObj) || a_e->baseObj == g_takeAllTok || a_e->baseObj == g_takeFoundTok)) {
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
        if (const auto id = ::HW::Integrations::LookupFormID(dh, kKitTokens[i], "Hearthward.esp")) {
            g_kitOf[id] = static_cast<std::uint16_t>(i);
            if (i < kKitListedLocked.size() && kKitListedLocked[i]) {  // 0.46.0
                auto* f = RE::TESForm::LookupByID(id);
                auto* named = f ? f->As<RE::TESFullName>() : nullptr;
                g_kitPlainName[id] = named ? std::string(named->fullName.c_str()) : std::string(Catalog::kPieces[i].label);
            }
        }
    }
    for (std::size_t i = 0; i < kTakeTokens.size(); ++i) {
        if (const auto id = ::HW::Integrations::LookupFormID(dh, kTakeTokens[i], "Hearthward.esp")) {
            g_takeOf[id] = kTakeGroups[i];
        }
    }
    for (const auto& d : kFoundDefs) {  // 0.37.0
        if (const auto id = ::HW::Integrations::LookupFormID(dh, d.token, "Hearthward.esp")) {
            g_foundOf[id] = d.tier;
        }
    }
    for (std::size_t i = 0; i < kWardColourTokens.size(); ++i) {
        if (const auto id = ::HW::Integrations::LookupFormID(dh, kWardColourTokens[i], "Hearthward.esp")) {
            g_colourOf[id] = static_cast<std::uint8_t>(i);
        }
    }
    g_takeAllTok = ::HW::Integrations::LookupFormID(dh, kTakeEverythingToken, "Hearthward.esp");
    g_takeFoundTok = ::HW::Integrations::LookupFormID(dh, kTakeFoundationToken, "Hearthward.esp");
    logger::info("Building menu: {} of {} foundation recipes, {} of {} ward colours, take down everything {}, foundation back to dirt {}", g_foundOf.size(), kFoundDefs.size(),
        g_colourOf.size(), kWardColourTokens.size(), g_takeAllTok ? "found" : "missing", g_takeFoundTok ? "found" : "missing");
    if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
        holder->AddEventSink<RE::TESContainerChangedEvent>(KitSink::Get());
    }
    logger::info("Building menu: {} of {} take-down recipes found", g_takeOf.size(), kTakeTokens.size());
    logger::info("Building menu: {} of {} kit recipes found in Hearthward.esp{}", g_kitOf.size(), kKitTokens.size(),
        g_kitOf.empty() ? " (the esp is older than the DLL: the workbench shows no camp pieces)" : "");
    SyncCloaksRecipes();  // 0.55.6: relax Fryssa's Guide condition on Spinning Wheel recipes at kDataLoaded
}
std::string SlotText(std::uint16_t a_piece);  // Slots.inl
std::string CostText(const std::array<Catalog::Cost, 3>& a_cost)
{
    auto*       dh = RE::TESDataHandler::GetSingleton();
    std::string out;
    for (const auto& c : a_cost) {
        auto* m = dh && c.id && c.n ? AsBound(::HW::Integrations::LookupForm(dh, c.id, "Skyrim.esm")) : nullptr;
        if (m) {
            out += std::format("{}{} {}", out.empty() ? "" : ", ", c.n, m->GetName());
        }
    }
    return out;
}
const char* WardColourName(int a_i);  // 0.37.0 Foundation.inl
// 0.37.0: under debug free crafting the recipes are their free twins (no Requires line; 0.53.17: the twin-less shrines are emptied in place): say so, and what it normally needs
std::string FreeNote(const std::string& a_needs)
{
    if (!Debug().freeCost || a_needs.empty()) {
        return {};
    }
    return std::format("\n\nFree (test mode); normally needs {}.", a_needs);
}
std::string KitDescText(RE::FormID a_kit)
{
    if (const auto t = g_foundOf.find(a_kit); t != g_foundOf.end()) {
        for (const auto& d : kFoundDefs) {
            if (d.tier == t->second) {
                const int tier = t->second;
                const int mat = FoundationMath::MaterialOf(tier);
                static constexpr const char* kLook[] = { "Packed earth", "Whiterun castle planks laid in a rosette", "Jorrvaskr flagstones laid in a rosette",
                    "Dressed Dragonsreach stone laid in a rosette", "Carved Nordic temple stone laid in a rosette", "Planks laid in a rosette with hides thrown over them" };
                return std::format("{}, a round raised foundation about {:.0f} m across, with stairs down at the camp's open front. It replaces your camp's foundation (only one at a time; "
                                   "the one it replaces gives its materials back), and the fire, the hides, the bench and everything you built stand on it. The ward "
                                   "bubble, the levelled ground and the cleared ground grow or shrink to fit it. Your camp is pitched on it wherever you go. "
                                   "\"Take down: (foundation, back to dirt)\" returns to the small dirt pad.{}",
                    kLook[mat], FoundationMath::Radius(tier) * 2.0f / 70.0f, FreeNote(CostText(d.cost)));
            }
        }
    }
    if (const auto c = g_colourOf.find(a_kit); c != g_colourOf.end()) {
        return std::format("Your ward bubble glows {} from now on. Free to change, and you can pick another color any time.", WardColourName(c->second));
    }
    if (a_kit && a_kit == g_takeAllTok) {
        return "Takes down everything you built at this camp or base: the materials come back to you and what the pieces hold goes into your pack. The fire, the hides, the "
               "Builder Workbench and the foundation stay. Your layout is kept: craft a piece again and it goes back where you had it.";
    }
    if (a_kit && a_kit == g_takeFoundTok) {
        return "Takes down the foundation you built (its materials come back to you); the camp stands on its small dirt pad again, and everything on it comes down to the ground with it. The ward bubble shrinks to fit.";
    }
    if (const auto t = g_takeOf.find(a_kit); t != g_takeOf.end()) {
        return std::format("Takes down what stands in the {} spot of your camp or base (the last one built, if it has several). Its materials come back to you, and what it holds goes into your pack. Craft the piece again to build it anew.", t->second);
    }
    const auto it = g_kitOf.find(a_kit);
    if (it == g_kitOf.end() || it->second >= Catalog::kPieces.size()) {
        return {};
    }
    const auto spot = SlotText(it->second);
    const auto lock = KitListedLocked(it->second) ? std::format("\n\nLocked: it {}. Crafting it now builds nothing and gives the materials back.", KitLockReason(it->second)) : std::string{};
    return std::format("{}{}{}{}{}", Catalog::DescOf(Catalog::kPieces[it->second]), spot.empty() ? "" : "\n\n", spot, FreeNote(CostText(Catalog::kPieces[it->second].cost)), lock);
}
bool SlotBuild(std::uint16_t a_piece, bool a_crafted);  // Slots.inl
RE::FormID SlotLastBuilt();                            // 0.37.1 Slots.inl
bool       StairSettleNow(RE::FormID a_id);            // 0.49.1 Foundation.inl
// 0.37.1 craft then place: a placeable piece crafted at the bench closes the crafting menu and goes into your hands (the move
// key's hold), so you set it down where you want it; setting it down saves the spot, cancelling leaves it at its own spot.
// The menu closes first; the hold starts once it is gone.
RE::FormID                    g_holdAfterCraft{ 0 };
std::chrono::steady_clock::time_point g_holdBy{};
bool SlotRemove(std::string_view a_group);             // Slots.inl
bool        FoundCraft(int a_tier);                    // 0.37.0 Foundation.inl
bool        FoundTakeDown();
std::size_t TakeDownEverything();
void        SetWardColour(int a_i);
// a special recipe token you carry: take it back and do what it says (n times for n crafted)
template <class F>
void TakeToken(RE::PlayerCharacter* a_p, RE::FormID a_tok, F&& a_do)
{
    auto*      f = a_tok ? RE::TESForm::LookupByID<RE::TESBoundObject>(a_tok) : nullptr;
    const auto n = f ? a_p->GetItemCount(f) : 0;
    if (n <= 0) {
        return;
    }
    a_p->RemoveItem(f, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    for (std::int32_t i = 0; i < n; ++i) {
        a_do();
    }
}
// kit tokens you carry become pieces in their spots (Slots.inl)
void TakeKits(RE::PlayerCharacter* a_p)
{
    TakeToken(a_p, g_takeAllTok, [] { TakeDownEverything(); });  // 0.37.0
    TakeToken(a_p, g_takeFoundTok, [] { FoundTakeDown(); });
    for (const auto& [tok, tier] : g_foundOf) {
        TakeToken(a_p, tok, [t = tier] { FoundCraft(t); });
    }
    for (const auto& [tok, i] : g_colourOf) {
        TakeToken(a_p, tok, [c = i] { SetWardColour(c); });
    }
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
        if (RefundLockedKit(a_p, piece, n) || RefundLockedShrine(a_p, piece, n)) {  // 0.46.0: listed while locked, crafted while locked (0.50.0: a shrine)
            continue;
        }
        logger::info("Camp crafting: {} x{} crafted", LabelOf(piece, 0), n);
        for (std::int32_t i = 0; i < n; ++i) {
            if (SlotBuild(piece, true) && SlotLastBuilt()) {
                // 0.49.1 (Renzo, 2:20 PM: "when crafted it still ties to place, it should auto place, along with the hitching post"): the
                // well and the hitching post belong at the foot of the stairs (the camp puts them there itself and took a hand-placed one
                // back), so they are set there now and not put in your hands.
                const auto lbl = LabelOf(piece, 0);
                if (lbl == "Camp well" || lbl == "Hitching post") {
                    const auto built = SlotLastBuilt();
                    logger::info("Camp crafting: {} {:08X} is placed by the camp (at the foot of the stairs); no placement mode", lbl, built);
                    if (!StairSettleNow(built)) {
                        logger::info("Camp crafting: {} {:08X} stands at its own spot until the foundation and ground are ready; the camp then moves it to the stairs", lbl, built);
                    }
                    continue;
                }
                g_holdAfterCraft = SlotLastBuilt();  // the last one built is the one you place (the rest stand at their own spots)
                g_holdBy = std::chrono::steady_clock::now() + std::chrono::seconds(6);
            }
        }
    }
    if (g_holdAfterCraft) {
        if (auto* q = RE::UIMessageQueue::GetSingleton()) {
            q->AddMessage(RE::CraftingMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);  // leave the bench
            BenchExitArm("camp craft: crafting menu hidden", false);  // 0.40.2: if the player is still in the bench afterwards, the engine takes them out
        }
    }
}
// 0.37.2 the Camper's Guide: given once (HW_GuideGiven keeps it, saved with the game). Bundles::TeachSetUpCamp asks for it the moment the first
// Camp Kit teaches Set up Camp, and on load for a camp that already stands; the book itself is free at the bench (Camper's Guide category).
void GuideTick(RE::PlayerCharacter* a_p)
{
    if (!g_guideWanted.load()) {
        return;
    }
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* gl = KitGlob(kGuideGlob);
    auto* book = dh ? ::HW::Integrations::LookupForm<RE::TESObjectBOOK>(dh, kGuideBook, "Hearthward.esp") : nullptr;
    if (!a_p || !gl || !book) {
        return;  // not ready yet: stays wanted
    }
    g_guideWanted = false;
    if (gl->value >= 1.0f) {
        return;
    }
    gl->value = 1.0f;
    a_p->AddObjectToContainer(book, nullptr, 1, nullptr);
    Notify("Hearthward: A Camper's Guide was added to your pack. You can make another at the Builder Workbench.");
    logger::info("Camper's Guide given");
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
    GuideTick(a_p);
    if (g_holdAfterCraft) {
        if (now > g_holdBy || Holding()) {
            g_holdAfterCraft = 0;
        } else if (!ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME) && !ui->GameIsPaused()) {
            const auto id = g_holdAfterCraft;
            g_holdAfterCraft = 0;
            if (!HoldRef(id)) {
                logger::info("Camp crafting: the new piece {:08X} could not be taken in hand; it stands at its own spot", id);
            }
        }
    }
    if (g_kitDirty.exchange(false) || now - g_kitScanAt > 2s) {
        g_kitScanAt = now;
        TakeKits(a_p);
    }
}
