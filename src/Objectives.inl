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

// 0.25.0 objectives instead of gold (docs/plans/objectives.md). Included by Sites.cpp (inside HW::Sites::<anon>).
//
// Two kinds of progress, both in the co-save (HWS1 v10):
//  * Kill BANKS, one per theme (Hunt, War, Night, Road, Arcane and the six lair schools). Every qualifying kill by you
//    or a follower adds 1. Spending objectives (upgrades, dedication, lair hearts, base stages, staff, quest hand-ins,
//    pets) take kills out of the bank, the way gold used to leave your purse.
//  * Lifetime counts that are never spent: kills per foe kind (wolves ... dragons), distinct locations entered and
//    nights slept at your sites. The rank TIERS (II-V) read them, with a character level per tier.
// [Bundles] bGoldCosts=1 swaps the spending objectives back to the old gold prices; fGrindMultiplier scales every count.

enum Pool : std::int32_t { kPHunt, kPWar, kPNight, kPRoad, kPArcane, kPUndead, kPMage, kPDaedra, kPDwemer, kPFlame, kPShadow, kPools };
inline constexpr const char* kPoolName[kPools] = { "beasts or bow kills", "warriors felled", "kills by night", "bandits on the roads",
    "kills with magic", "undead laid to rest", "hostile mages", "daedra banished", "Dwemer automatons", "Destruction kills", "kills from hiding" };

enum Foe : std::int32_t {
    kFWolf, kFSkeever, kFBandit, kFBear, kFSabre, kFTroll, kFSpriggan, kFSpider, kFDraugr, kFDraugrWight, kFDraugrLord, kFGiant, kFMammoth,
    kFDragon, kFDragonPriest, kFVampire, kFVampireLord, kFCenturion, kFAutomaton, kFDaedra, kFAtronach, kFUndead, kFMage, kFForsworn,
    kFHagraven, kFFalmer, kFNPC, kFAnimal, kFBow, kFMagic, kFNight, kFSneak, kFRoadBandit, kFDestruction, kFoes
};
inline constexpr const char* kFoeName[kFoes] = { "wolves", "skeevers", "bandits", "bears", "sabre cats", "trolls", "spriggans", "frostbite spiders",
    "draugr", "draugr (level 14+)", "draugr (level 36+)", "giants", "mammoths", "dragons", "dragon priests", "vampires", "vampire lords",
    "Dwarven centurions", "Dwemer automatons", "daedra", "atronachs", "undead", "hostile mages", "Forsworn", "hagravens", "Falmer",
    "people", "animals", "bow kills", "magic kills", "kills by night", "kills from hiding", "bandits on the roads", "Destruction kills" };

// Skyrim.esm RACE / KYWD / FACT ids (checked against the masters: tools/verify_ids.py reads these comments)
inline constexpr RE::FormID kRWolf = 0x01320A;         // WolfRace (RACE)
inline constexpr RE::FormID kRSkeever = 0x013201;      // SkeeverRace (RACE)
inline constexpr RE::FormID kRSkeeverW = 0x0C3EDF;     // SkeeverWhiteRace (RACE)
inline constexpr RE::FormID kRBear[3] = { 0x0131E7, 0x0131E8, 0x0131E9 };  // BearBrownRace, BearBlackRace, BearSnowRace (RACE)
inline constexpr RE::FormID kRSabre[2] = { 0x013200, 0x013202 };           // SabreCatRace, SabreCatSnowyRace (RACE)
inline constexpr RE::FormID kRTroll[2] = { 0x013205, 0x013206 };           // TrollRace, TrollFrostRace (RACE)
inline constexpr RE::FormID kRSpriggan[3] = { 0x013204, 0x0F3903, 0x09AA44 };  // SprigganRace, SprigganMatronRace, SprigganSwarmRace (RACE)
inline constexpr RE::FormID kRSpider[3] = { 0x0131F8, 0x053477, 0x04E507 };    // FrostbiteSpiderRace, ...Large, ...Giant (RACE)
inline constexpr RE::FormID kRDraugr[2] = { 0x000D53, 0x0F71DC };          // DraugrRace, DraugrMagicRace (RACE)
inline constexpr RE::FormID kRGiant = 0x0131F9;        // GiantRace (RACE)
inline constexpr RE::FormID kRMammoth = 0x0131FF;      // MammothRace (RACE)
inline constexpr RE::FormID kRDragonPriest = 0x0131EF; // DragonPriestRace (RACE)
inline constexpr RE::FormID kRCenturion = 0x0131F1;    // DwarvenCenturionRace (RACE)
inline constexpr RE::FormID kRAtronach[3] = { 0x0131F5, 0x0131F6, 0x0131F7 };  // AtronachFlameRace, AtronachFrostRace, AtronachStormRace (RACE)
inline constexpr RE::FormID kRHagraven = 0x0131FB;     // HagravenRace (RACE)
inline constexpr RE::FormID kRFalmer = 0x0131F4;       // FalmerRace (RACE)
inline constexpr RE::FormID kKNPC = 0x013794, kKAnimal = 0x013798, kKUndead = 0x013796, kKDaedra = 0x013797, kKDwarven = 0x01397A, kKDragon = 0x035D59;  // ActorType* (KYWD)
inline constexpr RE::FormID kFacBandit = 0x01BCC0;     // BanditFaction (FACT)
inline constexpr RE::FormID kFacVampire = 0x027242;    // VampireFaction (FACT)
inline constexpr RE::FormID kFacMage = 0x026724;       // WarlockFaction (FACT)
inline constexpr RE::FormID kFacForsworn = 0x043599;   // ForswornFaction (FACT)
inline constexpr RE::FormID kDGVampireBeastRace = 0x00283A;  // Dawnguard.esm DLC1VampireBeastRace (RACE), looked up by plugin name

