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

// 0.23.0 (docs/plans/planned-features.md #10, #13, #14). Included inside Sites.cpp's anonymous namespace, after
// Compound.inl, so it sees State, g_s, the board helpers, the instances and the bases.
//
// #10 hired staff: once the Caravan's Factor works for you (its quest "The Factor"), any rank III+ site can hire a cook,
//     a guard and a smith (Site care > Tend the site > Staff). They stand at the site while it stands (at a permanent
//     base with the Keep: by the staff quarters), keep to their stations by day and the beds by night, and every day,
//     whether you are there or not, leave their goods in the site's storage (up to 7 days are caught up).
// #13 pets and mounts: a pet idles at each lair, the Night Roost and the Arcane Camp and comes to greet you. Sleep at
//     a camp or a base with your own horse within 40 m and the horse gets Horse's Rest (stamina) for 12 game hours.
// #14 wanderers: themed wanderers stop by your rank II+ sites while you are there (one every fWandererDays at most),
//     greet you, and offer one small trade and one rumor (an uncleared outlaw hold nearby, from the bounty finder).
//
// Every vanilla form below is checked by tools/verify_ids.py (it reads the "// EDID (TYPE)" comments of this file).

constexpr std::int32_t kStaffRank = 3, kWandererRank = 2, kStaffCatchUp = 7;
constexpr float        kFolkReach = 8000.0f, kLeash = 1500.0f, kHorseReach = 2800.0f, kHorseRestHours = 12.0f;
constexpr RE::FormID   kPlayerHorseFaction = 0x068D78;

struct StaffKind
{
    const char*  role;
    const char*  name;
    Form         base;
    std::int32_t cost;
    float        dx, dy;     // from the companion's home (or the Keep's staff quarters)
    const char*  station[4]; // furniture names (substrings) worked by day
    const char*  goods;      // what they leave, for the menu
};
inline constexpr StaffKind kStaff[3] = {
    { "cook", "Hearth Cook", { "Skyrim.esm", 0x1034E6 }, 250, -90.0f, -90.0f, { "Cook", "Spit", "Pot", "Oven" }, "2 hot meals a day" },  // WEFarmerFemale (NPC_)
    { "guard", "Watch Guard", { "Skyrim.esm", 0x103505 }, 400, 90.0f, -90.0f, { nullptr, nullptr, nullptr, nullptr }, "a leather and 10 gold a day (road tolls)" },  // WEAdventurerBerserkerRedguardF (NPC_)
    { "smith", "Camp Smith", { "Skyrim.esm", 0x103503 }, 400, 0.0f, -170.0f, { "Anvil", "Forge", "Grindstone", "Workbench" }, "an ingot and 5 steel arrows a day" },  // WEAdventurerWarriorNordF (NPC_)
};
inline constexpr Form kMeals[5] = {
    { "Skyrim.esm", 0x0F431E },  // FoodVegetableSoup (ALCH)
    { "Skyrim.esm", 0x0F431D },  // FoodVenisonStew (ALCH)
    { "Skyrim.esm", 0x0F4314 },  // FoodBeefStew (ALCH)
    { "Skyrim.esm", 0x0F431B },  // FoodCabbagePotatoSoup (ALCH)
    { "Skyrim.esm", 0x0F4315 },  // FoodHorkerStew (ALCH)
};
inline constexpr Form kIngotIron{ "Skyrim.esm", 0x05ACE4 };   // IngotIron (MISC)
inline constexpr Form kIngotSteel{ "Skyrim.esm", 0x05ACE5 };  // IngotSteel (MISC)
inline constexpr Form kSteelArrow{ "Skyrim.esm", 0x01397F };  // SteelArrow (AMMO)
inline constexpr Form kLeather{ "Skyrim.esm", 0x0DB5D2 };     // Leather01 (MISC)

struct PetKind
{
    Form        base;
    const char* name;
    float       scale;
    const char* greet;
};
// by site type (3 Roost, 5-10 lairs, 11 Arcane); vanilla has no raven or bat actor, so the Roost keeps a wolf
inline constexpr PetKind kPets[kTypes] = {
    { {}, nullptr, 1.0f, nullptr },
    { {}, nullptr, 1.0f, nullptr },
    { {}, nullptr, 1.0f, nullptr },
    { { "Skyrim.esm", 0x023ABE }, "Night Wolf", 0.9f, "The night wolf pads over and leans against your leg." },                  // EncWolf (NPC_)
    { {}, nullptr, 1.0f, nullptr },
    { { "Skyrim.esm", 0x0829B3 }, "Sanctuary Fox", 1.0f, "The fox circles your feet, tail high." },                             // EncFox (NPC_)
    { { "Skyrim.esm", 0x04359C }, "Bastion Goat", 1.0f, "The goat bleats and butts your hand, looking for a treat." },           // EncGoatDomestic (NPC_)
    { { "Skyrim.esm", 0x0640B5 }, "Familiar", 0.9f, "The familiar flickers to your side, ears pricked." },                      // EncSummonFamiliar (NPC_)
    { { "Skyrim.esm", 0x023AAA }, "Tamed Frostbite Spider", 0.45f, "The little spider clicks its mandibles and scuttles closer." },  // EncFrostbiteSpider (NPC_)
    { { "Skyrim.esm", 0x023A92 }, "Ember Hound", 1.0f, "The hound bounds over, tail wagging, smelling of smoke." },              // EncDog (NPC_)
    { { "Skyrim.esm", 0x0829B6 }, "Pale Fox", 1.0f, "The pale fox slips out of the shadows to greet you." },                   // EncFoxArctic (NPC_)
    { { "Skyrim.esm", 0x0640B5 }, "Arcane Familiar", 0.9f, "The familiar circles you once, crackling softly." },               // EncSummonFamiliar (NPC_)
};

