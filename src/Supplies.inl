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


// 0.46.0 the Supplies Chest (docs: the plan Page, "0.46.0 Supplies Chest"). Included in Arrange.cpp's private namespace after
// Garden.inl. A camp storage piece like the others (Storage.inl: its contents stay in the site's holding container through
// pack-up, and crafting stations borrow from it); activating it asks first:
//   Open                          the chest, as any container
//   Store all supplies            everything you carry that some crafting recipe in the load order uses (any COBJ input, so
//                                 mod recipes such as Gourmet's and CACO's count), of the kinds the camp lends back for
//                                 crafting (misc items, ingredients, soul gems, food); favourites and quest items stay.
//                                 0.48.0: every ingredient (INGR) and horse feed (Horsefeed, A Horse's Life's feed) too
//   Light the camp fire           only without Campfire, while the basic camp's fire is laid cold: 1 Firewood, from camp
//                                 storage first, then your pack (Bundles.cpp)
// The activation is TESObjectCONT::Activate (vtable, like the workbench's TESFurniture hook); "Open" activates the chest again
// with the hook passing it through. bSuppliesChestMenu=0 opens it directly.

RE::FormID                          g_suppliesBase{ 0 };
RE::FormID                          g_chestPass{ 0 };
std::unordered_set<RE::FormID>      g_craftInputs;
bool                                g_craftInputsBuilt{ false };
std::vector<std::function<void()>>  g_chestActs;
constexpr RE::FormID                kSuppliesChestId = 0x80A;  // HW_SuppliesChest (CONT)

