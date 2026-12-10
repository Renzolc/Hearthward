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


// 0.19.0 site instances (docs/plans/lair-specialization.md, rev 2). Included inside Sites.cpp's anonymous namespace,
// after the ledger page, so it sees State, g_s and the board helpers.
//
// Every camp or lair you own is an instance: a type, a tier (0 neutral camp, 1 camp, 2 lair), a name and its own
// ledger State. The active instance of a type keeps its State in g_s (so all the ledger code is unchanged); the others
// keep theirs stashed here and are swapped in when you choose them as you set up or raise a site. Slots come from
// Renown (the sum of your sites' points). The neutral camp's builder workbench dedicates it to a style once that
// style's unlock quest is done; each camp's own workbench builds its ledger upgrades from recipes (Hearthfire style).
// The Hunter's Camp keeps its own Hunter's Ledger in Bundles, so it is a single instance.

struct Inst
{
    std::uint32_t id{ 0 };
    std::int32_t  type{ 0 };  // 0 neutral, 1 Hunter, 2 War, 3 Roost, 4 Caravan, 5-8 lairs, 9-10 lairs (0.20.0), 11 Arcane
    std::uint8_t  tier{ 0 };  // 0 neutral camp, 1 camp, 2 lair (3 permanent base: 0.21.0)
    std::uint8_t  mode{ 0 };  // reserved: 0 temporary
    std::string   name;
    RE::FormID    ws{ 0 };
    RE::NiPoint3  pos{};
    std::int32_t  founded{ 0 };  // game day
    bool          hasState{ false };
    State         st;  // the stashed ledger State while another instance of the type is active
};
// 0.20.0: types 9 Destruction lair, 10 Illusion lair (lair index 4, 5: type = 5 + Layouts::kLairs index) and 11 the
// Arcane Camp (style 4, Bundles kind 5). Old saves keep their type numbers.
constexpr std::int32_t kTypes = 12;
constexpr std::int32_t kTypeSite[kTypes] = { -1, -1, 4, 5, 6, 0, 1, 2, 3, 7, 8, 9 };  // kSites index of a type
constexpr std::int32_t kArcaneType = 11, kArcaneKind = 5;
constexpr const char*  kStyleName[kStyles] = { "Hunter's Camp", "War Camp", "Night Roost", "Nomad's Caravan", "Arcane Camp" };
static_assert(kStyles == 5 && std::size(kUnlockNames) == kStyles && std::size(kAttuneLairs) == 6);
constexpr bool         IsCampType(std::int32_t t) { return (t >= 0 && t <= 4) || t == kArcaneType; }
constexpr std::int32_t KindOfType(std::int32_t t) { return t == 0 ? 4 : t == kArcaneType ? kArcaneKind : t - 1; }  // Bundles kind of a camp type
constexpr std::int32_t StyleOfType(std::int32_t t) { return t >= 1 && t <= 4 ? t - 1 : t == kArcaneType ? 4 : -1; }
constexpr std::int32_t TypeOfStyle(std::int32_t a_s) { return a_s < 4 ? a_s + 1 : kArcaneType; }
constexpr RE::FormID   kSmithSteel = 0x000CB40D, kVampireRaceKw = 0x000A82BB, kCaravanHorseGlob = 0xE44;

std::vector<Inst>                   g_inst;
std::uint32_t                       g_nextId{ 1 };
std::uint32_t                       g_unlocked{ 0 };  // bit t: style t (0 Hunter .. 3 Caravan, 4 Arcane) unlocked
std::uint32_t                       g_firstWard{ 0 }; // 0.20.0: spells cast at your standing sites (the Arcane unlock)
std::uint32_t                       g_attuned{ 0 };   // 0.20.0: bit l: attuned to Layouts::kLairs[l]
std::uint32_t                       g_attuneAsked{ 0 };  // attunement quests started / completed this session
std::array<std::uint32_t, kTypes>   g_active{};       // the active instance of each type (0 none)
bool                                g_instLoaded{ false };
bool                                g_needMigrate{ false };
std::uint32_t                       g_met{ 0 };        // style conditions met (refreshed every 2 s)
std::uint32_t                       g_questAsked{ 0 }; // unlock quests we already started / completed this session
clock::time_point                   g_lastUnlock{};
std::mutex                          g_instLock;
InstancesView                       g_instView;