struct WandererKind
{
    const char*  name;
    Form         base;
    const char*  greet;
    Form         sells;
    std::int32_t n, price;
    const char*  lead;   // the rumor's opening
    const char*  quiet;  // when there is no outlaw hold left in these lands
};
inline constexpr WandererKind kWanderers[5] = {
    { "Wandering Pilgrim", { "Skyrim.esm", 0x015CC4 }, "Peace on your hearth, friend. May I rest a while?",  // dunEldergleamPilgrimNordM (NPC_)
      { "Skyrim.esm", 0x03EADE }, 2, 60,  // RestoreHealth02 (ALCH)
      "On the road I passed", "The roads were quiet. The Divines keep these lands well, it seems." },
    { "Itinerant Scholar", { "Skyrim.esm", 0x106117 }, "Fascinating place. I'm cataloguing the old ways of hearth-magic.",  // WEAdventurerMageShieldStaffHighElfF (NPC_)
      { "Skyrim.esm", 0x03EAE1 }, 2, 60,  // RestoreMagicka02 (ALCH)
      "My notes mention", "My notes are dull this season. Nothing dangerous between here and the next town." },
    { "Peddler", { "Skyrim.esm", 0x0BBCD2 }, "Good wares, fair prices! Well, fair-ish.",  // WEMerchantMiscMaleCommoner (NPC_)
      { "Skyrim.esm", 0x00000A }, 6, 40,  // Lockpick (MISC)
      "Mind the road past", "Trade's slow but the roads are safe. Can't complain." },
    { "Roving Hunter", { "Skyrim.esm", 0x0BFB47 }, "Saw your smoke. Mind if I warm my hands?",  // EncHunterRedguardF (NPC_)
      { "Skyrim.esm", 0x0DB5D2 }, 2, 40,  // Leather01 (MISC)
      "Steer clear of", "Game's plenty and the outlaws are gone. Good hunting country." },
    { "Sellsword", { "Skyrim.esm", 0x103504 }, "Just passing through. Unless you've work for a blade.",  // WEAdventurerWarriorRedguardM (NPC_)
      { "Skyrim.esm", 0x039BE8 }, 2, 50,  // RestoreStamina02 (ALCH)
      "There's coin to be made at", "No work for a blade around here. Someone's been thorough." },
};
// by site type: the two wanderer kinds that stop by (-1 none)
inline constexpr std::int8_t kWandererTheme[kTypes][2] = {
    { -1, -1 }, { -1, -1 }, { 4, 2 }, { 1, 0 }, { 2, 4 }, { 0, 1 }, { 1, 3 }, { 1, 4 }, { 1, 2 }, { 4, 3 }, { 0, 2 }, { 1, 0 },
};

struct FolkLive  // not saved
{
    bool              guestRolled{ false };
    bool              guestGreeted{ false };
    bool              petGreeted{ false };
    clock::time_point petFollowUntil{};
    float             staffLifeAt[3]{ -100.0f, -100.0f, -100.0f };
    std::int32_t      staffPhase[3]{ -1, -1, -1 };
};
std::array<FolkLive, kN> g_folk{};
RE::FormID              g_horseRested{ 0 };
float                   g_horseUntil{ 0.0f };
clock::time_point       g_folkSlow{};

std::int32_t TypeOf(std::size_t a_i) { return TypeOfSite(a_i); }
bool FactorIn(const State& s)
{
    const auto si = kTypeSite[4];
    if (si < 0) {
        return false;
    }
    const auto& d = kSites[si];
    for (std::size_t q = 0; q < d.quests.size() && q < kQ; ++q) {
        for (const auto& r : d.quests[q].rewards) {
            if (r.t == RewT::kCompanion && s.stage[q] >= 100) {
                return true;
            }
        }
    }
    return false;
}
bool FactorEarned()  // the Caravan's companion quest is done (the active caravan's ledger or a stashed one)
{
    const auto si = kTypeSite[4];
    if (si >= 0 && FactorIn(g_s[static_cast<std::size_t>(si)])) {
        return true;
    }
    return std::ranges::any_of(g_inst, [](const Inst& in) { return in.type == 4 && in.hasState && FactorIn(in.st); });
}
bool StaffOpen(std::size_t a_i) { return Settings::Get().siteStaff && RankNow(a_i) >= kStaffRank && FactorEarned(); }
std::int32_t StaffCount(const State& s) { return (s.staff & 1u) + ((s.staff >> 1) & 1u) + ((s.staff >> 2) & 1u); }