struct FoeN
{
    std::int32_t foe;
    std::int32_t n;
};
struct Tier
{
    std::int32_t level;
    FoeN         a, b;  // b.n 0: none
    std::int32_t places, nights;
};
// The rank tiers per theme: rank r needs kTiers[theme][r - 1] (and every tier below it). Counts x fGrindMultiplier.
// Tier I-II early game (levels 1-8: wolves, skeevers, bandits), III-IV mid (18-28: trolls, wights, spriggans, frost
// spiders), V late (40: draugr deathlords, dragon priests, dragons, vampire lords, giants, centurions).
inline constexpr std::int32_t kTierLevel[5] = { 1, 8, 18, 28, 40 };
inline constexpr std::int32_t kTierPlaces[5] = { 0, 5, 20, 40, 70 };
inline constexpr std::int32_t kTierNights[5] = { 0, 1, 5, 10, 20 };
#define HW_T(l, fa, na, fb, nb) Tier{ kTierLevel[l], { fa, na }, { fb, nb }, kTierPlaces[l], kTierNights[l] }
inline constexpr Tier kTiers[kPools][5] = {
    /* Hunt   */ { HW_T(0, kFWolf, 3, kFAnimal, 0), HW_T(1, kFWolf, 8, kFBear, 1), HW_T(2, kFSabre, 3, kFBear, 3), HW_T(3, kFTroll, 4, kFSabre, 6), HW_T(4, kFTroll, 10, kFDragon, 2) },
    /* War    */ { HW_T(0, kFBandit, 5, kFNPC, 0), HW_T(1, kFBandit, 15, kFDraugr, 5), HW_T(2, kFDraugrWight, 8, kFTroll, 2), HW_T(3, kFForsworn, 10, kFGiant, 1), HW_T(4, kFDraugrLord, 5, kFDragon, 3) },
    /* Night  */ { HW_T(0, kFSkeever, 5, kFNight, 5), HW_T(1, kFNight, 15, kFVampire, 2), HW_T(2, kFVampire, 6, kFSpriggan, 2), HW_T(3, kFVampire, 12, kFHagraven, 2), HW_T(4, kFVampireLord, 1, kFDragonPriest, 1) },
    /* Road   */ { HW_T(0, kFRoadBandit, 5, kFNPC, 0), HW_T(1, kFRoadBandit, 12, kFWolf, 5), HW_T(2, kFRoadBandit, 25, kFTroll, 2), HW_T(3, kFForsworn, 10, kFGiant, 2), HW_T(4, kFRoadBandit, 60, kFDragon, 2) },
    /* Arcane */ { HW_T(0, kFMagic, 5, kFNPC, 0), HW_T(1, kFMagic, 15, kFSkeever, 5), HW_T(2, kFMage, 6, kFSpider, 4), HW_T(3, kFAtronach, 6, kFMage, 12), HW_T(4, kFDragonPriest, 1, kFDragon, 2) },
    /* Undead */ { HW_T(0, kFUndead, 5, kFNPC, 0), HW_T(1, kFDraugr, 10, kFSkeever, 5), HW_T(2, kFDraugrWight, 8, kFSpriggan, 2), HW_T(3, kFUndead, 60, kFHagraven, 2), HW_T(4, kFDraugrLord, 5, kFDragonPriest, 1) },
    /* Mage   */ { HW_T(0, kFMage, 2, kFNPC, 0), HW_T(1, kFMage, 6, kFSpider, 3), HW_T(2, kFMage, 12, kFSpriggan, 3), HW_T(3, kFAtronach, 6, kFTroll, 4), HW_T(4, kFDragonPriest, 1, kFDragon, 2) },
    /* Daedra */ { HW_T(0, kFMagic, 5, kFNPC, 0), HW_T(1, kFAtronach, 3, kFSkeever, 5), HW_T(2, kFDaedra, 8, kFMage, 6), HW_T(3, kFDaedra, 15, kFHagraven, 2), HW_T(4, kFDragonPriest, 1, kFDaedra, 30) },
    /* Dwemer */ { HW_T(0, kFAutomaton, 3, kFNPC, 0), HW_T(1, kFAutomaton, 10, kFFalmer, 3), HW_T(2, kFAutomaton, 20, kFFalmer, 8), HW_T(3, kFCenturion, 2, kFFalmer, 15), HW_T(4, kFCenturion, 6, kFDragon, 2) },
    /* Flame  */ { HW_T(0, kFDestruction, 5, kFNPC, 0), HW_T(1, kFDestruction, 15, kFSkeever, 5), HW_T(2, kFDestruction, 30, kFTroll, 2), HW_T(3, kFAtronach, 6, kFGiant, 1), HW_T(4, kFDragon, 3, kFDestruction, 100) },
    /* Shadow */ { HW_T(0, kFSneak, 3, kFNPC, 0), HW_T(1, kFSneak, 10, kFSkeever, 5), HW_T(2, kFSneak, 20, kFSpider, 4), HW_T(3, kFSneak, 40, kFFalmer, 8), HW_T(4, kFDraugrLord, 4, kFDragonPriest, 1) },
};
#undef HW_T
// Spending: an upgrade of rank r takes kUpSpend[r] kills from the site's bank
inline constexpr std::int32_t kUpSpend[6] = { 0, 3, 5, 8, 12, 16 };
inline constexpr std::int32_t kDedSpend = 5, kHeartSpend = 15, kHeartLevel = 25;
// base recipes (BaseData RECIPES + RECIPES2 order: Hall, Wings, double bed, child bed, follower bed, Walls, Keep)
inline constexpr std::int32_t kBaseSpend[7] = { 20, 30, 3, 2, 2, 40, 50 };
inline constexpr std::int32_t kBaseLevel[7] = { 24, 30, 0, 0, 0, 36, 42 };
inline constexpr std::int32_t kBaseGold[7] = { 1500, 2500, 100, 50, 50, 4000, 6000 };  // legacy (bGoldCosts=1)
inline constexpr std::int32_t kDedGold = 100, kHeartGold = 500;                        // legacy
inline constexpr std::int32_t kStyleTheme[5] = { kPHunt, kPWar, kPNight, kPRoad, kPArcane };  // sites_data.CAMP_TYPES order
inline constexpr std::int32_t kLairTheme[6] = { kPUndead, kPMage, kPDaedra, kPDwemer, kPFlame, kPShadow };  // Layouts kLairs order
// Pets (0.25.0, earned): by site type, the theme bank and kills that earn the kind, and its role
struct PetEarn
{
    std::int32_t pool;
    std::int32_t n;
    std::int32_t level;
    const char*  role;
};
inline constexpr PetEarn kPetEarn[kTypes] = {
    { -1, 0, 0, nullptr }, { -1, 0, 0, nullptr }, { -1, 0, 0, nullptr },
    { kPNight, 10, 8, "hunts beside you: goes for hostile animals near the site" },                // 3 Night Wolf
    { -1, 0, 0, nullptr },
    { kPUndead, 8, 6, "forages: a little game meat in the site's storage every day" },            // 5 Sanctuary Fox
    { kPMage, 6, 6, "gives milk and hide: goat meat or leather in the storage every few days" },   // 6 Bastion Goat
    { kPDaedra, 8, 10, "gathers souls: an empty soul gem in the storage every few days" },         // 7 Familiar
    { kPDwemer, 8, 10, "spins and lays: spider eggs in the storage every few days" },              // 8 Frostbite Spider
    { kPFlame, 8, 10, "war dog: fights hostiles that come near the site" },                        // 9 Ember Hound
    { kPShadow, 8, 8, "forages by night: underground ingredients in the storage every few days" }, // 10 Pale Fox
    { kPArcane, 10, 12, "gathers souls: an empty soul gem in the storage every few days" },       // 11 Arcane Familiar
};

