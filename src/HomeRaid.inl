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

// 0.31.0 camp to base, milestone 5: home defense (docs/plans/home-defense-raids.md, camp-to-base.md section 5).
// Included in Sites.cpp's private namespace after BaseBuild.inl.
//
// - Who is raided: your camp at rank III or more, and a permanent base where your spouse or a child lives. Never a home
//   within fHomeRaidSafeMeters of a city or town, never in the built-in test mode (except its raid check), never within
//   fHomeRaidCooldownHours of the last raid.
// - When: every fHomeRaidDays a roll of fHomeRaidChance (+20% for a vampire or werewolf, -5% per defense, at most -25%).
//   A runner warns you first and the quest "Defend Your Home" starts (a map marker on the home). Get home within
//   fHomeRaidWarnHours: the raiders come a few seconds after you arrive. Ignore it and the raid is fought without you:
//   your defenses may hold, else 1-3 placed pieces are wrecked (never items, never people), and the next raid comes sooner.
// - Attackers match who you are (first that fits): a vampire is hunted by the Dawnguard (the Vigilants of Stendarr without
//   Dawnguard.esm); a werewolf or a Companion of the Circle by the Silver Hand; a Dawnguard by vampires; a Stormcloak by
//   Imperial soldiers and a legionnaire by Stormcloaks; a Dark Brotherhood assassin by the Penitus Oculatus; a camp whose
//   Hunter pieces stand by beasts; anyone else by bandits. Party by camp rank: III 3, IV 5 with a boss, V 7 with a boss in
//   two waves; one fewer per two defenses (at least 2). They come from beyond your outermost pieces.
// - Residents: children hide inside your hall or tent (or at their bed), invulnerable (ghost), essential and held in
//   place, and their health is restored every second: a child can never die, whatever the mods. Your spouse takes cover
//   with them (iSpouseRaidMode=0) or fights, essential unless bSpouseCanDie=1, and is Recovering for a week if downed.
//   Followers fight and are essential for the raid. Everything is undone when the raid ends.
// - Winning (every attacker dead or fled): points to the home's ledger, kills to its theme bank and a material bundle of
//   its theme; at rank IV+ a trophy piece in the stash; at V Hearth Defended (+10% damage at home for a day). No gold.
// - Losing (an attacker holds the hearth for 30 s while you are away from it, or you leave during the raid): 1-3 placed
//   pieces are wrecked (disabled), nothing is taken. Repair them with half their materials at the workbench (G).

namespace HR
{
    enum Kind : std::uint8_t { kBandits, kDawnguard, kVigilants, kSilverHand, kVampires, kImperials, kStormcloaks, kPenitus, kBeasts, kKinds };
    struct KindDef
    {
        const char*         label;
        const char*         arrive;
        std::array<Form, 4> members;  // cycled (an empty plugin ends the list)
        Form                boss;
        bool                force;    // not hostile to you by faction: made your enemies for the raid
        const char*         trophy;   // the rank IV+ trophy: a catalog piece label, or "" for the beast trophy
    };
    // Every vanilla form is checked against the masters' EDIDs (the comments: EDID (TYPE)).
    inline constexpr KindDef kKind[kKinds] = {
        { "Bandits", "Bandits pour out of the trees, after everything you own!",
          { Form{ "Skyrim.esm", 0x039CFC }, Form{ "Skyrim.esm", 0x01E770 }, Form{ "Skyrim.esm", 0x03DEC8 }, Form{} },  // LCharBanditMelee1H, LCharBanditMissile, LCharBanditMelee2H (LVLN)
          Form{ "Skyrim.esm", 0x03DF16 }, false, "Banner post" },                                                     // LCharBanditBoss (LVLN)
        { "Dawnguard hunters", "Crossbows in the dark: the Dawnguard have come for the vampire!",
          { Form{ "Dawnguard.esm", 0x014281 }, Form{ "Dawnguard.esm", 0x01A11B }, Form{ "Dawnguard.esm", 0x01A11C }, Form{} },  // LCharDawnguardMelee1H, ...NordF, ...RedguardM (LVLN)
          Form{ "Dawnguard.esm", 0x01A11A }, true, "Banner post" },                                                          // LCharDawnguardMelee1HOrcM (LVLN)
        { "Vigilants of Stendarr", "Vigilants of Stendarr march on your home, torches high!",
          { Form{ "Skyrim.esm", 0x0BFB53 }, Form{}, Form{}, Form{} },  // LCharVigilantOfStendarr (LVLN)
          Form{ "Skyrim.esm", 0x0BFB53 }, true, "Banner post" },
        { "The Silver Hand", "The Silver Hand! They have tracked the beast to its den.",
          { Form{ "Skyrim.esm", 0x04499F }, Form{ "Skyrim.esm", 0x108BBC }, Form{ "Skyrim.esm", 0x108BBE }, Form{} },  // LvlSilverHandMeleeAny, LvlSilverHandAmbush1, LvlSilverHandAmbush2 (NPC_)
          Form{ "Skyrim.esm", 0x108BBF }, true, "Banner post" },                                                       // LvlSilverHandAmbush5 (NPC_)
        { "Vampires", "Cold figures gather at the edge of the light. Vampires!",
          { Form{ "Skyrim.esm", 0x033973 }, Form{}, Form{}, Form{} },  // LCharVampire (LVLN)
          Form{ "Skyrim.esm", 0x0339A9 }, false, "Banner post" },      // LCharVampireBoss (LVLN)
        { "Imperial soldiers", "Legion boots on the road: the Empire has come for a rebel!",
          { Form{ "Skyrim.esm", 0x01FC5B }, Form{}, Form{}, Form{} },  // LCharSoldierImperial (LVLN)
          Form{ "Skyrim.esm", 0x01FC5B }, true, "Imperial banner" },
        { "Stormcloak soldiers", "Blue cloaks in the trees: the Stormcloaks want the Legion's friend!",
          { Form{ "Skyrim.esm", 0x01FC5C }, Form{}, Form{}, Form{} },  // LCharSoldierSons (LVLN)
          Form{ "Skyrim.esm", 0x01FC5C }, true, "Stormcloak banner" },
        { "The Penitus Oculatus", "Agents of the Penitus Oculatus close in on the assassin's home!",
          { Form{ "Skyrim.esm", 0x07D99F }, Form{}, Form{}, Form{} },  // LCharPenitusOculatus (LVLN)
          Form{ "Skyrim.esm", 0x07D99F }, true, "Imperial banner" },
        { "Beasts", "Something big and hungry is circling the camp!",
          { Form{ "Skyrim.esm", 0x0B83C2 }, Form{ "Skyrim.esm", 0x042266 }, Form{}, Form{} },  // LCharWolf, LCharBearAll (LVLN)
          Form{ "Skyrim.esm", 0x0FE2D6 }, false, "" },                                          // LvlSabreCatAll (NPC_)
    };
    inline constexpr Form kBeastTrophy{ "Skyrim.esm", 0x0D928D };      // WallMountedSabreCat01 (STAT)
    inline constexpr Form kVampireKw{ "Skyrim.esm", 0x0A82BB };        // Vampire (KYWD)
    inline constexpr Form kWerewolfChange{ "Skyrim.esm", 0x092C48 };   // WerewolfChange (SPEL)
    inline constexpr Form kCircle{ "Skyrim.esm", 0x0FF234 };           // CompanionsCircle (FACT)
    inline constexpr Form kDawnguardFac{ "Dawnguard.esm", 0x014217 };  // DLC1DawnguardFaction (FACT)
    inline constexpr Form kSons{ "Skyrim.esm", 0x02BF9B };             // CWSonsFaction (FACT)
    inline constexpr Form kLegion{ "Skyrim.esm", 0x02BF9A };           // CWImperialFaction (FACT)
    inline constexpr Form kBrotherhood{ "Skyrim.esm", 0x01BDB3 };      // DarkBrotherhoodFaction (FACT)
    inline constexpr Form kLocCity{ "Skyrim.esm", 0x013168 };          // LocTypeCity (KYWD)
    inline constexpr Form kLocTown{ "Skyrim.esm", 0x013166 };          // LocTypeTown (KYWD)
    // material bundles by theme (0 Imperial, 1 Nordic, 2 Wild; your camp is Wild): (form, count at III, IV, V)
    struct Mat
    {
        Form         form;
        std::int32_t n[3];
    };
    inline constexpr Mat kBundle[3][3] = {
        { { Form{ "Skyrim.esm", 0x05ACE4 }, { 3, 5, 8 } }, { Form{ "Skyrim.esm", 0x05ACE5 }, { 1, 2, 4 } }, { Form{ "Skyrim.esm", 0x06F993 }, { 4, 6, 8 } } },    // IngotIron, IngotSteel, Firewood01 (MISC)
        { { Form{ "Skyrim.esm", 0x06F993 }, { 8, 12, 16 } }, { Form{ "Skyrim.esm", 0x0DB5D2 }, { 2, 3, 5 } }, { Form{ "Skyrim.esm", 0x0800E4 }, { 4, 6, 10 } } },  // Firewood01, Leather01, LeatherStrips (MISC)
        { { Form{ "Skyrim.esm", 0x0DB5D2 }, { 3, 5, 8 } }, { Form{ "Skyrim.esm", 0x0800E4 }, { 2, 3, 5 } }, { Form{ "Skyrim.esm", 0x06F993 }, { 4, 6, 8 } } },    // Leather01, LeatherStrips, Firewood01 (MISC) (0.53.0: no wolf pelts)
    };
    inline constexpr std::int32_t kParty[3] = { 3, 5, 7 }, kPts[3] = { 6, 9, 12 }, kKills[3] = { 3, 5, 8 };

