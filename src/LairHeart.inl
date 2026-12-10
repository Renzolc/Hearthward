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

// 0.34.0 the lair as add-ons (docs/plans/camp-to-base.md section 2.1). Included in Sites.cpp's private namespace after
// HomeRaid.inl.
//
// - Ward totem (rank II, "Lair" folder): placed at your camp or a founded base, it holds hostiles at the edge of that
//   place while you are there (the old lair barrier as a piece). It stands down while a home raid is fought, and counts
//   as one defense against raids.
// - Lair Heart (rank III, one per school, crafted once you are attuned to the school): placed at your camp or base, it
//   attunes that place to the school: the school's ability while you are there, its blessing when you sleep there, its
//   pet bound to the heart, and the school's piece set (its upgrades) at the bench. One heart attunes a place; a second
//   one there does nothing until you store the first (swap by storing one and placing another).
// - Migration (once per save, after the 0.29.0 pass; bLegacySites=1 skips it as it skips 0.29.0): every lair you earned
//   (an attunement, a crafted heart token, a lair site or ledger) gives its Lair Heart into the stash and keeps its
//   attunement; earned lairs give one Ward totem; pets keep their kind and name (bound again where the heart stands).
//   Standing prebuilt lairs are retired by the 0.29.0 path (RetireStanding), unchanged.

inline constexpr RE::FormID kHeartForm[6] = {
    0x0E3FF4,  // Restoration: RiftenTempleofMaraBowl01 (Heart of Mercy)
    0x0BB9A2,  // Alteration: GiantObeliskBlue04 (Heart of Stone)
    0x0481B0,  // Conjuration: SoulGemHolderWithStand (Heart of Sigils)
    0x0E72C8,  // Dwemer: DweFloorLanternOn (Tonal Heart)
    0x0BD064,  // Destruction: SOVBrazier01 (Heart of Flame)
    0x0E72F6,  // Illusion: NocturnalAltar01 (Heart of Veils)
};
inline constexpr RE::FormID kWardForm = 0x0BD06E;  // SOVStoneTotem01 (Ward totem)
inline constexpr std::uint8_t kHeartMigrated = 2;  // g_mig.done bit (bit 0: the 0.29.0 pass)

struct HeartSite
{
    RE::FormID   ws{ 0 };
    RE::NiPoint3 center{};
    float        ring{ 0.0f };
    bool         base{ false };
    std::int32_t school{ -1 };  // the heart that attunes this place (the first found)
    RE::FormID   heartRef{ 0 };
    RE::NiPoint3 heartPos{};
    std::int32_t hearts{ 0 };   // hearts standing here (more than one: only the first counts)
    RE::FormID   wardRef{ 0 };
    float        bubbleR{ 0.0f };  // 0.36.3: the widest ward bubble standing here (its radius in units; 0: none)
    RE::FormID   bubbleRef{ 0 };   // 0.49.0: that bubble (it ripples where it holds a hostile)
};
std::vector<HeartSite> g_heartSites;  // read from the placed pieces every 2 s (not saved)
clock::time_point      g_heartScan{};
clock::time_point      g_heartAbility{};
clock::time_point      g_heartWardNote{};
clock::time_point      g_heartVeilNote{};
clock::time_point      g_heartTwoNote{};

std::int32_t HeartSchoolOfForm(RE::FormID a_full)
{
    if ((a_full >> 24) != 0) {  // Skyrim.esm is load index 0
        return -1;
    }
    for (std::int32_t l = 0; l < 6; ++l) {
        if (kHeartForm[l] == a_full) {
            return l;
        }
    }
    return -1;
}
std::size_t LairSiteOf(std::int32_t a_l) { return static_cast<std::size_t>(kTypeSite[5 + std::clamp(a_l, 0, 5)]); }