bool InstOn() { return Settings::Get().siteInstances; }
bool IsLairType(std::int32_t t) { return t >= 5 && t <= 10; }
Inst* FindInst(std::uint32_t a_id)
{
    for (auto& in : g_inst) {
        if (in.id == a_id) {
            return &in;
        }
    }
    return nullptr;
}
const char* TypeName(std::int32_t t)
{
    if (t == 0) {
        return "Camp";
    }
    if (const auto st = StyleOfType(t); st >= 0) {
        return kStyleName[st];
    }
    return t > 0 && t < kTypes ? kSites[kTypeSite[t]].title : "Site";
}
std::string UniqueName(std::int32_t t)
{
    const std::string base = TypeName(t);
    for (int n = 1;; ++n) {
        const auto name = n == 1 ? base : std::format("{} {}", base, n);
        if (std::ranges::none_of(g_inst, [&](const Inst& in) { return in.name == name; })) {
            return name;
        }
    }
}
std::int32_t InstPoints(const Inst& in)
{
    if (in.type == 1) {
        return Bundles::HunterPoints();
    }
    const auto si = in.type < kTypes ? kTypeSite[in.type] : -1;
    if (si < 0) {
        return 0;
    }
    return g_active[in.type] == in.id ? g_s[si].points : (in.hasState ? in.st.points : 0);
}
std::int32_t Renown()
{
    std::int32_t r = 0;
    for (const auto& in : g_inst) {
        r += InstPoints(in);
    }
    return r;
}
bool Linear() { return Settings::Get().linearProgression; }
std::string NextStepText();  // Chain.inl: the next step of The Hearthward Road
// 0.24.0: the unlock order: Hunter, War, Caravan, Night Roost, Arcane. A style may unlock once the one before it has.
constexpr std::int32_t kChainStyle[5] = { 0, 1, 3, 2, 4 };
bool StylePrereq(std::int32_t a_t)
{
    if (!Linear()) {
        return true;
    }
    for (std::size_t k = 1; k < 5; ++k) {
        if (kChainStyle[k] == a_t) {
            return (g_unlocked >> kChainStyle[k - 1]) & 1u;
        }
    }
    return true;
}
struct Slots
{
    std::int32_t sites{ 1 }, lairs{ 0 }, next{ -1 };  // next: Renown for the next slot (-1 none)
};
Slots SlotsNow()
{
    const auto   renown = Renown();
    std::size_t  k = 0;
    while (k + 1 < std::size(kSlotRenown) && renown >= kSlotRenown[k + 1]) {
        ++k;
    }
    const auto& s = Settings::Get();
    Slots       out{ std::min(kSlotSites[k], s.maxSites), std::min(kSlotLairs[k], s.maxLairs), -1 };
    if (Linear()) {  // 0.24.0: the chain opens slots too: one per unlocked style, and one per school you are attuned to
        const auto styles = static_cast<std::int32_t>(std::popcount(g_unlocked & 0x1Fu)), schools = static_cast<std::int32_t>(std::popcount(g_attuned & 0x3Fu));
        out.sites = std::max(out.sites, std::min(1 + styles + schools, s.maxSites));
        out.lairs = std::max(out.lairs, std::min(schools, s.maxLairs));
    }
    for (auto j = k + 1; j < std::size(kSlotRenown); ++j) {
        if (std::min(kSlotSites[j], s.maxSites) > out.sites || std::min(kSlotLairs[j], s.maxLairs) > out.lairs) {
            out.next = kSlotRenown[j];
            break;
        }
    }
    return out;
}
std::int32_t UsedLairs()
{
    return static_cast<std::int32_t>(std::ranges::count_if(g_inst, [](const Inst& in) { return in.tier == 2; }));
}
std::int32_t FreeSites() { return SlotsNow().sites - static_cast<std::int32_t>(g_inst.size()); }
std::int32_t FreeLairs() { return SlotsNow().lairs - UsedLairs(); }