    struct Who  // the player, for the attacker choice (a pure function, checked in the test mode)
    {
        bool vampire{ false }, werewolf{ false }, circle{ false }, dawnguard{ false }, sons{ false }, legion{ false }, brotherhood{ false }, hunterHome{ false };
        bool dawnguardEsm{ true };
    };
    constexpr Kind Pick(const Who& w)
    {
        if (w.vampire) {
            return w.dawnguardEsm ? kDawnguard : kVigilants;
        }
        if (w.werewolf || w.circle) {
            return kSilverHand;
        }
        if (w.dawnguard) {
            return kVampires;
        }
        if (w.sons) {
            return kImperials;
        }
        if (w.legion) {
            return kStormcloaks;
        }
        if (w.brotherhood) {
            return kPenitus;
        }
        return w.hunterHome ? kBeasts : kBandits;
    }

    struct Wreck
    {
        RE::FormID    ref{ 0 };
        std::uint16_t piece{ 0 };
    };
    struct Prot
    {
        RE::FormID   id{ 0 };
        std::uint8_t flags{ 0 };  // 1 hidden (ghost, held), 2 was essential, 4 made essential, 8 spouse
    };
    struct State  // saved (HWS1 v14)
    {
        std::uint8_t            phase{ 0 };     // 0 none, 1 warned, 2 fighting
        std::uint8_t            homeKind{ 0 };  // 1 your camp, 2 a base
        std::uint32_t           inst{ 0 };      // the base's instance
        std::uint8_t            kind{ 0 };
        std::uint8_t            tier{ 3 };
        std::uint8_t            wave2{ 0 };     // raiders still to come in the second wave
        std::uint8_t            report{ 0 };    // told when you are next at home: 1 held without you, 2 overrun without you
        std::uint8_t            pendingWreck{ 0 };
        float                   warnUntil{ 0.0f };
        float                   nextRoll{ 0.0f };
        float                   lastEnd{ -1000.0f };
        float                   defendedUntil{ 0.0f };
        float                   recoverUntil{ 0.0f };
        RE::FormID              recovering{ 0 };
        std::vector<RE::FormID> raiders;        // live and dead (bodies are cleared when you are far)
        std::vector<Wreck>      wrecked;
        std::vector<Prot>       prot;
        std::int32_t            won{ 0 }, lost{ 0 }, ignored{ 0 };
        std::uint16_t           stage{ 0 };     // the quest stage last set
    };
    struct Live  // not saved
    {
        clock::time_point tick{}, poke{}, spawnAt{};
        std::int32_t      hearthSecs{ 0 }, awaySecs{ 0 };
        bool              aliasOk{ false };
        bool              injured{ false };
        bool              force{ false };     // the test mode's raid check
        std::vector<std::pair<RE::FormID, RE::NiPoint3>> cities;
        bool              citiesRead{ false };
        std::int32_t      guarded{ 0 };       // health restores (test mode)
        RE::FormID        testSpouse{ 0 };    // 0.31.3: the raid check's stand-in spouse (only while forced)
    };
}
HR::State g_hr;
HR::Live  g_hrl;

struct HomeAt
{
    RE::FormID         ws{ 0 };
    RE::NiPoint3       center{};
    float              heading{ 0.0f };
    float              radius{ 0.0f };  // the outermost piece
    float              reach{ 0.0f };   // where its pieces may stand
    RE::TESObjectREFR* anchor{ nullptr };
    Base*              base{ nullptr };
    std::string        name;
    std::int32_t       theme{ 2 };
};
bool HomeFrame(std::uint8_t a_kind, std::uint32_t a_inst, HomeAt& a_out)
{
    const float maxR = Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter;
    if (a_kind == 1) {
        Bundles::CampInfo ci;
        if (!Bundles::CampFrame(4, ci)) {
            return false;
        }
        a_out.ws = ci.worldspace;
        a_out.center = ci.center;
        a_out.heading = ci.heading;
        a_out.reach = maxR + 300.0f;
        a_out.radius = std::max(ci.radius, Arrange::FarthestWithin(ci.center, a_out.reach));
        a_out.anchor = ci.anchor;
        a_out.base = nullptr;
        a_out.name = "your camp";
        a_out.theme = 2;
        return true;
    }
    if (a_kind == 2) {
        auto* b = BaseOfInst(a_inst);
        if (!b) {
            return false;
        }
        a_out.ws = b->ws;
        a_out.center = b->center;
        a_out.heading = b->heading;
        a_out.reach = BaseReach(*b);
        a_out.radius = std::max(b->pieceMode ? b->hostRadius : RingOf(*b), Arrange::FarthestWithin(b->center, a_out.reach));
        a_out.anchor = AnchorOf(*b);
        a_out.base = b;
        a_out.name = BaseName(*b);
        a_out.theme = std::clamp<std::int32_t>(b->theme, 0, 2);
        return true;
    }
    return false;
}
bool HouseholdAt(const Base& b) { return b.resident[0] != 0 || ChildCount(b) > 0; }