// the ward bubble's dome form (Hearthward.esp, 0.36.3)
RE::FormID WardBubbleForm()
{
    static RE::FormID f = 0;
    if (!f) {
        if (auto* dh = RE::TESDataHandler::GetSingleton()) {
            f = ::HW::Integrations::LookupFormID(dh, 0x850, "Hearthward.esp");
        }
    }
    return f;
}
void HeartScanOne(HeartSite& s)
{
    for (const auto id : Arrange::FreeRefsWithin(s.center, s.ring + 300.0f)) {
        auto* ref = Ref(id);
        auto* b = ref && !ref->IsDisabled() && !ref->IsDeleted() ? ref->GetBaseObject() : nullptr;
        if (!b) {
            continue;
        }
        const auto fid = b->GetFormID();
        if (fid == kWardForm && !s.wardRef) {
            s.wardRef = id;
        }
        if (WardBubbleForm() && fid == WardBubbleForm()) {  // 0.36.3: a ward bubble is a ward, as wide as its tier
            if (ref->GetScale() * 296.0f > s.bubbleR) {
                s.bubbleRef = id;
            }
            s.bubbleR = std::max(s.bubbleR, ref->GetScale() * 296.0f);
            if (!s.wardRef) {
                s.wardRef = id;
            }
        }
        if (const auto l = HeartSchoolOfForm(fid); l >= 0) {
            ++s.hearts;
            if (s.school < 0) {
                s.school = l;
                s.heartRef = id;
                s.heartPos = ref->GetPosition();
            }
        }
    }
}
void HeartScan()
{
    g_heartSites.clear();
    if (!C2B()) {
        return;
    }
    Bundles::CampInfo ci;
    if (Bundles::CampFrame(4, ci)) {
        HeartSite s;
        s.ws = ci.worldspace;
        s.center = ci.center;
        s.ring = std::max(ci.radius, Settings::Units(Settings::Get().campRadiusMeters));
        HeartScanOne(s);
        g_heartSites.push_back(s);
    }
    for (const auto& b : g_bases) {
        if (std::ranges::any_of(g_heartSites, [&](const HeartSite& h) { return h.ws == b.ws && Dist2D(h.center, b.center) < 500.0f; })) {
            continue;  // the founded camp: already read
        }
        HeartSite s;
        s.ws = b.ws;
        s.center = b.center;
        s.ring = b.pieceMode ? BD::kRingR[kLastStage] : RingOf(b);
        s.base = true;
        HeartScanOne(s);
        g_heartSites.push_back(s);
    }
}
const HeartSite* HeartSiteOfSchool(std::int32_t a_l)
{
    for (const auto& s : g_heartSites) {
        if (s.school == a_l) {
            return &s;
        }
    }
    return nullptr;
}
// Folk.inl: a lair site's pet lives where that school's heart stands
bool HeartFrameFor(std::size_t a_i, Frame& a_f)
{
    for (std::int32_t l = 0; l < 6; ++l) {
        if (LairSiteOf(l) != a_i) {
            continue;
        }
        const auto* s = HeartSiteOfSchool(l);
        auto*       anchor = s ? Ref(s->heartRef) : nullptr;
        if (!s || !anchor) {
            return false;
        }
        a_f = Frame{ s->heartPos, 0.0f, s->heartPos.z, 600.0f, s->ws, anchor };
        return true;
    }
    return false;
}
// the school's piece set (its ledger upgrades) opens at the bench while its heart stands, at your camp rank
std::int32_t HeartRankFor(std::size_t a_i)
{
    for (std::int32_t l = 0; l < 6; ++l) {
        if (LairSiteOf(l) == a_i && HeartSiteOfSchool(l)) {
            return CampRank();
        }
    }
    return 0;
}