// The journal follows the ledger State that was swapped in.
void Remirror(std::size_t a_i, const std::array<std::uint16_t, kQ>& a_prev)
{
    const auto& d = kSites[a_i];
    const auto& s = g_s[a_i];
    for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
        if (a_prev[q] == s.stage[q]) {
            continue;
        }
        auto* qu = QuestOf(d, q);
        if (!qu) {
            continue;
        }
        Native(qu, "Quest", "Reset");
        if (s.stage[q] > 0) {
            const auto last = static_cast<std::uint16_t>(10 * d.quests[q].steps.size());
            Native(qu, "Quest", "SetCurrentStageID", static_cast<std::int32_t>(s.stage[q]));
            if (s.stage[q] >= 10 && s.stage[q] <= last) {
                Native(qu, "Quest", "SetObjectiveDisplayed", static_cast<std::int32_t>(s.stage[q]), true, false);
            }
        }
    }
}
// Make an instance the active one of its type (only while that type's host is down).
void Activate(std::uint32_t a_id)
{
    auto* in = FindInst(a_id);
    if (!in || g_active[in->type] == a_id) {
        return;
    }
    const auto t = in->type;
    const auto si = kTypeSite[t];
    if (Frame f; si >= 0 && TempHostFrame(kSites[si], f)) {
        logger::warn("Sites: {} not made active: its type's site is standing", in->name);
        return;
    }
    if (si >= 0) {
        const auto i = static_cast<std::size_t>(si);
        TearDown(i);
        const auto prev = g_s[i].stage;
        if (auto* old = FindInst(g_active[t])) {
            old->st = std::move(g_s[i]);
            old->hasState = true;
            g_s[i] = State{};
        }
        if (in->hasState) {  // no stash and no active one before: the instance adopts what the ledger holds
            g_s[i] = std::move(in->st);
        }
        in->st = State{};
        in->hasState = false;
        auto& s = g_s[i];
        s.refreshSpells = true;
        s.verify = true;
        s.builtMask = ~s.mask;  // rebuild at the next host
        Remirror(i, prev);
        logger::info("Sites: {} is now the active {} (points {}, mask {:03X})", in->name, kSites[i].key, s.points, s.mask);
    }
    g_active[t] = a_id;
}
std::uint32_t Create(std::int32_t a_type, std::uint8_t a_tier, std::string a_name)
{
    Inst in;
    in.id = g_nextId++;
    in.type = a_type;
    in.tier = a_tier;
    in.name = a_name.empty() ? UniqueName(a_type) : std::move(a_name);
    in.founded = DayNow();
    const bool adopt = g_active[a_type] == 0;
    if (!adopt && kTypeSite[a_type] >= 0) {
        in.hasState = true;  // a fresh ledger, swapped in when it becomes active
    }
    g_inst.push_back(std::move(in));
    const auto id = g_inst.back().id;
    if (adopt) {
        g_active[a_type] = id;
    }
    logger::info("Sites: new site {} '{}' (type {}, tier {}), {} site(s) owned", id, g_inst.back().name, a_type, a_tier, g_inst.size());
    return id;
}

std::string NoSlotText(bool a_lair)
{
    const auto sl = SlotsNow();
    const auto renown = Renown();
    std::string out = a_lair && FreeSites() > 0 ? std::format("Your lair slots are full ({} of {}).", UsedLairs(), sl.lairs) :
                                                  std::format("Your site slots are full ({} of {}).", g_inst.size(), sl.sites);
    if (Linear()) {
        return out + std::format(" {}", NextStepText());  // 0.24.0: a slot opens at each step of the road
    }
    out += sl.next > 0 ? std::format(" Renown {}: the next slot opens at {}.", renown, sl.next) : std::string(" No more slots open.");
    return out;
}

void InstPositions()
{
    for (std::int32_t t = 0; t < kTypes; ++t) {
        auto* in = FindInst(g_active[t]);
        if (!in || in->mode == 1) {  // 0.21.0: a permanent base keeps its place
            continue;
        }
        RE::FormID   ws = 0;
        RE::NiPoint3 at{};
        if (IsCampType(t)) {
            Bundles::CampInfo ci;
            if (!Bundles::CampFrame(KindOfType(t), ci)) {
                continue;
            }
            ws = ci.worldspace, at = ci.center;
        } else {
            Frame f;
            if (!HostFrame(kSites[kTypeSite[t]], f)) {
                continue;
            }
            ws = f.worldspace, at = f.center;
        }
        in->ws = ws;
        in->pos = at;
    }
}