// ---- safe near cities: the map markers of every city and town location ----
const std::vector<std::pair<RE::FormID, RE::NiPoint3>>& Cities()
{
    if (g_hrl.citiesRead) {
        return g_hrl.cities;
    }
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* city = dh ? ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, HR::kLocCity.id, HR::kLocCity.plugin) : nullptr;
    auto* town = dh ? ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, HR::kLocTown.id, HR::kLocTown.plugin) : nullptr;
    if (!dh || (!city && !town)) {
        return g_hrl.cities;
    }
    g_hrl.citiesRead = true;
    for (auto* loc : dh->GetFormArray<RE::BGSLocation>()) {
        if (!loc || !((city && loc->HasKeyword(city)) || (town && loc->HasKeyword(town)))) {
            continue;
        }
        auto marker = loc->worldLocMarker.get();
        auto* ws = marker ? marker->GetWorldspace() : nullptr;
        if (marker && ws) {
            g_hrl.cities.emplace_back(ws->GetFormID(), marker->GetPosition());
        }
    }
    logger::info("Home defense: {} city and town markers (no raids within {} m)", g_hrl.cities.size(), Settings::Get().homeRaidSafeMeters);
    return g_hrl.cities;
}
bool NearCity(RE::FormID a_ws, const RE::NiPoint3& a_pos)
{
    const float r = Settings::Get().homeRaidSafeMeters * Settings::kUnitsPerMeter;
    if (r <= 0.0f) {
        return false;
    }
    return std::ranges::any_of(Cities(), [&](const auto& c) { return c.first == a_ws && Dist2D(c.second, a_pos) < r; });
}

// ---- defenses: what you placed ----
std::int32_t Defenses(const HomeAt& h)
{
    std::int32_t walls = 0, towers = 0, stakes = 0, braziers = 0;
    for (const auto id : Arrange::FreeRefsWithin(h.center, h.reach)) {
        std::uint16_t piece = 0;
        RE::FormID    form = 0;
        bool          ex = false;
        if (!Arrange::FreeInfo(id, piece, form, ex) || piece >= Arrange::Catalog::kPieces.size()) {
            continue;
        }
        const auto&       p = Arrange::Catalog::kPieces[piece];
        const std::string cat = Arrange::Catalog::kCats[p.cat].name;
        if (p.role == Arrange::Catalog::kRoleWall || p.role == Arrange::Catalog::kRoleGate) {
            ++walls;
        } else if (p.role == Arrange::Catalog::kRoleTower || p.role == Arrange::Catalog::kRoleKeep) {
            ++towers;
        } else if (cat == "Palisade") {
            ++stakes;
        } else if (cat == "Lights II") {
            ++braziers;
        }
    }
    return std::min(5, walls / 4 + towers + stakes / 3 + braziers / 2 + (WardWithin(h.center, h.reach) ? 1 : 0));  // 0.34.0 ward totem
}

// ---- the attackers ----
HR::Who WhoNow(const HomeAt& h)
{
    HR::Who w;
    auto*   player = RE::PlayerCharacter::GetSingleton();
    auto*   dh = RE::TESDataHandler::GetSingleton();
    if (!player || !dh) {
        return w;
    }
    auto fac = [&](const Form& f) {
        auto* x = ::HW::Integrations::LookupForm<RE::TESFaction>(dh, f.id, f.plugin);
        return x && player->IsInFaction(x);
    };
    auto* kw = ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, HR::kVampireKw.id, HR::kVampireKw.plugin);
    auto* race = player->GetRace();
    w.vampire = kw && race && race->HasKeyword(kw);
    auto* wc = ::HW::Integrations::LookupForm<RE::SpellItem>(dh, HR::kWerewolfChange.id, HR::kWerewolfChange.plugin);
    w.werewolf = wc && player->HasSpell(wc);
    w.circle = fac(HR::kCircle);
    w.dawnguardEsm = ::HW::Integrations::LookupLoadedModByName(dh, "Dawnguard.esm") != nullptr;
    w.dawnguard = w.dawnguardEsm && fac(HR::kDawnguardFac);
    w.sons = fac(HR::kSons);
    w.legion = fac(HR::kLegion);
    w.brotherhood = fac(HR::kBrotherhood);
    w.hunterHome = !h.base && g_bb.hunterPlaced;
    return w;
}
float Threat(const HR::Who& w) { return (w.vampire || w.werewolf) ? 0.20f : 0.0f; }

void HRStage(std::uint16_t a_stage, std::initializer_list<std::int32_t> a_done, std::initializer_list<std::int32_t> a_show)
{
    auto* q = Own<RE::TESQuest>(BD::kHomeQuest);
    if (!q) {
        return;
    }
    g_hr.stage = a_stage;
    Native(q, "Quest", "SetCurrentStageID", static_cast<std::int32_t>(a_stage));
    for (const auto o : a_done) {
        Native(q, "Quest", "SetObjectiveCompleted", o, true);
    }
    for (const auto o : a_show) {
        Native(q, "Quest", "SetObjectiveDisplayed", o, true, false);
    }
    logger::info("Home defense: quest stage {}", a_stage);
}
std::string Hours(float a_h) { return a_h >= 1.5f ? std::format("{:.0f} hours", a_h) : "an hour"; }

void HRWarn(std::uint8_t a_homeKind, std::uint32_t a_inst, const HomeAt& h)
{
    const auto w = WhoNow(h);
    g_hr.phase = 1;
    g_hr.homeKind = a_homeKind;
    g_hr.inst = a_inst;
    g_hr.kind = HR::Pick(w);
    g_hr.tier = static_cast<std::uint8_t>(std::clamp(CampRank(), 3, 5));
    g_hr.warnUntil = HoursNow() + Settings::Get().homeRaidWarnHours;
    g_hr.wave2 = 0;
    g_hrl.spawnAt = {};
    g_hrl.aliasOk = false;
    if (auto* q = Own<RE::TESQuest>(BD::kHomeQuest)) {
        Native(q, "Quest", "Reset");
        Native(q, "Quest", "Start");
    }
    HRStage(10, {}, { 10 });
    logger::info("Home defense: {} warned of {} (tier {}), {} h to get home", h.name, HR::kKind[g_hr.kind].label, g_hr.tier, Settings::Get().homeRaidWarnHours);
    Message(std::format("A runner finds you, out of breath: {} are gathering to raid {}. Get home within {} to defend it (Defend Your Home).", HR::kKind[g_hr.kind].label,
        h.name, Hours(Settings::Get().homeRaidWarnHours)));
}

