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


// 0.37.3 persistent per-site storage and crafting from it (docs/plans/0.37.3.md, "Storage"). Included in Arrange.cpp's
// private namespace after Foundation.inl.
//
// Storage: every camp and lair (a site owner) has one hidden holding container (Hearthward.esp HW_WorkshopStorage,
// a plain non-respawning chest, placed persistent and disabled in the holding cell). The storage chests you build are its
// front: packing the site up, taking a chest down at the bench or a lair folding away moves a chest's contents into the
// holding container instead of your pack, and the next storage chest standing at that site takes them out again. Every move
// is logged with its count. Off (bCampStorage=0) everything goes into your pack as before.
//
// Crafting from storage: activating a crafting station (any furniture with a workbench: forge, tanning rack, smelter,
// cooking spit or pot, alchemy and enchanting tables, the Builder Workbench) at a site lends the plain materials in its
// storage to you; when the crafting menu closes what is left goes back (BorrowLedger.h). Plain: misc items, ingredients,
// soul gems and food without extra data (so never stolen, never quest items, never enchanted or named), and no more than you
// can carry (no over-encumbered message). The loan is in the co-save while it is open: a game saved and loaded with the menu
// open puts it back on load. Off with bCraftFromStorage=0, or by itself when a craft-from-containers mod is installed.

std::unordered_map<std::uint32_t, RE::FormID> g_hold;       // site owner -> its holding container
BorrowLedger::Ledger                          g_borrow;     // the open loan (empty: none)
bool                                          g_borrowLoaded{ false };  // a loan came with a loaded game: settle it on the next tick
clock::time_point                             g_borrowAt{};  // when the loan was made
bool                                          g_borrowMenuSeen{ false };
std::string                                   g_cfcMod;      // a craft-from-containers mod found at start (borrowing stays off)
clock::time_point                             g_storeTickAt{};
clock::time_point                             g_storeLastTick{};
clock::duration                               g_borrowIdle{};
constexpr RE::FormID                          kHoldBase = 0x808;    // HW_WorkshopStorage (CONT, no respawn)
constexpr RE::FormID                          kHoldMarkerId = 0x806;  // HW_HoldingMarker (HW_HoldingCell)