// ---- 0.20.0: school attunement (Arcane Camp at rank III) ----
bool ArcaneRankIII()
{
    return std::ranges::any_of(g_inst, [](const Inst& in) { return in.type == kArcaneType && RankOf(InstPoints(in)) >= kHeartRank; });
}
bool AttuneMet(std::int32_t a_l, RE::PlayerCharacter* a_player)
{
    auto* av = a_player->AsActorValueOwner();
    const auto skill = [av](RE::ActorValue a_v) { return av->GetBaseActorValue(a_v); };
    switch (a_l) {
    case 0:
        return skill(RE::ActorValue::kRestoration) >= 30.0f;
    case 1:
        return skill(RE::ActorValue::kAlteration) >= 30.0f;
    case 2:
        return skill(RE::ActorValue::kConjuration) >= 50.0f;
    case 3:
        if (auto* dg = ::HW::Integrations::LookupForm<RE::TESQuest>(RE::TESDataHandler::GetSingleton(), 0x005817, "Dawnguard.esm")) {  // Lost to the Ages (Unlocks.cpp rule)
            return dg->IsCompleted() || dg->GetCurrentStageID() >= 255;
        }
        return Settings::Get().unlockDwemerWithoutDawnguard;
    case 4:
        return skill(RE::ActorValue::kDestruction) >= 30.0f;
    case 5:
        return skill(RE::ActorValue::kIllusion) >= 30.0f || skill(RE::ActorValue::kSneak) >= 40.0f;
    default:
        return false;
    }
}
void AttuneTick(RE::PlayerCharacter* a_player)
{
    const bool open = ArcaneRankIII() || g_attuned != 0 || (C2B() && CampRank() >= kHeartRank);  // 0.34.0: camp rank III
    for (std::int32_t l = 0; l < 6; ++l) {
        const auto bit = 1u << l;
        if (!(g_attuned & bit) && open && AttuneMet(l, a_player)) {
            g_attuned |= bit;
            Notify(C2B() ? std::format("Attuned: {}. Craft its {} at your builder workbench (Lair) and set it at your camp or base.", kAttuneNames[l], kHeartNames[l])
                         : std::format("Attuned: {}. Craft its lair heart at your Arcane Camp's workbench.", kAttuneNames[l]));
            logger::info("Sites: attuned to {} ({})", kAttuneLairs[l], kAttuneNames[l]);
        }
        auto* q = Own<RE::TESQuest>(kAttuneQuest + static_cast<RE::FormID>(l));
        if (!q || (g_attuneAsked & bit) || !open) {
            continue;
        }
        const auto stage = q->GetCurrentStageID();
        if (g_attuned & bit) {
            if (stage < 100) {
                if (stage >= 10) {
                    Native(q, "Quest", "SetObjectiveCompleted", 10, true);
                }
                Native(q, "Quest", "SetCurrentStageID", 100);
            }
        } else if (stage < 10) {
            Native(q, "Quest", "SetCurrentStageID", 10);
            Native(q, "Quest", "SetObjectiveDisplayed", 10, true, false);
        }
        g_attuneAsked |= bit;
    }
}
// First Ward (the Arcane unlock): spells cast while you stand at one of your standing camps or lairs
void FirstWardCast(RE::PlayerCharacter* a_player)
{
    if (!InstOn() || (g_unlocked & (1u << 4)) || g_firstWard >= static_cast<std::uint32_t>(kFirstWardCasts)) {
        return;
    }
    bool at = false;
    for (std::size_t i = 0; i < kN && !at; ++i) {
        at = PlayerAt(kSites[i], 200.0f);
    }
    for (const std::int32_t k : { 0, 4 }) {  // the Hunter's Camp and the neutral camp have no ledger site
        if (at) {
            break;
        }
        Bundles::CampInfo ci;
        const auto        ws = PlaceOf(a_player);
        at = Bundles::CampFrame(k, ci) && ws && ws->GetFormID() == ci.worldspace && Dist2D(a_player->GetPosition(), ci.center) < ci.radius + 200.0f;
    }
    if (at && ++g_firstWard % 10 == 0) {
        Notify(std::format("First Ward: {} of {} spells cast at your sites.", g_firstWard, kFirstWardCasts));
    }
}