// where a folk actor stands: local (x, y) in the site's frame; at a Keep-stage base the staff use the quarters
void StaffHome(std::size_t a_i, std::size_t a_r, float& a_x, float& a_y)
{
    const auto& d = kSites[a_i];
    const auto& k = kStaff[a_r];
    if (const auto* b = ActiveBase(a_i); b && StageOf(*b) >= 4) {
        a_x = BD::kStaffSpot[a_r][0];  // esp/base_data.py STAFF_HOME / STAFF_OFF (the navmesh gate checks these spots)
        a_y = BD::kStaffSpot[a_r][1];
        return;
    }
    a_x = d.companion.x + k.dx;
    a_y = d.companion.y + k.dy;
}
RE::NiPoint3 FolkPoint(std::size_t a_i, const Frame& f, float a_x, float a_y)
{
    if (ActiveBase(a_i) && std::hypot(a_x, a_y) > 900.0f) {  // in a base's yard: on the ground
        return SitePoint(f, a_x, a_y, 8.0f, true);
    }
    return SitePoint(f, a_x, a_y, kSites[a_i].companion.z + 8.0f, false);  // the companion's floor height
}
RE::Actor* PlaceFolk(std::size_t a_i, const Frame& f, const Form& a_base, float a_x, float a_y, const char* a_name)
{
    auto* a = PlaceActor(f, a_base, a_x, a_y, kSites[a_i].companion.z, a_name);
    if (a) {
        a->SetPosition(FolkPoint(a_i, f, a_x, a_y), true);
    }
    return a;
}
void Leash(RE::Actor* a_actor, const RE::NiPoint3& a_home)
{
    if (a_actor && !a_actor->IsInCombat() && Dist2D(a_actor->GetPosition(), a_home) > kLeash) {
        a_actor->SetPosition(a_home, true);
    }
}

// ---- #10 staff ----
void StaffProduce(std::size_t a_i)
{
    const auto& d = kSites[a_i];
    auto&       s = g_s[a_i];
    if (!(s.staff & 7u)) {
        return;
    }
    const auto day = DayNow();
    auto*      box = Storage(d);
    if (!box) {
        return;
    }
    const bool  top = RankNow(a_i) >= 5;
    std::string what;
    for (std::size_t r = 0; r < 3; ++r) {
        if (!((s.staff >> r) & 1u)) {
            continue;
        }
        if (s.staffDay[r] <= 0 || s.staffDay[r] > day) {
            s.staffDay[r] = day;
            continue;
        }
        const auto days = std::min(day - s.staffDay[r], kStaffCatchUp);
        if (days <= 0) {
            continue;
        }
        s.staffDay[r] = day;
        auto add = [&](const Form& a_f, std::int32_t a_n) {
            if (auto* it = Bound(a_f); it && a_n > 0) {
                box->AddObjectToContainer(it, nullptr, a_n, nullptr);
            }
        };
        if (r == 0) {
            for (std::int32_t k = 0; k < days; ++k) {
                add(kMeals[static_cast<std::size_t>(day + k) % std::size(kMeals)], 1);
                add(kMeals[static_cast<std::size_t>(day + k + 2) % std::size(kMeals)], top ? 2 : 1);
            }
            what += std::format("{}{} meals", what.empty() ? "" : ", ", days * (top ? 3 : 2));
        } else if (r == 1) {
            add(kLeather, days);
            if (auto* g = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold)) {
                box->AddObjectToContainer(g, nullptr, days * (top ? 15 : 10), nullptr);
            }
            what += std::format("{}{} leather, {} gold", what.empty() ? "" : ", ", days, days * (top ? 15 : 10));
        } else {
            for (std::int32_t k = 0; k < days; ++k) {
                add(((day + k) & 1) ? kIngotSteel : kIngotIron, 1);
            }
            add(kSteelArrow, days * (top ? 8 : 5));
            what += std::format("{}{} ingots, {} steel arrows", what.empty() ? "" : ", ", days, days * (top ? 8 : 5));
        }
    }
    if (!what.empty()) {
        logger::info("Sites: {} staff left {} in storage", d.key, what);
        if (PlayerAt(d, 1500.0f)) {
            Notify(std::format("Your staff left goods in the {} storage: {}.", d.shortName, what));
        }
    }
}
void StaffLife(std::size_t a_i, const Frame& f, RE::PlayerCharacter* a_player)
{
    auto&       s = g_s[a_i];
    auto&       live = g_folk[a_i];
    const float hours = HoursNow();
    const float hour = std::fmod(hours, 24.0f);
    const bool  night = hour >= 22.0f || hour < 6.0f;
    std::vector<RE::TESObjectREFR*> taken;
    for (std::size_t r = 0; r < 3; ++r) {
        auto* a = LiveActor(s.staffRef[r]);
        if (!a || !a->Is3DLoaded() || a->IsInCombat() || a->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) {
            continue;
        }
        const auto phase = night ? 1 : 0;
        if (phase == live.staffPhase[r] && hours - live.staffLifeAt[r] < 2.0f && hours >= live.staffLifeAt[r]) {
            continue;
        }
        live.staffPhase[r] = phase;
        live.staffLifeAt[r] = hours;
        float hx = 0.0f, hy = 0.0f;
        StaffHome(a_i, r, hx, hy);
        const auto         home = Local(f.center, f.heading, hx, hy);
        RE::TESObjectREFR* pick = nullptr;
        float              best = 1e9f;
        ForFurniture(f, [&](RE::TESObjectREFR* a_ref, RE::TESFurniture* a_furn) {
            if (std::ranges::find(taken, a_ref) != taken.end()) {
                return;
            }
            const bool bed = a_furn->furnFlags.all(RE::TESFurniture::ActiveMarker::kCanSleep);
            bool       want = night && bed;
            if (!night && !bed) {
                const std::string_view n = a_furn->GetName() ? a_furn->GetName() : "";
                for (const char* st : kStaff[r].station) {
                    want = want || (st && n.find(st) != std::string_view::npos);
                }
            }
            const float dist = Dist2D(a_ref->GetPosition(), home);
            if (want && dist < best && dist < 1500.0f && Dist2D(a_ref->GetPosition(), a_player->GetPosition()) > 150.0f) {
                best = dist;
                pick = a_ref;
            }
        });
        if (pick) {
            taken.push_back(pick);
            Native(pick, "ObjectReference", "Activate", static_cast<RE::TESObjectREFR*>(a), false);
            logger::info("Sites: {} {} to {:08X} ({})", kSites[a_i].key, kStaff[r].role, pick->GetFormID(), night ? "bed" : "station");
        }
    }
}