// ---- residents: hidden, invulnerable, never killable ----
RE::NiPoint3 HideSpot(const HomeAt& h, std::size_t a_n)
{
    RE::NiPoint3 best = h.anchor ? h.anchor->GetPosition() : h.center;
    float        bestD = 1.0e9f;
    for (const auto id : Arrange::FreeRefsWithin(h.center, h.reach)) {
        std::uint16_t piece = 0;
        RE::FormID    form = 0;
        bool          ex = false;
        auto*         r = Ref(id);
        if (!r || !Arrange::FreeInfo(id, piece, form, ex) || piece >= Arrange::Catalog::kPieces.size()) {
            continue;
        }
        const auto role = Arrange::Catalog::kPieces[piece].role;
        if ((role == Arrange::Catalog::kRoleHall || role == Arrange::Catalog::kRoleBuilding) && Dist2D(r->GetPosition(), h.center) < bestD) {
            bestD = Dist2D(r->GetPosition(), h.center);
            best = r->GetPosition();
        }
    }
    if (bestD > 1.0e8f && h.base) {
        for (std::size_t k = 1; k <= 6; ++k) {
            if (auto* bed = Ref(h.base->bed[k])) {
                best = bed->GetPosition();
                break;
            }
        }
    }
    const float a = static_cast<float>(a_n) * 1.2566f;
    return RE::NiPoint3{ best.x + 50.0f * std::cos(a), best.y + 50.0f * std::sin(a), best.z + 8.0f };
}
bool IsProtected(RE::FormID a_id)
{
    return std::ranges::any_of(g_hr.prot, [&](const HR::Prot& p) { return p.id == a_id; });
}
void HRProtect(RE::Actor* a, bool a_hide, bool a_essential, bool a_spouse, const RE::NiPoint3& a_spot)
{
    if (!a || IsProtected(a->GetFormID())) {
        return;
    }
    HR::Prot p;
    p.id = a->GetFormID();
    auto& flags = a->GetActorRuntimeData().boolFlags;
    if (flags.all(RE::Actor::BOOL_FLAGS::kEssential)) {
        p.flags |= 2;
    } else if (a_essential) {
        flags.set(RE::Actor::BOOL_FLAGS::kEssential);
        p.flags |= 4;
    }
    if (a_spouse) {
        p.flags |= 8;
    }
    if (a_hide) {
        p.flags |= 1;
        a->StopCombat();
        Native(a, "Actor", "SetGhost", true);
        a->SetPosition(a_spot, true);
        Native(a, "Actor", "SetRestrained", true);
    }
    g_hr.prot.push_back(p);
    logger::info("Home defense: {} {:08X} {}", a->GetDisplayFullName(), p.id, a_hide ? "hides (ghost, held, essential)" : (a_essential ? "fights (essential)" : "fights"));
}
void HRProtectAll(const HomeAt& h)
{
    const auto& st = Settings::Get();
    auto*       sp = Spouse();
    if (!sp && g_hrl.force) {
        sp = LiveActor(g_hrl.testSpouse);  // 0.31.3: the test save has no spouse
    }
    std::size_t n = 0;
    auto        visit = [&](RE::Actor* a) {
        if (!a || a->IsDead() || a == RE::PlayerCharacter::GetSingleton()) {
            return;
        }
        if (a->IsChild()) {
            HRProtect(a, true, true, false, HideSpot(h, n++));
        } else if (sp && a == sp) {
            const bool cover = st.spouseRaidMode == 0;
            HRProtect(a, cover, cover || !st.spouseCanDie, true, HideSpot(h, n++));
        } else if (a->IsPlayerTeammate()) {
            HRProtect(a, false, true, false, {});
        }
    };
    if (h.base) {
        for (const auto id : h.base->resident) {
            visit(LiveActor(id));
        }
    }
    for (auto* a : NearActors(h.center, h.reach + 3000.0f, [](RE::Actor* x) { return x->IsChild() || x->IsPlayerTeammate(); })) {
        visit(a);
    }
    if (sp && Dist2D(sp->GetPosition(), h.center) < h.reach + 3000.0f) {
        visit(sp);
    }
}
void HRRelease()
{
    for (const auto& p : g_hr.prot) {
        auto* a = RE::TESForm::LookupByID<RE::Actor>(p.id);
        if (!a) {
            continue;
        }
        if (p.flags & 4) {
            a->GetActorRuntimeData().boolFlags.reset(RE::Actor::BOOL_FLAGS::kEssential);
        }
        if (p.flags & 1) {
            Native(a, "Actor", "SetRestrained", false);
            Native(a, "Actor", "SetGhost", false);
        }
        Native(a, "Actor", "EvaluatePackage");
    }
    if (!g_hr.prot.empty()) {
        logger::info("Home defense: {} resident(s) released", g_hr.prot.size());
    }
    g_hr.prot.clear();
}
// every second of a raid: no protected actor may fall, children stay hidden
void HRGuard(const HomeAt& h)
{
    for (const auto& p : g_hr.prot) {
        auto* a = RE::TESForm::LookupByID<RE::Actor>(p.id);
        if (!a || a->IsDead()) {
            continue;
        }
        auto*       av = a->AsActorValueOwner();
        const float hp = av->GetActorValue(RE::ActorValue::kHealth), full = av->GetPermanentActorValue(RE::ActorValue::kHealth);
        if ((p.flags & 8) && !(p.flags & 1) && hp < 0.05f * full) {
            g_hrl.injured = true;  // a fighting spouse went down
        }
        if ((p.flags & 1) || (p.flags & 4)) {
            if (hp < 0.5f * full) {
                av->RestoreActorValue(RE::ActorValue::kHealth, full);
                ++g_hrl.guarded;
            }
        }
        if (p.flags & 1) {
            if (a->IsInCombat()) {
                a->StopCombat();
            }
            if (a->Is3DLoaded() && Dist2D(a->GetPosition(), h.center) > h.radius + 600.0f) {
                a->SetPosition(HideSpot(h, 0), true);
            }
        }
    }
}

// ---- spawning ----
RE::TESBoundObject* MemberForm(const HR::KindDef& k, std::size_t a_n)
{
    std::size_t n = 0;
    while (n < k.members.size() && k.members[n].plugin) {
        ++n;
    }
    return n ? Bound(k.members[a_n % n]) : nullptr;
}
void HRRaider(RE::TESBoundObject* a_form, const HomeAt& h, float a_angle, float a_dist, bool a_boss)
{
    auto pos = Toward(h.center, a_angle, a_dist);
    if (!a_form || !GroundAt(pos.x, pos.y, h.center.z, pos.z)) {
        return;
    }
    pos.z += 16.0f;
    auto* r = PlaceAt(a_form, pos, false);
    auto* a = r ? r->As<RE::Actor>() : nullptr;
    if (!a) {
        return;
    }
    g_hr.raiders.push_back(a->GetFormID());
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (HR::kKind[g_hr.kind].force && player) {
        a->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 1.0f);
        Native(a, "Actor", "SetRelationshipRank", static_cast<RE::Actor*>(player), static_cast<std::int32_t>(-4));
    }
    if (a_boss) {
        auto* av = a->AsActorValueOwner();
        av->ModBaseActorValue(RE::ActorValue::kHealth, 0.5f * av->GetBaseActorValue(RE::ActorValue::kHealth));
    }
}
void HRWave(const HomeAt& h, std::int32_t a_n, bool a_boss)
{
    const auto& k = HR::kKind[g_hr.kind];
    const float base = RandAngle();
    const float d0 = std::max(2500.0f, h.radius + 700.0f);
    for (std::int32_t i = 0; i < a_n; ++i) {
        const float a = base + 0.35f * static_cast<float>(i - a_n / 2);
        const float d = d0 + 250.0f * static_cast<float>(i % 3);
        HRRaider(MemberForm(k, static_cast<std::size_t>(i)), h, a, d, false);
    }
    if (a_boss) {
        HRRaider(Bound(k.boss), h, base, d0 + 600.0f, true);
    }
}
std::int32_t PartySize(const HomeAt& h)
{
    const auto t = std::clamp<std::int32_t>(g_hr.tier, 3, 5) - 3;
    return std::max(2, HR::kParty[t] - Defenses(h) / 2);
}
void HRSpawn(const HomeAt& h)
{
    for (auto& id : g_hr.raiders) {
        Unplace(id);  // bodies of an earlier raid
    }
    g_hr.raiders.clear();
    HRProtectAll(h);
    const bool boss = g_hr.tier >= 4;
    const auto n = PartySize(h) - (boss ? 1 : 0);  // the boss is one of the party
    const auto first = g_hr.tier >= 5 ? (n + 1) / 2 : n;
    HRWave(h, first, boss);
    g_hr.wave2 = static_cast<std::uint8_t>(std::max(0, n - first));
    g_hr.phase = 2;
    g_hrl.hearthSecs = 0;
    g_hrl.awaySecs = 0;
    g_hrl.injured = false;
    g_hrl.poke = {};
    HRStage(20, { 10 }, { 20, 25 });
    logger::info("Home defense: {} attacked by {} ({} now, {} in a second wave, boss {}), {} defenses, {} protected", h.name, HR::kKind[g_hr.kind].label, g_hr.raiders.size(),
        g_hr.wave2, boss, Defenses(h), g_hr.prot.size());
    Notify(std::format("{}: {}", h.name, HR::kKind[g_hr.kind].arrive));
}
void HRClearBodies()
{
    for (auto& id : g_hr.raiders) {
        Unplace(id);
    }
    g_hr.raiders.clear();
}