// ---- unlock quests ----
bool StyleMet(std::int32_t a_t, RE::PlayerCharacter* a_player)
{
    auto* av = a_player->AsActorValueOwner();
    switch (a_t) {
    case 0:
        return av->GetBaseActorValue(RE::ActorValue::kArchery) >= 25.0f;
    case 1:
        {
            auto* perk = RE::TESForm::LookupByID<RE::BGSPerk>(kSmithSteel);
            return av->GetBaseActorValue(RE::ActorValue::kSmithing) >= 30.0f && perk && a_player->HasPerk(perk);
        }
    case 2:
        {
            auto* kw = RE::TESForm::LookupByID<RE::BGSKeyword>(kVampireRaceKw);
            auto* race = a_player->GetRace();
            const bool vamp = kw && ((race && race->HasKeyword(kw)) || a_player->HasKeyword(kw));
            const bool alt = Linear() && av->GetBaseActorValue(RE::ActorValue::kSneak) >= 40.0f;  // 0.24.0: a way for non-vampires
            return (vamp || alt) && av->GetBaseActorValue(RE::ActorValue::kAlchemy) >= 30.0f;
        }
    case 3:
        {
            auto* horse = Own<RE::TESGlobal>(kCaravanHorseGlob);
            return av->GetBaseActorValue(RE::ActorValue::kSpeech) >= 25.0f && horse && horse->value >= 1.0f;
        }
    case 4:
        return g_firstWard >= static_cast<std::uint32_t>(kFirstWardCasts);
    default:
        return false;
    }
}
void UnlockTick(RE::PlayerCharacter* a_player)
{
    g_met = 0;
    for (std::int32_t t = 0; t < kStyles; ++t) {
        g_met |= (StylePrereq(t) && StyleMet(t, a_player)) ? 1u << t : 0u;
    }
    if (!InstOn()) {
        return;
    }
    AttuneTick(a_player);
    for (std::int32_t t = 0; t < kStyles; ++t) {
        auto*      q = Own<RE::TESQuest>(kUnlockQuest[t]);
        const auto bit = 1u << t;
        if (!(g_unlocked & bit) && (g_met & bit)) {
            g_unlocked |= bit;
            Notify(std::format("Style unlocked: {}. See the camp ledger (Camp options, or Set up Camp at your camp).", kStyleName[t]));  // 0.47.0
            logger::info("Sites: style {} unlocked", kStyleName[t]);
        }
        if (!q || (g_questAsked & bit) || (!(g_unlocked & bit) && !StylePrereq(t))) {  // 0.24.0: only the current step's quest shows
            continue;
        }
        const auto stage = q->GetCurrentStageID();
        if (g_unlocked & bit) {
            if (stage < 100) {
                if (stage >= 10) {
                    Native(q, "Quest", "SetObjectiveCompleted", 10, true);
                }
                Native(q, "Quest", "SetCurrentStageID", 100);
            }
            g_questAsked |= bit;
        } else if (stage < 10) {
            Native(q, "Quest", "SetCurrentStageID", 10);
            Native(q, "Quest", "SetObjectiveDisplayed", 10, true, false);
            g_questAsked |= bit;
        } else {
            g_questAsked |= bit;
        }
    }
}

// ---- save migration: every site you had before 0.19.0 becomes an instance (over the cap if need be) ----
void Migrate(RE::PlayerCharacter* a_player)
{
    g_needMigrate = false;
    auto has = [](std::int32_t t) { return std::ranges::any_of(g_inst, [t](const Inst& in) { return in.type == t; }); };
    auto add = [&](std::int32_t t, std::uint8_t tier, const char* why) {
        if (!has(t)) {
            Create(t, tier, TypeName(t));
            logger::info("Sites: migration: {} ({})", TypeName(t), why);
        }
    };
    for (std::size_t i = 0; i < kN; ++i) {
        const auto& s = g_s[i];
        Frame       f;
        const bool  used = s.points > 0 || s.mask != 0 || std::ranges::any_of(s.stage, [](std::uint16_t v) { return v > 0; });
        if (used || HostFrame(kSites[i], f)) {
            const auto t = static_cast<std::int32_t>(std::ranges::find(kTypeSite, static_cast<std::int32_t>(i)) - std::begin(kTypeSite));
            add(t, kSites[i].host == 0 ? 2 : 1, used ? "ledger progress" : "standing");
        }
    }
    for (std::int32_t l = 0; l < 4; ++l) {
        const auto& d = kSites[kTypeSite[5 + l]];
        if (auto* power = Lair::PowerFor(d.key); power && a_player->HasSpell(power)) {
            add(5 + l, 2, "summon power known");
        }
    }
    for (std::int32_t k = 1; k <= 3; ++k) {
        if (Bundles::CampStanding(k) || Bundles::DebugCount(k) > 0) {
            add(k + 1, 1, "bundle carried or camp standing");
        }
    }
    if (Bundles::HunterLearned() || Bundles::HunterPoints() > 0 || Bundles::CampStanding(0) || Bundles::DebugCount(0) > 0) {
        add(1, 1, "Hunter's Camp learned or used");
    }
    if (Bundles::CampStanding(4)) {
        add(0, 0, "standing");
    }
    for (const auto& in : g_inst) {
        if (const auto st = StyleOfType(in.type); st >= 0) {
            g_unlocked |= 1u << st;
        }
    }
    g_instLoaded = true;
    logger::info("Sites: migrated to site instances: {} site(s), styles unlocked {:X}, Renown {}", g_inst.size(), g_unlocked, Renown());
    if (!g_inst.empty()) {
        Notify(std::format("Hearthward: your {} site(s) are in the ledger (Renown {}).", g_inst.size(), Renown()));
    }
}