// ---- #13 the lair pet ----
// 0.24.0: every pet kind the lairs and the Roost have, choosable at any site once its source is unlocked (petKind 1..7);
// 0 keeps the site's own pet, 255 means none. A rename is kept with the site (State::petName).
constexpr std::int32_t kPetChoiceType[7] = { 3, 5, 6, 7, 8, 9, 10 };  // the site type each kind comes from
// 0.25.0: a kind must be earned (its objective, Site care > Customize > Earn a pet) before any site can keep it
bool PetEarned(std::int32_t a_type)
{
    return !Settings::Get().petsEarned || (a_type >= 0 && a_type < kTypes && ((g_obj.petEarned >> a_type) & 1u));
}
bool PetChoiceUnlocked(std::size_t a_c)
{
    if (!PetEarned(kPetChoiceType[a_c])) {
        return false;
    }
    if (!Linear()) {
        return true;
    }
    const auto t = kPetChoiceType[a_c];
    if (t == 3) {
        return (g_unlocked >> 2) & 1u;
    }
    return (g_attuned >> (t - 5)) & 1u;
}
const PetKind* PetPick(std::size_t a_i)
{
    const auto  t = TypeOf(a_i);
    const auto& s = g_s[a_i];
    if (t < 0 || t >= kTypes || s.petKind == 255) {
        return nullptr;
    }
    if (s.petKind >= 1 && s.petKind <= 7) {
        return PetEarned(kPetChoiceType[s.petKind - 1]) ? &kPets[kPetChoiceType[s.petKind - 1]] : nullptr;
    }
    return kPets[t].name && PetEarned(t) ? &kPets[t] : nullptr;  // 0.25.0: the site's own pet is earned too, not given
}
std::int32_t PetTypeOf(std::size_t a_i)
{
    const auto& s = g_s[a_i];
    if (s.petKind >= 1 && s.petKind <= 7) {
        return kPetChoiceType[s.petKind - 1];
    }
    return TypeOf(a_i);
}
// the kinds you can earn: the site's own and every kind whose source you have unlocked (linear mode), not yet earned
void OpenPetEarn(std::size_t a_i)
{
    g_acts.clear();
    std::vector<std::string> labels;
    std::vector<std::int32_t> kinds;
    const auto own = TypeOf(a_i);
    for (std::int32_t t = 0; t < kTypes; ++t) {
        if (!kPets[t].name || !kPetEarn[t].role || PetEarned(t) || std::ranges::find(kinds, t) != kinds.end()) {
            continue;
        }
        bool open = t == own || !Linear();
        for (std::size_t c = 0; c < 7 && !open; ++c) {
            if (kPetChoiceType[c] == t) {
                open = t == 3 ? ((g_unlocked >> 2) & 1u) != 0 : ((g_attuned >> (t - 5)) & 1u) != 0;
            }
        }
        if (open) {
            kinds.push_back(t);
        }
    }
    std::string text = "Earn a pet. Once earned, a kind can be chosen at any of your sites (Customize > Pet).";
    for (const auto t : kinds) {
        const auto req = PetReq(t);
        text += std::format("\n{}: {}. Needs {}.", kPets[t].name, kPetEarn[t].role, ReqText(req));
        labels.push_back(std::format("Earn: {}", kPets[t].name));
        g_acts.push_back([a_i, t] {
            const auto r = PetReq(t);
            if (!ReqMet(r)) {
                Notify(std::format("{} needs {}.", kPets[t].name, ReqText(r)));
                OpenPetEarn(a_i);
                return;
            }
            ReqSpend(r);
            g_obj.petEarned |= 1u << t;
            logger::info("Sites: pet {} earned (mask {:X})", kPets[t].name, g_obj.petEarned);
            Notify(std::format("{} is yours: choose it in Customize > Pet.", kPets[t].name));
            OpenPetEarn(a_i);
        });
        if (labels.size() >= 5) {
            break;
        }
    }
    if (kinds.empty()) {
        text += "\nNo kind left to earn here (unlock more styles and attunements for more).";
    }
    labels.emplace_back("Back");
    g_acts.push_back([] {});
    ShowButtons(text, labels);
}
// 0.25.0 pet roles: gifts into the site's storage (one gift per interval, no catch-up, so nothing piles up), or a fighter
inline constexpr Form kPetGift[kTypes] = {
    {}, {}, {}, {}, {},
    { "Skyrim.esm", 0x065C9E },  // FoodRabbit (ALCH): Sanctuary Fox
    { "Skyrim.esm", 0x03AD8E },  // GoatHide (MISC): Bastion Goat
    { "Skyrim.esm", 0x02E4E2 },  // SoulGemPetty (SLGM): Familiar
    { "Skyrim.esm", 0x09151B },  // SpiderEgg (INGR): Frostbite Spider
    {},
    { "Skyrim.esm", 0x07EE01 },  // GlowingMushroom (INGR): Pale Fox
    { "Skyrim.esm", 0x02E4E2 },  // SoulGemPetty (SLGM): Arcane Familiar
};
inline constexpr std::int32_t kPetGiftDays[kTypes] = { 0, 0, 0, 0, 0, 1, 2, 3, 2, 0, 2, 3 };
inline constexpr std::int32_t kPetGiftCap = 10;  // no gift while the storage already holds this many of it
bool PetRoleTick(std::size_t a_i, RE::Actor* a_pet, RE::PlayerCharacter* a_player, bool a_force)
{
    auto&      s = g_s[a_i];
    const auto t = PetTypeOf(a_i);
    if (t < 0 || t >= kTypes) {
        return false;
    }
    if (t == 3 || t == 9) {  // fighters: the Night Wolf goes for hostile animals, the Ember Hound for any hostile near the site
        if (!a_pet || a_pet->IsInCombat() || Dist2D(a_pet->GetPosition(), a_player->GetPosition()) > 2000.0f) {
            return false;
        }
        for (auto* a : NearActors(a_pet->GetPosition(), 1200.0f, [&](RE::Actor* x) {
                 return x != a_pet && x != a_player && !x->IsDead() && x->IsHostileToActor(a_player) && (t == 9 || HasKw(x, kKAnimal));
             })) {
            Native(a_pet, "Actor", "StartCombat", a);
            logger::info("Sites: {} pet engages {:08X}", kSites[a_i].key, a->GetFormID());
            return true;
        }
        return false;
    }
    if (!kPetGiftDays[t]) {
        return false;
    }
    const auto day = DayNow();
    if (!a_force && s.petGiftDay > 0 && day - s.petGiftDay < kPetGiftDays[t]) {
        return false;
    }
    if (!a_force && s.petGiftDay <= 0) {
        s.petGiftDay = day;  // the first gift comes after one interval
        return false;
    }
    auto* box = Storage(kSites[a_i]);
    auto* it = Bound(kPetGift[t]);
    if (!box || !it) {
        return false;
    }
    s.petGiftDay = day;
    std::int32_t have = 0;
    for (const auto& [obj, cnt] : box->GetInventoryCounts([&](RE::TESBoundObject& o) { return &o == it; })) {
        have += cnt;
    }
    if (have >= kPetGiftCap) {
        return false;
    }
    box->AddObjectToContainer(it, nullptr, 1, nullptr);
    logger::info("Sites: {} pet left {} in the storage", kSites[a_i].key, it->GetName());
    return true;
}
std::string PetLabel(std::size_t a_i)
{
    const auto* k = PetPick(a_i);
    const auto& s = g_s[a_i];
    return !k ? std::string("none") : s.petName[0] ? std::format("{} ({})", s.petName.data(), k->name) : std::string(k->name);
}
// cycles: own pet, then each unlocked kind, then none
void PetCycle(std::size_t a_i)
{
    auto& s = g_s[a_i];
    std::uint8_t next = s.petKind;
    for (int n = 0; n < 10; ++n) {
        next = next == 255 ? 0 : next >= 7 ? 255 : static_cast<std::uint8_t>(next + 1);
        if (next == 0 || next == 255 || PetChoiceUnlocked(next - 1u)) {
            break;
        }
    }
    s.petKind = next;
    Unplace(s.pet);  // the new one comes at once
    s.pet = 0;
    s.petDay = -100;
}
bool PetOpen(std::size_t a_i)
{
    return Settings::Get().sitePets && PetPick(a_i);
}
void PetHome(std::size_t a_i, float& a_x, float& a_y)
{
    const auto& c = kSites[a_i].companion;
    a_x = c.x + 110.0f;
    a_y = c.y + 110.0f;
}
void PetTick(std::size_t a_i, const Frame& f, RE::PlayerCharacter* a_player)
{
    auto& s = g_s[a_i];
    auto& live = g_folk[a_i];
    auto* pet = LiveActor(s.pet);
    if (!pet) {
        if (s.pet) {  // dead or gone: a new one comes the next day
            if (auto* r = Ref(s.pet); r && r->As<RE::Actor>() && r->As<RE::Actor>()->IsDead()) {
                s.petDay = DayNow();
            }
            Unplace(s.pet);
        }
        if (DayNow() <= s.petDay) {
            return;
        }
        const auto* kp = PetPick(a_i);
        if (!kp) {
            return;
        }
        const auto& k = *kp;
        float       x = 0.0f, y = 0.0f;
        PetHome(a_i, x, y);
        if (auto* a = PlaceFolk(a_i, f, k.base, x, y, s.petName[0] ? s.petName.data() : k.name)) {
            a->SetScale(k.scale);
            a->AsActorValueOwner()->SetActorValue(RE::ActorValue::kConfidence, 3.0f);  // brave: it does not run from you
            s.pet = a->GetFormID();
            live.petGreeted = false;
            logger::info("Sites: {} pet {} placed ({:08X})", kSites[a_i].key, k.name, s.pet);
        }
        return;
    }
    float x = 0.0f, y = 0.0f;
    PetHome(a_i, x, y);
    const auto  now = clock::now();
    const float close = Dist2D(pet->GetPosition(), a_player->GetPosition());
    if (live.petFollowUntil != clock::time_point{} && now >= live.petFollowUntil) {
        live.petFollowUntil = {};
        Native(pet, "Actor", "ClearKeepOffsetFromActor");
    }
    if (live.petFollowUntil == clock::time_point{}) {
        Leash(pet, FolkPoint(a_i, f, x, y));
    }
    if (!live.petGreeted && close < 400.0f && pet->Is3DLoaded() && !a_player->IsInCombat()) {  // it reacts to you: comes over for a moment
        live.petGreeted = true;
        live.petFollowUntil = now + 8s;
        Native(pet, "Actor", "KeepOffsetFromActor", static_cast<RE::Actor*>(a_player), 60.0f, 110.0f, 0.0f, 0.0f, 0.0f, 180.0f, 200.0f, 60.0f);
        if (const auto* kp = PetPick(a_i)) {
            Notify(s.petName[0] ? std::format("{} comes over to greet you.", s.petName.data()) : std::string(kp->greet));
        }
    } else if (live.petGreeted && close > 2000.0f) {
        live.petGreeted = false;  // greets you again when you come back
    }
    if (PetRoleTick(a_i, pet, a_player, false)) {  // 0.25.0
        if (const auto t = PetTypeOf(a_i); t >= 0 && t < kTypes && kPetGiftDays[t] && close < 4000.0f) {
            Notify(std::format("{} left something in the site's storage.", s.petName[0] ? s.petName.data() : kPets[t].name));
        }
    }
}