bool IsStoragePiece(std::uint16_t a_piece)
{
    if (!IsCat(a_piece) || a_piece >= Catalog::kPieces.size()) {
        return false;
    }
    const std::string_view l = Catalog::kPieces[a_piece].label;
    return l == "Storage chest" || l == "Chest of drawers" || l == "Hunter's chest" || l == "Caravan trunk" || l == "Supplies chest";  // 0.46.0 Supplies chest
}
std::int32_t ItemCount(RE::TESObjectREFR* a_ref)
{
    std::int32_t n = 0;
    if (a_ref) {
        for (const auto& [obj, data] : a_ref->GetInventory()) {
            n += std::max(0, data.first);
        }
    }
    return n;
}
// the site's holding container (a_create: place one when it has none)
RE::TESObjectREFR* HoldFor(std::uint32_t a_owner, bool a_create)
{
    if (!a_owner) {
        return nullptr;
    }
    if (const auto it = g_hold.find(a_owner); it != g_hold.end()) {
        if (auto* r = Ref(it->second); r && !r->IsDeleted()) {
            return r;
        }
        logger::warn("Storage: the holding container {:08X} of site {:08X} is gone; a new one is made", it->second, a_owner);
        g_hold.erase(it);
    }
    if (!a_create) {
        return nullptr;
    }
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* base = dh ? ::HW::Integrations::LookupForm<RE::TESObjectCONT>(dh, kHoldBase, "Hearthward.esp") : nullptr;
    auto  ref = p && base ? p->PlaceObjectAtMe(base, true) : RE::NiPointer<RE::TESObjectREFR>{};
    if (!ref) {
        logger::error("Storage: no holding container could be made for site {:08X} ({})", a_owner, base ? "the game refused to place it" : "HW_WorkshopStorage missing");
        return nullptr;
    }
    for (const auto& [obj, data] : ref->GetInventory()) {  // (the base holds nothing; be sure)
        if (data.first > 0) {
            ref->RemoveItem(obj, data.first, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        }
    }
    ref->Disable();
    if (auto* marker = ::HW::Integrations::LookupFormID(dh, kHoldMarkerId, "Hearthward.esp") ? Ref(::HW::Integrations::LookupFormID(dh, kHoldMarkerId, "Hearthward.esp")) : nullptr) {
        ref->MoveTo(marker);
    }
    g_hold[a_owner] = ref->GetFormID();
    logger::info("Storage: holding container {:08X} made for site {:08X}", ref->GetFormID(), a_owner);
    return ref.get();
}
// ToStash: where a stashed piece's contents go (the site's holding container for a storage chest, else your pack)
RE::TESObjectREFR* StashContentsTo(std::uint16_t a_piece, std::uint32_t a_owner)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!Settings::Get().campStorage || Settings::Get().prepareUninstall || !IsStoragePiece(a_piece) || !a_owner) {
        return p;
    }
    auto* h = HoldFor(a_owner, true);
    return h ? h : p;
}
std::int32_t EmptyInto(RE::TESObjectREFR* a_from, RE::TESObjectREFR* a_to);
// a standing storage chest at the site (the front of its storage)
RE::TESObjectREFR* FrontChest(std::uint32_t a_owner)
{
    for (const auto& [id, f] : g_free) {
        if (!f.placed || f.spot.owner != a_owner || !IsStoragePiece(f.piece) || (g_holding && id == g_held.ref)) {
            continue;
        }
        if (auto* r = Ref(id); r && !r->IsDeleted() && !r->IsDisabled()) {
            return r;
        }
    }
    return nullptr;
}
// every 2 s: a site's held things go into a storage chest standing there; preparing to uninstall, every holding container
// empties into your pack
void StorageFrontTick()
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    for (const auto& [owner, id] : g_hold) {
        auto* h = Ref(id);
        if (!h || h->IsDeleted() || ItemCount(h) == 0) {
            continue;
        }
        if (Settings::Get().prepareUninstall) {
            const auto n = EmptyInto(h, p);
            logger::info("Storage: preparing to uninstall: {} item(s) from site {:08X}'s holding container into your pack", n, owner);
            if (n > 0) {
                Notify(std::format("Hearthward: {} stored item{} are back in your pack.", n, n == 1 ? "" : "s"));
            }
            continue;
        }
        if (auto* chest = FrontChest(owner)) {
            const auto n = EmptyInto(h, chest);
            logger::info("Storage: {} item(s) from site {:08X}'s holding container {:08X} into the {} {:08X}", n, owner, id, chest->GetName(), chest->GetFormID());
            if (n > 0) {
                Notify(std::format("Your stored things are in the {} again ({} item{}).", chest->GetName(), n, n == 1 ? "" : "s"));
            }
        }
    }
}