// ---- the GLOBs the recipes read ----
void SetG(RE::FormID a_id, float a_v)
{
    if (auto* g = Own<RE::TESGlobal>(a_id)) {
        g->value = a_v;
    }
}
void        BaseSyncGlobs(RE::PlayerCharacter* a_player);  // 0.21.0 (Compound.inl)
std::string BaseKindText(std::uint32_t a_inst);
void SyncInstGlobs(RE::PlayerCharacter* a_player)
{
    const bool on = InstOn();
    SetG(kGlobFreeSlots, on ? static_cast<float>(std::max(0, FreeSites())) : 1.0f);
    SetG(kGlobHasNeutral, on && std::ranges::any_of(g_inst, [](const Inst& in) { return in.type == 0; }) ? 1.0f : 0.0f);
    for (std::int32_t t = 0; t < kStyles; ++t) {
        const auto bit = 1u << t;
        const auto type = TypeOfStyle(t);
        const bool owns = std::ranges::any_of(g_inst, [type](const Inst& in) { return in.type == type && in.tier >= 1; });
        SetG(kGlobUnlocked[t], (on ? (g_unlocked & bit) : (g_met & bit)) ? 1.0f : 0.0f);
        // Off: the bundles are crafted as before 0.19.0 (the style's skill conditions)
        SetG(kGlobOwns[t], (on ? owns : (g_met & bit) != 0) ? 1.0f : 0.0f);
    }
    // 0.20.0: lair hearts (attunement, a free lair slot)
    SetG(kGlobFreeLairs, on ? static_cast<float>(std::max(0, FreeLairs())) : 0.0f);
    for (std::uint32_t l = 0; l < 6; ++l) {
        SetG(kGlobAttuned + l, on && ((g_attuned >> l) & 1u) ? 1.0f : 0.0f);
    }
    // the builder workbench: which site you are at, its rank and what is built
    std::int32_t site = 0;
    if (on && Bundles::CampStanding(4)) {
        Bundles::CampInfo ci;
        const auto        ws = PlaceOf(a_player);  // 0.42.0: the cell indoors
        if (Bundles::CampFrame(4, ci) && ws && ws->GetFormID() == ci.worldspace && Dist2D(a_player->GetPosition(), ci.center) < ci.radius + 300.0f) {
            site = kBenchNeutral;
        }
    }
    for (std::size_t i = 0; i < kN && site == 0; ++i) {
        if (PlayerAt(kSites[i], 200.0f)) {
            site = static_cast<std::int32_t>(i) + 1;
        }
    }
    SetG(kGlobBenchSite, static_cast<float>(site));
    BaseSyncGlobs(a_player);  // 0.21.0: the compound recipes
    const bool atSite = site >= 1 && site <= static_cast<std::int32_t>(kN);
    SetG(kGlobBenchLair, atSite && kSites[site - 1].host == 0 ? 1.0f : 0.0f);  // 0.20.0: the lair builder's own recipes
    SetG(kGlobBenchRank, atSite ? static_cast<float>(RankNow(static_cast<std::size_t>(site - 1))) : 0.0f);
    for (std::uint32_t b = 0; b < 12; ++b) {
        SetG(kGlobBenchBuilt + b, atSite && ((g_s[site - 1].mask >> b) & 1u) ? 1.0f : 0.0f);
    }
    ObjSyncGlobs(site);  // 0.25.0: the objective each recipe needs instead of gold
    BenchSyncGlobs(site);  // 0.26.0: decor and cross-path recipes
}

