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
    return dh ? dh->LookupForm<RE::TESGlobal>(a_local, "Renzo-Hearthward.esp") : nullptr;
}
void SyncBenchGlobs(RE::PlayerCharacter* a_p);  // 0.37.0 Foundation.inl
// 0.37.1 quest gates (esp/build_menu_records.py GATES): a piece of a faction or a story shows in the list once the player's quest
// stage is done. The DLL reads the quest's executed stages (a quest of a DLC master is looked up by name at run time, so no DLC
// is a master), keeps one GLOB a gate, and says what opened. Existing pieces are never taken back: a gate only hides the recipe.
bool QuestStageDone(const char* a_plugin, std::uint32_t a_quest, std::uint16_t a_stage)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* q = dh ? dh->LookupForm<RE::TESQuest>(a_quest, a_plugin) : nullptr;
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
    GateTick();
    SyncBenchGlobs(RE::PlayerCharacter::GetSingleton());  // 0.37.0: take-down entries for what is built, the foundation tier, the ward colour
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
        if (const auto id = dh->LookupFormID(kKitTokens[i], "Renzo-Hearthward.esp")) {
            g_kitOf[id] = static_cast<std::uint16_t>(i);
        }
    }
    for (std::size_t i = 0; i < kTakeTokens.size(); ++i) {
        if (const auto id = dh->LookupFormID(kTakeTokens[i], "Renzo-Hearthward.esp")) {
            g_takeOf[id] = kTakeGroups[i];
        }
    }
    for (const auto& d : kFoundDefs) {  // 0.37.0
        if (const auto id = dh->LookupFormID(d.token, "Renzo-Hearthward.esp")) {
            g_foundOf[id] = d.tier;
        }
    }
    for (std::size_t i = 0; i < kWardColourTokens.size(); ++i) {
        if (const auto id = dh->LookupFormID(kWardColourTokens[i], "Renzo-Hearthward.esp")) {
            g_colourOf[id] = static_cast<std::uint8_t>(i);
        }
    }
    g_takeAllTok = dh->LookupFormID(kTakeEverythingToken, "Renzo-Hearthward.esp");
    g_takeFoundTok = dh->LookupFormID(kTakeFoundationToken, "Renzo-Hearthward.esp");
    logger::info("Building menu: {} of {} foundation recipes, {} of {} ward colours, take down everything {}, foundation back to dirt {}", g_foundOf.size(), kFoundDefs.size(),
        g_colourOf.size(), kWardColourTokens.size(), g_takeAllTok ? "found" : "missing", g_takeFoundTok ? "found" : "missing");
    if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
        holder->AddEventSink<RE::TESContainerChangedEvent>(KitSink::Get());
    }
    logger::info("Building menu: {} of {} take-down recipes found", g_takeOf.size(), kTakeTokens.size());
    logger::info("Building menu: {} of {} kit recipes found in Renzo-Hearthward.esp{}", g_kitOf.size(), kKitTokens.size(),
        g_kitOf.empty() ? " (the esp is older than the DLL: the workbench shows no camp pieces)" : "");
}
std::string SlotText(std::uint16_t a_piece);  // Slots.inl
std::string CostText(const std::array<Catalog::Cost, 3>& a_cost)
{
    auto*       dh = RE::TESDataHandler::GetSingleton();
    std::string out;
    for (const auto& c : a_cost) {
        auto* m = dh && c.id && c.n ? AsBound(dh->LookupForm(c.id, "Skyrim.esm")) : nullptr;
        if (m) {
            out += std::format("{}{} {}", out.empty() ? "" : ", ", c.n, m->GetName());
        }
    }
    return out;
}
const char* WardColourName(int a_i);  // 0.37.0 Foundation.inl
// 0.37.0: under debug free crafting the recipes are their free twins (no Requires line): say so, and what it normally needs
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
                return std::format("{}, a round foundation about {:.0f} m across, flush with the ground (no stairs). It replaces your camp's foundation (only one at a time; "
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
    return std::format("{}{}{}{}", Catalog::DescOf(Catalog::kPieces[it->second]), spot.empty() ? "" : "\n\n", spot, FreeNote(CostText(Catalog::kPieces[it->second].cost)));
}
bool SlotBuild(std::uint16_t a_piece, bool a_crafted);  // Slots.inl
RE::FormID SlotLastBuilt();                            // 0.37.1 Slots.inl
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
        logger::info("Camp crafting: {} x{} crafted", LabelOf(piece, 0), n);
        for (std::int32_t i = 0; i < n; ++i) {
            if (SlotBuild(piece, true) && SlotLastBuilt()) {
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
    auto* book = dh ? dh->LookupForm<RE::TESObjectBOOK>(kGuideBook, "Renzo-Hearthward.esp") : nullptr;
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