struct ObjState  // saved (HWS1 v10)
{
    std::array<std::int32_t, kPools> bank{};
    std::array<std::int32_t, kPools> total{};
    std::array<std::int32_t, kFoes>  foe{};
    std::vector<RE::FormID>          places;
    std::int32_t                     nights{ 0 };
    std::int32_t                     nightDay{ -1 };
    std::uint32_t                    petEarned{ 0 };   // bit = site type of the kind
    std::int32_t                     huntFloor{ -1 };  // the Hunter's Camp rank you had (kept); -1: take it on the first query
};
ObjState                  g_obj{};
std::array<std::int32_t, kN> g_tierCap = [] { std::array<std::int32_t, kN> a{}; a.fill(5); return a; }();
struct LastHit
{
    std::uint8_t      kind{ 0 };  // 1 bow or crossbow, 2 spell, scroll or staff
    std::int32_t      school{ -1 };
    clock::time_point at{};
};
std::unordered_map<RE::FormID, LastHit> g_hits;  // not saved: the player's last hit on each actor
std::mutex                              g_hitLock;
bool                                    g_objTestNoGates{ false };  // test mode only (never saved)

bool         GoldMode() { return Settings::Get().goldCosts; }
std::int32_t Scaled(std::int32_t a_n) { return a_n <= 0 ? 0 : std::max(1, static_cast<std::int32_t>(std::ceil(static_cast<float>(a_n) * Settings::Get().grindMultiplier))); }
std::int32_t PlayerLevel()
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    return p ? static_cast<std::int32_t>(p->GetLevel()) : 1;
}
std::int32_t PoolOfSite(std::size_t a_i)
{
    const std::string_view k = kSites[a_i].key;
    if (k == "War") return kPWar;
    if (k == "Roost") return kPNight;
    if (k == "Caravan") return kPRoad;
    if (k == "Arcane") return kPArcane;
    if (k == "Restoration") return kPUndead;
    if (k == "Alteration") return kPMage;
    if (k == "Conjuration") return kPDaedra;
    if (k == "Dwemer") return kPDwemer;
    if (k == "Destruction") return kPFlame;
    if (k == "Illusion") return kPShadow;
    return kPHunt;
}