// ---- wrecks and repairs ----
std::int32_t HRWreck(const HomeAt& h, std::int32_t a_n)
{
    if (!Settings::Get().homeRaidConsequences) {
        return 0;
    }
    std::vector<std::pair<RE::FormID, std::uint16_t>> can;
    for (const auto id : Arrange::FreeRefsWithin(h.center, h.reach)) {
        std::uint16_t piece = 0;
        RE::FormID    form = 0;
        bool          ex = false;
        auto*         r = Ref(id);
        auto*         base = r ? r->GetBaseObject() : nullptr;
        if (!base || !Arrange::FreeInfo(id, piece, form, ex) || ex || piece >= Arrange::Catalog::kPieces.size()) {
            continue;  // style pieces and pieces with a light are never wrecked
        }
        const auto t = base->GetFormType();
        if (t == RE::FormType::Furniture || t == RE::FormType::Container || t == RE::FormType::Activator) {
            continue;  // beds, seats, stations and chests stay usable
        }
        can.emplace_back(id, piece);
    }
    std::int32_t n = 0;
    while (n < a_n && !can.empty()) {
        const auto k = static_cast<std::size_t>(Rand01() * static_cast<float>(can.size())) % can.size();
        const auto [id, piece] = can[k];
        can.erase(can.begin() + static_cast<std::ptrdiff_t>(k));
        if (auto* r = Ref(id)) {
            r->Disable();
            g_hr.wrecked.push_back(HR::Wreck{ id, piece });
            ++n;
            logger::info("Home defense: {} wrecked at {} ({:08X})", Arrange::Catalog::kPieces[piece].label, h.name, id);
        }
    }
    if (n) {
        if (h.base) {
            h.base->navDirtyAt = clock::now();
        } else {
            g_bb.campDirtyAt = clock::now();
        }
    }
    return n;
}
std::int32_t Half(std::int32_t a_n) { return (a_n + 1) / 2; }
std::string RepairCost(const HR::Wreck& w)
{
    std::string out;
    for (const auto& c : Arrange::Catalog::kPieces[w.piece].cost) {
        if (c.n) {
            auto*       f = CatForm(c.id);
            const char* n = f ? f->GetName() : nullptr;
            out += std::format("{}{} {}", out.empty() ? "" : ", ", Half(c.n), n && *n ? n : "?");
        }
    }
    return out;
}
bool HRRepairOne(std::size_t a_k, std::string& a_missing)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player || a_k >= g_hr.wrecked.size()) {
        return false;
    }
    const auto& w = g_hr.wrecked[a_k];
    const auto& p = Arrange::Catalog::kPieces[w.piece];
    bool        ok = true;
    for (const auto& c : p.cost) {
        if (c.n && CountItem(player, CatForm(c.id)) < Half(c.n)) {
            ok = false;
            auto*       f = CatForm(c.id);
            const char* n = f ? f->GetName() : nullptr;
            a_missing += std::format("{}{} {}", a_missing.empty() ? "" : ", ", Half(c.n), n && *n ? n : "?");
        }
    }
    if (!ok) {
        return false;
    }
    for (const auto& c : p.cost) {
        if (c.n) {
            Take(player, CatForm(c.id), Half(c.n));
        }
    }
    if (auto* r = Ref(w.ref)) {
        Native(r, "ObjectReference", "Enable", false);
    }
    logger::info("Home defense: {} repaired ({:08X})", p.label, w.ref);
    g_hr.wrecked.erase(g_hr.wrecked.begin() + static_cast<std::ptrdiff_t>(a_k));
    for (auto& b : g_bases) {
        b.navDirtyAt = clock::now();
    }
    g_bb.campDirtyAt = clock::now();
    if (g_hr.wrecked.empty() && g_hr.stage == 150) {
        HRStage(160, { 30 }, {});
    }
    return true;
}
std::int32_t HRRepairAll(std::string& a_missing)
{
    std::int32_t n = 0;
    for (std::size_t k = 0; k < g_hr.wrecked.size();) {
        if (HRRepairOne(k, a_missing)) {
            ++n;
        } else {
            ++k;
        }
    }
    return n;
}