bool HeartFoe(RE::Actor* a, RE::PlayerCharacter* a_player)
{
    if (!a || a == a_player || a->IsDead() || a->IsPlayerTeammate() || a->IsCommandedActor()) {
        return false;
    }
    if (a->IsHostileToActor(a_player)) {
        return true;
    }
    const auto t = a->GetActorRuntimeData().currentCombatTarget.get();
    return t && t.get() == a_player;
}
template <class F>
void ForHigh(F&& a_fn)
{
    if (auto* pl = RE::ProcessLists::GetSingleton()) {
        pl->ForEachHighActor([&](RE::Actor* a) {
            if (a) {
                a_fn(a);
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
}
// the ward: hostiles are held at the edge of the place while you are there (not while a home raid is fought)
std::int32_t WardHold(const HeartSite& s, RE::PlayerCharacter* a_player, float a_hold)
{
    std::int32_t pushed = 0;
    ForHigh([&](RE::Actor* a) {
        if (a->IsInRagdollState() || !HeartFoe(a, a_player)) {
            return;
        }
        const auto  pos = a->GetPosition();
        const float d = Dist2D(pos, s.center);
        if (d >= a_hold) {
            return;
        }
        float nx = 1.0f, ny = 0.0f;
        if (d > 1.0f) {
            nx = (pos.x - s.center.x) / d;
            ny = (pos.y - s.center.y) / d;
        }
        a->SetPosition(RE::NiPoint3{ s.center.x + nx * a_hold, s.center.y + ny * a_hold, pos.z }, true);
        ++pushed;
        if (auto* bubble = s.bubbleRef ? Ref(s.bubbleRef) : nullptr) {  // 0.49.0: a ripple where the bubble holds it
            WardFx::ImpactToward(bubble, RE::NiPoint3{ pos.x, pos.y, pos.z + 90.0f }, a->GetFormID());
        }
    });
    if (pushed && clock::now() - g_heartWardNote > 30s) {
        g_heartWardNote = clock::now();
        Notify("The ward holds them at the edge of your camp.");
        logger::info("Lair ward: held {} hostile(s) at {:.0f} units", pushed, a_hold);
    }
    return pushed;
}
void Restore(RE::Actor* a, RE::ActorValue a_v, float a_n) { a->AsActorValueOwner()->RestoreActorValue(a_v, a_n); }
// the school's ability, once a second while you are at the attuned place
void HeartAbility(const HeartSite& s, RE::PlayerCharacter* a_player)
{
    const float r = s.ring + 300.0f;
    const auto  inside = [&](RE::Actor* a) { return Dist2D(a->GetPosition(), s.center) < r; };
    switch (s.school) {
    case 0:  // Mercy: you and your allies mend
        Restore(a_player, RE::ActorValue::kHealth, 3.0f);
        ForHigh([&](RE::Actor* a) {
            if (a != a_player && !a->IsDead() && (a->IsPlayerTeammate() || a->IsCommandedActor()) && inside(a)) {
                Restore(a, RE::ActorValue::kHealth, 3.0f);
            }
        });
        break;
    case 1:  // Stone: the heart holds the ground like a ward (with a ward totem the hold reaches further)
        if (!s.wardRef) {
            WardHold(s, a_player, std::max(600.0f, s.ring * 0.75f));
        }
        Restore(a_player, RE::ActorValue::kStamina, 2.0f);
        break;
    case 2:  // Sigils: magicka flows; your summons mend
        Restore(a_player, RE::ActorValue::kMagicka, 3.0f);
        ForHigh([&](RE::Actor* a) {
            if (a->IsCommandedActor() && !a->IsDead() && inside(a)) {
                Restore(a, RE::ActorValue::kHealth, 4.0f);
            }
        });
        break;
    case 3:  // Tonal: stamina and magicka hum back
        Restore(a_player, RE::ActorValue::kStamina, 3.0f);
        Restore(a_player, RE::ActorValue::kMagicka, 1.5f);
        break;
    case 4:  // Flame: hostiles in the place burn (the 0.20.0 Forge ward)
    {
        std::int32_t burned = 0;
        ForHigh([&](RE::Actor* a) {
            if (HeartFoe(a, a_player) && inside(a)) {
                a->AsActorValueOwner()->DamageActorValue(RE::ActorValue::kHealth, 6.0f);
                ++burned;
            }
        });
        if (burned && Settings::Get().verboseLog) {
            logger::info("Heart of Flame: {} hostile(s) burned", burned);
        }
        break;
    }
    case 5:  // Veils: hostiles far from the heart lose your trail (the 0.20.0 Veil)
    {
        std::int32_t lost = 0;
        ForHigh([&](RE::Actor* a) {
            if (a->IsInCombat() && HeartFoe(a, a_player) && Dist2D(a->GetPosition(), s.heartPos) > 1400.0f) {
                a->StopCombat();
                ++lost;
            }
        });
        if (lost && clock::now() - g_heartVeilNote > 30s) {
            g_heartVeilNote = clock::now();
            Notify("The veil hides you: they lose your trail.");
        }
        break;
    }
    default:
        break;
    }
}
// StyleSlept (BaseBuild.inl): the school's blessing when you sleep where its heart stands
std::int32_t HeartSlept(RE::PlayerCharacter* a_player)
{
    if (!C2B() || !a_player) {
        return 0;
    }
    HeartScan();
    auto* ws = a_player->GetWorldspace();
    for (const auto& s : g_heartSites) {
        if (s.school >= 0 && ws && ws->GetFormID() == s.ws && Dist2D(a_player->GetPosition(), s.center) < s.ring + 600.0f) {
            Lair::GrantBlessing(kAttuneLairs[s.school]);
            logger::info("Lair heart: slept at a place attuned to {}: its blessing", kAttuneLairs[s.school]);
            return 1;
        }
    }
    return 0;
}
// HomeRaid.inl Defenses(): a ward totem counts as one defense
bool WardWithin(const RE::NiPoint3& a_c, float a_r)
{
    for (const auto id : Arrange::FreeRefsWithin(a_c, a_r)) {
        auto* ref = Ref(id);
        if (ref && !ref->IsDisabled() && ref->GetBaseObject() && (ref->GetBaseObject()->GetFormID() == kWardForm || (WardBubbleForm() && ref->GetBaseObject()->GetFormID() == WardBubbleForm()))) {
            return true;
        }
    }
    return false;
}

// ---- migration (once per save) ----
void HeartMigrate(RE::PlayerCharacter* a_player)
{
    if (!(g_mig.done & 1u) || (g_mig.done & kHeartMigrated) || !C2B() || !a_player) {
        return;
    }
    std::vector<std::string> log;
    std::int32_t             earned = 0;
    auto*                    dh = RE::TESDataHandler::GetSingleton();
    for (std::int32_t l = 0; l < 6; ++l) {
        const auto si = LairSiteOf(l);
        auto*      token = Own<RE::TESBoundObject>(kHeartToken + static_cast<RE::FormID>(l));
        const auto held = token ? a_player->GetItemCount(token) : 0;
        const bool inst = std::ranges::any_of(g_inst, [l](const Inst& in) { return in.type == 5 + l; });
        const bool ledger = si < kN && (g_s[si].points > 0 || g_s[si].mask != 0);
        const bool attuned = ((g_attuned >> l) & 1u) != 0;
        if (!(held > 0 || inst || ledger || attuned)) {
            continue;
        }
        ++earned;
        g_attuned |= 1u << l;  // an earned lair keeps (or gains) its attunement
        if (held > 0) {
            a_player->RemoveItem(token, held, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        }
        auto* heart = dh ? AsBound(::HW::Integrations::LookupForm(dh, kHeartForm[l], "Skyrim.esm"sv)) : nullptr;
        if (heart && Arrange::CountForm(heart->GetFormID()) == 0) {
            Arrange::StashForm(heart->GetFormID(), 0, 0.0f, 0.0f, 0.0f, 0.0f);
            log.push_back(std::format("{} into the stash ({})", kHeartNames[l], held > 0 ? "your heart token" : inst ? "your lair" : ledger ? "your lair's ledger" : "your attunement"));
        }
        if (si < kN && g_s[si].pet) {  // a pet already bound to this lair: it is yours, bound to the heart
            g_obj.petEarned |= 1u << (5 + l);
        }
    }
    if (earned) {
        auto* ward = dh ? AsBound(::HW::Integrations::LookupForm(dh, kWardForm, "Skyrim.esm"sv)) : nullptr;
        if (ward && Arrange::CountForm(ward->GetFormID()) == 0) {
            Arrange::StashForm(ward->GetFormID(), 0, 0.0f, 0.0f, 0.0f, 0.0f);
            log.push_back("Ward totem into the stash");
        }
    }
    g_mig.done |= kHeartMigrated;
    for (const auto& l : log) {
        logger::info("Migration 0.34.0: {}", l);
    }
    logger::info("Migration 0.34.0: {} earned lair(s), attuned mask {:X}", earned, g_attuned);
    if (!log.empty()) {
        MigrationMessage("Hearthward 0.34.0: lairs are now add-ons. Place a Ward totem and a Lair Heart at your camp or base (Lair folder, or the stash).", log);
    }
}

void HeartTick(RE::PlayerCharacter* a_player)
{
    if (!C2B() || !a_player) {
        g_heartSites.clear();
        return;
    }
    const auto now = clock::now();
    if (now - g_heartScan >= 2s) {
        g_heartScan = now;
        HeartMigrate(a_player);
        if (!InstOn()) {
            AttuneTick(a_player);  // attunement opens at camp rank III (it ran with the site instances before)
        }
        for (std::uint32_t l = 0; l < 6; ++l) {
            SetG(kGlobAttuned + l, ((g_attuned >> l) & 1u) ? 1.0f : 0.0f);  // the heart recipes read these
        }
        HeartScan();
        for (const auto& s : g_heartSites) {
            if (s.school >= 0) {
                g_obj.petEarned |= 1u << (5 + s.school);  // the heart binds its school's pet
            }
        }
    }
    if (now - g_heartAbility < 1s) {
        return;
    }
    g_heartAbility = now;
    auto* ws = a_player->GetWorldspace();
    if (!ws) {
        return;
    }
    for (const auto& s : g_heartSites) {
        if (s.ws != ws->GetFormID()) {
            continue;
        }
        const float d = Dist2D(a_player->GetPosition(), s.center);
        if (d > s.ring + 600.0f) {
            continue;
        }
        if (s.wardRef && g_hr.phase != 2) {
            // 0.36.3: a ward bubble holds hostiles at its own edge; the totem alone holds them at the camp's ring
            WardHold(s, a_player, s.bubbleR > 0.0f ? s.bubbleR * 0.97f : std::max(800.0f, s.ring) * (s.school == 1 ? 1.25f : 1.0f));
        }
        if (s.school >= 0) {
            HeartAbility(s, a_player);
        }
        if (s.hearts > 1 && now - g_heartTwoNote > 120s) {
            g_heartTwoNote = now;
            Notify(std::format("One Lair Heart attunes a place: the {} rules here. Store the other to swap.", kHeartNames[s.school]));
        }
    }
}
