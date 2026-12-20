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


// 0.38.0 the Alchemy totem and the garden planters. Included in Arrange.cpp's private namespace after Storage.inl.
//
// ---- Alchemy totem ----
// A catalog piece (Crafting stations I, camp rank II; the vanilla static HagravenDeadSkeeverPole01 by form, like the Cat's Eye
// totem). Once built at a camp or base it is "built" for that site (kept in the co-save, HWX1): packing the camp up keeps it (the
// totem stands again when you pitch), only taking it down (or swapping it out) at the Builder Workbench drops it.
// While it is built there, every potion or poison you brew at an alchemy lab standing at that site is worth (1 + fAlchemyTotemBonus)
// times its value, +100% by default. How, robustly on 1.7.104:
//   The game does not give a brewed potion a value of its own: it shares one created AlchemyItem (a 0xFF form kept by
//   BGSCreatedObjectManager) between every potion with the same list of effects, and its value is worked out from those effects.
//   Raising that form's value would raise every such potion, brewed anywhere, made before or after. So a camp brew becomes its own
//   form: when the crafting menu at a camp alchemy lab hands you a potion (ItemCrafted names it; the count is what you have of it
//   now less what you had when you sat down at the lab, so potions you already carried are never touched), that many are
//   swapped for a "camp-brewed twin": a created potion (BGSCreatedObjectManager::AddPotion, or AddPoison for a poison) with the same effects plus HW_CampBrewMark (MGEF 0xE6D: hidden, no magnitude, no cost, a script
//   effect with no script, so it does nothing and never names the potion). The engine's own de-duplication then keeps every camp
//   brew of that recipe on one twin and never mixes it with potions brewed elsewhere. The twin gets the original's name and a cost
//   override (ALCH ENIT "manual calc": kCostOverride, costOverride = value x 2). The override is put on again after every load and
//   after every swap, by scanning the created potions and poisons for the mark (idempotent; it does not matter whether the save
//   keeps the override), and the twins' names are kept in HWX1 in case the engine rebuilds one without its name. Potions you
//   already had, potions brewed at any other lab, and the experience you earn are never touched.
// 0.40.0 rework (Renzo: "it isn't enhancing the value of crafted potions"):
//   Why 0.38/0.39 did nothing: the brewing session was opened by the workbench activation hook and closed again by BrewTick as soon
//   as the crafting menu was not open 3 s after that activation. Walking to the lab and sitting down usually takes longer than 3 s,
//   so the session was gone before the menu opened; ItemCrafted was then ignored and no brew was ever swapped (every save loaded
//   "0 brewed / 0 worth more"). A lab reached without that hook (a mod's own crafting call) never opened a session at all.
//   Now: a session waits up to 30 s for the crafting menu, stays open while it is open and closes when it closes; and when the
//   crafting menu opens with no session, the furniture you are sitting in opens one (so any way of reaching the lab counts).
//   Value: each boosted brew gains a random iAlchemyTotemGoldMin..iAlchemyTotemGoldMax gold (200..500, steps of 10), instead of
//   x(1+bonus). The bonus rides on the mark itself (its magnitude), so the twin's value is its own effects' value + that magnitude,
//   read back from the twin (if the engine's de-duplication put the brew on an older twin of the same recipe, its bonus is used).
//   Twins from 0.38/0.39 (magnitude 0) keep the old fAlchemyTotemBonus doubling.
//   Experience: the bonus also counts as Alchemy skill use (PlayerCharacter::AddSkillExperience, bonus x fAlchemyTotemXPMult): the
//   experience the potion would have given had it been worth that much more.
//   0.43.0 (Renzo): the experience bonus is 100-500% of the brew's own experience (its value as skill use), by its tier: the gold
//   roll's place between the least and the most (200 -> 100%, 275 -> 200%, 350 -> 300%, 425 -> 400%, 500 -> 500% by default),
//   x fAlchemyTotemXPMult. Only the boosted brews (iAlchemyTotemPotions, 5) get it.
//   Limit: iAlchemyTotemPotions boosted brews (5), then the totem rests fAlchemyTotemCooldownMinutes of real time (30; Quota.cpp,
//   co-save HWJ1, wall clock, so it runs on while the game is closed and a reload does not reset it). Brews while it rests are
//   ordinary. Each boosted brew says the gold and how many are left; a resting totem says how long.
// 0.40.1 fix (Renzo's crash, 2026-12-07: the crafting menu of a Caravan Trunk crashed in ContainerMenu, std::__non_rtti_object):
//   The twin of a poison was made with AddPoison into a CreatedObjPtr that was released on return. AddPoison does not take a
//   reference for that pointer (it is typed as a plain BSTSmartPointer), so the release left the twin's refcount at 0 while it
//   sat in your pack: BGSCreatedObjectManager freed it, the form ID (FF002A72) went to the next form made (the Caravan Trunk), and
//   the pack entry pointed at freed memory. Now:
//   - a twin is held for good: Hearthward takes one created-object reference on every twin it makes or finds (IncrementRef) and
//     never gives it back (g_brew.held). After a load the holds are taken again on every marked twin the save brought back.
//     AddPoison's pointer is never released.
//   - the original brew leaves your pack only once the twin resolves (TESForm::LookupByID) to that very AlchemyItem, a dynamic form
//     with the mark, held and known to BGSCreatedObjectManager; otherwise nothing is swapped (or the twin copies are taken back).
//   - every 2 s the holds are checked; a twin that no longer resolves to itself is logged ("is gone"), as is a twin named in the
//     co-save that the save did not bring back.
//   - the bonus: the engine drops the mark's magnitude (the mark has "no magnitude"), so 0.40.0 read 0 and fell back to x2. The
//     gold is now kept by Hearthward per twin (co-save HWX1 v2) and put on as costOverride = the twin's own value + gold, after
//     every load as well. One recipe brewed at camp shares one twin (the engine's de-duplication), so it keeps the gold of its first
//     boosted brew (200..500); every potion of it is worth that much more.
//   - on load, your pack and the camp containers are checked: an entry whose item is not an item at all (a freed twin's form ID
//     reused by a reference) is taken out of the list and logged.
//
// ---- Garden planters ----
// Two catalog pieces sharing the "planters" spot group (three spots down the right of the camp): the Garden planter (Decor I, rank I,
// one plot; the Solitude dirt planter SBigPlanter02.nif at 0.75 scale) and the Large garden planter (Crafting stations I, rank II,
// three plots; the Hearthfire greenhouse planter BYOHBYOHGreenhsPlanter01.nif). Both are Hearthward.esp ACTI records (0xE6B,
// 0xE6C) with vanilla meshes by path.
// Plantable: any ingredient or food that some flora or tree in the load order yields (directly or through a leveled list one or two
// deep), so crops and mod-added herbs count. Found at runtime the first time a planter is used.
// Activate a planter: ripe plots are harvested (iPlanterYield of the planted ingredient each, 3 by default; the planted one stays in the
// soil and grows again for another fPlanterHours, 12 game hours by default). Otherwise a menu: plant (one ingredient per plot, from your
// pack), empty the planter (what is planted comes back to your pack), close. The plant shows on the soil: the flora or tree that yields
// it, placed as its own reference (activation blocked; using it tends the planter), shrunk to fit the plot and growing with time.
// What is planted is kept per planter spot (site owner + spot index) in the co-save (HWN1), not on the planter reference: packing the
// camp up, a lair or base folding away and pitching again find it in the same spot, and the clock (game hours) keeps running while
// the camp is packed. Taking a planter down (or swapping it out) gives back what was planted, and the yield if it was ripe.

constexpr RE::FormID    kBrewMarkId = 0xE6D;              // HW_CampBrewMark (MGEF)
constexpr RE::FormID    kAlchemyTotemBase = 0x00BD06E;    // Runic Ward Totem (replaces retired Alchemy totem)
constexpr float         kSmallPlanterScale = 0.75f;       // the Solitude planter is 97 units tall; 73 at this scale
constexpr std::uint32_t kGardenRecord = 'HWN1';           // 0.38.0 planted plots and their plant references
constexpr std::uint32_t kGardenVersion = 2;               // 0.47.0 v2: + each plot's growing time, the soil's fertilizer (v1 still read)
constexpr RE::FormID    kBoneMeal = 0x034CDD;             // Skyrim.esm BoneMeal (INGR): the fertilizer, as CACO's soil takes
constexpr float         kFertDays = 30.0f;                // CACO_GardenFertilizerDays
constexpr std::uint32_t kBrewRecord = 'HWX1';             // 0.38.0 Alchemy totems built, camp-brew names, counts
constexpr std::uint32_t kBrewVersion = 2;                 // 0.40.1 v2: + twin gold bonuses (v1 still read)

RE::TESForm* HWForm(RE::FormID a_local)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? ::HW::Integrations::LookupForm(dh, a_local, "Hearthward.esp"sv) : nullptr;
}
std::uint16_t PieceByLabel(std::string_view a_label)
{
    for (std::uint16_t i = 0; i < Catalog::kPieces.size(); ++i) {
        if (a_label == Catalog::kPieces[i].label) {
            return i;
        }
    }
    return kFormPiece;
}
bool IsTotemPiece(std::uint16_t a_piece) { return IsCat(a_piece) && (std::string_view(Catalog::kPieces[a_piece].label) == "Ward totem" || std::string_view(Catalog::kPieces[a_piece].label) == "Runic ward totem"); }
bool IsPlanterPiece(std::uint16_t a_piece)
{
    if (!IsCat(a_piece)) {
        return false;
    }
    const std::string_view l = Catalog::kPieces[a_piece].label;
    return l == "Garden planter" || l == "Large garden planter";
}
int PlotsOf(std::uint16_t a_piece) { return IsCat(a_piece) && std::string_view(Catalog::kPieces[a_piece].label) == "Large garden planter" ? 3 : 1; }

// ============================== Alchemy totem ==============================
struct BrewState
{
    std::set<std::uint32_t>              built;   // site owners with an Alchemy totem built (pack-up keeps it; take-down drops it)
    std::map<RE::FormID, std::string>    names;   // camp-brewed twins -> the name they carry
    std::uint32_t                        brewed{ 0 }, swapped{ 0 };  // lifetime: camp brews seen, camp brews doubled
    // the open session: the crafting menu at an alchemy lab standing at a site
    std::uint32_t                        owner{ 0 };
    RE::FormID                           station{ 0 };
    bool                                 bonus{ false };
    clock::time_point                    at{};
    std::map<RE::FormID, std::int32_t>   base;    // created potions in your pack when the session opened (or after the last swap)
    std::set<RE::FormID>                 crafted; // potions ItemCrafted named this session
    bool                                 reapply{ true };
    bool                                 menuSeen{ false };  // 0.40.0: the crafting menu has opened in this session
    bool                                 restSaid{ false };  // 0.40.0: "the totem rests" said once per session
    std::map<RE::FormID, std::int32_t>   gold;    // 0.40.1: twin -> its gold bonus (co-save HWX1 v2)
    std::map<RE::FormID, RE::AlchemyItem*> held;  // 0.40.1: twins Hearthward holds a created-object reference on (this session)
    bool                                 guard{ true };  // 0.40.1: check the inventories once after a load
};
BrewState         g_brew;
std::atomic<bool> g_brewLive{ false };