// ---- spending objectives ----
// struct Req is declared in Sites.cpp (before the board code that uses it)
Req MakeReq(std::int32_t a_pool, std::int32_t a_n, std::int32_t a_level, std::int32_t a_gold)
{
    return Req{ a_pool, Scaled(a_n), a_level, a_gold };
}
RE::TESBoundObject* GoldForm() { return RE::TESForm::LookupByID<RE::TESBoundObject>(kGold); }
bool ReqMet(const Req& a_r)
{
    if (g_objTestNoGates) {
        return true;
    }
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p) {
        return false;
    }
    if (GoldMode()) {
        return a_r.gold <= 0 || CountItem(p, GoldForm()) >= a_r.gold;
    }
    if (a_r.level > 0 && PlayerLevel() < a_r.level) {
        return false;
    }
    return a_r.pool < 0 || a_r.n <= 0 || g_obj.bank[a_r.pool] >= a_r.n;
}
void ReqSpend(const Req& a_r)
{
    if (g_objTestNoGates) {
        return;
    }
    if (GoldMode()) {
        if (auto* p = RE::PlayerCharacter::GetSingleton(); p && a_r.gold > 0) {
            Take(p, GoldForm(), a_r.gold);
        }
        return;
    }
    if (a_r.pool >= 0 && a_r.n > 0) {
        g_obj.bank[a_r.pool] = std::max(0, g_obj.bank[a_r.pool] - a_r.n);
        logger::info("Objectives: spent {} {} (bank {})", a_r.n, kPoolName[a_r.pool], g_obj.bank[a_r.pool]);
    }
}
std::string ReqText(const Req& a_r)
{
    if (GoldMode()) {
        return a_r.gold > 0 ? std::format("{} gold", a_r.gold) : std::string();
    }
    std::string out;
    if (a_r.pool >= 0 && a_r.n > 0) {
        out = std::format("{} {}/{}", kPoolName[a_r.pool], std::min(g_obj.bank[a_r.pool], a_r.n), a_r.n);
        out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    }
    if (a_r.level > 0) {
        out += std::format("{}level {} (you {})", out.empty() ? "" : ", ", a_r.level, PlayerLevel());
    }
    return out;
}
// materials (have/need) + the objective, for menus and refusals
std::string NeedText(std::span<const Count> a_items, const Req& a_r)
{
    std::string out;
    auto*       p = RE::PlayerCharacter::GetSingleton();
    for (const auto& c : a_items) {
        out += std::format("{}{} {}/{}", out.empty() ? "" : ", ", Name(c.form), p ? std::min(CountItem(p, Bound(c.form)), c.n) : 0, c.n);
    }
    const auto o = ReqText(a_r);
    if (!o.empty()) {
        out += (out.empty() ? "" : ", ") + o;
    }
    return out.empty() ? "nothing" : out;
}
Req UpReq(std::size_t a_i, std::size_t a_b)
{
    const auto& u = kSites[a_i].upgrades[a_b];
    return MakeReq(PoolOfSite(a_i), kUpSpend[std::clamp(u.rank, 0, 5)], 0, u.gold);
}
Req DedReq(std::int32_t a_t) { return MakeReq(kStyleTheme[std::clamp(a_t, 0, 4)], kDedSpend, 0, kDedGold); }
Req HeartReq(std::int32_t a_l) { return MakeReq(kLairTheme[std::clamp(a_l, 0, 5)], kHeartSpend, kHeartLevel, kHeartGold); }
Req BaseReq(std::int32_t a_tok, std::int32_t a_pool)
{
    const auto t = std::clamp(a_tok, 0, 6);
    return MakeReq(a_pool, kBaseSpend[t], kBaseLevel[t], kBaseGold[t]);
}
Req StepReq(std::size_t a_i, const Step& a_st) { return a_st.gold > 0 ? MakeReq(PoolOfSite(a_i), std::max(1, a_st.gold / 50), 0, a_st.gold) : Req{}; }
Req StaffReq(std::size_t a_i, std::int32_t a_cost) { return MakeReq(PoolOfSite(a_i), std::max(1, a_cost / 50), 0, a_cost); }
Req PetReq(std::int32_t a_type)
{
    const auto& e = kPetEarn[std::clamp(a_type, 0, kTypes - 1)];
    return MakeReq(e.pool, e.n, e.level, e.n * 50);
}