// ---- #14 wanderers ----
const WandererKind* GuestKind(const State& s) { return s.guestKind >= 0 && s.guestKind < static_cast<std::int8_t>(std::size(kWanderers)) ? &kWanderers[s.guestKind] : nullptr; }
void GuestLeave(std::size_t a_i, bool a_say)
{
    auto& s = g_s[a_i];
    if (a_say) {
        if (const auto* k = GuestKind(s); k && LiveActor(s.guest)) {
            Notify(std::format("The {} moves on.", k->name));
        }
    }
    Unplace(s.guest);
    s.guestKind = -1;
}
void OpenGuest(std::size_t a_i);
void GuestRumor(std::size_t a_i)
{
    auto&       s = g_s[a_i];
    const auto* k = GuestKind(s);
    Frame       f;
    if (!k || !HostFrame(kSites[a_i], f)) {
        return;
    }
    s.guestDone |= 2u;
    FindBounties(a_i, f);
    std::string text;
    if (!g_bountyOffers.empty()) {
        const auto& o = g_bountyOffers[static_cast<std::size_t>(std::rand()) % g_bountyOffers.size()];
        bool        fort = false;
        const char* label = "camp";
        if (auto* loc = RE::TESForm::LookupByID<RE::BGSLocation>(o.loc)) {
            BountyKind(loc, fort, label);
        }
        text = std::format("{}: \"{} {} ({}, {} from here). Outlaws hold it still.\"", k->name, k->lead, LocName(o.loc), label, Where(f.center, o.at));
        g_bountyOffers.clear();  // the bounty board looks again when it is opened
    } else {
        text = std::format("{}: \"{}\"", k->name, k->quiet);
    }
    g_acts.assign(1, [a_i] { OpenGuest(a_i); });
    if (!ShowButtons(text, { "Back" })) {
        Notify(text);
    }
}
void GuestBuy(std::size_t a_i)
{
    auto&       s = g_s[a_i];
    const auto* k = GuestKind(s);
    auto*       player = RE::PlayerCharacter::GetSingleton();
    auto*       gold = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold);
    auto*       item = k ? Bound(k->sells) : nullptr;
    if (!k || !player || !gold || !item) {
        return;
    }
    if (player->GetItemCount(gold) < k->price) {
        Notify(std::format("{} gold needed.", k->price));
        OpenGuest(a_i);
        return;
    }
    player->RemoveItem(gold, k->price, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    player->AddObjectToContainer(item, nullptr, k->n, nullptr);
    s.guestDone |= 1u;
    Notify(std::format("Bought {} {} for {} gold.", k->n, Name(k->sells), k->price));
    OpenGuest(a_i);
}
void OpenGuest(std::size_t a_i)
{
    auto&       s = g_s[a_i];
    const auto* k = GuestKind(s);
    if (!k || !LiveActor(s.guest)) {
        return;
    }
    g_acts.clear();
    std::vector<std::string> labels;
    if (!(s.guestDone & 1u)) {
        labels.push_back(std::format("Buy {} {} ({} gold)", k->n, Name(k->sells), k->price));
        g_acts.push_back([a_i] { GuestBuy(a_i); });
    }
    if (!(s.guestDone & 2u)) {
        labels.emplace_back("Any news from the road?");
        g_acts.push_back([a_i] { GuestRumor(a_i); });
    }
    labels.emplace_back("Farewell");
    g_acts.push_back([] {});
    ShowButtons(std::format("{}: \"{}\"", k->name, k->greet), labels);
}
bool MenuBusy()
{
    auto* ui = RE::UI::GetSingleton();
    return !ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) || ui->IsMenuOpen(RE::MessageBoxMenu::MENU_NAME);
}
void GuestTick(std::size_t a_i, const Frame& f, RE::PlayerCharacter* a_player)
{
    auto&      s = g_s[a_i];
    auto&      live = g_folk[a_i];
    const auto t = TypeOf(a_i);
    const bool at = PlayerAt(kSites[a_i], 1500.0f);
    if (s.guest) {
        auto* g = LiveActor(s.guest);
        if (!g || HoursNow() >= s.guestUntil || !PlayerAt(kSites[a_i], 4000.0f)) {
            GuestLeave(a_i, g && at);
            return;
        }
        Leash(g, FolkPoint(a_i, f, kSites[a_i].board.x + 140.0f, kSites[a_i].board.y - 60.0f));
        if (!live.guestGreeted && Dist2D(g->GetPosition(), a_player->GetPosition()) < 300.0f && !a_player->IsInCombat() && !MenuBusy()) {
            live.guestGreeted = true;
            OpenGuest(a_i);
        }
        return;
    }
    if (!at) {
        live.guestRolled = false;
        return;
    }
    if (live.guestRolled || !Settings::Get().siteWanderers || Settings::Get().autoTest || t < 0 || kWandererTheme[t][0] < 0 || RankNow(a_i) < kWandererRank) {
        return;
    }
    live.guestRolled = true;  // one roll per visit
    if (static_cast<float>(DayNow() - s.guestDay) < Settings::Get().wandererDays || Rand01() > 0.6f) {
        return;
    }
    const auto  kind = kWandererTheme[t][std::rand() & 1];
    const auto& k = kWanderers[kind];
    if (auto* a = PlaceFolk(a_i, f, k.base, kSites[a_i].board.x + 140.0f, kSites[a_i].board.y - 60.0f, k.name)) {
        s.guest = a->GetFormID();
        s.guestKind = kind;
        s.guestDay = DayNow();
        s.guestUntil = HoursNow() + 8.0f;
        s.guestDone = 0;
        live.guestGreeted = false;
        Notify(std::format("A {} has stopped at the {}.", k.name, kSites[a_i].shortName));
        logger::info("Sites: {} wanderer {} ({:08X})", kSites[a_i].key, k.name, s.guest);
    }
}