void InstTick(RE::PlayerCharacter* a_player)
{
    if (g_needMigrate) {
        Migrate(a_player);
    }
    InstPositions();
    if (const auto now = clock::now(); now - g_lastUnlock >= 2s) {
        g_lastUnlock = now;
        UnlockTick(a_player);
        ObjRefreshCaps();  // 0.25.0: the rank tiers
    }
    SyncInstGlobs(a_player);
}

// ---- crafted at a builder workbench ----
void Built(std::size_t a_i, std::size_t a_b);
void Dedicate(std::int32_t a_t)
{
    auto* in = FindInst(g_active[0]);
    if (!in || !Bundles::CampStanding(4)) {
        Notify("Dedicate a camp at the workbench of your standing neutral camp.");
        return;
    }
    const auto type = TypeOfStyle(a_t);
    if (type == 1 && std::ranges::any_of(g_inst, [](const Inst& x) { return x.type == 1; })) {
        Notify("You already have a Hunter's Camp.");
        return;
    }
    const auto old = in->name;
    in->type = type;
    in->tier = 1;
    in->name = UniqueName(type);
    g_active[0] = 0;
    for (const auto& x : g_inst) {  // another neutral camp becomes the active one
        if (x.type == 0) {
            g_active[0] = x.id;
            break;
        }
    }
    const auto id = in->id;
    if (kTypeSite[type] >= 0) {
        if (g_active[type] == 0) {
            g_active[type] = id;  // adopts the type's ledger (empty unless you used it with instances off)
        } else {
            in->hasState = true;  // fresh; becomes active when you set it up
            in->st = State{};
        }
    } else if (g_active[type] == 0) {
        g_active[type] = id;
    }
    logger::info("Sites: '{}' dedicated as {} ('{}')", old, TypeName(type), FindInst(id)->name);
    Bundles::DedicateNeutral(KindOfType(type));
}

// 0.20.0: a lair heart crafted at a rank III Arcane Camp's workbench turns that camp into a lair of the heart's school.
// The camp is packed away for good (no bundle back), the instance becomes a lair (its Insight carries over as the
// lair's points), the Arcane ledger starts fresh for your next Arcane Camp, and you learn the lair's power.
void Convert(std::int32_t a_lair, RE::PlayerCharacter* a_player)
{
    if (a_lair < 0 || a_lair >= static_cast<std::int32_t>(std::size(kAttuneLairs))) {
        return;
    }
    const auto ai = static_cast<std::size_t>(kTypeSite[kArcaneType]);
    auto*      in = FindInst(g_active[kArcaneType]);
    if (!in || !Bundles::CampStanding(kArcaneKind) || !PlayerAt(kSites[ai], 300.0f)) {
        Notify("Craft a lair heart at the workbench of your standing Arcane Camp.");
        return;
    }
    if (RankNow(ai) < kHeartRank || FreeLairs() < 1) {
        Notify(RankNow(ai) < kHeartRank ? "The Arcane Camp must be rank III to hold a lair heart." : NoSlotText(true));
        return;
    }
    const auto  lt = 5 + a_lair;
    const auto  li = static_cast<std::size_t>(kTypeSite[lt]);
    const auto& ld = kSites[li];
    const auto  carried = g_s[ai].points;
    const auto  id = in->id;
    // 1. pack the camp away for good; its ledger pieces go with it
    Bundles::PackUpNoReturn(kArcaneKind);
    TearDown(ai);
    // 2. the Arcane ledger starts fresh (another Arcane Camp you own becomes the active one)
    const auto prevA = g_s[ai].stage;
    g_s[ai] = State{};
    Remirror(ai, prevA);
    g_active[kArcaneType] = 0;
    // 3. the instance becomes a lair of that school, with the camp's points
    in = FindInst(id);
    in->type = lt;
    in->tier = 2;
    in->name = UniqueName(lt);
    Frame f;
    if (g_active[lt] == 0 && !HostFrame(ld, f)) {
        const auto prev = g_s[li].stage;
        TearDown(li);
        g_s[li] = State{};
        g_s[li].points = carried;
        g_s[li].refreshSpells = true;
        g_s[li].verify = true;
        Remirror(li, prev);
        g_active[lt] = id;
    } else {
        in->hasState = true;
        in->st = State{};
        in->st.points = carried;
    }
    for (const auto& x : g_inst) {
        if (x.type == kArcaneType && x.id != id) {
            Activate(x.id);
            break;
        }
    }
    std::string power;
    if (auto* sp = Lair::PowerFor(ld.key, &power); sp && !a_player->HasSpell(sp)) {
        a_player->AddSpell(sp);
    }
    logger::info("Sites: Arcane Camp {} became '{}' ({} lair, {} points carried)", id, in->name, ld.key, carried);
    Notify(std::format("Your Arcane Camp is now the {}. Use the {} power to raise it.", in->name, power.empty() ? ld.title : power));
}
void OnBenchToken(RE::FormID a_local, std::int32_t a_count)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* tok = Bound(Form{ kPlugin, a_local });
    if (!player || !tok) {
        return;
    }
    Take(player, tok, a_count);
    // 0.25.0: the recipe needed its objective (HW_Obj* == 1); it is spent here, as the gold was by the recipe
    if (a_local >= kHeartToken && a_local < kHeartToken + 6) {
        ReqSpend(HeartReq(static_cast<std::int32_t>(a_local - kHeartToken)));
        Convert(static_cast<std::int32_t>(a_local - kHeartToken), player);
        return;
    }
    if (a_local >= kDedToken && a_local < kDedToken + static_cast<RE::FormID>(kStyles)) {
        ReqSpend(DedReq(static_cast<std::int32_t>(a_local - kDedToken)));
        Dedicate(static_cast<std::int32_t>(a_local - kDedToken));
        return;
    }
    const auto n = a_local - kUpToken;
    const auto i = n / 12, b = n % 12;
    if (i < kN && b < kSites[i].upgrades.size() && !((g_s[i].mask >> b) & 1u)) {
        ReqSpend(UpReq(i, b));
        Built(i, b);
    }
}