// ---- rank tiers (lifetime counts, never spent) ----
std::int32_t Places() { return static_cast<std::int32_t>(g_obj.places.size()); }
bool TierMet(std::int32_t a_pool, std::int32_t a_rank)
{
    if (a_rank <= 0) {
        return true;
    }
    const auto& t = kTiers[a_pool][std::clamp(a_rank, 1, 5) - 1];
    return PlayerLevel() >= t.level && g_obj.foe[t.a.foe] >= Scaled(t.a.n) && (t.b.n <= 0 || g_obj.foe[t.b.foe] >= Scaled(t.b.n)) &&
           Places() >= Scaled(t.places) && g_obj.nights >= Scaled(t.nights);
}
std::string TierText(std::int32_t a_pool, std::int32_t a_rank)
{
    const auto& t = kTiers[a_pool][std::clamp(a_rank, 1, 5) - 1];
    std::string out = std::format("{} {}/{}", kFoeName[t.a.foe], std::min(g_obj.foe[t.a.foe], Scaled(t.a.n)), Scaled(t.a.n));
    if (t.b.n > 0) {
        out += std::format(", {} {}/{}", kFoeName[t.b.foe], std::min(g_obj.foe[t.b.foe], Scaled(t.b.n)), Scaled(t.b.n));
    }
    if (t.places > 0) {
        out += std::format(", places visited {}/{}", std::min(Places(), Scaled(t.places)), Scaled(t.places));
    }
    if (t.nights > 0) {
        out += std::format(", nights at your sites {}/{}", std::min(g_obj.nights, Scaled(t.nights)), Scaled(t.nights));
    }
    out += std::format(", level {} (you {})", t.level, PlayerLevel());
    out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}