// ---- outcomes ----
std::int32_t HRPool(const HomeAt& h)
{
    if (!h.base) {
        return g_bb.hunterPlaced ? kPHunt : kPWar;
    }
    switch (h.base->type) {
    case 4: return kPRoad;
    case 3: return kPNight;
    default: return kPWar;
    }
}
void HRGiveReward(const HomeAt& h, std::string& a_log)
{
    auto*      player = RE::PlayerCharacter::GetSingleton();
    const auto t = std::clamp<std::int32_t>(g_hr.tier, 3, 5) - 3;
    const auto pts = HR::kPts[t];
    if (h.base) {
        AddPoints(SiteOfBase(*h.base), pts);
    }
    g_camp.points += pts;
    const auto pool = HRPool(h);
    g_obj.bank[pool] += HR::kKills[t];
    a_log = std::format("+{} points, +{} {}", pts, HR::kKills[t], kPoolName[pool]);
    for (const auto& m : HR::kBundle[h.theme]) {
        if (auto* f = Bound(m.form); f && player) {
            player->AddObjectToContainer(f, nullptr, m.n[t], nullptr);
            a_log += std::format(", {} {}", m.n[t], f->GetName());
        }
    }
    if (g_hr.tier >= 4) {
        const auto& k = HR::kKind[g_hr.kind];
        if (!*k.trophy) {
            if (auto* f = Bound(HR::kBeastTrophy)) {
                Arrange::StashForm(f->GetFormID(), 0, 0.0f, 0.0f, 0.0f, 0.0f);
                a_log += ", a beast trophy in the stash";
            }
        } else {
            for (std::size_t i = 0; i < Arrange::Catalog::kPieces.size(); ++i) {
                if (std::string_view(Arrange::Catalog::kPieces[i].label) == k.trophy) {
                    Arrange::AddToStash(static_cast<std::uint16_t>(i));
                    a_log += std::format(", their {} in the stash", k.trophy);
                    break;
                }
            }
        }
    }
    if (g_hr.tier >= 5) {
        g_hr.defendedUntil = HoursNow() + 24.0f;
        a_log += ", Hearth Defended for a day";
    }
}
void HRAfterFight()
{
    if (g_hrl.injured || (Settings::Get().spouseRaidMode == 1 && std::ranges::any_of(g_hr.prot, [](const HR::Prot& p) {
            auto* a = (p.flags & 8) ? RE::TESForm::LookupByID<RE::Actor>(p.id) : nullptr;
            return a && a->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) < 0.05f * a->AsActorValueOwner()->GetPermanentActorValue(RE::ActorValue::kHealth);
        }))) {
        if (auto* sp = Spouse(); sp && !sp->IsDead()) {
            if (auto* rec = Own<RE::SpellItem>(BD::kRecovering)) {
                sp->AddSpell(rec);
                g_hr.recovering = sp->GetFormID();
                g_hr.recoverUntil = HoursNow() + 7.0f * 24.0f;
                Notify(std::format("{} was hurt defending the home and is Recovering for a week.", sp->GetDisplayFullName()));
            }
        }
    }
    HRRelease();
    g_hr.phase = 0;
    g_hr.wave2 = 0;
    g_hr.lastEnd = HoursNow();
    g_hrl.spawnAt = {};
}
void HRWon(const HomeAt& h)
{
    std::string log;
    HRGiveReward(h, log);
    HRStage(100, { 20, 25 }, {});
    ++g_hr.won;
    HRAfterFight();
    logger::info("Home defense: {} held ({}): {}", h.name, HR::kKind[g_hr.kind].label, log);
    Notify(std::format("The home held! {}.", log));
}
void HRLost(const HomeAt& h, bool a_left)
{
    for (auto& id : g_hr.raiders) {
        if (LiveActor(id)) {
            Unplace(id);  // they leave with nothing: nothing is ever stolen
        }
    }
    std::erase(g_hr.raiders, RE::FormID{ 0 });
    const auto n = HRWreck(h, std::clamp<std::int32_t>(g_hr.tier, 3, 5) - 2);
    HRStage(150, {}, n > 0 ? std::initializer_list<std::int32_t>{ 30 } : std::initializer_list<std::int32_t>{});
    ++g_hr.lost;
    HRAfterFight();
    logger::info("Home defense: {} overrun ({}), {} piece(s) wrecked", h.name, a_left ? "you left" : "the hearth was held", n);
    Message(std::format("{} was overrun{}. The raiders wrecked {} piece{} and fled; nobody was taken and nothing was stolen. Repair the damage at your workbench (G).",
        h.name, a_left ? " while you were away" : "", n, n == 1 ? "" : "s"));
    if (n == 0 && g_hr.stage == 150) {
        HRStage(160, {}, {});
    }
}
void HRIgnored(const HomeAt& h, bool a_frame)
{
    const auto def = a_frame ? Defenses(h) : 0;
    const float hold = std::min(0.75f, 0.25f + 0.1f * static_cast<float>(def));
    const bool  held = Rand01() < hold;
    ++g_hr.ignored;
    g_hr.phase = 0;
    g_hr.lastEnd = HoursNow();
    g_hr.nextRoll = HoursNow() + Settings::Get().homeRaidDays * 12.0f;  // left alone, they come back sooner
    if (held) {
        g_hr.report = 1;
        HRStage(110, { 10 }, {});
    } else {
        g_hr.report = 2;
        g_hr.pendingWreck = static_cast<std::uint8_t>(std::clamp<std::int32_t>(g_hr.tier, 3, 5) - 2);
        HRStage(150, { 10 }, {});
    }
    logger::info("Home defense: the raid on {} was fought without you: {} (defenses {}, hold chance {:.0f}%)", a_frame ? h.name : "your home", held ? "held" : "overrun", def,
        100.0f * hold);
    Notify(held ? std::string("Word reaches you: your home's defenses held the raiders off without you.") :
                  std::string("Word reaches you: raiders broke into your home while you were away. Go back and see the damage."));
}
void HRScatter(const char* a_why)
{
    for (auto& id : g_hr.raiders) {
        Unplace(id);
    }
    g_hr.raiders.clear();
    HRRelease();
    if (g_hr.phase) {
        logger::info("Home defense: the raid is called off ({})", a_why);
        if (auto* q = Own<RE::TESQuest>(BD::kHomeQuest); q && q->IsRunning()) {
            Native(q, "Quest", "Stop");
        }
    }
    g_hr.phase = 0;
    g_hr.wave2 = 0;
    g_hrl.spawnAt = {};
}