// ---- the menus (Site care > Tend the site) ----
void OpenStaff(std::size_t a_i)
{
    const auto& d = kSites[a_i];
    auto&       s = g_s[a_i];
    g_acts.clear();
    std::vector<std::string> labels;
    for (std::size_t r = 0; r < 3; ++r) {
        const auto& k = kStaff[r];
        if ((s.staff >> r) & 1u) {
            labels.push_back(std::format("Let the {} go", k.role));
            g_acts.push_back([a_i, r] {
                auto& st = g_s[a_i];
                st.staff &= static_cast<std::uint8_t>(~(1u << r));
                Unplace(st.staffRef[r]);
                Notify(std::format("The {} packs up and leaves.", kStaff[r].role));
                OpenStaff(a_i);
            });
        } else {
            labels.push_back(std::format("Hire a {} ({})", k.role, ReqText(StaffReq(a_i, k.cost))));  // 0.25.0: a slay objective, no gold
            g_acts.push_back([a_i, r] {
                auto*      player = RE::PlayerCharacter::GetSingleton();
                auto&      st = g_s[a_i];
                const auto req = StaffReq(a_i, kStaff[r].cost);
                if (!player || !ReqMet(req)) {
                    Notify(std::format("To hire a {}: {}.", kStaff[r].role, ReqText(req)));
                    OpenStaff(a_i);
                    return;
                }
                ReqSpend(req);
                st.staff |= static_cast<std::uint8_t>(1u << r);
                st.staffDay[r] = DayNow();
                logger::info("Sites: {} hired a {}", kSites[a_i].key, kStaff[r].role);
                Notify(std::format("The Factor sends word: a {} is on the way to the {}.", kStaff[r].role, kSites[a_i].shortName));
                OpenStaff(a_i);
            });
        }
    }
    labels.emplace_back("Back");
    g_acts.push_back([a_i] { OpenTend(a_i); });
    const bool keep = ActiveBase(a_i) && StageOf(*ActiveBase(a_i)) >= 4;
    ShowButtons(std::format("Staff of the {}, found by the Factor. They work while you are away and leave their goods in the site's storage: "
                            "a cook {}, a guard {}, a smith {} (more at rank V).{}",
                    d.shortName, kStaff[0].goods, kStaff[1].goods, kStaff[2].goods, keep ? " They live in the Keep's staff quarters." : ""),
        labels);
}
bool FolkTendShown(std::size_t a_i) { return StaffOpen(a_i) || (g_s[a_i].staff & 7u) || LiveActor(g_s[a_i].guest); }
void FolkTend(std::size_t a_i, std::vector<std::string>& a_labels)
{
    auto& s = g_s[a_i];
    if (StaffOpen(a_i) || (s.staff & 7u)) {
        a_labels.push_back(std::format("Staff ({} of 3 hired)", StaffCount(s)));
        g_acts.push_back([a_i] { OpenStaff(a_i); });
    }
    if (const auto* k = GuestKind(s); k && LiveActor(s.guest)) {
        a_labels.push_back(std::format("Talk with the {}", k->name));
        g_acts.push_back([a_i] { OpenGuest(a_i); });
    }
}