// ---- the ledger page: your sites ----
void BuildInstView()
{
    InstancesView v;
    v.on = InstOn();
    const auto sl = SlotsNow();
    v.header = std::format("Renown {}. Sites {} of {} (lairs {} of {}){}", Renown(), g_inst.size(), sl.sites, UsedLairs(), sl.lairs,
        sl.next > 0 ? std::format("; next slot at Renown {}", sl.next) : std::string());
    if (Linear()) {
        v.unlocks.push_back(NextStepText());  // 0.24.0: the journal line, here too
    }
    for (std::int32_t t = 0; t < kStyles; ++t) {
        v.unlocks.push_back(std::format("{}: {}", kStyleName[t], (g_unlocked >> t) & 1u ? "unlocked" : std::format("quest \"{}\"", kUnlockNames[t])));
    }
    for (std::int32_t l = 0; l < 6; ++l) {  // 0.20.0
        if ((g_attuned >> l) & 1u) {
            v.unlocks.push_back(std::format("Attuned: {} (lair heart: {})", kAttuneNames[l], kHeartNames[l]));
        }
    }
    for (const auto& in : g_inst) {
        InstanceView iv;
        iv.id = in.id;
        iv.name = in.name;
        iv.kind = std::format("{} ({})", TypeName(in.type), in.mode == 1 ? BaseKindText(in.id) : in.tier == 0 ? "neutral camp" : in.tier == 2 ? "lair" : "camp");
        bool standing = in.mode == 1;
        if (!standing && g_active[in.type] == in.id) {
            if (IsCampType(in.type)) {
                standing = Bundles::CampStanding(KindOfType(in.type));
            } else {
                Frame f;
                standing = HostFrame(kSites[kTypeSite[in.type]], f);
            }
        }
        {
            const State* ps = g_active[in.type] == in.id && kTypeSite[in.type] >= 0 ? &g_s[static_cast<std::size_t>(kTypeSite[in.type])] : (in.hasState ? &in.st : nullptr);
            iv.hasPet = ps && ps->petKind != 255 && kTypeSite[in.type] >= 0;
            iv.pet = ps ? ps->petName.data() : "";
        }
        iv.state = std::format("{}; {} points; founded day {}{}", standing ? "standing" : "packed away", InstPoints(in), in.founded,
            in.ws ? std::format("; last at ({:.0f}, {:.0f})", in.pos.x, in.pos.y) : std::string());
        v.list.push_back(std::move(iv));
    }
    std::scoped_lock l(g_instLock);
    g_instView = std::move(v);
}