// ---- the tick ----
bool AtHomeFrame(RE::PlayerCharacter* a_player, const HomeAt& h, float a_extra)
{
    auto* ws = a_player->GetWorldspace();
    return ws && ws->GetFormID() == h.ws && Dist2D(a_player->GetPosition(), h.center) < h.radius + a_extra;
}
void HRFight(RE::PlayerCharacter* a_player, const HomeAt& h)
{
    const auto now = clock::now();
    if (!AtHomeFrame(a_player, h, 5000.0f)) {
        if (g_hrl.awaySecs++ == 0) {
            Notify(std::format("{} is under attack! Go back, or it will be overrun.", h.name));
        }
        if (g_hrl.awaySecs >= 30) {
            HRLost(h, true);
        }
        return;
    }
    g_hrl.awaySecs = 0;
    HRGuard(h);
    std::size_t alive = 0;
    bool        atHearth = false;
    const bool  poke = now - g_hrl.poke >= 2s;
    for (auto& id : g_hr.raiders) {
        auto* a = LiveActor(id);
        if (!a) {
            continue;
        }
        if (Dist2D(a->GetPosition(), h.center) > h.radius + 9000.0f) {
            Unplace(id);  // fled
            continue;
        }
        ++alive;
        atHearth = atHearth || Dist2D(a->GetPosition(), h.center) < 500.0f;
        if (poke && a->Is3DLoaded()) {
            auto tgt = a->GetActorRuntimeData().currentCombatTarget.get();
            if (tgt && IsProtected(tgt->GetFormID()) && tgt->IsChild()) {
                a->StopCombat();  // never after a child
            }
            if (!a->IsInCombat() || (tgt && tgt->IsChild())) {
                Native(a, "Actor", "StartCombat", static_cast<RE::Actor*>(a_player));
            }
        }
    }
    std::erase(g_hr.raiders, RE::FormID{ 0 });
    if (poke) {
        g_hrl.poke = now;
    }
    if (atHearth && Dist2D(a_player->GetPosition(), h.center) > 1200.0f) {
        ++g_hrl.hearthSecs;
        if (g_hrl.hearthSecs == 1 || g_hrl.hearthSecs == 20) {
            Notify("The raiders are at your hearth! Drive them off.");
        }
        if (g_hrl.hearthSecs >= 30) {
            HRLost(h, false);
            return;
        }
    }
    if (g_hr.wave2 > 0 && alive <= 2) {
        const auto n = g_hr.wave2;
        g_hr.wave2 = 0;
        HRWave(h, n, false);
        Notify("More raiders come out of the trees!");
        return;
    }
    if (alive == 0 && g_hr.wave2 == 0) {
        HRWon(h);
    }
}
std::string HRBlocked(bool a_roll)
{
    const auto& st = Settings::Get();
    if (!C2B() || !st.homeRaids) {
        return "home raids are off (bHomeRaids, or bLegacySites=1)";
    }
    if (st.autoTest && !g_hrl.force) {
        return "the built-in test mode runs (raids only in its raid check)";
    }
    if (a_roll && HoursNow() - g_hr.lastEnd < st.homeRaidCooldownHours) {
        return std::format("the last raid ended {:.0f} game hours ago (fHomeRaidCooldownHours {:.0f})", HoursNow() - g_hr.lastEnd, st.homeRaidCooldownHours);
    }
    return {};
}
// the homes that can be raided now (kind, inst)
std::vector<std::pair<std::uint8_t, std::uint32_t>> RaidableHomes()
{
    std::vector<std::pair<std::uint8_t, std::uint32_t>> out;
    HomeAt                                              h;
    if (CampRank() >= 3 && HomeFrame(1, 0, h) && !NearCity(h.ws, h.center)) {
        out.emplace_back(1, 0);
    }
    for (const auto& b : g_bases) {
        if (HouseholdAt(b) && HomeFrame(2, b.inst, h) && !NearCity(h.ws, h.center)) {
            out.emplace_back(2, b.inst);
        }
    }
    return out;
}
void HRRoll()
{
    const auto& st = Settings::Get();
    const float now = HoursNow();
    if (g_hr.nextRoll <= 0.0f || g_hr.nextRoll - now > 60.0f * 24.0f) {
        g_hr.nextRoll = now + st.homeRaidDays * 24.0f;  // a new save or a clock change: the first roll is a full interval away
        return;
    }
    if (now < g_hr.nextRoll) {
        return;
    }
    g_hr.nextRoll = now + st.homeRaidDays * 24.0f * (0.8f + 0.4f * Rand01());
    if (const auto why = HRBlocked(true); !why.empty()) {
        logger::info("Home defense: no raid roll: {}", why);
        return;
    }
    const auto homes = RaidableHomes();
    if (homes.empty()) {
        return;
    }
    const auto [kind, inst] = homes[static_cast<std::size_t>(Rand01() * static_cast<float>(homes.size())) % homes.size()];
    HomeAt     h;
    if (!HomeFrame(kind, inst, h)) {
        return;
    }
    const float chance = std::clamp(st.homeRaidChance + Threat(WhoNow(h)) - std::min(0.25f, 0.05f * static_cast<float>(Defenses(h))), 0.0f, 1.0f);
    const float roll = Rand01();
    logger::info("Home defense: raid roll for {}: {:.2f} against {:.2f}", h.name, roll, chance);
    if (roll < chance) {
        HRWarn(kind, inst, h);
    }
}
void HRMaintain(RE::PlayerCharacter* a_player)
{
    const float now = HoursNow();
    if (auto* hd = Own<RE::SpellItem>(BD::kHearthDefended)) {
        const bool want = now < g_hr.defendedUntil && AtHome(a_player);
        if (want != a_player->HasSpell(hd)) {
            want ? (void)a_player->AddSpell(hd) : (void)a_player->RemoveSpell(hd);
        }
    }
    if (g_hr.recovering && now >= g_hr.recoverUntil) {
        if (auto* a = RE::TESForm::LookupByID<RE::Actor>(g_hr.recovering); a && Own<RE::SpellItem>(BD::kRecovering)) {
            a->RemoveSpell(Own<RE::SpellItem>(BD::kRecovering));
        }
        g_hr.recovering = 0;
    }
    std::erase_if(g_hr.wrecked, [](const HR::Wreck& w) {
        std::uint16_t p = 0;
        RE::FormID    f = 0;
        bool          ex = false;
        auto*         r = RE::TESForm::LookupByID<RE::TESObjectREFR>(w.ref);
        return !r || r->IsDeleted() || !Arrange::FreeInfo(w.ref, p, f, ex) || w.piece >= Arrange::Catalog::kPieces.size();  // stashed or gone
    });
    // what happened while you were away, told when you come home
    if (g_hr.report && g_hr.phase == 0) {
        HomeAt h;
        if (!HomeFrame(g_hr.homeKind, g_hr.inst, h)) {
            g_hr.report = 0;
            g_hr.pendingWreck = 0;
        } else if (AtHomeFrame(a_player, h, 600.0f)) {
            std::int32_t n = 0;
            if (g_hr.pendingWreck) {
                n = HRWreck(h, g_hr.pendingWreck);
                g_hr.pendingWreck = 0;
                if (n > 0) {
                    HRStage(150, {}, { 30 });
                } else {
                    HRStage(160, {}, {});
                }
            }
            Message(g_hr.report == 1 ? std::format("{} held without you: the walls you built kept the raiders out.", h.name) :
                                       std::format("Raiders broke into {} while you were away: {} piece{} wrecked, nothing stolen, nobody taken. Repair at your workbench (G).",
                                           h.name, n, n == 1 ? "" : "s"));
            g_hr.report = 0;
        }
    }
    if (g_hr.phase == 0 && !g_hr.raiders.empty()) {
        HomeAt h;
        if (!HomeFrame(g_hr.homeKind, g_hr.inst, h) || !AtHomeFrame(a_player, h, 8000.0f)) {
            HRClearBodies();  // the fallen are gone when you come back
        }
    }
}
void HomeRaidTick(RE::PlayerCharacter* a_player)
{
    const auto now = clock::now();
    if (!a_player || now - g_hrl.tick < 1s) {
        return;
    }
    g_hrl.tick = now;
    if (!C2B() || !Settings::Get().homeRaids) {
        if (g_hr.phase || !g_hr.prot.empty()) {
            HRScatter("home raids are off");
        }
        return;
    }
    HRMaintain(a_player);
    if (g_hr.phase && !g_hrl.aliasOk) {
        HomeAt h;
        auto*  q = Own<RE::TESQuest>(BD::kHomeQuest);
        if (q && q->IsRunning() && HomeFrame(g_hr.homeKind, g_hr.inst, h) && h.anchor) {
            q->ForceRefIntoAlias(0, h.anchor);
            g_hrl.aliasOk = true;
        }
    }
    if (g_hrl.force) {
        return;  // the test mode's raid check drives the raid itself, step by step
    }
    if (g_hr.phase == 0) {
        if (!g_hr.prot.empty()) {
            HRRelease();  // a save made during a raid
        }
        HRRoll();
        return;
    }
    HomeAt h;
    if (!HomeFrame(g_hr.homeKind, g_hr.inst, h)) {
        HRScatter("the home is gone");
        return;
    }
    if (g_hr.phase == 1) {
        if (AtHomeFrame(a_player, h, 1500.0f)) {
            if (g_hrl.spawnAt == clock::time_point{}) {
                g_hrl.spawnAt = now + 8s;
                Notify(std::format("You are home in time. {} are close: get ready!", HR::kKind[g_hr.kind].label));
            } else if (now >= g_hrl.spawnAt) {
                HRSpawn(h);
            }
        } else if (HoursNow() > g_hr.warnUntil) {
            HRIgnored(h, true);
        }
        return;
    }
    if (g_hr.phase == 2) {
        if (g_hr.raiders.empty() && g_hr.wave2 == 0) {
            HRAfterFight();  // a save loaded mid-raid whose attackers did not survive the load
            return;
        }
        HRFight(a_player, h);
    }
}