// ---- #13 Horse's Rest ----
RE::Actor* OwnHorseNear(RE::PlayerCharacter* a_player)
{
    auto  h = a_player->GetInfoRuntimeData().lastRiddenMount.get();
    auto* horse = h.get();
    auto* fac = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerHorseFaction);
    if (!horse || horse->IsDead() || (fac && !horse->IsInFaction(fac)) || horse->GetWorldspace() != a_player->GetWorldspace() ||
        Dist2D(horse->GetPosition(), a_player->GetPosition()) > kHorseReach) {
        return nullptr;
    }
    return horse;
}
bool AtCampForHorse(RE::PlayerCharacter* a_player)
{
    auto* ws = a_player->GetWorldspace();
    if (!ws) {
        return false;
    }
    for (std::int32_t kind = 0; kind <= kArcaneKind; ++kind) {  // every camp style, the neutral camp too
        Bundles::CampInfo ci;
        if (Bundles::CampFrame(kind, ci) && ci.worldspace == ws->GetFormID() && Dist2D(a_player->GetPosition(), ci.center) < ci.radius + 400.0f) {
            return true;
        }
    }
    return BaseHere(a_player, 200.0f) != nullptr;
}
void HorseRestOff()
{
    if (auto* old = RE::TESForm::LookupByID<RE::Actor>(g_horseRested)) {
        if (auto* sp = Own<RE::SpellItem>(BD::kHorseRest); sp && old->HasSpell(sp)) {
            old->RemoveSpell(sp);
        }
    }
    g_horseRested = 0;
    g_horseUntil = 0.0f;
}
void FolkSlept(float a_slept)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!Settings::Get().horseRest || !player || a_slept < 1.0f || !AtCampForHorse(player)) {
        return;
    }
    auto* horse = OwnHorseNear(player);
    auto* sp = Own<RE::SpellItem>(BD::kHorseRest);
    if (!horse || !sp) {
        return;
    }
    if (g_horseRested && g_horseRested != horse->GetFormID()) {
        HorseRestOff();
    }
    if (!horse->HasSpell(sp)) {
        horse->AddSpell(sp);
    }
    g_horseRested = horse->GetFormID();
    g_horseUntil = HoursNow() + kHorseRestHours;  // sleeping again refreshes it (it never stacks)
    Notify(std::format("{} rested too: Horse's Rest (more stamina) for {:.0f} hours.", horse->GetDisplayFullName(), kHorseRestHours));
    logger::info("Sites: Horse's Rest on {:08X} until {:.1f}", g_horseRested, g_horseUntil);
}