std::int32_t TierAllowed(std::int32_t a_pool)
{
    if (!Settings::Get().progressionGates || g_objTestNoGates) {
        return 5;
    }
    std::int32_t r = 0;
    while (r < 5 && TierMet(a_pool, r + 1)) {
        ++r;
    }
    return r;
}
std::int32_t TierCapOf(std::size_t a_i) { return a_i < kN ? g_tierCap[a_i] : 5; }
void ObjRefreshCaps()
{
    for (std::size_t i = 0; i < kN; ++i) {
        auto&      s = g_s[i];
        const auto allowed = std::max(static_cast<std::int32_t>(s.rankFloor), TierAllowed(PoolOfSite(i)));
        const auto prev = g_tierCap[i];
        g_tierCap[i] = allowed;
        const auto now = std::min(RankOf(s.points), allowed);
        if (now > s.rankFloor) {
            s.rankFloor = static_cast<std::uint8_t>(now);  // a rank once reached is kept (a later fGrindMultiplier change never takes it away)
        }
        if (prev != allowed && RankOf(s.points) > prev && allowed > prev && (s.points > 0 || s.mask)) {
            Notify(std::format("{}: the road to rank {} is open.", kSites[i].shortName, Roman(std::min(RankOf(s.points), allowed))));
            s.refreshSpells = true;
        }
    }
}
// the ledger line: what the next rank needs (points and the tier)
std::string NextRankText(std::size_t a_i)
{
    const auto& s = g_s[a_i];
    const auto  r = RankNow(a_i);
    if (r >= 5) {
        return {};
    }
    std::string out;
    if (s.points < kRankPoints[r]) {
        out = std::format("{}/{} {}", s.points, kRankPoints[r], kSites[a_i].points);
    }
    if (Settings::Get().progressionGates && !TierMet(PoolOfSite(a_i), r + 1)) {
        out += (out.empty() ? "" : "; ") + TierText(PoolOfSite(a_i), r + 1);
    }
    return out;
}
// what each rank grants (shown with the next rank)
std::string RankGrants(std::size_t a_i, std::int32_t a_rank)
{
    const auto& d = kSites[a_i];
    std::string ups;
    for (const auto& u : d.upgrades) {
        if (u.rank == a_rank) {
            ups += std::format("{}{}", ups.empty() ? "" : ", ", u.name);
        }
    }
    return std::format("rank {} opens: {}{}", Roman(a_rank), ups.empty() ? "a stronger rested buff" : ups, a_rank >= 3 ? "; stronger rested buff" : "");
}