// every COBJ input in the load order (built once, after data load)
void BuildCraftInputs()
{
    if (g_craftInputsBuilt) {
        return;
    }
    auto* dh = RE::TESDataHandler::GetSingleton();
    if (!dh) {
        return;
    }
    g_craftInputsBuilt = true;
    std::size_t recipes = 0;
    for (auto* c : dh->GetFormArray<RE::BGSConstructibleObject>()) {
        if (!c) {
            continue;
        }
        ++recipes;
        c->requiredItems.ForEachContainerObject([](RE::ContainerObject& a_e) {
            if (a_e.obj && a_e.obj->GetFormID() != 0x00000F) {
                g_craftInputs.insert(a_e.obj->GetFormID());
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
    logger::info("Supplies: {} crafting input(s) from {} recipe(s) in the load order", g_craftInputs.size(), recipes);
}
// 0.48.0 (GGMA-197 #9): A Horse's Life's horse feed (AHorsesLife.esl, soft: looked up by GetFormFromFile, nothing needed): its feed
// sacks (MISC AHLSackofApples/Gourds/Cabbages/Carrots/Leeks 0x0F6-0x0FA) and the foods its horses eat (FLST AHLFood 0x0B4: apples,
// cabbage, carrots, gourds, leeks...; ALCH), and Hearthward's own Horsefeed (MISC). They are stored by "Store all supplies" and a
// Route Planning Table trip takes them from camp storage.
constexpr std::string_view kAhlPlugin = "AHorsesLife.esl"sv;
std::unordered_set<RE::FormID> g_horseFeed;
bool                           g_horseFeedBuilt{ false };
void BuildHorseFeed()
{
    if (g_horseFeedBuilt) {
        return;
    }
    auto* dh = RE::TESDataHandler::GetSingleton();
    if (!dh) {
        return;
    }
    g_horseFeedBuilt = true;
    if (auto* own = HWForm(kHorsefeed)) {
        g_horseFeed.insert(own->GetFormID());
    }
    std::size_t sacks = 0, foods = 0;
    if (::HW::Integrations::LookupModByName(dh, kAhlPlugin)) {
        for (RE::FormID id = 0x0F6; id <= 0x0FA; ++id) {
            auto* f = ::HW::Integrations::LookupForm(dh, id, kAhlPlugin);
            if (f && (f->Is(RE::FormType::Misc) || f->Is(RE::FormType::AlchemyItem) || f->Is(RE::FormType::Ingredient))) {
                g_horseFeed.insert(f->GetFormID());
                ++sacks;
            }
        }
        if (auto* fl = ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, 0x0B4, kAhlPlugin)) {
            fl->ForEachForm([&](RE::TESForm* a_f) {
                if (a_f && (a_f->Is(RE::FormType::Misc) || a_f->Is(RE::FormType::AlchemyItem) || a_f->Is(RE::FormType::Ingredient))) {
                    g_horseFeed.insert(a_f->GetFormID());
                    ++foods;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
    }
    logger::info("Supplies: horse feed: Horsefeed{}; A Horse's Life {} ({} feed sack(s), {} horse food(s))", HWForm(kHorsefeed) ? "" : " (MISSING)",
        ::HW::Integrations::LookupModByName(dh, kAhlPlugin) ? "installed" : "not installed", sacks, foods);
}
bool IsHorseFeed(RE::TESBoundObject* a_obj)
{
    BuildHorseFeed();
    return a_obj && g_horseFeed.contains(a_obj->GetFormID());
}
// 0.48.0 (GGMA-197 #10): every ingredient (INGR, from any plugin) is a supply, a crafting input or not (Activated Werebeast Blood,
// Bleeding Crown, Clouded Funnel Cap, Crushed Amber, Horse Hair, Pheasant Feathers, Torchbug Abdomen, White Cap, Wolf Eye...)
bool IsSupplyItem(RE::TESBoundObject* a_obj)
{
    if (!a_obj || a_obj->GetFormID() == 0x00000F) {
        return false;
    }
    if (a_obj->Is(RE::FormType::Ingredient) || IsHorseFeed(a_obj)) {
        return true;
    }
    return g_craftInputs.contains(a_obj->GetFormID()) && Borrowable(a_obj);
}

// "Store all supplies": crafting inputs from your pack into a_chest (favourites and quest items stay)
std::int32_t StoreAllSupplies(RE::TESObjectREFR* a_chest)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p || !a_chest) {
        return 0;
    }
    BuildCraftInputs();
    if (g_borrow.Open()) {
        BorrowSettle("store all supplies");  // a loan is settled by counts in your pack: settle it before anything moves
    }
    auto         inv = p->GetInventory([](RE::TESBoundObject& a_o) { return IsSupplyItem(&a_o); });
    std::int32_t moved = 0, kinds = 0, kept = 0;
    for (auto& [obj, data] : inv) {
        auto& [count, entry] = data;
        if (count <= 0 || !entry) {
            continue;
        }
        if (entry->IsQuestObject() || entry->IsFavorited() || entry->IsWorn()) {
            ++kept;
            continue;
        }
        std::int32_t left = count, n = 0;
        if (entry->extraLists) {
            std::vector<RE::ExtraDataList*> lists(entry->extraLists->begin(), entry->extraLists->end());
            for (auto* xl : lists) {
                const auto k = xl ? std::min(xl->GetCount(), left) : 0;
                if (k > 0) {
                    p->RemoveItem(obj, k, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, a_chest);
                    left -= k, n += k;
                }
            }
        }
        if (left > 0) {
            p->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_chest);
            n += left;
        }
        if (n > 0) {
            moved += n, ++kinds;
        }
    }
    logger::info("Supplies: stored {} item(s) of {} kind(s) in {:08X}; {} kind(s) kept (favourite, quest or worn)", moved, kinds, a_chest->GetFormID(), kept);
    const char* chestName = a_chest->GetName() && *a_chest->GetName() ? a_chest->GetName() : "camp storage";
    Notify(moved > 0 ? std::format("Stored {} supplies ({} kind{}) in the {}. Favorites stay in your pack.", moved, kinds, kinds == 1 ? "" : "s", chestName)
                     : std::string("You carry no crafting supplies to store (favorites stay in your pack)."));
    return moved;
}

// a site's storage: its standing storage chests, then its holding container
std::vector<RE::TESObjectREFR*> StoreSources(std::uint32_t a_owner)
{
    std::vector<RE::TESObjectREFR*> sources;
    for (const auto& [id, f] : g_free) {
        if (f.placed && f.spot.owner == a_owner && IsStoragePiece(f.piece)) {
            if (auto* r = Ref(id); r && !r->IsDeleted()) {
                sources.push_back(r);
            }
        }
    }
    if (auto* hold = HoldFor(a_owner, false)) {
        sources.push_back(hold);
    }
    return sources;
}
// 0.48.0 (GGMA-197 #11): the horse feed in a site's storage, by kind (Horsefeed first, then A Horse's Life's sacks, then its foods)
std::vector<std::pair<RE::TESBoundObject*, std::int32_t>> FeedInStores(std::uint32_t a_owner)
{
    std::vector<std::pair<RE::TESBoundObject*, std::int32_t>> out;
    if (!a_owner) {
        return out;
    }
    for (auto* src : StoreSources(a_owner)) {
        for (const auto& [obj, data] : src->GetInventory([](RE::TESBoundObject& a_o) { return IsHorseFeed(&a_o); })) {
            if (data.first <= 0) {
                continue;
            }
            auto it = std::ranges::find_if(out, [&](const auto& a_e) { return a_e.first == obj; });
            if (it == out.end()) {
                out.emplace_back(obj, data.first);
            } else {
                it->second += data.first;
            }
        }
    }
    auto* own = HWForm(kHorsefeed);
    std::ranges::stable_sort(out, [own](const auto& a, const auto& b) {
        const int ra = a.first == own ? 0 : a.first->Is(RE::FormType::Misc) ? 1 : 2, rb = b.first == own ? 0 : b.first->Is(RE::FormType::Misc) ? 1 : 2;
        return ra < rb;
    });
    return out;
}
// take a_n of a_obj from a site's storage (its standing storage chests, then its holding container); what was taken
std::int32_t TakeFromStores(std::uint32_t a_owner, RE::TESBoundObject* a_obj, std::int32_t a_n)
{
    if (!a_owner || !a_obj || a_n <= 0) {
        return 0;
    }
    const auto sources = StoreSources(a_owner);
    std::int32_t taken = 0;
    for (auto* src : sources) {
        if (taken >= a_n) {
            break;
        }
        std::int32_t have = 0;
        for (const auto& [obj, data] : src->GetInventory([a_obj](RE::TESBoundObject& a_o) { return &a_o == a_obj; })) {
            have += std::max(0, data.first);
        }
        const auto k = std::min(have, a_n - taken);
        if (k > 0) {
            src->RemoveItem(a_obj, k, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            taken += k;
            logger::info("Supplies: took {} x {} from {:08X} (site {:08X})", k, a_obj->GetName(), src->GetFormID(), a_owner);
        }
    }
    return taken;
}

void ChestChoice(std::uint8_t a_button)
{
    if (a_button < g_chestActs.size()) {
        auto fn = g_chestActs[a_button];
        SKSE::GetTaskInterface()->AddTask([fn] { fn(); });
    }
}
void OpenChestPlain(RE::FormID a_id)
{
    auto* r = Ref(a_id);
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!r || !p) {
        return;
    }
    g_chestPass = a_id;
    r->ActivateRef(p, 0, nullptr, 1, false);
    g_chestPass = 0;
}
bool SuppliesMenu(RE::FormID a_id)
{
    g_chestActs.clear();
    std::vector<std::string> l;
    l.emplace_back("Open");
    g_chestActs.emplace_back([a_id] { OpenChestPlain(a_id); });
    l.emplace_back("Store all supplies");
    g_chestActs.emplace_back([a_id] {
        if (auto* r = Ref(a_id)) {
            StoreAllSupplies(r);
        }
    });
    if (Bundles::VanillaFireCold()) {
        l.emplace_back("Light the camp fire (1 Firewood)");
        g_chestActs.emplace_back([] { Bundles::LightVanillaFire(); });
    }
    l.emplace_back("Cancel");
    g_chestActs.emplace_back([] {});
    auto b = [&](std::size_t i) { return l[i].c_str(); };
    auto*             r = Ref(a_id);
    const std::string title = r && r->GetName() && *r->GetName() ? r->GetName() : "Supplies Chest";  // 0.47.0: every storage style has this menu
    switch (l.size()) {
    case 3: return RE::MessageBoxMenu::Create(title.c_str(), ChestChoice, 0, 4, 10, b(0), b(1), b(2));
    default: return RE::MessageBoxMenu::Create(title.c_str(), ChestChoice, 0, 4, 10, b(0), b(1), b(2), b(3));
    }
}
// 0.47.0 (GGMA-196 #13): every camp storage style (Storage chest, Hunter's chest, Caravan trunk, Chest of drawers, Supplies chest)
// is the camp's one store and has the Supplies chest's menu
bool IsCampStoreRef(RE::TESObjectCONT* a_base, RE::TESObjectREFR* a_target)
{
    if (g_suppliesBase && a_base->GetFormID() == g_suppliesBase) {
        return true;
    }
    const auto it = g_free.find(a_target->GetFormID());
    return it != g_free.end() && it->second.placed && it->second.spot.owner && IsStoragePiece(it->second.piece) && !g_reg.contains(a_target->GetFormID());
}
struct ChestActivate
{
    static bool Thunk(RE::TESObjectCONT* a_this, RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_activator, std::uint8_t a_arg3, RE::TESBoundObject* a_obj, std::int32_t a_count)
    {
        if (a_this && a_target && a_activator && a_activator->IsPlayerRef() && IsCampStoreRef(a_this, a_target) && a_target->GetFormID() != g_chestPass &&
            !g_holding && Settings::Get().suppliesChestMenu && !Settings::Get().prepareUninstall) {
            const auto id = a_target->GetFormID();
            SKSE::GetTaskInterface()->AddTask([id] {
                if (!SuppliesMenu(id)) {
                    logger::warn("Supplies: the chest's menu could not be shown; opening it");
                    OpenChestPlain(id);
                }
            });
            return true;
        }
        return func(a_this, a_target, a_activator, a_arg3, a_obj, a_count);
    }
    static inline REL::Relocation<decltype(Thunk)> func;
};
// 0.46.0 soft integrations: Gourmet and CACO are found by plugin and keyword EDID at run time (no masters). Their cooking pot
// recipes (CraftingCookpot) already show at the camp's cooking pot (the vanilla cooking spit carries that keyword), their
// ingredients count for "Store all supplies" (COBJ inputs) and are lent like any crafting input. Logged once.
void LogCookingMods()
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* pot = dh ? ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, 0x0A5CB3, "Skyrim.esm") : nullptr;  // CraftingCookpot
    struct Mod { const char* name; const char* plugin; const char* kywd; };
    static constexpr Mod kMods[] = { { "Gourmet", "Gourmet.esp", "MAG_IsGourmetActive" }, { "CACO", "Complete Alchemy & Cooking Overhaul.esp", "CraftingAlchemy_Retort" } };
    for (const auto& m : kMods) {
        const auto* file = dh ? ::HW::Integrations::LookupModByName(dh, m.plugin) : nullptr;
        auto*       kw = file ? RE::TESForm::LookupByEditorID<RE::BGSKeyword>(m.kywd) : nullptr;
        if (!file || !kw) {
            logger::info("Integrations: {} not found ({}{})", m.name, m.plugin, file ? std::format(" is loaded but {} is not", m.kywd) : std::string(" is not loaded"));
            continue;
        }
        std::size_t atPot = 0, other = 0;
        for (auto* c : dh->GetFormArray<RE::BGSConstructibleObject>()) {
            const auto* f = c ? c->GetFile(0) : nullptr;
            if (!f || std::string_view(f->GetFilename()) != m.plugin) {
                continue;
            }
            (pot && c->benchKeyword == pot ? atPot : other)++;
        }
        logger::info("Integrations: {} found ({}): {} cooking pot recipe(s) show at the camp's cooking pot; {} other recipe(s) need their own stations; its ingredients are camp supplies",
            m.name, m.plugin, atPot, other);
    }
}
void SuppliesInstall()
{
    if (auto* dh = RE::TESDataHandler::GetSingleton()) {
        g_suppliesBase = ::HW::Integrations::LookupFormID(dh, kSuppliesChestId, "Hearthward.esp");
    }
    REL::Relocation<std::uintptr_t> vt{ RE::VTABLE_TESObjectCONT[0] };
    ChestActivate::func = vt.write_vfunc(0x37, ChestActivate::Thunk);
    logger::info("Supplies: Supplies Chest {:08X}, activation hook installed (TESObjectCONT::Activate); menu {}", g_suppliesBase,
        Settings::Get().suppliesChestMenu ? "on" : "off (bSuppliesChestMenu=0)");
    BuildCraftInputs();
    LogCookingMods();
}