// ---- the building menu ----
void OpenHomeDefense()
{
    auto*                    player = RE::PlayerCharacter::GetSingleton();
    std::string              text = "Home defense.";
    const auto               homes = RaidableHomes();
    HomeAt                   h;
    if (g_hr.phase && HomeFrame(g_hr.homeKind, g_hr.inst, h)) {
        text += g_hr.phase == 1 ? std::format(" {} are coming for {}: get there within {}.", HR::kKind[g_hr.kind].label, h.name, Hours(std::max(0.0f, g_hr.warnUntil - HoursNow()))) :
                                  std::format(" {} is under attack by {}!", h.name, HR::kKind[g_hr.kind].label);
    } else if (const auto why = HRBlocked(false); !why.empty()) {
        text += " No raids: " + why + ".";
    } else if (homes.empty()) {
        text += " No home can be raided now (your camp below rank III, or no spouse or child at a base, or too close to a city or town).";
    } else {
        text += std::format(" {} home{} can be raided; the next roll is in about {:.0f} days.", homes.size(), homes.size() == 1 ? "" : "s",
            std::max(0.0f, g_hr.nextRoll - HoursNow()) / 24.0f);
    }
    if (player) {
        if (auto* b = BaseHere(player, 600.0f); b && HomeFrame(2, b->inst, h)) {
            text += std::format(" Defenses here: {}/5.", Defenses(h));
        } else if (HomeFrame(1, 0, h) && AtHomeFrame(player, h, 600.0f)) {
            text += std::format(" Defenses here: {}/5.", Defenses(h));
        }
    }
    text += std::format(" Raids held {}, lost {}, fought without you {}.", g_hr.won, g_hr.lost, g_hr.ignored);
    std::vector<std::string> labels;
    g_acts.clear();
    if (!g_hr.wrecked.empty()) {
        std::string cost;
        for (const auto& w : g_hr.wrecked) {
            cost += std::format("{}{} ({})", cost.empty() ? "" : "; ", Arrange::Catalog::kPieces[w.piece].label, RepairCost(w));
        }
        text += std::format(" Wrecked: {}.", cost);
        labels.push_back(std::format("Repair {} wrecked piece{}", g_hr.wrecked.size(), g_hr.wrecked.size() == 1 ? "" : "s"));
        g_acts.push_back([] {
            std::string missing;
            const auto  n = HRRepairAll(missing);
            Notify(n ? std::format("{} piece{} repaired.", n, n == 1 ? "" : "s") : std::string("Nothing repaired."));
            if (!missing.empty()) {
                Notify("Still short: " + missing + ".");
            }
            OpenHomeDefense();
        });
    }
    labels.emplace_back("Back");
    g_acts.push_back([] { OpenBuilding2(); });
    ShowButtons(text, labels);
}
std::string HomeDefenseLabel()
{
    return g_hr.wrecked.empty() ? std::string("Home defense") : std::format("Home defense ({} wrecked)", g_hr.wrecked.size());
}

// ---- HWS1 v14 ----
void HomeRaidSave(SKSE::SerializationInterface* a_intfc)
{
    W(a_intfc, g_hr.phase), W(a_intfc, g_hr.homeKind), W(a_intfc, g_hr.inst), W(a_intfc, g_hr.kind), W(a_intfc, g_hr.tier), W(a_intfc, g_hr.wave2);
    W(a_intfc, g_hr.report), W(a_intfc, g_hr.pendingWreck), W(a_intfc, g_hr.warnUntil), W(a_intfc, g_hr.nextRoll), W(a_intfc, g_hr.lastEnd);
    W(a_intfc, g_hr.defendedUntil), W(a_intfc, g_hr.recoverUntil), W(a_intfc, g_hr.recovering), W(a_intfc, g_hr.stage);
    W(a_intfc, g_hr.won), W(a_intfc, g_hr.lost), W(a_intfc, g_hr.ignored);
    WIds(a_intfc, g_hr.raiders);
    W(a_intfc, static_cast<std::uint32_t>(g_hr.wrecked.size()));
    for (const auto& w : g_hr.wrecked) {
        W(a_intfc, w.ref), W(a_intfc, w.piece);
    }
    W(a_intfc, static_cast<std::uint32_t>(g_hr.prot.size()));
    for (const auto& p : g_hr.prot) {
        W(a_intfc, p.id), W(a_intfc, p.flags);
    }
}
void HomeRaidLoad(SKSE::SerializationInterface* a_intfc)
{
    R(a_intfc, g_hr.phase), R(a_intfc, g_hr.homeKind), R(a_intfc, g_hr.inst), R(a_intfc, g_hr.kind), R(a_intfc, g_hr.tier), R(a_intfc, g_hr.wave2);
    R(a_intfc, g_hr.report), R(a_intfc, g_hr.pendingWreck), R(a_intfc, g_hr.warnUntil), R(a_intfc, g_hr.nextRoll), R(a_intfc, g_hr.lastEnd);
    R(a_intfc, g_hr.defendedUntil), R(a_intfc, g_hr.recoverUntil), R(a_intfc, g_hr.recovering), R(a_intfc, g_hr.stage);
    R(a_intfc, g_hr.won), R(a_intfc, g_hr.lost), R(a_intfc, g_hr.ignored);
    RIds(a_intfc, g_hr.raiders);
    auto resolve = [&](RE::FormID& a_id) {
        RE::FormID out = 0;
        if (!a_id || !a_intfc->ResolveFormID(a_id, out)) {
            a_id = 0;
            return;
        }
        a_id = out;
    };
    resolve(g_hr.recovering);
    std::uint32_t n = 0;
    R(a_intfc, n);
    for (std::uint32_t k = 0; k < n && k < 256; ++k) {
        HR::Wreck w;
        R(a_intfc, w.ref), R(a_intfc, w.piece);
        resolve(w.ref);
        if (w.ref) {
            g_hr.wrecked.push_back(w);
        }
    }
    R(a_intfc, n);
    for (std::uint32_t k = 0; k < n && k < 256; ++k) {
        HR::Prot p;
        R(a_intfc, p.id), R(a_intfc, p.flags);
        resolve(p.id);
        if (p.id) {
            g_hr.prot.push_back(p);
        }
    }
    if (g_hr.kind >= HR::kKinds) {
        g_hr.kind = HR::kBandits;
    }
    logger::info("Co-save: HWS1 v14: home defense phase {}, {} raider(s), {} wrecked, held {} lost {} ignored {}", g_hr.phase, g_hr.raiders.size(), g_hr.wrecked.size(), g_hr.won,
        g_hr.lost, g_hr.ignored);
}
void HomeRaidRevert()
{
    g_hr = HR::State{};
    const bool force = g_hrl.force;
    auto       cities = std::move(g_hrl.cities);
    const bool read = g_hrl.citiesRead;
    g_hrl = HR::Live{};
    g_hrl.force = force;
    g_hrl.cities = std::move(cities);
    g_hrl.citiesRead = read;
}