// ---- crafting from storage ----
std::string FindCraftFromContainersMod()
{
    static constexpr std::array<const char*, 6> kPlugins{ { "Linked Crafting Storage.esp", "LinkedCraftingStorage.esp", "CraftingInventoryExtender.esp",
        "Crafting Inventory Extender.esp", "CraftFromContainers.esp", "Craft From Containers.esp" } };
    static constexpr std::array<const char*, 4> kDlls{ { "CraftFromContainers.dll", "CraftingFromContainers.dll", "LinkedCraftingStorage.dll", "CraftingInventoryExtender.dll" } };
    if (auto* dh = RE::TESDataHandler::GetSingleton()) {
        for (const auto* name : kPlugins) {
            if (::HW::Integrations::LookupModByName(dh, name)) {
                return name;
            }
        }
    }
    for (const auto* name : kDlls) {
        std::error_code ec;
        if (!::HW::Integrations::Blocked(name) && std::filesystem::exists(std::filesystem::path("Data/SKSE/Plugins") / name, ec)) {
            return name;
        }
    }
    return {};
}
bool Borrowable(RE::TESBoundObject* a_obj)
{
    if (!a_obj || a_obj->GetFormID() == 0x00000F) {  // never gold
        return false;
    }
    // 0.55.9: plain Misc, Ingredient, SoulGem, AlchemyItem (food, oils, potions used in recipes/Campfire tinder), and Light (torches)
    if (a_obj->Is(RE::FormType::Misc) || a_obj->Is(RE::FormType::Ingredient) || a_obj->Is(RE::FormType::SoulGem) ||
        a_obj->Is(RE::FormType::AlchemyItem) || a_obj->Is(RE::FormType::Light)) {
        return true;
    }
    return false;
}
bool IsCampfireRef(RE::TESObjectREFR* a_ref)
{
    if (!a_ref) {
        return false;
    }
    auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    auto* pol = vm ? vm->GetObjectHandlePolicy() : nullptr;
    if (pol) {
        const auto handle = pol->GetHandleForObject(RE::TESObjectREFR::FORMTYPE, a_ref);
        RE::BSTSmartPointer<RE::BSScript::Object> obj;
        if (handle && vm->FindBoundObject(handle, "CampCampfire", obj) && obj) {
            return true;
        }
    }
    if (const auto* base = a_ref->GetBaseObject()) {
        if (const char* nm = base->GetName(); nm && *nm) {
            std::string s(nm);
            for (char& c : s) {
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            }
            if (s.find("campfire") != std::string::npos || s.find("fire pit") != std::string::npos ||
                s.find("cooking") != std::string::npos || s.find("drying rack") != std::string::npos ||
                s.find("spinning wheel") != std::string::npos || s.find("tanning") != std::string::npos ||
                s.find("smelter") != std::string::npos || s.find("forge") != std::string::npos ||
                s.find("anvil") != std::string::npos || s.find("workbench") != std::string::npos ||
                s.find("grindstone") != std::string::npos || s.find("enchanter") != std::string::npos ||
                s.find("alchemy") != std::string::npos) {
                return true;
            }
        }
    }
    return false;
}
std::int32_t HeldCount(RE::PlayerCharacter* a_p, RE::TESBoundObject* a_obj)
{
    const auto counts = a_p->GetInventoryCounts([a_obj](RE::TESBoundObject& a_o) { return &a_o == a_obj; });
    const auto it = counts.find(a_obj);
    return it != counts.end() ? it->second : 0;
}
void BorrowSettle(const char* a_why);
void ChopTick(RE::PlayerCharacter* a_p, clock::time_point a_now);
void ChopStart(RE::TESFurniture* a_furn, RE::TESObjectREFR* a_ref);
// the player is about to use a crafting station a_furn (a_ref): lend the site's storage
void StorageBorrowForRef(RE::TESObjectREFR* a_ref, bool a_forceStation)
{
    const auto& st = Settings::Get();
    auto*       p = RE::PlayerCharacter::GetSingleton();
    if (!p || !a_ref || !st.craftFromStorage || !g_cfcMod.empty()) {
        return;
    }
    if (!a_forceStation && !IsCampfireRef(a_ref)) {
        return;
    }
    Sites::CraftHome h;
    Frame            fr;
    if (!SlotHome(p, h, fr) || !h.owner) {
        return;
    }
    // 0.55.9: CampCampfire re-activates itself after the player picks "Use" in its MessageBoxMenu; refresh the open loan instead of settling mid-script
    if (g_borrow.Open() && g_borrow.owner == h.owner) {
        g_borrowAt = clock::now();
        g_borrowIdle = {};
        return;
    }
    if (g_borrow.Open()) {
        BorrowSettle("a new station was used before the last loan was settled");
    }
    std::vector<RE::TESObjectREFR*> sources;
    for (const auto& [id, f] : g_free) {
        if (f.placed && f.spot.owner == h.owner && IsStoragePiece(f.piece)) {
            if (auto* r = Ref(id); r && !r->IsDeleted()) {
                sources.push_back(r);
            }
        }
    }
    if (auto* hold = HoldFor(h.owner, false)) {
        sources.push_back(hold);
    }
    if (sources.empty()) {
        return;
    }
    // 0.46.0: no carry limit during a loan (the plan: lift "no more than you can carry"); a loan is open only while a crafting
    // menu is, and what is left goes back when it closes. bLoanCarryLimit=1 keeps the old limit.
    float room = Settings::Get().loanCarryLimit ? p->GetTotalCarryWeight() - p->GetWeightInContainer() : 1.0e9f;
    g_borrow.owner = h.owner;
    std::int32_t lent = 0, kinds = 0, skipped = 0;
    for (auto* src : sources) {
        auto inv = src->GetInventory();
        for (auto& [obj, data] : inv) {
            auto& [count, entry] = data;
            if (count <= 0 || !Borrowable(obj) || (entry && entry->IsQuestObject())) {
                continue;
            }
            std::int32_t plain = count;
            if (entry && entry->extraLists) {
                for (auto* xl : *entry->extraLists) {
                    plain -= xl ? xl->GetCount() : 0;  // owned (stolen), quest-aliased, named...: stays in storage
                }
            }
            if (plain <= 0) {
                continue;
            }
            const float w = obj->GetWeight();
            if (w > 0.0f) {
                const auto fit = static_cast<std::int32_t>(std::floor(std::max(0.0f, room) / w));
                if (fit < plain) {
                    skipped += plain - fit;
                    plain = fit;
                }
            }
            if (plain <= 0) {
                continue;
            }
            const auto before = HeldCount(p, obj);
            src->RemoveItem(obj, plain, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, p);
            const auto got = HeldCount(p, obj) - before;
            if (got > 0) {
                g_borrow.Lend(obj->GetFormID(), src->GetFormID(), got, before);
                lent += got, ++kinds;
                room -= w * static_cast<float>(got);
            }
            if (got != plain) {
                logger::warn("Storage: lending {} x {:08X} from {:08X} moved {}", plain, obj->GetFormID(), src->GetFormID(), got);
            }
        }
    }
    if (!g_borrow.Open()) {
        g_borrow.Clear();
        return;
    }
    g_borrowAt = clock::now();
    g_borrowIdle = {};
    g_borrowMenuSeen = false;
    logger::info("Storage: {} lent {} item(s) of {} kind(s) from {} container(s) of site {:08X} for crafting{}", a_ref->GetName(), lent, kinds, sources.size(), h.owner,
        skipped ? std::format("; {} left in storage (more than you can carry)", skipped) : std::string{});
}
void StorageBorrowFor(RE::TESFurniture* a_furn, RE::TESObjectREFR* a_ref)
{
    ChopStart(a_furn, a_ref);  // the wood chopping block (not a crafting station)
    if (!a_furn || !a_ref) {
        return;
    }
    const bool isBench = a_furn->workBenchData.benchType != RE::TESFurniture::WorkBenchData::BenchType::kNone;
    StorageBorrowForRef(a_ref, isBench || IsCampfireRef(a_ref));
}
// the loan comes back: what is left of each lent item, to the container it came from (its site's holding container if that
// one is gone; your pack keeps it if the site has none)
void BorrowSettle(const char* a_why)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p || !g_borrow.Open()) {
        g_borrow.Clear();
        return;
    }
    const auto owner = g_borrow.owner;
    std::map<std::uint32_t, RE::TESBoundObject*> objs;
    const auto moves = g_borrow.Settle([&](std::uint32_t a_item) {
        auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(a_item);
        objs[a_item] = obj;
        return obj ? HeldCount(p, obj) : 0;
    });
    std::int32_t back = 0, kept = 0;
    for (const auto& m : moves) {
        auto* obj = objs[m.item];
        auto* to = Ref(m.source);
        if (!to || to->IsDeleted()) {
            to = HoldFor(owner, true);
        }
        if (!obj || !to) {
            kept += m.n;
            logger::warn("Storage: {} x {:08X} stay in your pack (no container to return them to)", m.n, m.item);
            continue;
        }
        const auto before = HeldCount(p, obj);
        p->RemoveItem(obj, m.n, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, to);
        const auto moved = before - HeldCount(p, obj);
        back += moved;
        logger::info("Storage: returned {} x {} ({:08X}) to {:08X}", moved, obj->GetName(), m.item, to->GetFormID());
    }
    logger::info("Storage: loan for site {:08X} settled ({}): {} item(s) back in storage{}", owner, a_why, back, kept ? std::format(", {} kept in your pack", kept) : std::string{});
}
// a crafting menu opened / closed (the UI's event, main thread)
class CraftMenuSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
{
public:
    static CraftMenuSink* Get()
    {
        static CraftMenuSink s;
        return &s;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (a_e && a_e->menuName == RE::CraftingMenu::MENU_NAME) {
            const bool opening = a_e->opening;
            SKSE::GetTaskInterface()->AddTask([opening]() {
                if (opening) {
                    g_borrowMenuSeen = true;
                    // 0.45.0 (bug 6): our own test log on every bench open: the runtime, the camp rank the recipes see, the ward gate
                    const auto v = REL::Module::get().version();
                    auto*      rank = KitGlob(kKitRankGlob);
                    auto*      ward = KitGlob(kWardBuiltGlob);
                    logger::info("Bench open: runtime {}, HW_BuildRank {}, Ward gate {}", v.string("."), rank ? rank->value : -1.0f, ward ? ward->value : -1.0f);
                } else if (g_borrow.Open()) {
                    BorrowSettle("crafting menu closed");
                }
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
void StorageInstall()
{
    g_cfcMod = FindCraftFromContainersMod();
    if (auto* ui = RE::UI::GetSingleton()) {
        ui->AddEventSink<RE::MenuOpenCloseEvent>(CraftMenuSink::Get());
    }
    logger::info("Storage: camp storage {}, crafting from storage {}", Settings::Get().campStorage ? "on" : "off (bCampStorage=0)",
        !Settings::Get().craftFromStorage ? "off (bCraftFromStorage=0)" : g_cfcMod.empty() ? "on" : std::format("off ({} is installed: it does that already)", g_cfcMod));
}
// ---- 0.37.3 the wood chopping block: what you chop goes to the site's storage ----
// The vanilla block does the chopping (its own script, the Woodcutter's Axe check). Using it at a camp or lair notes your
// firewood; when you get up, the firewood you gained goes into a storage chest standing there ("+N Firewood to camp
// storage"); with no storage chest it stays in your pack.
constexpr RE::FormID kChopBlock = 0x07022E;  // Skyrim.esm WoodChoppingBlock
constexpr RE::FormID kFirewoodId = 0x06F993;  // Skyrim.esm Firewood01
struct ChopState
{
    RE::FormID        ref{ 0 };
    std::uint32_t     owner{ 0 };
    std::int32_t      before{ 0 };
    clock::time_point at{};
};
ChopState g_chop;
void ChopStart(RE::TESFurniture* a_furn, RE::TESObjectREFR* a_ref)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* fw = RE::TESForm::LookupByID<RE::TESBoundObject>(kFirewoodId);
    if (!p || !a_furn || !a_ref || !fw || a_furn->GetFormID() != kChopBlock || g_chop.ref) {
        return;
    }
    Sites::CraftHome h;
    Frame            fr;
    if (!SlotHome(p, h, fr) || !h.owner) {
        return;
    }
    g_chop = { a_ref->GetFormID(), h.owner, HeldCount(p, fw), clock::now() };
    logger::info("Storage: chopping at {:08X} (site {:08X}), {} firewood in your pack", a_ref->GetFormID(), h.owner, g_chop.before);
}
void ChopTick(RE::PlayerCharacter* a_p, clock::time_point a_now)
{
    if (!g_chop.ref || !a_p || a_now - g_chop.at < 2s) {
        return;
    }
    const auto occ = a_p->GetOccupiedFurniture().get();
    if (occ && occ->GetFormID() == g_chop.ref) {
        return;  // still chopping
    }
    if (a_now - g_chop.at > 3s && occ.get() == nullptr) {
        auto*      fw = RE::TESForm::LookupByID<RE::TESBoundObject>(kFirewoodId);
        const auto gained = fw ? HeldCount(a_p, fw) - g_chop.before : 0;
        if (gained > 0) {
            if (auto* chest = Settings::Get().campStorage ? FrontChest(g_chop.owner) : nullptr) {
                a_p->RemoveItem(fw, gained, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, chest);
                Notify(std::format("+{} Firewood to camp storage", gained));
                logger::info("Storage: {} chopped firewood into the {} {:08X}", gained, chest->GetName(), chest->GetFormID());
            } else {
                logger::info("Storage: {} chopped firewood stay in your pack (no storage chest at site {:08X})", gained, g_chop.owner);
            }
        }
        g_chop = {};
    } else if (a_now - g_chop.at > 600s) {
        g_chop = {};
    }
}

// main thread, the game running
void StorageTick(RE::PlayerCharacter* a_p)
{
    const auto now = clock::now();
    auto*      ui = RE::UI::GetSingleton();
    const bool crafting = ui && ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME);
    const bool msgBox = ui && ui->IsMenuOpen(RE::MessageBoxMenu::MENU_NAME);
    const bool busy = crafting || msgBox;
    // game time running since the last tick (a pausing menu, a message box, does not count): capped per tick
    const auto step = g_storeLastTick == clock::time_point{} ? clock::duration{} : std::min<clock::duration>(now - g_storeLastTick, 100ms);
    g_storeLastTick = now;
    if (g_borrow.Open() && !busy) {
        g_borrowIdle += step;
        if (g_borrowLoaded) {
            BorrowSettle("a game saved with the crafting menu open was loaded");
        } else if (g_borrowMenuSeen || g_borrowIdle > 10s) {  // 0.55.9: 10s grace for Campfire MessageBoxMenu / Place Cooking Pot / Add Fuel scripts
            BorrowSettle(g_borrowMenuSeen ? "crafting menu gone" : "no crafting menu opened");
        }
    }
    g_borrowLoaded = false;
    if (now >= g_storeTickAt && a_p && !crafting) {
        g_storeTickAt = now + 2s;
        StorageFrontTick();
    }
    ChopTick(a_p, now);
}
// ---- co-save HWQ1: the holding containers and an open loan ----
void StorageSave(SKSE::SerializationInterface* a_intfc)
{
    if (!a_intfc->OpenRecord(kStorageRecord, kStorageVersion)) {
        return;
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_hold.size()));
    for (const auto& [owner, id] : g_hold) {
        a_intfc->WriteRecordData(owner), a_intfc->WriteRecordData(id);
    }
    const auto w = g_borrow.Words();
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(w.size()));
    for (const auto v : w) {
        a_intfc->WriteRecordData(v);
    }
    logger::info("Co-save: HWQ1 v{}: {} holding container(s), loan {}", kStorageVersion, g_hold.size(), g_borrow.Open() ? std::format("open ({} line(s))", g_borrow.loans.size()) : "none");
}
bool StorageLoad(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
{
    if (a_version < 1 || a_version > kStorageVersion) {
        return false;
    }
    std::uint32_t n = 0;
    a_intfc->ReadRecordData(n);
    for (std::uint32_t i = 0; i < n && i < 4096; ++i) {
        std::uint32_t owner = 0;
        RE::FormID    id = 0, now = 0;
        a_intfc->ReadRecordData(owner), a_intfc->ReadRecordData(id);
        if (a_intfc->ResolveFormID(id, now) && now) {
            g_hold[owner] = now;
        } else {
            logger::warn("Storage: the holding container {:08X} of site {:08X} did not load", id, owner);
        }
    }
    std::uint32_t nw = 0;
    a_intfc->ReadRecordData(nw);
    std::vector<std::uint32_t> w;
    for (std::uint32_t i = 0; i < nw && i < 20000; ++i) {
        std::uint32_t v = 0;
        a_intfc->ReadRecordData(v);
        w.push_back(v);
    }
    if (!g_borrow.FromWords(w)) {
        logger::warn("Storage: the saved loan could not be read; nothing moves");
        g_borrow.Clear();
    }
    // the ids in the loan are form ids of this save's load order: resolve them
    std::vector<BorrowLedger::Loan> loans;
    for (auto l : g_borrow.loans) {
        RE::FormID item = 0, src = 0;
        if (a_intfc->ResolveFormID(l.item, item) && item) {
            l.item = item;
            l.source = a_intfc->ResolveFormID(l.source, src) ? src : 0;
            loans.push_back(l);
        }
    }
    std::map<std::uint32_t, std::int32_t> own;
    for (const auto& [i, k] : g_borrow.own) {
        RE::FormID item = 0;
        if (a_intfc->ResolveFormID(i, item) && item) {
            own[item] = k;
        }
    }
    g_borrow.loans = std::move(loans), g_borrow.own = std::move(own);
    g_borrowLoaded = g_borrow.Open();
    logger::info("Co-save: HWQ1 v{}: {} holding container(s), loan {}", a_version, g_hold.size(), g_borrowLoaded ? "open: it is settled when the game runs" : "none");
    return true;
}
void StorageRevert()
{
    g_hold.clear();
    g_borrow.Clear();
    g_borrowLoaded = false;
    g_borrowMenuSeen = false;
    g_chop = {};
}