bool HasBrewMark(const RE::MagicItem* a_item, const RE::EffectSetting* a_mark)
{
    if (!a_item || !a_mark) {
        return false;
    }
    for (const auto* e : a_item->effects) {
        if (e && e->baseEffect == a_mark) {
            return true;
        }
    }
    return false;
}
// a totem of this site stands, or waits in the stash to stand again (the camp is packed up)
bool TotemAt(std::uint32_t a_owner, bool* a_standing = nullptr)
{
    bool standing = false, stashed = false;
    for (const auto& [id, f] : g_free) {
        if (f.placed && f.spot.owner == a_owner && IsTotemPiece(f.piece)) {
            if (auto* r = Ref(id); r && !r->IsDisabled()) {
                standing = true;
            }
        }
    }
    for (const auto& st : g_stash) {
        if (st.hasSpot && st.spot.owner == a_owner && IsTotemPiece(st.piece)) {
            stashed = true;
        }
    }
    if (a_standing) {
        *a_standing = standing;
    }
    return standing || stashed;
}
bool BrewBonusAt(std::uint32_t a_owner) { return Settings::Get().alchemyTotem && !Settings::Get().prepareUninstall && a_owner && g_brew.built.contains(a_owner); }
// 0.40.0: the mark's magnitude is the gold a brew gained (0: a 0.38/0.39 camp brew, worth x(1+fAlchemyTotemBonus))
float BrewMarkGold(const RE::MagicItem* a_item, const RE::EffectSetting* a_mark)
{
    if (!a_item || !a_mark) {
        return 0.0f;
    }
    for (const auto* e : a_item->effects) {
        if (e && e->baseEffect == a_mark) {
            return std::max(e->effectItem.magnitude, 0.0f);
        }
    }
    return 0.0f;
}
std::int32_t BrewRollGold()
{
    const auto& s = Settings::Get();
    const int lo = std::min(s.alchemyTotemGoldMin, s.alchemyTotemGoldMax), hi = std::max(s.alchemyTotemGoldMin, s.alchemyTotemGoldMax);
    static std::mt19937 rng{ std::random_device{}() };
    const int steps = (hi - lo) / 10;
    return lo + 10 * std::uniform_int_distribution<int>(0, std::max(steps, 0))(rng);
}
// 0.43.0: the experience bonus of a boosted brew, in percent: its tier (where its gold roll falls between the least and the most)
// from iAlchemyTotemXPMinPct to iAlchemyTotemXPMaxPct, in steps of 100% (100, 200, 300, 400, 500 by default)
int BrewXPPercent(std::int32_t a_gold)
{
    const auto& s = Settings::Get();
    const int   lo = std::min(s.alchemyTotemGoldMin, s.alchemyTotemGoldMax), hi = std::max(s.alchemyTotemGoldMin, s.alchemyTotemGoldMax);
    const int   pLo = std::min(s.alchemyTotemXPMinPct, s.alchemyTotemXPMaxPct), pHi = std::max(s.alchemyTotemXPMinPct, s.alchemyTotemXPMaxPct);
    const float t = hi > lo ? std::clamp(static_cast<float>(a_gold - lo) / static_cast<float>(hi - lo), 0.0f, 1.0f) : 1.0f;
    const int   tiers = std::max((pHi - pLo) / 100, 0);  // 4 steps between 100% and 500%: five tiers
    const int   tier = static_cast<int>(std::lround(t * static_cast<float>(tiers)));
    return std::min(pLo + 100 * tier, pHi);
}
std::int32_t BrewValue(std::int32_t a_base)
{
    const double v = static_cast<double>(std::max(a_base, 0)) * (1.0 + static_cast<double>(Settings::Get().alchemyTotemBonus));
    return static_cast<std::int32_t>(std::lround(std::min(v, 2.0e9)));
}
// 0.40.1: a twin that resolves to itself: the very AlchemyItem, a dynamic form, carrying the mark
bool BrewTwinOk(RE::FormID a_id, const RE::AlchemyItem* a_expect)
{
    auto* mark = HWForm(kBrewMarkId) ? HWForm(kBrewMarkId)->As<RE::EffectSetting>() : nullptr;
    auto* f = RE::TESForm::LookupByID(a_id);
    if (!f || (a_expect && f != a_expect) || !f->Is(RE::FormType::AlchemyItem) || !f->IsDynamicForm()) {
        return false;
    }
    return HasBrewMark(f->As<RE::AlchemyItem>(), mark);
}
// 0.40.1: BGSCreatedObjectManager still keeps this twin
bool BrewInManager(const RE::AlchemyItem* a_twin)
{
    auto* mgr = RE::BGSCreatedObjectManager::GetSingleton();
    if (!mgr || !a_twin) {
        return false;
    }
    RE::BSSpinLockGuard l(mgr->lock);
    for (auto* map : { &mgr->potions, &mgr->poisons }) {
        for (auto& kv : *map) {
            if (kv.second.magicItem == a_twin) {
                return true;
            }
        }
    }
    return false;
}
// 0.40.1: take Hearthward's own reference on a twin (once a session; never given back, so the engine never frees it)
void BrewHold(RE::AlchemyItem* a_twin)
{
    auto* mgr = RE::BGSCreatedObjectManager::GetSingleton();
    if (!mgr || !a_twin || !a_twin->IsDynamicForm()) {
        return;
    }
    const auto id = a_twin->GetFormID();
    if (const auto it = g_brew.held.find(id); it != g_brew.held.end()) {
        if (it->second == a_twin) {
            return;
        }
        logger::warn("Alchemy totem: camp brew {:08X} is a new form now (the held one was replaced); holding the new one", id);
    }
    mgr->IncrementRef(a_twin);
    g_brew.held[id] = a_twin;
}
// 0.40.1: every held twin must still resolve to itself; one that does not is logged and dropped (never touched through the pointer)
std::size_t BrewCheckHeld()
{
    std::size_t gone = 0;
    for (auto it = g_brew.held.begin(); it != g_brew.held.end();) {
        if (BrewTwinOk(it->first, it->second)) {
            ++it;
            continue;
        }
        auto*       now = RE::TESForm::LookupByID(it->first);
        const auto  nm = g_brew.names.find(it->first);
        logger::error("Alchemy totem: camp brew {:08X} '{}' is gone (freed or replaced; the ID is now {}) although Hearthward held it", it->first,
            nm != g_brew.names.end() ? nm->second : std::string("?"), now ? std::format("form type {}", static_cast<int>(now->GetFormType())) : std::string("unused"));
        ++gone;
        it = g_brew.held.erase(it);
    }
    return gone;
}
// put the camp-brew value (and name) on a twin: base value + its gold (0.40.1), or x(1+fAlchemyTotemBonus) for a twin of
// 0.38..0.40.0 with no gold recorded (only if it lacks an override); true if it had to be put on
bool BrewApply(RE::AlchemyItem* a_twin, const char* a_name)
{
    if (!a_twin) {
        return false;
    }
    bool changed = false;
    if (a_name && *a_name && (!a_twin->GetFullName() || !*a_twin->GetFullName())) {
        a_twin->fullName = a_name;
        changed = true;
    }
    const bool had = a_twin->data.flags.any(RE::AlchemyItem::AlchemyFlag::kCostOverride);
    if (const auto g = g_brew.gold.find(a_twin->GetFormID()); g != g_brew.gold.end()) {
        const auto old = had ? a_twin->data.costOverride : -1;
        a_twin->data.flags.reset(RE::AlchemyItem::AlchemyFlag::kCostOverride);
        const auto base = a_twin->GetGoldValue();  // auto-calculated from the effects (the mark adds nothing)
        const auto want = static_cast<std::int32_t>(std::min<double>(static_cast<double>(std::max(base, 0)) + std::max(g->second, 0), 2.0e9));
        a_twin->data.costOverride = want;
        a_twin->data.flags.set(RE::AlchemyItem::AlchemyFlag::kCostOverride);
        if (old != want) {
            logger::info("Alchemy totem: camp brew {:08X} '{}' worth {} ({} + {} gold)", a_twin->GetFormID(), a_twin->GetName(), want, base, g->second);
            changed = true;
        }
    } else if (!had) {
        const auto base = a_twin->GetGoldValue();
        a_twin->data.costOverride = BrewValue(base);
        a_twin->data.flags.set(RE::AlchemyItem::AlchemyFlag::kCostOverride);
        logger::info("Alchemy totem: older camp brew {:08X} '{}' worth {} (was {}; no gold recorded, x{:.2f})", a_twin->GetFormID(), a_twin->GetName(), a_twin->data.costOverride, base,
            1.0 + Settings::Get().alchemyTotemBonus);
        changed = true;
    }
    return changed;
}
// every created potion and poison that carries the mark gets its value (after a load, after a swap)
std::size_t BrewReapply()
{
    auto* mgr = RE::BGSCreatedObjectManager::GetSingleton();
    auto* mark = HWForm(kBrewMarkId) ? HWForm(kBrewMarkId)->As<RE::EffectSetting>() : nullptr;
    if (!mgr || !mark) {
        return 0;
    }
    std::vector<RE::AlchemyItem*> twins;
    {
        RE::BSSpinLockGuard l(mgr->lock);
        for (auto* map : { &mgr->potions, &mgr->poisons }) {
            for (auto& kv : *map) {
                auto* a = kv.second.magicItem ? kv.second.magicItem->As<RE::AlchemyItem>() : nullptr;
                if (a && HasBrewMark(a, mark)) {
                    twins.push_back(a);
                }
            }
        }
    }
    std::size_t n = 0;
    std::set<RE::FormID> seen;
    for (auto* a : twins) {
        BrewHold(a);  // 0.40.1: held again after a load
        seen.insert(a->GetFormID());
        const auto it = g_brew.names.find(a->GetFormID());
        if (BrewApply(a, it != g_brew.names.end() ? it->second.c_str() : nullptr)) {
            ++n;
        }
    }
    if (n) {
        logger::info("Alchemy totem: camp-brew value put on {} of {} camp brew form(s)", n, twins.size());
    }
    // 0.40.1: a twin the co-save knows that the save did not bring back was freed before the save was made
    for (auto it = g_brew.names.begin(); it != g_brew.names.end();) {
        if (seen.contains(it->first)) {
            ++it;
            continue;
        }
        logger::warn("Alchemy totem: camp brew {:08X} '{}' from the co-save is missing (freed before this save was made); forgotten", it->first, it->second);
        g_brew.gold.erase(it->first);
        it = g_brew.names.erase(it);
    }
    for (auto it = g_brew.gold.begin(); it != g_brew.gold.end();) {
        it = seen.contains(it->first) ? std::next(it) : g_brew.gold.erase(it);
    }
    return n;
}
// swap n brewed potions of a_orig in your pack for its camp-brewed twin; the count swapped
std::int32_t BrewSwap(RE::AlchemyItem* a_orig, std::int32_t a_n, std::int32_t a_gold, std::int32_t* a_goldOut = nullptr)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* mgr = RE::BGSCreatedObjectManager::GetSingleton();
    auto* mark = HWForm(kBrewMarkId) ? HWForm(kBrewMarkId)->As<RE::EffectSetting>() : nullptr;
    if (!p || !mgr || !mark || !a_orig || a_n <= 0 || HasBrewMark(a_orig, mark)) {
        return 0;
    }
    const auto have = p->GetItemCount(a_orig);
    const auto n = std::min(a_n, have);
    if (n <= 0) {
        return 0;
    }
    RE::BSTArray<RE::Effect> fx;
    for (const auto* e : a_orig->effects) {
        if (!e || !e->baseEffect) {
            continue;
        }
        auto& c = fx.emplace_back();
        c.effectItem = e->effectItem;
        c.baseEffect = e->baseEffect;
        c.cost = e->cost;
    }
    if (fx.empty()) {
        return 0;
    }
    auto& m = fx.emplace_back();
    m.effectItem.magnitude = 0.0f;  // 0.40.1: the engine drops it anyway (no-magnitude mark); the gold is kept in g_brew.gold
    m.effectItem.area = 0;
    m.effectItem.duration = 0;
    m.baseEffect = mark;
    m.cost = 0.0f;
    RE::AlchemyItem* twin = nullptr;
    if (a_orig->IsPoison()) {
        // 0.40.1: AddPoison's pointer holds no reference of ours, so it is never released (0.40.0 released it and the twin was freed)
        struct RawOut
        {
            RE::AlchemyItem* p{ nullptr };
        } out;
        mgr->AddPoison(reinterpret_cast<RE::BSTSmartPointer<RE::AlchemyItem>&>(out), fx);
        twin = out.p;
        if (twin) {
            BrewHold(twin);
        }
    } else {
        RE::CreatedObjPtr<RE::AlchemyItem> hold;
        mgr->AddPotion(hold, fx);
        twin = hold.get();
        if (twin) {
            BrewHold(twin);  // before this pointer lets go of its reference
        }
    }
    if (!twin || twin == a_orig || !HasBrewMark(twin, mark)) {
        logger::warn("Alchemy totem: no camp brew could be made for {:08X} '{}'; it keeps its value", a_orig->GetFormID(), a_orig->GetName());
        return 0;
    }
    const auto tid = twin->GetFormID();
    // 0.40.1: the twin must resolve to this very AlchemyItem, held and kept by the manager, before anything moves
    if (!BrewTwinOk(tid, twin) || !g_brew.held.contains(tid) || !BrewInManager(twin)) {
        logger::error("Alchemy totem: the camp brew {:08X} made for '{}' does not resolve to a valid potion; nothing is swapped", tid, a_orig->GetName());
        return 0;
    }
    const std::string name = a_orig->GetName();
    g_brew.names[tid] = name;
    std::int32_t gold = std::max(a_gold, 0);
    if (const auto g = g_brew.gold.find(tid); g != g_brew.gold.end()) {
        gold = g->second;  // this recipe's camp brew already has its bonus: every potion of it shares the form
    } else {
        g_brew.gold[tid] = gold;
    }
    BrewApply(twin, name.c_str());
    p->AddObjectToContainer(twin, nullptr, n, nullptr);
    if (p->GetItemCount(twin) <= 0) {
        logger::warn("Alchemy totem: the camp brew {:08X} did not reach your pack; the brewed potion stays as it is", tid);
        return 0;
    }
    if (!BrewTwinOk(tid, twin) || !BrewInManager(twin)) {
        logger::error("Alchemy totem: the camp brew {:08X} stopped resolving after it was added; the brewed potion stays as it is", tid);
        if (RE::TESForm::LookupByID(tid) == twin) {
            p->RemoveItem(twin, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        }
        return 0;
    }
    p->RemoveItem(a_orig, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    if (a_goldOut) {
        *a_goldOut = twin->GetGoldValue() - a_orig->GetGoldValue();
    }
    logger::info("Alchemy totem: {} x '{}' brewed at site {:08X}: {:08X} (worth {}) -> camp brew {:08X} (worth {}, +{} gold, held)", n, name, g_brew.owner, a_orig->GetFormID(),
        a_orig->GetGoldValue(), tid, twin->GetGoldValue(), gold);
    return n;
}
// 0.40.1: after a load, an inventory entry whose item is not an item at all (a freed camp brew whose form ID went to a reference, as
// in the 0.40.0 crash) is taken out of the list. Only such entries: everything that is a real item stays.
void BrewGuardInventories()
{
    std::vector<RE::TESObjectREFR*> refs;
    if (auto* p = RE::PlayerCharacter::GetSingleton()) {
        refs.push_back(p);
    }
    for (const auto& [owner, id] : g_hold) {
        if (auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(id)) {
            refs.push_back(r);
        }
    }
    for (const auto& [id, f] : g_free) {
        if (auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(id); r && IsStoragePiece(f.piece)) {
            refs.push_back(r);
        }
    }
    std::size_t checked = 0, dropped = 0, empty = 0;
    for (auto* r : refs) {
        auto* ch = r->GetInventoryChanges(true);
        if (!ch || !ch->entryList) {
            continue;
        }
        ++checked;
        // walked node by node (CommonLib's const iterators do not build here); a bad entry is unlinked and its node left allocated
        using List = RE::BSSimpleList<RE::InventoryEntryData*>;
        auto* head = reinterpret_cast<List::Node*>(ch->entryList);  // the head node is the list's first member
        List::Node* prev = nullptr;
        for (auto* node = head; node;) {
            auto* e = node->item;
            auto* obj = e ? e->object : nullptr;
            if (!e || !obj) {
                empty += e ? 1 : 0;
                prev = node;
                node = node->next;
                continue;
            }
            if (obj->IsBoundObject()) {
                prev = node;
                node = node->next;
                continue;
            }
            logger::error("Alchemy totem: {:08X}'s inventory holds {:08X} (form type {}, x{}), which is not an item (a freed camp brew's ID?); the entry is taken out", r->GetFormID(),
                obj->GetFormID(), static_cast<int>(obj->GetFormType()), e->countDelta);
            ++dropped;
            ch->changed = true;
            if (prev) {
                prev->next = node->next;  // unlink
                node = prev->next;
            } else if (auto* next = head->next) {
                head->item = next->item;  // the head is part of the list itself: the next entry moves into it
                head->next = next->next;
                node = head;
            } else {
                head->item = nullptr;  // the only entry: the list is empty now
                node = nullptr;
            }
        }
    }
    if (dropped) {
        Notify(std::format("Hearthward: {} broken item entr{} taken out of your pack or camp chests (a freed camp brew); see the log.", dropped, dropped == 1 ? "y" : "ies"));
    }
    logger::info("Alchemy totem: load check: {} inventor{} checked, {} broken entr{} taken out, {} empty entr{} left alone; {} camp brew form(s) held", checked,
        checked == 1 ? "y" : "ies", dropped, dropped == 1 ? "y" : "ies", empty, empty == 1 ? "y" : "ies", g_brew.held.size());
}
// the potions brewed this session go over to their twins. Counted from your pack: what you have of a brewed potion now, less what you
// had when the session opened (or after the last swap), so a potion of the same recipe you already carried is never touched. Safe to
// run any number of times (each craft runs it twice, a frame apart, and the session's end once more), whichever order the game
// sends ItemCrafted and the item in.
void BrewFlush()
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p || !g_brew.owner) {
        return;
    }
    // what ItemCrafted named, and any other created potion that came in while you sat at the lab (nothing else hands you one
    // there), in case a mod's alchemy menu sends no ItemCrafted
    auto* mark = HWForm(kBrewMarkId) ? HWForm(kBrewMarkId)->As<RE::EffectSetting>() : nullptr;
    for (const auto& [obj, inv] : p->GetInventory()) {
        if (obj && obj->IsDynamicForm() && obj->Is(RE::FormType::AlchemyItem) && inv.first > 0) {
            const auto it = g_brew.base.find(obj->GetFormID());
            if (inv.first > (it != g_brew.base.end() ? it->second : 0) && !HasBrewMark(obj->As<RE::AlchemyItem>(), mark)) {
                g_brew.crafted.insert(obj->GetFormID());
            }
        }
    }
    for (const auto id : g_brew.crafted) {
        auto* orig = RE::TESForm::LookupByID<RE::AlchemyItem>(id);
        if (!orig) {
            continue;
        }
        const auto now = p->GetItemCount(orig);
        auto&      had = g_brew.base[id];  // 0 if you had none when the session opened
        const auto n = now - had;
        if (n <= 0) {
            had = std::min(had, now);
            continue;
        }
        g_brew.brewed += static_cast<std::uint32_t>(n);
        std::int32_t s = 0;
        for (std::int32_t i = 0; g_brew.bonus && i < n; ++i) {  // 0.40.0: one potion at a time, each with its own roll, while the totem has brews left
            if (Quota::Remaining(Quota::Kind::kBrew) <= 0) {
                if (!g_brew.restSaid) {
                    g_brew.restSaid = true;
                    Notify(std::format("The Alchemy totem rests ({} of real time left). This brew is ordinary.", QuotaMath::LeftText(Quota::SecondsLeft(Quota::Kind::kBrew))));
                }
                break;
            }
            std::int32_t gained = 0;
            if (BrewSwap(orig, 1, BrewRollGold(), &gained) != 1) {
                break;
            }
            ++s;
            Quota::Use(Quota::Kind::kBrew);
            // 0.43.0: an Alchemy experience bonus of iAlchemyTotemXPMinPct..iAlchemyTotemXPMaxPct (100..500%) of what the brew itself
            // gives (the game's skill use for a brewed potion is its value), scaling with the brew's tier: the gold it rolled, from
            // the least (100%) to the most (500%)
            const auto& st = Settings::Get();
            const int   pct = BrewXPPercent(gained);
            const float xp = static_cast<float>(std::max(orig->GetGoldValue(), 1)) * static_cast<float>(pct) / 100.0f * st.alchemyTotemXPMult;
            if (xp > 0.0f) {
                p->AddSkillExperience(RE::ActorValue::kAlchemy, xp);
            }
            logger::info("Alchemy totem: +{} gold, +{}% Alchemy experience (+{:.0f} skill use on a brew worth {}); totem {}", gained, pct, xp, orig->GetGoldValue(),
                Quota::StatusLine(Quota::Kind::kBrew));
            const auto left = Quota::Remaining(Quota::Kind::kBrew);
            const auto xpText = xp > 0.0f ? std::format(", +{}% Alchemy experience", pct) : std::string{};
            if (Quota::Cap(Quota::Kind::kBrew) <= 0) {
                Notify(std::format("Alchemy totem: +{} gold{} on this brew.", gained, xpText));
            } else if (left > 0) {
                Notify(std::format("Alchemy totem: +{} gold{} on this brew ({} of {} left).", gained, xpText, left, Quota::Cap(Quota::Kind::kBrew)));
            } else {
                g_brew.restSaid = true;
                Notify(std::format("Alchemy totem: +{} gold{} on this brew. The totem rests for {} of real time.", gained, xpText,
                    QuotaMath::LeftText(Quota::SecondsLeft(Quota::Kind::kBrew))));
            }
        }
        g_brew.swapped += static_cast<std::uint32_t>(s);
        had = p->GetItemCount(orig);  // swapped ones are gone; a failed swap is not retried
    }
}
void BrewCrafted(RE::FormID a_item)
{
    auto* a = RE::TESForm::LookupByID<RE::AlchemyItem>(a_item);
    auto* mark = HWForm(kBrewMarkId) ? HWForm(kBrewMarkId)->As<RE::EffectSetting>() : nullptr;
    if (!g_brew.owner || !a || HasBrewMark(a, mark)) {
        return;
    }
    g_brew.crafted.insert(a_item);
    BrewFlush();
    SKSE::GetTaskInterface()->AddTask([] { BrewFlush(); });  // again once the item has surely arrived
}
// the player is about to use a crafting station a_furn (a_ref): an alchemy lab at a site opens a brewing session
void BrewStart(RE::TESFurniture* a_furn, RE::TESObjectREFR* a_ref)
{
    using BT = RE::TESFurniture::WorkBenchData::BenchType;
    if (!a_furn || !a_ref || (a_furn->workBenchData.benchType != BT::kAlchemy && a_furn->workBenchData.benchType != BT::kAlchemyExperiment)) {
        return;
    }
    const auto       ws = PlaceOf(a_ref);  // 0.42.0: the cell indoors
    Sites::CraftHome h;
    if (!Sites::CraftHomeAt(a_ref->GetPosition(), ws.id, h) || !h.owner) {
        g_brew.owner = 0;
        g_brewLive = false;
        return;  // an alchemy lab out in the world: nothing to do
    }
    g_brew.owner = h.owner;
    g_brew.station = a_ref->GetFormID();
    g_brew.bonus = BrewBonusAt(h.owner);
    g_brew.at = clock::now();
    g_brew.crafted.clear();
    g_brew.base.clear();
    g_brew.menuSeen = false;
    g_brew.restSaid = false;
    if (auto* pl = RE::PlayerCharacter::GetSingleton()) {
        for (const auto& [obj, inv] : pl->GetInventory()) {
            if (obj && obj->IsDynamicForm() && obj->Is(RE::FormType::AlchemyItem) && inv.first > 0) {
                g_brew.base[obj->GetFormID()] = inv.first;
            }
        }
    }
    g_brewLive = true;
    logger::info("Alchemy totem: brewing at {:08X} ({}, site {:08X}): {}", a_ref->GetFormID(), h.name, h.owner,
        g_brew.bonus ? std::format("camp brews +{}..{} gold, totem {}", Settings::Get().alchemyTotemGoldMin, Settings::Get().alchemyTotemGoldMax,
                           Quota::StatusLine(Quota::Kind::kBrew)) :
        !Settings::Get().alchemyTotem ? "off (bAlchemyTotem=0)" : "no Alchemy totem built here");
}
void BrewTick(RE::PlayerCharacter* a_p, clock::time_point a_now)
{
    static clock::time_point s_at{};
    if (g_brew.reapply) {
        g_brew.reapply = false;
        BrewReapply();
    }
    if (g_brew.guard) {
        g_brew.guard = false;
        BrewGuardInventories();
    }
    // 0.40.0: the crafting menu opened without a session (a lab reached some other way): the furniture you sit in opens one
    auto*      ui = RE::UI::GetSingleton();
    const bool craftOpen = ui && ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME);
    static bool s_tried = false;
    if (!craftOpen) {
        s_tried = false;
    } else if (!g_brew.owner && !s_tried && a_p) {
        s_tried = true;
        if (auto furn = a_p->GetOccupiedFurniture().get()) {
            if (auto* base = furn->GetBaseObject(); base && base->Is(RE::FormType::Furniture)) {
                BrewStart(base->As<RE::TESFurniture>(), furn.get());
            }
        }
    }
    if (g_brew.owner) {
        if (craftOpen) {
            g_brew.menuSeen = true;
        }
        // 0.40.0: was "menu not open 3 s after the activation" (closed every session before you had sat down). Now: closed when the
        // menu closes, or 30 s after the activation if it never opened
        if (!craftOpen && (g_brew.menuSeen || a_now - g_brew.at > 30s)) {
            BrewFlush();
            g_brew.owner = 0;
            g_brew.crafted.clear();
            g_brew.base.clear();
            g_brewLive = false;
        }
    }
    if (a_now < s_at || !a_p) {
        return;
    }
    s_at = a_now + 2s;
    BrewCheckHeld();  // 0.40.1
    // a totem standing at a site is built there; a site with no totem standing or stashed has none
    for (const auto& [id, f] : g_free) {
        if (f.placed && IsTotemPiece(f.piece) && f.spot.owner && !g_brew.built.contains(f.spot.owner)) {
            if (auto* r = Ref(id); r && !r->IsDisabled()) {
                g_brew.built.insert(f.spot.owner);
                logger::info("Alchemy totem: built at site {:08X}; brews there gain {}..{} gold until it is taken down", f.spot.owner, Settings::Get().alchemyTotemGoldMin,
                    Settings::Get().alchemyTotemGoldMax);
            }
        }
    }
    for (auto it = g_brew.built.begin(); it != g_brew.built.end();) {
        if (!TotemAt(*it)) {
            logger::info("Alchemy totem: site {:08X} has no totem standing or packed; its bonus is gone", *it);
            it = g_brew.built.erase(it);
        } else {
            ++it;
        }
    }
}
class BrewSink :
    public RE::BSTEventSink<RE::ItemCrafted::Event>
{
public:
    static BrewSink* Get()
    {
        static BrewSink s;
        return &s;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::ItemCrafted::Event* a_e, RE::BSTEventSource<RE::ItemCrafted::Event>*) override
    {
        if (a_e && a_e->item) {
            if (a_e->item->Is(RE::FormType::AlchemyItem)) {
                const auto id = a_e->item->GetFormID();
                const bool live = g_brewLive.load();
                SKSE::GetTaskInterface()->AddTask([id, live] {
                    ThreeTotems::OnPotionBrewed(1);
                    if (live) {
                        BrewCrafted(id);
                    }
                });
            } else if (a_e->unk09) {
                SKSE::GetTaskInterface()->AddTask([] { ThreeTotems::OnItemEnchanted(1); });
            } else {
                SKSE::GetTaskInterface()->AddTask([] { ThreeTotems::OnItemCraftedOrTempered(1); });
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

// ============================== Garden planters ==============================
struct Plot
{
    RE::FormID item{ 0 };   // the planted ingredient or food (0: empty)
    float      since{ 0 };  // game hours when it was planted or last harvested
    float      need{ 0 };   // 0.47.0: hours it takes to ripen this time (0: fPlanterHours; less on fertilized soil)
};
struct Bed
{
    std::uint8_t              plots{ 1 };
    std::array<Plot, 3>       p{};
    std::array<RE::FormID, 3> vis{};  // the plant references shown on the soil (not saved as state: re-made)
    std::array<float, 3>      visScale{};
    float                     fertUntil{ 0 };  // 0.47.0 (GGMA-196 #2): game hours the Bone Meal lasts (CACO: 30 days)
    std::uint8_t              fertCount{ 0 };  // Bone Meal given while it lasts (CACO's growth factor by count)
    RE::FormID                fertVis{ 0 };    // the bowl of Bone Meal shown on the soil (re-made, not saved)
};
std::map<std::uint64_t, Bed>                    g_beds;   // (owner << 16 | spot) -> what is planted there
std::unordered_map<RE::FormID, RE::FormID>      g_plantOf;  // plantable item -> the flora or tree that shows it
bool                                            g_plantsBuilt{ false };
std::vector<RE::FormID>                         g_visLoaded;  // plant references a loaded game had: removed, then made anew
std::vector<std::function<void()>>              g_gardenActs;
std::mutex                                      g_gardenLineLock;
std::vector<std::string>                        g_gardenLines;  // the Status page (refreshed on the main thread)

std::uint64_t BedKey(std::uint32_t a_owner, std::uint16_t a_spot) { return (static_cast<std::uint64_t>(a_owner) << 16) | a_spot; }
std::uint32_t BedOwner(std::uint64_t a_key) { return static_cast<std::uint32_t>(a_key >> 16); }
std::uint16_t BedSpot(std::uint64_t a_key) { return static_cast<std::uint16_t>(a_key & 0xFFFF); }
const SlotGroup* PlanterGroup()
{
    for (const auto& g : SlotGroups()) {
        if (std::string_view(g.name) == "planters") {
            return &g;
        }
    }
    return nullptr;
}
float PlanterHours() { return Settings::Get().planterHours; }
float HoursNowG()
{
    auto* cal = RE::Calendar::GetSingleton();
    return cal ? cal->GetHoursPassed() : 0.0f;
}
float PlotNeed(const Plot& a_p) { return a_p.need > 0.0f ? a_p.need : PlanterHours(); }
bool PlotRipe(const Plot& a_p) { return a_p.item && HoursNowG() - a_p.since >= PlotNeed(a_p); }
float PlotGrowth(const Plot& a_p) { return a_p.item ? std::clamp((HoursNowG() - a_p.since) / std::max(PlotNeed(a_p), 0.1f), 0.0f, 1.0f) : 0.0f; }
// 0.47.0 CACO's growth factor on fertilized soil by the Bone Meal given (1: 0.95, 2: 0.9 ... 7 and more: 0.65); 1 when none lasts
bool  BedFertile(const Bed& a_b) { return a_b.fertCount > 0 && HoursNowG() < a_b.fertUntil; }
float FertMult(const Bed& a_b) { return BedFertile(a_b) ? 1.0f - 0.05f * static_cast<float>(std::min<int>(a_b.fertCount, 7)) : 1.0f; }
float BedNeed(const Bed& a_b) { return PlanterHours() * FertMult(a_b); }

bool PlantableItem(RE::TESForm* a_f)
{
    if (!a_f) {
        return false;
    }
    if (a_f->Is(RE::FormType::Ingredient)) {
        return true;
    }
    auto* a = a_f->As<RE::AlchemyItem>();
    return a && a->IsFood() && !a->IsPoison();
}
void BuildPlantables()
{
    g_plantsBuilt = true;
    g_plantOf.clear();
    auto* dh = RE::TESDataHandler::GetSingleton();
    if (!dh) {
        return;
    }
    std::unordered_map<RE::FormID, int> score;
    auto consider = [&](RE::TESBoundObject* a_base, RE::TESBoundObject* a_prod, int a_kind) {
        if (!a_base || !a_prod) {
            return;
        }
        auto* model = a_base->As<RE::TESModel>();
        const std::string m = model && model->GetModel() ? model->GetModel() : "";
        if (m.empty()) {
            return;
        }
        std::string lm = m;
        std::ranges::transform(lm, lm.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        // flora that is not a plant: dead animals, fish, eggs and nests, clams, the giants' cheese bowl, effects
        for (const auto* no : { "deadanimal", "effects\\", "critter", "fish", "eggcluster", "eggs", "birdsnest", "chickennest", "clam", "cheese", "skeever", "chaurus" }) {
            if (lm.find(no) != std::string::npos) {
                return;
            }
        }
        const int s = a_kind + (lm.find("planter") != std::string::npos ? 4 : 0) + (lm.find("_byoh") != std::string::npos ? 2 : 0) -
                      (lm.find("hanging") != std::string::npos || lm.find("wall") != std::string::npos || lm.find("ceiling") != std::string::npos ? 3 : 0);
        std::vector<RE::TESForm*> items;
        std::function<void(RE::TESForm*, int)> walk = [&](RE::TESForm* a_f, int a_depth) {
            if (!a_f) {
                return;
            }
            if (PlantableItem(a_f)) {
                items.push_back(a_f);
            } else if (auto* lv = a_f->As<RE::TESLevItem>(); lv && a_depth < 2) {
                for (std::uint32_t i = 0; i < lv->numEntries; ++i) {
                    walk(lv->entries[i].form, a_depth + 1);
                }
            }
        };
        walk(a_prod, 0);
        for (auto* it : items) {
            const auto id = it->GetFormID();
            const auto sc = score.find(id);
            if (sc == score.end() || s > sc->second) {
                score[id] = s;
                g_plantOf[id] = a_base->GetFormID();
            }
        }
    };
    for (auto* fl : dh->GetFormArray<RE::TESFlora>()) {
        if (fl) {
            consider(fl, fl->produceItem, 1);
        }
    }
    for (auto* tr : dh->GetFormArray<RE::TESObjectTREE>()) {
        if (tr) {
            consider(tr, tr->produceItem, 0);
        }
    }
    logger::info("Garden: {} plantable ingredients and foods (from the flora and trees of the load order)", g_plantOf.size());
}
bool IsPlantable(RE::FormID a_item)
{
    if (!g_plantsBuilt) {
        BuildPlantables();
    }
    return g_plantOf.contains(a_item);
}
// where a planted plot sits on its planter, in the planter's model space (soil height and plot centre), and how big a plant may be
struct PlotFrame
{
    float x, y, z, r, h;
};
PlotFrame PlotAt(bool a_large, int a_k)
{
    if (a_large) {
        return PlotFrame{ -66.0f + 66.0f * static_cast<float>(a_k), 0.0f, 39.9f, 34.0f, 72.0f };  // the greenhouse planter's soil: 198 x 56 at 39.9
    }
    return PlotFrame{ 0.0f, 0.0f, 74.6f, 30.0f, 64.0f };  // the Solitude planter's soil: 40 x 40 at 74.6 (x 0.75 on the ref)
}
// the planter standing at a bed's spot (nullptr: packed up, taken down, not loaded)
RE::TESObjectREFR* BedPlanter(std::uint64_t a_key, std::uint16_t* a_piece = nullptr)
{
    const auto* g = PlanterGroup();
    if (!g || BedSpot(a_key) >= g->spots.size()) {
        return nullptr;
    }
    const auto occ = SlotOccupants(*g, BedOwner(a_key));
    const auto id = occ[BedSpot(a_key)];
    const auto it = id ? g_free.find(id) : g_free.end();
    if (it == g_free.end() || !IsPlanterPiece(it->second.piece)) {
        return nullptr;
    }
    if (a_piece) {
        *a_piece = it->second.piece;
    }
    auto* r = Ref(id);
    return r && !r->IsDisabled() ? r : nullptr;
}
// the bed a planter reference stands for (false: not a planter in a spot)
bool BedOf(RE::FormID a_ref, std::uint64_t& a_key, std::uint16_t& a_piece)
{
    const auto it = g_free.find(a_ref);
    const auto* g = PlanterGroup();
    if (it == g_free.end() || !g || !it->second.placed || !IsPlanterPiece(it->second.piece)) {
        return false;
    }
    const auto occ = SlotOccupants(*g, it->second.spot.owner);
    for (std::size_t k = 0; k < occ.size(); ++k) {
        if (occ[k] == a_ref) {
            a_key = BedKey(it->second.spot.owner, static_cast<std::uint16_t>(k));
            a_piece = it->second.piece;
            return true;
        }
    }
    return false;
}
void DropVisual(RE::FormID& a_id)
{
    if (auto* r = Ref(a_id)) {
        r->Disable();
        r->SetDelete(true);
    }
    a_id = 0;
}
void DropVisuals(Bed& a_b)
{
    for (auto& v : a_b.vis) {
        DropVisual(v);
    }
    DropVisual(a_b.fertVis);
    a_b.visScale = {};
}
// 0.47.0: a bowl of Bone Meal stands on fertilized soil while it lasts (the vanilla Bone Meal, held still and not takeable)
void SyncFertVisual(RE::TESObjectREFR* a_planter, bool a_large, Bed& a_b)
{
    auto* base = BedFertile(a_b) ? RE::TESForm::LookupByID<RE::TESBoundObject>(kBoneMeal) : nullptr;
    auto* r = Ref(a_b.fertVis);
    if (!base) {
        DropVisual(a_b.fertVis);
        return;
    }
    const float ps = a_planter->GetScale();
    const auto  pos = a_planter->GetPosition();
    const float yaw = a_planter->GetAngleZ();
    const auto  pf = PlotAt(a_large, 0);
    const float lx = a_large ? 92.0f : 13.0f, ly = a_large ? 18.0f : 13.0f;  // a corner of the soil, clear of the plants
    float       wx = 0.0f, wy = 0.0f;
    ToWorld(yaw, lx * ps, ly * ps, wx, wy);
    const RE::NiPoint3 want{ pos.x + wx, pos.y + wy, pos.z + pf.z * ps + 1.0f };
    if (!r) {
        auto made = a_planter->PlaceObjectAtMe(base, true);
        r = made.get();
        if (!r) {
            return;
        }
        a_b.fertVis = r->GetFormID();
        r->SetActivationBlocked(true);
        r->SetPosition(want);
        r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, yaw });
        Sync3D(r);
        logger::info("Garden: Bone Meal shown on the soil of {:08X}", a_planter->GetFormID());
    } else if (std::hypot(r->GetPosition().x - want.x, r->GetPosition().y - want.y) > 2.0f || std::abs(r->GetPosition().z - want.z) > 3.0f) {
        r->SetPosition(want);
        Sync3D(r);
    }
    if (r->Is3DLoaded()) {
        r->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);  // it must not roll off the planter
    }
}
// the plants on one planter: made, moved, grown, or removed to match what is planted
void SyncBedVisuals(std::uint64_t a_key, Bed& a_b)
{
    std::uint16_t piece = kFormPiece;
    auto*         planter = BedPlanter(a_key, &piece);
    if (!planter) {
        DropVisuals(a_b);  // packed up or taken down: the plants go with it (the plots are kept)
        return;
    }
    if (!planter->Is3DLoaded()) {
        return;
    }
    const bool  large = PlotsOf(piece) == 3;
    const float ps = planter->GetScale();
    const auto  pos = planter->GetPosition();
    const float yaw = planter->GetAngleZ();
    SyncFertVisual(planter, large, a_b);
    for (int k = 0; k < 3; ++k) {
        const auto& plot = a_b.p[k];
        auto*       base = plot.item && k < a_b.plots && g_plantOf.contains(plot.item) ? RE::TESForm::LookupByID<RE::TESBoundObject>(g_plantOf[plot.item]) : nullptr;
        auto*       r = Ref(a_b.vis[k]);
        if (!base) {
            DropVisual(a_b.vis[k]);
            continue;
        }
        if (r && r->GetBaseObject() != base) {
            DropVisual(a_b.vis[k]);
            r = nullptr;
        }
        const auto  pf = PlotAt(large, k);
        const auto& bd = base->boundData;
        const float wide = std::max({ std::abs(static_cast<float>(bd.boundMin.x)), std::abs(static_cast<float>(bd.boundMax.x)), std::abs(static_cast<float>(bd.boundMin.y)),
                                        std::abs(static_cast<float>(bd.boundMax.y)), 1.0f });
        // a plant stands on its origin (roots a little below it); a hanging one (a garlic braid, elves ear) hangs from it: that one is
        // lifted so its bottom rests on the soil
        const float lo = static_cast<float>(bd.boundMin.z), hi = static_cast<float>(bd.boundMax.z);
        const bool  hangs = -lo > 0.5f * std::max(hi - lo, 1.0f);
        const float tall = std::max(hangs ? hi - lo : hi, 1.0f);
        const float fit = std::min({ 1.0f, pf.r * ps / wide, pf.h * ps / tall });
        const float scale = std::max(0.05f, fit * (0.35f + 0.65f * PlotGrowth(plot)));
        float       wx = 0.0f, wy = 0.0f;
        ToWorld(yaw, pf.x * ps, pf.y * ps, wx, wy);
        const RE::NiPoint3 want{ pos.x + wx, pos.y + wy, pos.z + pf.z * ps + (hangs ? -lo * scale : 0.0f) };
        if (!r) {
            auto made = planter->PlaceObjectAtMe(base, true);
            r = made.get();
            if (!r) {
                continue;
            }
            a_b.vis[k] = r->GetFormID();
            r->SetActivationBlocked(true);  // using the plant tends the planter (Garden activate sink), it is never harvested by the game
            r->SetPosition(want);
            r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, yaw + 1.3f * static_cast<float>(k) });
            r->SetScale(scale);
            a_b.visScale[k] = scale;
            Sync3D(r);
            logger::info("Garden: plot {} of {:08X} shows {:08X} ({}) at scale {:.2f}", k + 1, planter->GetFormID(), base->GetFormID(), base->GetName(), scale);
            continue;
        }
        const auto at = r->GetPosition();
        bool       moved = false;
        if (std::hypot(at.x - want.x, at.y - want.y) > 2.0f || std::abs(at.z - want.z) > 2.0f) {
            r->SetPosition(want);
            moved = true;
        }
        if (std::abs(a_b.visScale[k] - scale) > 0.03f) {
            r->SetScale(scale);
            a_b.visScale[k] = scale;
            moved = true;
        }
        if (moved) {
            Sync3D(r);
        }
    }
}
std::string ItemName(RE::FormID a_id)
{
    auto* f = RE::TESForm::LookupByID(a_id);
    return f && f->GetName() && *f->GetName() ? f->GetName() : std::format("{:08X}", a_id);
}
std::string PlotLine(const Plot& a_p, int a_k)
{
    if (!a_p.item) {
        return std::format("Plot {}: empty", a_k + 1);
    }
    if (PlotRipe(a_p)) {
        return std::format("Plot {}: {}, ready to harvest ({})", a_k + 1, ItemName(a_p.item), Settings::Get().planterYield);
    }
    const float left = PlotNeed(a_p) - (HoursNowG() - a_p.since);
    return std::format("Plot {}: {}, about {:.0f} hour{} to go", a_k + 1, ItemName(a_p.item), std::max(left, 1.0f), left > 1.5f ? "s" : "");
}
// give back what is planted (and a ripe yield) and clear the bed; returns the text of what came back
std::string EmptyBed(Bed& a_b, bool a_withYield)
{
    auto*       p = RE::PlayerCharacter::GetSingleton();
    std::string out;
    for (int k = 0; k < 3; ++k) {
        auto& plot = a_b.p[k];
        if (!plot.item) {
            continue;
        }
        auto*      obj = RE::TESForm::LookupByID<RE::TESBoundObject>(plot.item);
        const auto n = 1 + (a_withYield && PlotRipe(plot) ? Settings::Get().planterYield : 0);
        if (p && obj) {
            p->AddObjectToContainer(obj, nullptr, n, nullptr);
            out += std::format("{}{} {}", out.empty() ? "" : ", ", n, obj->GetName());
        }
        plot = {};
    }
    DropVisuals(a_b);
    return out;
}
void GardenChoice(std::uint8_t a_button)
{
    if (a_button < g_gardenActs.size()) {
        auto fn = g_gardenActs[a_button];
        SKSE::GetTaskInterface()->AddTask([fn] { fn(); });
    }
}
bool GardenButtons(const std::string& a_title, const std::vector<std::pair<std::string, std::function<void()>>>& a_b)
{
    g_gardenActs.clear();
    std::vector<std::string> l;
    for (const auto& [label, fn] : a_b) {
        l.push_back(label);
        g_gardenActs.push_back(fn);
    }
    auto b = [&](std::size_t i) { return l[i].c_str(); };
    switch (l.size()) {
    case 1: return RE::MessageBoxMenu::Create(a_title.c_str(), GardenChoice, 0, 4, 10, b(0));
    case 2: return RE::MessageBoxMenu::Create(a_title.c_str(), GardenChoice, 0, 4, 10, b(0), b(1));
    case 3: return RE::MessageBoxMenu::Create(a_title.c_str(), GardenChoice, 0, 4, 10, b(0), b(1), b(2));
    case 4: return RE::MessageBoxMenu::Create(a_title.c_str(), GardenChoice, 0, 4, 10, b(0), b(1), b(2), b(3));
    case 5: return RE::MessageBoxMenu::Create(a_title.c_str(), GardenChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4));
    default: return RE::MessageBoxMenu::Create(a_title.c_str(), GardenChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4), b(5));
    }
}
// plantable things in your pack, by name
std::vector<std::pair<RE::TESBoundObject*, std::int32_t>> PlantablesHeld()
{
    std::vector<std::pair<RE::TESBoundObject*, std::int32_t>> out;
    auto*                                                     p = RE::PlayerCharacter::GetSingleton();
    if (!p) {
        return out;
    }
    if (!g_plantsBuilt) {
        BuildPlantables();
    }
    auto inv = p->GetInventory([](RE::TESBoundObject& a_o) { return g_plantOf.contains(a_o.GetFormID()); });
    for (auto& [obj, data] : inv) {
        if (data.first > 0 && !(data.second && data.second->IsQuestObject())) {
            out.emplace_back(obj, data.first);
        }
    }
    std::ranges::sort(out, [](const auto& a, const auto& b) { return std::string_view(a.first->GetName()) < std::string_view(b.first->GetName()); });
    return out;
}
void OpenPlanter(std::uint64_t a_key);
// 0.47.0 (GGMA-196 #2): the soil works as CACO's soil plots. Activating it (nothing ripe) asks "What would you like to do?":
// Do nothing / Plant crop (a list of the plantable things you carry; each pick says "Item planted.", shows the plant, and the list
// stays open while a row is empty) or Clear planter (what is planted comes back) / Fertilize soil (a list of the Bone Meal you
// carry: "Soil fertilized.", a bowl of Bone Meal on the soil; crops ripen faster for 30 days, more for each more given, as CACO's
// factor). The mechanics are mirrored in this plugin; nothing of CACO's is used or needed. CACO opens its lists in the Gift menu
// (a hidden container); here they are message box pages.
void PlantMenu(std::uint64_t a_key, std::size_t a_page)
{
    auto it = g_beds.find(a_key);
    if (it == g_beds.end()) {
        return;
    }
    auto& b = it->second;
    int   k = -1;
    for (int i = 0; i < b.plots && k < 0; ++i) {
        if (!b.p[i].item) {
            k = i;
        }
    }
    if (k < 0) {
        return;  // every row planted: the list closes
    }
    const auto held = PlantablesHeld();
    if (held.empty()) {
        Notify("You have nothing to plant.");
        return;
    }
    constexpr std::size_t kPer = 4;
    const std::size_t     pages = (held.size() + kPer - 1) / kPer;
    const std::size_t     page = a_page % pages;
    std::vector<std::pair<std::string, std::function<void()>>> btn;
    for (std::size_t i = page * kPer; i < std::min(held.size(), (page + 1) * kPer); ++i) {
        auto*      obj = held[i].first;
        const auto id = obj->GetFormID();
        btn.emplace_back(std::format("{} ({})", obj->GetName(), held[i].second), [a_key, id, k, page] {
            auto* p = RE::PlayerCharacter::GetSingleton();
            auto* o = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
            auto  bt = g_beds.find(a_key);
            if (!p || !o || bt == g_beds.end() || bt->second.p[k].item || p->GetItemCount(o) <= 0) {
                return;
            }
            p->RemoveItem(o, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            bt->second.p[k] = Plot{ id, HoursNowG(), BedNeed(bt->second) };
            Sounds::Play(Sounds::Cue::Place);
            Notify("Item planted.");
            logger::info("Garden: {} planted in row {} of bed {:08X}/{} at hour {:.1f} (ripe in {:.1f} h{})", o->GetName(), k + 1, BedOwner(a_key), BedSpot(a_key),
                bt->second.p[k].since, bt->second.p[k].need, BedFertile(bt->second) ? ", fertilized" : "");
            SyncBedVisuals(a_key, bt->second);
            PlantMenu(a_key, page);  // the list stays open while a row is empty
        });
    }
    if (pages > 1) {
        btn.emplace_back(std::format("More ({}/{})", page + 1, pages), [a_key, page] { PlantMenu(a_key, page + 1); });
    }
    btn.emplace_back("Done", [] {});
    GardenButtons("Plant crop", btn);
}
// 0.48.0 (GGMA-197 #1): "Plant crop" opens the soil as a container, as CACO's soil plots do: a container named "Soil" (Hearthward.esp
// HW_Soil) is laid under the planter and holds, while it is open, the seeds and ingredients you carry that can be planted (moved from
// your pack, quest items excepted). Each one you take from it is planted in the next empty row ("Item planted."); once every row is
// planted the window closes. Closing it puts everything left in the soil back in your pack and the container goes.
struct SoilPick
{
    RE::FormID                chest{ 0 };
    std::uint64_t             key{ 0 };
    bool                      open{ false };   // the container menu was seen open
    clock::time_point         at{};
    std::int32_t              planted{ 0 };
};
SoilPick g_soil;
std::int32_t BedEmptyRow(const Bed& a_b)
{
    for (int i = 0; i < a_b.plots; ++i) {
        if (!a_b.p[i].item) {
            return i;
        }
    }
    return -1;
}
void SoilClose(const char* a_why)
{
    if (!g_soil.chest) {
        return;
    }
    auto* r = Ref(g_soil.chest);
    auto* p = RE::PlayerCharacter::GetSingleton();
    std::int32_t back = 0;
    if (r && p) {
        auto inv = r->GetInventory();
        for (auto& [obj, data] : inv) {
            auto& [count, entry] = data;
            if (count <= 0 || !obj) {
                continue;
            }
            std::int32_t left = count;
            if (entry && entry->extraLists) {
                std::vector<RE::ExtraDataList*> lists(entry->extraLists->begin(), entry->extraLists->end());
                for (auto* xl : lists) {
                    const auto k = xl ? std::min(xl->GetCount(), left) : 0;
                    if (k > 0) {
                        r->RemoveItem(obj, k, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, p);
                        left -= k, back += k;
                    }
                }
            }
            if (left > 0) {
                r->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, p);
                back += left;
            }
        }
        r->Disable();
        r->SetDelete(true);
    }
    logger::info("Garden: soil picker closed ({}): {} planted, {} item(s) back in the pack", a_why, g_soil.planted, back);
    g_soil = {};
}
void SoilPicker(std::uint64_t a_key)
{
    auto it = g_beds.find(a_key);
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (it == g_beds.end() || !p) {
        return;
    }
    if (BedEmptyRow(it->second) < 0) {
        Notify("Every row of this planter is planted.");
        return;
    }
    if (g_soil.chest) {
        SoilClose("a new one opened");
    }
    const auto held = PlantablesHeld();
    if (held.empty()) {
        Notify("You have nothing to plant.");
        return;
    }
    auto* base = AsBound(HWForm(kSoilCont));
    if (!base) {
        logger::warn("Garden: HW_Soil (CONT {:03X}) is missing from Hearthward.esp; the plant list opens instead", kSoilCont);
        PlantMenu(a_key, 0);
        return;
    }
    auto at = p->GetPosition();
    if (auto* pl = BedPlanter(a_key)) {
        at = pl->GetPosition();
    }
    auto ref = p->PlaceObjectAtMe(base, false);
    if (!ref) {
        PlantMenu(a_key, 0);
        return;
    }
    at.z -= 400.0f;  // out of sight under the planter
    ref->SetPosition(at);
    g_soil = { ref->GetFormID(), a_key, false, clock::now(), 0 };
    std::int32_t moved = 0;
    auto inv = p->GetInventory([](RE::TESBoundObject& a_o) { return g_plantOf.contains(a_o.GetFormID()); });
    for (auto& [obj, data] : inv) {
        auto& [count, entry] = data;
        if (count <= 0 || !entry || entry->IsQuestObject()) {
            continue;
        }
        std::int32_t left = count;
        if (entry->extraLists) {
            std::vector<RE::ExtraDataList*> lists(entry->extraLists->begin(), entry->extraLists->end());
            for (auto* xl : lists) {
                const auto k = xl ? std::min(xl->GetCount(), left) : 0;
                if (k > 0) {
                    p->RemoveItem(obj, k, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, ref.get());
                    left -= k, moved += k;
                }
            }
        }
        if (left > 0) {
            p->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, ref.get());
            moved += left;
        }
    }
    logger::info("Garden: soil picker {:08X} for bed {:08X}/{}: {} plantable item(s) of {} kind(s) laid out", ref->GetFormID(), BedOwner(a_key), BedSpot(a_key), moved, inv.size());
    const auto id = ref->GetFormID();
    SKSE::GetTaskInterface()->AddTask([id] {
        auto* r = Ref(id);
        auto* pc = RE::PlayerCharacter::GetSingleton();
        if (r && pc && g_soil.chest == id) {
            r->ActivateRef(pc, 0, nullptr, 1, false);
            Notify("Take what you want to plant: one per row.");
        }
    });
}
// an item taken out of the soil: planted in the next empty row
void SoilTaken(RE::FormID a_item, std::int32_t a_count)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* o = RE::TESForm::LookupByID<RE::TESBoundObject>(a_item);
    auto  bt = g_beds.find(g_soil.key);
    if (!p || !o || bt == g_beds.end() || !g_plantOf.contains(a_item)) {
        return;
    }
    for (std::int32_t n = 0; n < a_count; ++n) {
        const auto k = BedEmptyRow(bt->second);
        if (k < 0 || p->GetItemCount(o) <= 0) {
            break;
        }
        p->RemoveItem(o, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        bt->second.p[k] = Plot{ a_item, HoursNowG(), BedNeed(bt->second) };
        ++g_soil.planted;
        Sounds::Play(Sounds::Cue::Place);
        Notify("Item planted.");
        logger::info("Garden: {} planted in row {} of bed {:08X}/{} from the soil (ripe in {:.1f} h{})", o->GetName(), k + 1, BedOwner(g_soil.key), BedSpot(g_soil.key),
            bt->second.p[k].need, BedFertile(bt->second) ? ", fertilized" : "");
    }
    SyncBedVisuals(g_soil.key, bt->second);
    if (BedEmptyRow(bt->second) < 0) {
        Notify("Every row is planted.");
        if (auto* q = RE::UIMessageQueue::GetSingleton()) {
            q->AddMessage(RE::ContainerMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
        }
    }
}
class SoilSink :
    public RE::BSTEventSink<RE::TESContainerChangedEvent>,
    public RE::BSTEventSink<RE::MenuOpenCloseEvent>
{
public:
    static SoilSink* Get()
    {
        static SoilSink s;
        return &s;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
    {
        const auto chest = g_soil.chest;
        if (a_e && chest && a_e->oldContainer == chest && a_e->newContainer == 0x14 && a_e->itemCount > 0) {
            const auto item = a_e->baseObj;
            const auto n = a_e->itemCount;
            SKSE::GetTaskInterface()->AddTask([item, n, chest] {
                if (g_soil.chest == chest) {
                    SoilTaken(item, n);
                }
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (!a_e || !g_soil.chest || a_e->menuName != RE::ContainerMenu::MENU_NAME) {
            return RE::BSEventNotifyControl::kContinue;
        }
        if (a_e->opening) {
            g_soil.open = true;
        } else {
            const auto chest = g_soil.chest;
            SKSE::GetTaskInterface()->AddTask([chest] {
                if (g_soil.chest == chest) {
                    SoilClose("the window closed");
                }
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
// a soil container that never opened (or a load in between): its items back after 10 s
void SoilTick(clock::time_point a_now)
{
    if (g_soil.chest && !g_soil.open && a_now - g_soil.at > 10s) {
        SoilClose("its window never opened");
    }
}
void FertilizeMenu(std::uint64_t a_key)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* meal = RE::TESForm::LookupByID<RE::TESBoundObject>(kBoneMeal);
    const auto n = p && meal ? p->GetItemCount(meal) : 0;
    if (n <= 0) {
        Notify("You have no Bone Meal to fertilize the soil with.");
        return;
    }
    std::vector<std::pair<std::string, std::function<void()>>> btn;
    btn.emplace_back(std::format("{} ({})", meal->GetName(), n), [a_key] {
        auto* p = RE::PlayerCharacter::GetSingleton();
        auto* meal = RE::TESForm::LookupByID<RE::TESBoundObject>(kBoneMeal);
        auto  bt = g_beds.find(a_key);
        if (!p || !meal || bt == g_beds.end() || p->GetItemCount(meal) <= 0) {
            return;
        }
        p->RemoveItem(meal, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        auto& b = bt->second;
        b.fertCount = BedFertile(b) ? static_cast<std::uint8_t>(std::min<int>(b.fertCount + 1, 7)) : 1;
        b.fertUntil = HoursNowG() + kFertDays * 24.0f;
        for (int i = 0; i < b.plots; ++i) {  // what grows now ripens by the new factor too (never later than it would have)
            if (b.p[i].item) {
                b.p[i].need = std::min(PlotNeed(b.p[i]), BedNeed(b));
            }
        }
        Sounds::Play(Sounds::Cue::Place);
        Notify("Soil fertilized.");
        logger::info("Garden: bed {:08X}/{} fertilized (Bone Meal x{} while it lasts, growth x{:.2f}, until hour {:.0f})", BedOwner(a_key), BedSpot(a_key), b.fertCount, FertMult(b),
            b.fertUntil);
        SyncBedVisuals(a_key, b);
    });
    btn.emplace_back("Done", [] {});
    GardenButtons("Fertilize soil", btn);
}
void OpenPlanter(std::uint64_t a_key)
{
    auto it = g_beds.find(a_key);
    if (it == g_beds.end()) {
        return;
    }
    auto& b = it->second;
    bool  empty = false, planted = false;
    for (int k = 0; k < b.plots; ++k) {
        empty = empty || !b.p[k].item;
        planted = planted || b.p[k].item;
    }
    std::vector<std::pair<std::string, std::function<void()>>> btn;
    btn.emplace_back("Do nothing", [] {});
    if (empty) {
        btn.emplace_back("Plant crop", [a_key] { SoilPicker(a_key); });  // 0.48.0 (GGMA-197 #1): the soil opens as a container
    }
    if (planted) {
        btn.emplace_back("Clear planter", [a_key] {
            auto bt = g_beds.find(a_key);
            if (bt == g_beds.end()) {
                return;
            }
            const auto back = EmptyBed(bt->second, true);
            SyncBedVisuals(a_key, bt->second);  // (the Bone Meal stays while it lasts)
            Notify(back.empty() ? std::string("The planter is clear.") : std::format("You clear the planter. Back in your pack: {}.", back));
            logger::info("Garden: bed {:08X}/{} cleared by hand: {}", BedOwner(a_key), BedSpot(a_key), back.empty() ? "nothing" : back);
        });
    }
    btn.emplace_back("Fertilize soil", [a_key] { FertilizeMenu(a_key); });
    GardenButtons("What would you like to do?", btn);
}
// activate: harvest what is ripe, else the planter's menu
void UsePlanter(RE::FormID a_ref)
{
    std::uint64_t key = 0;
    std::uint16_t piece = kFormPiece;
    if (!BedOf(a_ref, key, piece)) {
        Notify("This planter grows things once it stands in its spot at your camp or base.");
        return;
    }
    auto& b = g_beds[key];
    const auto plots = static_cast<std::uint8_t>(PlotsOf(piece));
    if (b.plots != plots) {
        for (int k = plots; k < 3; ++k) {  // a smaller planter in a bed that had more (an old save): the rest comes back
            if (b.p[k].item) {
                if (auto* o = RE::TESForm::LookupByID<RE::TESBoundObject>(b.p[k].item); o && RE::PlayerCharacter::GetSingleton()) {
                    RE::PlayerCharacter::GetSingleton()->AddObjectToContainer(o, nullptr, 1, nullptr);
                }
                b.p[k] = {};
            }
        }
        b.plots = plots;
    }
    auto*        p = RE::PlayerCharacter::GetSingleton();
    std::map<RE::FormID, std::int32_t> got;
    for (int k = 0; k < b.plots; ++k) {
        if (PlotRipe(b.p[k])) {
            got[b.p[k].item] += Settings::Get().planterYield;
            b.p[k].since = HoursNowG();  // grows again from the same plant
            b.p[k].need = BedNeed(b);
        }
    }
    if (!got.empty() && p) {
        std::string text;
        for (const auto& [id, n] : got) {
            if (auto* o = RE::TESForm::LookupByID<RE::TESBoundObject>(id)) {
                p->AddObjectToContainer(o, nullptr, n, nullptr);
                text += std::format("{}{} {}", text.empty() ? "" : ", ", n, o->GetName());
            }
        }
        std::int32_t harvestedTotal = 0;
        for (const auto& [id, n] : got) harvestedTotal += n;
        ThreeTotems::OnIngredientHarvested(std::max(1, harvestedTotal));
        Sounds::Play(Sounds::Cue::Craft);
        Notify(std::format("You harvest {}. It grows again: next harvest in about {:.0f} hours.", text, BedNeed(b)));
        logger::info("Garden: harvested {} from bed {:08X}/{}", text, BedOwner(key), BedSpot(key));
        SyncBedVisuals(key, b);
        return;
    }
    OpenPlanter(key);
}
// the reference you used: a planter, or one of the plants on a planter
RE::FormID PlanterFor(RE::FormID a_ref)
{
    if (const auto it = g_free.find(a_ref); it != g_free.end() && IsPlanterPiece(it->second.piece)) {
        return a_ref;
    }
    for (auto& [key, b] : g_beds) {
        if (std::ranges::find(b.vis, a_ref) != b.vis.end()) {
            auto* r = BedPlanter(key);
            return r ? r->GetFormID() : 0;
        }
    }
    return 0;
}
class GardenSink : public RE::BSTEventSink<RE::TESActivateEvent>
{
public:
    static GardenSink* Get()
    {
        static GardenSink s;
        return &s;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_e, RE::BSTEventSource<RE::TESActivateEvent>*) override
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!a_e || !a_e->objectActivated || !player || a_e->actionRef.get() != player) {
            return RE::BSEventNotifyControl::kContinue;
        }
        auto* base = a_e->objectActivated->GetBaseObject();
        if (!base) {
            return RE::BSEventNotifyControl::kContinue;
        }
        const auto t = base->GetFormType();
        if (t != RE::FormType::Activator && t != RE::FormType::Flora && t != RE::FormType::Tree) {
            return RE::BSEventNotifyControl::kContinue;
        }
        const auto id = a_e->objectActivated->GetFormID();
        SKSE::GetTaskInterface()->AddTask([id] {
            if (const auto planter = PlanterFor(id)) {
                UsePlanter(planter);
            }
        });
        return RE::BSEventNotifyControl::kContinue;
    }
};
// a piece is being taken down at the bench (or swapped out): a planter gives back its plants, a totem ends its bonus
void PieceTakenDown(RE::FormID a_ref, std::uint16_t a_piece, std::uint32_t a_owner, std::uint16_t a_group, std::uint16_t a_spot)
{
    (void)a_ref;
    if (IsTotemPiece(a_piece) && a_owner && g_brew.built.erase(a_owner)) {
        Notify("The Alchemy totem is taken down: brews here are worth their usual value again.");
        logger::info("Alchemy totem: taken down at site {:08X}; its bonus is gone", a_owner);
    }
    const auto* g = PlanterGroup();
    if (IsPlanterPiece(a_piece) && g && a_group == GroupIndex(g)) {
        const auto key = BedKey(a_owner, a_spot);
        if (auto it = g_beds.find(key); it != g_beds.end()) {
            const auto back = EmptyBed(it->second, true);
            g_beds.erase(it);
            if (!back.empty()) {
                Notify(std::format("What grew in the planter is in your pack: {}.", back));
            }
            logger::info("Garden: planter at {:08X}/{} taken down; back: {}", a_owner, a_spot, back.empty() ? "nothing" : back);
        }
    }
}
void GardenStatusRefresh()
{
    std::vector<std::string> l;
    for (const auto& [key, b] : g_beds) {
        bool any = false;
        for (int k = 0; k < b.plots; ++k) {
            any = any || b.p[k].item;
        }
        if (!any) {
            continue;
        }
        std::string s = std::format("{} {} (spot {}{}):", b.plots > 1 ? "Large garden planter" : "Garden planter", BedOwner(key) == OwnerId('C', "4") ? "at your camp" : "at your base",
            BedSpot(key) + 1, BedPlanter(key) ? "" : ", packed up");
        for (int k = 0; k < b.plots; ++k) {
            s += " " + PlotLine(b.p[k], k) + ".";
        }
        l.push_back(s);
    }
    for (const auto o : g_brew.built) {
        l.push_back(std::format("Alchemy totem built {}: potions and poisons brewed at its alchemy lab gain {}-{} gold and as much Alchemy experience{}.",
            o == OwnerId('C', "4") ? "at your camp" : "at your base", Settings::Get().alchemyTotemGoldMin, Settings::Get().alchemyTotemGoldMax,
            Settings::Get().alchemyTotem ? "" : " (off: bAlchemyTotem=0)"));
    }
    l.push_back(std::format("Alchemy totem boosts: {} ({} per {:.0f} real minutes).", Quota::StatusLine(Quota::Kind::kBrew), Settings::Get().alchemyTotemPotions,
        Settings::Get().alchemyTotemCooldownMinutes));
    if (g_brew.brewed) {
        l.push_back(std::format("Camp brews made: {} ({} worth more).", g_brew.brewed, g_brew.swapped));
    }
    std::scoped_lock lk(g_gardenLineLock);
    g_gardenLines = std::move(l);
}
void GardenTick(RE::PlayerCharacter* a_p, clock::time_point a_now)
{
    static clock::time_point s_at{};
    if (a_now < s_at || !a_p) {
        return;
    }
    SoilTick(a_now);
    s_at = a_now + 2s;
    if (!g_visLoaded.empty()) {  // the plants a loaded game had are made anew (the plots are what counts)
        for (auto& id : g_visLoaded) {
            DropVisual(id);
        }
        g_visLoaded.clear();
    }
    if (!g_beds.empty() && !g_plantsBuilt) {
        BuildPlantables();
    }
    for (auto& [key, b] : g_beds) {
        SyncBedVisuals(key, b);
    }
    GardenStatusRefresh();
}
void GardenInstall()
{
    if (auto* src = RE::ItemCrafted::GetEventSource()) {
        src->AddEventSink<RE::ItemCrafted::Event>(BrewSink::Get());
    }
    if (auto* h = RE::ScriptEventSourceHolder::GetSingleton()) {
        h->AddEventSink<RE::TESActivateEvent>(GardenSink::Get());
        h->AddEventSink<RE::TESContainerChangedEvent>(SoilSink::Get());  // 0.48.0 the soil picker
    }
    if (auto* ui = RE::UI::GetSingleton()) {
        ui->AddEventSink<RE::MenuOpenCloseEvent>(SoilSink::Get());
    }
    logger::info("Garden: Alchemy totem {} (camp brews +{}..{} gold, {} per {:.0f} real minutes, XP x{:.2f}), planters (a yield of {} every {:.0f} game hours)",
        Settings::Get().alchemyTotem ? "on" : "off (bAlchemyTotem=0)", Settings::Get().alchemyTotemGoldMin, Settings::Get().alchemyTotemGoldMax,
        Settings::Get().alchemyTotemPotions, Settings::Get().alchemyTotemCooldownMinutes, Settings::Get().alchemyTotemXPMult, Settings::Get().planterYield,
        Settings::Get().planterHours);
}
// ---- co-save HWN1 (planted plots) and HWX1 (Alchemy totems, camp-brew names) ----
void GardenSave(SKSE::SerializationInterface* a_intfc)
{
    if (a_intfc->OpenRecord(kGardenRecord, kGardenVersion)) {
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_beds.size()));
        for (const auto& [key, b] : g_beds) {
            a_intfc->WriteRecordData(key);
            a_intfc->WriteRecordData(b.plots);
            for (int k = 0; k < 3; ++k) {
                a_intfc->WriteRecordData(b.p[k].item);
                a_intfc->WriteRecordData(b.p[k].since);
                a_intfc->WriteRecordData(b.vis[k]);
                a_intfc->WriteRecordData(b.p[k].need);  // v2
            }
            a_intfc->WriteRecordData(b.fertUntil);  // v2
            a_intfc->WriteRecordData(b.fertCount);
            a_intfc->WriteRecordData(b.fertVis);
        }
        logger::info("Co-save: HWN1 v{}: {} planter bed(s)", kGardenVersion, g_beds.size());
    }
    if (a_intfc->OpenRecord(kBrewRecord, kBrewVersion)) {
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_brew.built.size()));
        for (const auto o : g_brew.built) {
            a_intfc->WriteRecordData(o);
        }
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_brew.names.size()));
        for (const auto& [id, name] : g_brew.names) {
            a_intfc->WriteRecordData(id);
            const auto n = static_cast<std::uint16_t>(std::min<std::size_t>(name.size(), 255));
            a_intfc->WriteRecordData(n);
            a_intfc->WriteRecordData(name.data(), n);
        }
        a_intfc->WriteRecordData(g_brew.brewed);
        a_intfc->WriteRecordData(g_brew.swapped);
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_brew.gold.size()));  // v2
        for (const auto& [id, g] : g_brew.gold) {
            a_intfc->WriteRecordData(id);
            a_intfc->WriteRecordData(g);
        }
        logger::info("Co-save: HWX1 v{}: Alchemy totem built at {} site(s), {} camp brew(s) named, {} with gold, {} held, {} brewed / {} worth more", kBrewVersion, g_brew.built.size(),
            g_brew.names.size(), g_brew.gold.size(), g_brew.held.size(), g_brew.brewed, g_brew.swapped);
    }
}
bool GardenLoad(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
{
    if (a_version < 1 || a_version > kGardenVersion) {
        return false;
    }
    std::uint32_t n = 0;
    a_intfc->ReadRecordData(n);
    for (std::uint32_t i = 0; i < n && i < 4096; ++i) {
        std::uint64_t key = 0;
        Bed           b;
        a_intfc->ReadRecordData(key);
        a_intfc->ReadRecordData(b.plots);
        b.plots = static_cast<std::uint8_t>(std::clamp<int>(b.plots, 1, 3));
        for (int k = 0; k < 3; ++k) {
            RE::FormID item = 0, vis = 0;
            float      since = 0, need = 0;
            a_intfc->ReadRecordData(item);
            a_intfc->ReadRecordData(since);
            a_intfc->ReadRecordData(vis);
            if (a_version >= 2) {
                a_intfc->ReadRecordData(need);
            }
            RE::FormID now = 0;
            if (item && a_intfc->ResolveFormID(item, now) && now) {
                b.p[k] = Plot{ now, since, need };
            } else if (item) {
                logger::warn("Garden: plot {} of bed {:08X}/{}: the planted {:08X} is gone from the load order; the plot is empty", k + 1, BedOwner(key), BedSpot(key), item);
            }
            if (vis && a_intfc->ResolveFormID(vis, now) && now) {
                g_visLoaded.push_back(now);
            }
        }
        if (a_version >= 2) {
            RE::FormID fv = 0, now = 0;
            a_intfc->ReadRecordData(b.fertUntil);
            a_intfc->ReadRecordData(b.fertCount);
            a_intfc->ReadRecordData(fv);
            if (fv && a_intfc->ResolveFormID(fv, now) && now) {
                g_visLoaded.push_back(now);
            }
        }
        g_beds[key] = b;
    }
    logger::info("Co-save: HWN1 v{}: {} planter bed(s)", a_version, g_beds.size());
    return true;
}
bool BrewLoad(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
{
    if (a_version != 1 && a_version != kBrewVersion) {
        return false;
    }
    std::uint32_t n = 0;
    a_intfc->ReadRecordData(n);
    for (std::uint32_t i = 0; i < n && i < 4096; ++i) {
        std::uint32_t o = 0;
        a_intfc->ReadRecordData(o);
        g_brew.built.insert(o);
    }
    a_intfc->ReadRecordData(n);
    for (std::uint32_t i = 0; i < n && i < 65536; ++i) {
        RE::FormID    id = 0;
        std::uint16_t len = 0;
        a_intfc->ReadRecordData(id);
        a_intfc->ReadRecordData(len);
        std::string s(len, '\0');
        if (len) {
            a_intfc->ReadRecordData(s.data(), len);
        }
        RE::FormID now = 0;
        if (a_intfc->ResolveFormID(id, now) && now) {
            g_brew.names[now] = s;
        }
    }
    a_intfc->ReadRecordData(g_brew.brewed);
    a_intfc->ReadRecordData(g_brew.swapped);
    if (a_version >= 2) {
        a_intfc->ReadRecordData(n);
        for (std::uint32_t i = 0; i < n && i < 65536; ++i) {
            RE::FormID   id = 0;
            std::int32_t g = 0;
            a_intfc->ReadRecordData(id);
            a_intfc->ReadRecordData(g);
            RE::FormID now = 0;
            if (a_intfc->ResolveFormID(id, now) && now) {
                g_brew.gold[now] = g;
            }
        }
    }
    g_brew.reapply = true;
    g_brew.guard = true;
    logger::info("Co-save: HWX1 v{}: Alchemy totem built at {} site(s), {} camp brew name(s), {} with gold", a_version, g_brew.built.size(), g_brew.names.size(), g_brew.gold.size());
    return true;
}
void GardenRevert()
{
    g_beds.clear();
    g_visLoaded.clear();
    g_gardenActs.clear();
    g_brew = BrewState{};
    g_brewLive = false;
    std::scoped_lock lk(g_gardenLineLock);
    g_gardenLines.clear();
}
void GardenRenameOwner(std::uint32_t a_from, std::uint32_t a_to)
{
    std::map<std::uint64_t, Bed> moved;
    for (auto it = g_beds.begin(); it != g_beds.end();) {
        if (BedOwner(it->first) == a_from) {
            moved[BedKey(a_to, BedSpot(it->first))] = it->second;
            it = g_beds.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& [k, b] : moved) {
        g_beds[k] = b;
    }
    if (g_brew.built.erase(a_from)) {
        g_brew.built.insert(a_to);
    }
}
// test mode (main thread): forms, catalog, spots, the plantable scan, a plant / harvest / take-down round on a test bed, the brew value
std::vector<std::array<std::string, 3>> GardenTests()
{
    std::vector<std::array<std::string, 3>> out;
    auto*      mark = HWForm(kBrewMarkId) ? HWForm(kBrewMarkId)->As<RE::EffectSetting>() : nullptr;
    auto*      smallPl = HWForm(0xE6B);
    auto*      largePl = HWForm(0xE6C);
    auto*      dh = RE::TESDataHandler::GetSingleton();
    auto*      totem = dh ? ::HW::Integrations::LookupForm(dh, kAlchemyTotemBase, "Skyrim.esm"sv) : nullptr;
    out.push_back({ mark && smallPl && largePl && totem ? "PASS" : "FAIL", "Alchemy totem and planter forms resolve",
        std::format("mark {}, planters {} / {}, totem static {}", mark ? "ok" : "missing", smallPl ? "ok" : "missing", largePl ? "ok" : "missing", totem ? "ok" : "missing") });
    {  // 0.47.0 (GGMA-196 #2): CACO's soil flow: the planters read "Soil"; Bone Meal shortens growth by count while it lasts
        const char* sn = smallPl ? smallPl->GetName() : nullptr;
        const char* ln = largePl ? largePl->GetName() : nullptr;
        const bool  soil = sn && ln && std::string_view(sn) == "Soil" && std::string_view(ln) == "Soil";
        out.push_back({ soil ? "PASS" : "FAIL", "the planters' prompt reads Soil", std::format("small '{}', large '{}'", sn ? sn : "?", ln ? ln : "?") });
        Bed b;
        const bool plain = FertMult(b) == 1.0f;
        b.fertCount = 1;
        b.fertUntil = HoursNowG() + kFertDays * 24.0f;
        const bool once = std::abs(FertMult(b) - 0.95f) < 0.001f;
        b.fertCount = 9;
        const bool capped = std::abs(FertMult(b) - 0.65f) < 0.001f;
        b.fertUntil = HoursNowG() - 1.0f;
        const bool lapsed = FertMult(b) == 1.0f;
        auto*      bone = RE::TESForm::LookupByID<RE::TESBoundObject>(kBoneMeal);
        out.push_back({ plain && once && capped && lapsed && bone ? "PASS" : "FAIL", "Bone Meal fertilizing (x0.95 per meal, capped at 7, lapses after 30 days)",
            std::format("unfertilized {}, one meal {}, capped {}, lapsed {}, Bone Meal form {}", plain, once, capped, lapsed, bone ? "ok" : "missing") });
    }
    if (mark) {
        const bool hidden = mark->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI);
        const bool hostile = mark->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHostile);
        out.push_back({ hidden && !hostile && mark->data.baseCost == 0.0f ? "PASS" : "FAIL", "the camp-brew mark is hidden, harmless and costless",
            std::format("hidden {}, hostile {}, base cost {:.1f}", hidden, hostile, mark->data.baseCost) });
    }
    const auto ti = PieceByLabel("Alchemy totem"), si = PieceByLabel("Garden planter"), li = PieceByLabel("Large garden planter");
    const bool cat = IsCat(ti) && IsCat(si) && IsCat(li);
    out.push_back({ cat && SlotGroupOf(ti) && SlotGroupOf(si) == PlanterGroup() && SlotGroupOf(li) == PlanterGroup() ? "PASS" : "FAIL", "catalog pieces with their spots",
        cat ? std::format("totem rank {}, planter rank {}, large planter rank {}; {} planter spots", Catalog::kCats[Catalog::kPieces[ti].cat].rank,
                  Catalog::kCats[Catalog::kPieces[si].cat].rank, Catalog::kCats[Catalog::kPieces[li].cat].rank, PlanterGroup() ? PlanterGroup()->spots.size() : 0) :
              std::string("missing from the catalog") });
    BuildPlantables();
    auto has = [&](RE::FormID a_id) { return g_plantOf.contains(a_id); };
    const bool vanilla = has(0x0004B0BA) /* Wheat */ && has(0x00077E1C) /* Blue Mountain Flower */ && has(0x00064B3F) /* Cabbage */;
    out.push_back({ vanilla && g_plantOf.size() >= 30 ? "PASS" : "FAIL", "plantable ingredients and crops found in the load order",
        std::format("{} plantable; wheat {}, blue mountain flower {}, cabbage {}", g_plantOf.size(), has(0x0004B0BA), has(0x00077E1C), has(0x00064B3F)) });
    // a plant / harvest / take-down round on a bed that no planter stands in (spot 0xFFF0: never a real spot)
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* wheat = RE::TESForm::LookupByID<RE::TESBoundObject>(0x0004B0BA);
    if (p && wheat) {
        const auto key = BedKey(0x7E57u, 0xFFF0);
        const auto before = p->GetItemCount(wheat);
        auto&      b = g_beds[key];
        b.plots = 3;
        b.p[0] = Plot{ wheat->GetFormID(), HoursNowG() - PlanterHours() - 0.5f };  // planted 12.5 hours ago: ripe
        b.p[1] = Plot{ wheat->GetFormID(), HoursNowG() };                         // just planted: growing
        const bool ripe = PlotRipe(b.p[0]) && !PlotRipe(b.p[1]);
        const auto back = EmptyBed(b, true);
        const auto after = p->GetItemCount(wheat);
        const auto want = 1 + Settings::Get().planterYield + 1;
        out.push_back({ ripe && after - before == want ? "PASS" : "FAIL", "a ripe plot and a growing one; emptying gives the planted ones and the ripe yield",
            std::format("ripe {}, back {} ({} wheat, want {})", ripe, back, after - before, want) });
        if (after > before) {
            p->RemoveItem(wheat, after - before, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);  // the test's wheat goes again
        }
        g_beds.erase(key);
    }
    out.push_back({ BrewValue(40) == static_cast<std::int32_t>(std::lround(40.0 * (1.0 + Settings::Get().alchemyTotemBonus))) ? "PASS" : "FAIL",
        "a 0.38/0.39 camp brew's value (legacy)", std::format("40 gold -> {} (fAlchemyTotemBonus {:.2f})", BrewValue(40), Settings::Get().alchemyTotemBonus) });
    {  // 0.40.0: the gold roll
        const int lo = std::min(Settings::Get().alchemyTotemGoldMin, Settings::Get().alchemyTotemGoldMax), hi = std::max(Settings::Get().alchemyTotemGoldMin, Settings::Get().alchemyTotemGoldMax);
        int  mn = 1 << 30, mx = -1;
        bool step = true;
        for (int i = 0; i < 400; ++i) {
            const int g = BrewRollGold();
            mn = std::min(mn, g), mx = std::max(mx, g);
            step = step && (g - lo) % 10 == 0;
        }
        out.push_back({ mn >= lo && mx <= hi && step ? "PASS" : "FAIL", "a boosted brew's gold roll",
            std::format("400 rolls in {}..{} (want {}..{}, steps of 10 {})", mn, mx, lo, hi, step) });
        out.push_back({ "INFO", "Alchemy totem boosts left", Quota::StatusLine(Quota::Kind::kBrew) });
    }
    std::size_t twins = 0;
    if (auto* mgr = RE::BGSCreatedObjectManager::GetSingleton(); mgr && mark) {
        RE::BSSpinLockGuard l(mgr->lock);
        for (auto* map : { &mgr->potions, &mgr->poisons }) {
            for (auto& kv : *map) {
                auto* a = kv.second.magicItem ? kv.second.magicItem->As<RE::AlchemyItem>() : nullptr;
                if (a && HasBrewMark(a, mark)) {
                    ++twins;
                }
            }
        }
    }
    out.push_back({ "INFO", "camp brews in this save", std::format("{} camp-brew form(s), {} brewed at camp, {} worth more; Alchemy totem built at {} site(s)", twins, g_brew.brewed, g_brew.swapped,
        g_brew.built.size()) });
    std::size_t bad = 0;
    for (const auto& [id, ptr] : g_brew.held) {
        bad += BrewTwinOk(id, ptr) ? 0 : 1;
    }
    out.push_back({ g_brew.held.size() >= twins && !bad ? "PASS" : "FAIL", "camp brews held (0.40.1)",
        std::format("{} held for {} camp-brew form(s), {} no longer resolving", g_brew.held.size(), twins, bad) });
    return out;
}