// ---- the tick (every 2 s) and tear-down ----
void FolkTearDown(std::size_t a_i)
{
    auto& s = g_s[a_i];
    for (auto& id : s.staffRef) {
        Unplace(id);
    }
    Unplace(s.pet);
    if (s.guest) {
        GuestLeave(a_i, false);
    }
    g_folk[a_i] = FolkLive{};
}
void FolkTick(RE::PlayerCharacter* a_player)
{
    const auto now = clock::now();
    if (now - g_folkSlow < 2s) {
        return;
    }
    g_folkSlow = now;
    if (g_horseRested && (HoursNow() >= g_horseUntil || !Settings::Get().horseRest)) {
        HorseRestOff();
    }
    auto* ws = a_player->GetWorldspace();
    for (std::size_t i = 0; i < kN; ++i) {
        auto& s = g_s[i];
        StaffProduce(i);
        Frame f;
        if (!HostFrame(kSites[i], f)) {
            if (HeartFrameFor(i, f)) {  // 0.34.0: this lair's pet is bound where its Lair Heart stands
                const bool atHeart = ws && ws->GetFormID() == f.worldspace && Dist2D(a_player->GetPosition(), f.center) < kFolkReach;
                if (PetOpen(i) && atHeart) {
                    PetTick(i, f, a_player);
                } else if (!PetOpen(i)) {
                    Unplace(s.pet);
                }
                continue;
            }
            if (s.pet || s.guest || std::ranges::any_of(s.staffRef, [](RE::FormID id) { return id != 0; })) {
                FolkTearDown(i);
            }
            continue;
        }
        const bool close = ws && ws->GetFormID() == f.worldspace && f.anchor && Dist2D(a_player->GetPosition(), f.center) < kFolkReach;
        // staff: placed while you are close, gone when the site folds (they keep working)
        for (std::size_t r = 0; r < 3; ++r) {
            const bool want = Settings::Get().siteStaff && ((s.staff >> r) & 1u);
            if (!want) {
                Unplace(s.staffRef[r]);
                continue;
            }
            if (!close) {
                continue;
            }
            float x = 0.0f, y = 0.0f;
            StaffHome(i, r, x, y);
            if (auto* a = LiveActor(s.staffRef[r])) {
                if (a->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal) {
                    Leash(a, FolkPoint(i, f, x, y));
                }
                continue;
            }
            Unplace(s.staffRef[r]);
            if (auto* a = PlaceFolk(i, f, kStaff[r].base, x, y, kStaff[r].name)) {
                s.staffRef[r] = a->GetFormID();
                if (r == 1) {
                    a->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 1.0f);  // the guard takes on what comes at the site
                    a->AsActorValueOwner()->SetActorValue(RE::ActorValue::kConfidence, 3.0f);
                }
                logger::info("Sites: {} {} placed ({:08X})", kSites[i].key, kStaff[r].role, s.staffRef[r]);
            }
        }
        if (close && PlayerAt(kSites[i], 1500.0f)) {
            StaffLife(i, f, a_player);
        }
        if (PetOpen(i) && close) {
            PetTick(i, f, a_player);
        } else if (!PetOpen(i)) {
            Unplace(s.pet);
        }
        GuestTick(i, f, a_player);  // a wanderer also leaves while you are away
    }
}

// ---- co-save (HWS1 v8): Horse's Rest (the rest is in each State) ----
void FolkSave(SKSE::SerializationInterface* a_intfc)
{
    W(a_intfc, g_horseRested), W(a_intfc, g_horseUntil);
}
void FolkLoad(SKSE::SerializationInterface* a_intfc)
{
    R(a_intfc, g_horseRested), R(a_intfc, g_horseUntil);
    g_horseRested = Fix(a_intfc, g_horseRested);
}
void FolkRevert()
{
    g_horseRested = 0;
    g_horseUntil = 0.0f;
    g_folk = {};
}
std::string FolkText()
{
    std::string out;
    for (std::size_t i = 0; i < kN; ++i) {
        const auto& s = g_s[i];
        if ((s.staff & 7u) || s.pet || s.guest) {
            out += std::format("{}: staff {:X}, pet {:08X}, wanderer {:08X}\n", kSites[i].key, s.staff, s.pet, s.guest);
        }
    }
    if (g_horseRested) {
        out += std::format("Horse's Rest on {:08X} until hour {:.1f}\n", g_horseRested, g_horseUntil);
    }
    return out;
}