// ---- Hunter's Camp (Bundles keeps its own rank; Sites keeps its tier gate) ----
}  // namespace (reopened below)
std::int32_t HuntRankCap(std::int32_t a_rank)
{
    if (g_obj.huntFloor < 0) {
        g_obj.huntFloor = a_rank;  // migrated save: the rank you had is kept
    }
    const auto r = std::min(a_rank, std::max(g_obj.huntFloor, TierAllowed(kPHunt)));
    g_obj.huntFloor = std::max(g_obj.huntFloor, r);
    return r;
}
std::string HuntRankNeed(std::int32_t a_rank) { return a_rank >= 1 && a_rank <= 5 ? TierText(kPHunt, a_rank) : std::string(); }
bool HuntReq(std::int32_t a_n, std::int32_t a_gold, std::string& a_text, bool a_spend)
{
    const auto r = MakeReq(kPHunt, a_n, 0, a_gold);
    a_text = ReqText(r);
    if (!ReqMet(r)) {
        return false;
    }
    if (a_spend) {
        ReqSpend(r);
    }
    return true;
}
std::int32_t HuntUpSpend(std::int32_t a_rank) { return kUpSpend[std::clamp(a_rank, 0, 5)]; }
namespace
{

// ---- counting ----
void ObjHit(RE::FormID a_target, RE::FormID a_source)
{
    auto* src = RE::TESForm::LookupByID(a_source);
    if (!src) {
        return;
    }
    LastHit h;
    h.at = clock::now();
    if (auto* w = src->As<RE::TESObjectWEAP>()) {
        if (w->IsBow() || w->IsCrossbow()) {
            h.kind = 1;
        } else if (w->IsStaff()) {
            h.kind = 2;
        }
    } else if (auto* m = src->As<RE::MagicItem>()) {
        h.kind = 2;
        h.school = static_cast<std::int32_t>(m->GetAssociatedSkill());
    }
    if (!h.kind) {
        return;
    }
    std::scoped_lock l(g_hitLock);
    if (g_hits.size() > 512) {
        g_hits.clear();
    }
    g_hits[a_target] = h;
}
bool RaceIs(RE::TESRace* a_race, std::span<const RE::FormID> a_ids)
{
    return a_race && std::ranges::find(a_ids, a_race->GetFormID()) != a_ids.end();
}
bool InFaction(RE::Actor* a, RE::FormID a_fac)
{
    auto* f = RE::TESForm::LookupByID<RE::TESFaction>(a_fac);
    return f && a->IsInFaction(f);
}
bool HasKw(RE::Actor* a, RE::FormID a_kw)
{
    auto* k = RE::TESForm::LookupByID<RE::BGSKeyword>(a_kw);
    return k && a->HasKeyword(k);
}
void ObjKill(RE::Actor* a_dead, bool a_byPlayer)
{
    if (!a_dead) {
        return;
    }
    auto*  player = RE::PlayerCharacter::GetSingleton();
    auto*  race = a_dead->GetRace();
    const auto lvl = static_cast<std::int32_t>(a_dead->GetLevel());
    LastHit h;
    {
        std::scoped_lock l(g_hitLock);
        if (auto it = g_hits.find(a_dead->GetFormID()); it != g_hits.end()) {
            if (clock::now() - it->second.at < 10s) {
                h = it->second;
            }
            g_hits.erase(it);
        }
    }
    std::array<bool, kFoes> m{};
    m[kFWolf] = RaceIs(race, std::array{ kRWolf });
    m[kFSkeever] = RaceIs(race, std::array{ kRSkeever, kRSkeeverW });
    m[kFBandit] = InFaction(a_dead, kFacBandit);
    m[kFBear] = RaceIs(race, kRBear);
    m[kFSabre] = RaceIs(race, kRSabre);
    m[kFTroll] = RaceIs(race, kRTroll);
    m[kFSpriggan] = RaceIs(race, kRSpriggan);
    m[kFSpider] = RaceIs(race, kRSpider);
    m[kFDraugr] = RaceIs(race, kRDraugr);
    m[kFDraugrWight] = m[kFDraugr] && lvl >= 14;
    m[kFDraugrLord] = m[kFDraugr] && lvl >= 36;
    m[kFGiant] = RaceIs(race, std::array{ kRGiant });
    m[kFMammoth] = RaceIs(race, std::array{ kRMammoth });
    m[kFDragon] = HasKw(a_dead, kKDragon);
    m[kFDragonPriest] = RaceIs(race, std::array{ kRDragonPriest });
    m[kFVampire] = InFaction(a_dead, kFacVampire);
    if (auto* dh = RE::TESDataHandler::GetSingleton(); dh && race) {
        if (const auto id = ::HW::Integrations::LookupFormID(dh, kDGVampireBeastRace, "Dawnguard.esm"); id && race->GetFormID() == id) {
            m[kFVampireLord] = true;
            m[kFVampire] = true;
        }
    }
    m[kFCenturion] = RaceIs(race, std::array{ kRCenturion });
    m[kFAutomaton] = HasKw(a_dead, kKDwarven);
    m[kFDaedra] = HasKw(a_dead, kKDaedra);
    m[kFAtronach] = RaceIs(race, kRAtronach);
    m[kFUndead] = HasKw(a_dead, kKUndead);
    m[kFMage] = InFaction(a_dead, kFacMage);
    m[kFForsworn] = InFaction(a_dead, kFacForsworn);
    m[kFHagraven] = RaceIs(race, std::array{ kRHagraven });
    m[kFFalmer] = RaceIs(race, std::array{ kRFalmer });
    m[kFNPC] = HasKw(a_dead, kKNPC);
    m[kFAnimal] = HasKw(a_dead, kKAnimal);
    m[kFBow] = a_byPlayer && h.kind == 1;
    m[kFMagic] = a_byPlayer && h.kind == 2;
    m[kFDestruction] = m[kFMagic] && h.school == static_cast<std::int32_t>(RE::ActorValue::kDestruction);
    const float hour = std::fmod(HoursNow(), 24.0f);
    m[kFNight] = hour >= 20.0f || hour < 6.0f;
    m[kFSneak] = a_byPlayer && player && player->IsSneaking();
    auto* cell = a_dead->GetParentCell();
    m[kFRoadBandit] = m[kFBandit] && cell && !cell->IsInteriorCell();
    // a hostile "kill by night" needs something that fought you (no chickens): an NPC, a creature or an animal that was hostile
    if (m[kFNight] && player && !a_dead->IsHostileToActor(player) && !m[kFBandit] && !m[kFVampire] && !m[kFUndead]) {
        m[kFNight] = false;
    }
    std::string any;
    for (std::int32_t f = 0; f < kFoes; ++f) {
        if (m[f]) {
            ++g_obj.foe[f];
        }
    }
    std::array<bool, kPools> p{};
    p[kPHunt] = m[kFAnimal] || m[kFBow];
    p[kPWar] = m[kFNPC] && (m[kFBandit] || m[kFForsworn] || m[kFVampire] || m[kFMage] || (player && a_dead->IsHostileToActor(player)));
    p[kPNight] = m[kFNight];
    p[kPRoad] = m[kFRoadBandit];
    p[kPArcane] = m[kFMagic];
    p[kPUndead] = m[kFUndead];
    p[kPMage] = m[kFMage];
    p[kPDaedra] = m[kFDaedra];
    p[kPDwemer] = m[kFAutomaton];
    p[kPFlame] = m[kFDestruction];
    p[kPShadow] = m[kFSneak];
    for (std::int32_t k = 0; k < kPools; ++k) {
        if (p[k]) {
            ++g_obj.bank[k];
            ++g_obj.total[k];
        }
    }
}
void ObjPlace(RE::BGSLocation* a_loc)
{
    if (a_loc && std::ranges::find(g_obj.places, a_loc->GetFormID()) == g_obj.places.end() && g_obj.places.size() < 2000) {
        g_obj.places.push_back(a_loc->GetFormID());
    }
}
void ObjSlept(float a_slept)
{
    const auto day = DayNow();
    if (a_slept >= 4.0f && g_obj.nightDay != day) {
        g_obj.nightDay = day;
        ++g_obj.nights;
        logger::info("Objectives: night at a site ({} total)", g_obj.nights);
    }
}

// ---- the recipe GLOBs (the builder workbench) ----
inline constexpr RE::FormID kGlobObjUp = 0x890, kGlobObjDed = 0x89C, kGlobObjHeart = 0x8A1, kGlobObjBase = 0x8A7;
void ObjSyncGlobs(std::int32_t a_site)
{
    auto setg = [](RE::FormID id, bool v) {
        if (auto* g = Own<RE::TESGlobal>(id)) {
            g->value = v ? 1.0f : 0.0f;
        }
    };
    const bool atSite = a_site >= 1 && a_site <= static_cast<std::int32_t>(kN);
    for (std::uint32_t b = 0; b < 12; ++b) {
        setg(kGlobObjUp + b, atSite && b < kSites[a_site - 1].upgrades.size() && ReqMet(UpReq(static_cast<std::size_t>(a_site - 1), b)));
    }
    const bool legacy = Settings::Get().legacySites || Settings::Get().testMode;  // 0.29.0: no dedication or lair heart recipes in camp-to-base mode
    for (std::int32_t t = 0; t < 5; ++t) {
        setg(kGlobObjDed + t, legacy && ReqMet(DedReq(t)));
    }
    for (std::int32_t l = 0; l < 6; ++l) {
        setg(kGlobObjHeart + l, legacy && ReqMet(HeartReq(l)));
    }
}
void ObjSyncBaseGlobs(std::int32_t a_pool)
{
    for (std::int32_t t = 0; t < 7; ++t) {
        if (auto* g = Own<RE::TESGlobal>(kGlobObjBase + t)) {
            g->value = a_pool >= 0 && ReqMet(BaseReq(t, a_pool)) ? 1.0f : 0.0f;
        }
    }
}

// ---- the ledger page: progress ----
std::vector<std::string> ObjLines()
{
    std::vector<std::string> out;
    std::string              banks;
    for (std::int32_t k = 0; k < kPools; ++k) {
        banks += std::format("{}{} {}", banks.empty() ? "" : ", ", kPoolName[k], g_obj.bank[k]);
    }
    out.push_back(GoldMode() ? std::string("Costs: gold (bGoldCosts=1)") : "Kill banks (spent by upgrades and dedications): " + banks);
    out.push_back(std::format("Places visited {}, nights at your sites {}, level {}", Places(), g_obj.nights, PlayerLevel()));
    return out;
}

