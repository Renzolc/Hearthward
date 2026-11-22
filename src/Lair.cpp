#include "Lair.h"
#include "Ground.h"
#include "Layouts.h"
#include "Settings.h"
#include "Warmth.h"

// Declared but not defined by CommonLibSSE-NG; layout matches Papyrus OnSleepStart(start, desiredEnd).
namespace RE
{
    struct TESSleepStartEvent
    {
        float startTime;
        float endTime;
    };
}

namespace HW::Lair
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        constexpr std::string_view kPlugin = "Renzo-Hearthward.esp"sv;
        constexpr RE::FormID       kM0Spell = 0x801;
        constexpr RE::FormID       kChestRef = 0x805;
        constexpr RE::FormID       kHoldMarker = 0x806;

        struct Def
        {
            const Layouts::Lair* layout{ nullptr };
            RE::EffectSetting*   effect{ nullptr };
            RE::SpellItem*       power{ nullptr };
            RE::SpellItem*       buff{ nullptr };
            RE::TESObjectSTAT*   dome{ nullptr };  // our own dome mesh, shaped to this lair's floor
        };
        std::vector<Def>       g_defs;
        RE::SpellItem*         g_m0Spell{ nullptr };

        struct State
        {
            bool                    active{ false };
            bool                    barrierUp{ false };
            std::int32_t            lair{ -1 };
            RE::FormID              domeRef{ 0 };
            RE::FormID              worldspace{ 0 };
            RE::NiPoint3            center{};
            float                   radius{ 0.0f };       // dome
            float                   hold{ 0.0f };         // dome + hold-off
            float                   clearRadius{ 0.0f };  // footprint + margin
            std::vector<RE::FormID> flora;
            std::vector<RE::FormID> objects;  // refs this lair placed (deleted on dismiss)
            RE::FormID              bedRef{ 0 };
            RE::FormID              cookRef{ 0 };
            float                   lastUpkeepHours{ 0.0f };
            clock::time_point       brokenUntil{};
            bool                    playerInside{ false };
            bool                    pactWarned{ false };
            clock::time_point       lastWarm{};
            clock::time_point       lastGrass{};
            clock::time_point       lastPushLog{};
            clock::time_point       lastToggle{};
        };
        State g;

        // Survives dismiss: cooldown and the one active sleep buff.
        struct Persist
        {
            float      dismissedAtHours{ -1000.0f };
            RE::FormID buffSpell{ 0 };
            float      buffExpiresHours{ 0.0f };
            bool       sleepInLair{ false };
            float      sleepStartHours{ 0.0f };
            std::int32_t sleepLair{ -1 };
        };
        Persist gp;

        // 0.0.1/0.0.2 test-lair leftovers from an older save: cleaned up once on load.
        struct Legacy
        {
            RE::FormID              domeRef{ 0 };
            RE::NiPoint3            center{};
            float                   clearRadius{ 0.0f };
            std::vector<RE::FormID> flora;
        };
        std::optional<Legacy> g_legacy;

        std::mutex                         g_queueLock;
        std::vector<std::function<void()>> g_queue;
        void QueueMain(std::function<void()> a_fn)
        {
            std::scoped_lock l(g_queueLock);
            g_queue.push_back(std::move(a_fn));
        }
        void DrainQueue()
        {
            std::vector<std::function<void()>> work;
            {
                std::scoped_lock l(g_queueLock);
                work.swap(g_queue);
            }
            for (auto& fn : work) {
                fn();
            }
        }

        void Notify(const std::string& a_msg)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str());
            logger::info("HUD: {}", a_msg);
        }

        float Dist2D(const RE::NiPoint3& a, const RE::NiPoint3& b)
        {
            const float dx = a.x - b.x, dy = a.y - b.y;
            return std::sqrt(dx * dx + dy * dy);
        }

        float HoursNow()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetHoursPassed() : 0.0f;
        }

        RE::TESObjectREFR* Ref(RE::FormID a_id)
        {
            return a_id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id) : nullptr;
        }
        RE::TESObjectREFR* DomeRef() { return Ref(g.domeRef); }

        const Def* Current()
        {
            return (g.lair >= 0 && g.lair < static_cast<std::int32_t>(g_defs.size())) ? &g_defs[g.lair] : nullptr;
        }

        LairSize SizeFor(const Layouts::Lair& a_l)
        {
            auto& s = Settings::Get();
            std::string k(a_l.id);
            std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (const auto it = s.lairs.find(k); it != s.lairs.end()) {
                return it->second;  // ini override
            }
            return LairSize{ a_l.rimRadius / Settings::kUnitsPerMeter, a_l.clearRadius / Settings::kUnitsPerMeter, s.defaults.footprintMarginMeters };
        }

        bool IsAlly(RE::Actor* a_actor, RE::PlayerCharacter* a_player)
        {
            if (!a_actor) {
                return false;
            }
            if (a_actor == a_player || a_actor->IsPlayerTeammate()) {
                return true;
            }
            if (a_actor->IsCommandedActor()) {
                if (auto cmd = a_actor->GetCommandingActor(); cmd && (cmd.get() == a_player || cmd->IsPlayerTeammate())) {
                    return true;
                }
            }
            RE::NiPointer<RE::Actor> mount;
            return a_player->GetMount(mount) && mount.get() == a_actor;
        }

        bool IsHostile(RE::Actor* a_actor, RE::PlayerCharacter* a_player)
        {
            if (!a_actor || a_actor->IsDead() || IsAlly(a_actor, a_player)) {
                return false;
            }
            if (a_actor->IsHostileToActor(a_player)) {
                return true;
            }
            if (auto target = a_actor->GetActorRuntimeData().currentCombatTarget.get()) {
                return target.get() == a_player || target->IsPlayerTeammate();
            }
            return false;
        }

        bool AnyHostileWithin(const RE::NiPoint3& a_center, float a_r)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            bool  found = false;
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (a && IsHostile(a, player) && Dist2D(a->GetPosition(), a_center) < a_r) {
                        found = true;
                        return RE::BSContainer::ForEachResult::kStop;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            return found;
        }

        // 0.1.0 used LookupForm<TESBoundObject>, whose FORMTYPE check never matches a concrete
        // type (STAT, FURN, ACTI...), so every piece came back null. Resolve untyped, then check bound.
        RE::TESBoundObject* LookupBase(const Layouts::Item& a_item)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* form = dh ? dh->LookupForm(a_item.id, a_item.plugin) : nullptr;
            return (form && form->IsBoundObject()) ? static_cast<RE::TESBoundObject*>(form) : nullptr;
        }

        // Startup self-test: every required layout piece must resolve to a bound object of the expected plugin.
        // Optional pieces (Wintersun shrines) are counted separately: they are skipped when Wintersun is absent.
        void SelfTest()
        {
            auto*       dh = RE::TESDataHandler::GetSingleton();
            std::size_t total = 0, ok = 0, optTotal = 0, optOk = 0;
            std::string missing;
            for (const auto& L : Layouts::kLairs) {
                for (std::size_t i = 0; i < L.count; ++i) {
                    const auto& it = L.items[i];
                    const bool  good = it.role == Layouts::Role::kChest ?
                                           (dh && RE::TESForm::LookupByID<RE::TESObjectREFR>(dh->LookupFormID(it.id, it.plugin)) != nullptr) :
                                           LookupBase(it) != nullptr;
                    if (it.optional) {
                        ++optTotal;
                        optOk += good;
                        if (!good) {
                            logger::info("Self-test: {} optional piece {} {:06X} ({}) not available; it will be skipped", L.id, it.plugin, it.id, it.editorID);
                        }
                        continue;
                    }
                    ++total;
                    if (good) {
                        ++ok;
                    } else {
                        logger::error("Self-test: {} piece {} {:06X} ({}) does not resolve", L.id, it.plugin, it.id, it.editorID);
                        missing += std::format("{}{}:{}", missing.empty() ? "" : ", ", L.id, it.editorID);
                    }
                }
            }
            for (const auto& d : g_defs) {
                if (!d.dome) {
                    missing += std::format("{}{}:dome", missing.empty() ? "" : ", ", d.layout->id);
                }
            }
            logger::info("Self-test: {}/{} layout pieces resolve across {} lairs, optional Wintersun shrines {}/{}{}{}", ok, total, std::size(Layouts::kLairs),
                optOk, optTotal, missing.empty() ? " - OK" : " - MISSING: ", missing);
        }

        // The Lair Storage chest wears the current lair's chest model (the base form is shared by all lairs).
        void DressChest(RE::TESObjectREFR* a_chest, const Layouts::Lair& a_lair, bool a_reload)
        {
            auto* base = a_chest ? a_chest->GetBaseObject() : nullptr;
            auto* cont = base ? base->As<RE::TESObjectCONT>() : nullptr;  // form-type check, no RTTI
            if (!cont) {
                return;
            }
            static_cast<RE::TESModel*>(cont)->SetModel(a_lair.chestModel);  // virtual: no Address Library ID
            if (a_reload && !a_chest->IsDisabled()) {
                a_chest->Disable();
                a_chest->Enable(false);
            }
        }

        bool InSettlement(RE::PlayerCharacter* a_player)
        {
            auto* loc = a_player->GetCurrentLocation();
            for (int depth = 0; loc && depth < 4; ++depth, loc = loc->parentLoc) {
                for (const RE::FormID kw : { 0x13168u, 0x13166u, 0x130DCu, 0xFC1A3u }) {  // City, Town, Dwelling, PlayerHouse
                    if (auto* k = RE::TESForm::LookupByID<RE::BGSKeyword>(kw); k && loc->HasKeyword(k)) {
                        return true;
                    }
                }
            }
            return false;
        }

        RE::NiPoint3 Local(const RE::NiPoint3& a_center, float a_heading, float a_x, float a_y)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            return { a_center.x + a_x * c + a_y * s, a_center.y - a_x * s + a_y * c, a_center.z };
        }

        void Summon(std::int32_t a_idx)
        {
            auto& s = Settings::Get();
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* cell = player ? player->GetParentCell() : nullptr;
            const auto& def = g_defs[a_idx];
            const auto& L = *def.layout;
            if (!player || !def.dome) {
                return;
            }
            if (!cell || cell->IsInteriorCell() || !player->GetWorldspace()) {
                Notify(std::format("The {} can only be raised outdoors.", L.name));
                return;
            }
            if (s.blockInSettlements && InSettlement(player)) {
                Notify("There's no room to raise a lair here. Find open wilderness.");
                return;
            }
            if (const auto now = clock::now(); now < g.brokenUntil) {
                const auto left = std::chrono::duration_cast<std::chrono::seconds>(g.brokenUntil - now).count();
                Notify(std::format("Hearth Broken: the ward will not answer for {}:{:02}.", left / 60, left % 60));
                return;
            }
            const float hoursSince = HoursNow() - gp.dismissedAtHours;
            if (!s.testMode && hoursSince < s.resummonCooldownHours) {
                Notify(std::format("The hearth-ward is still settling. Try again in {:.0f} minutes (game time).", (s.resummonCooldownHours - hoursSince) * 60.0f));
                return;
            }
            const auto  size = SizeFor(L);
            const float domeR = L.rimRadius;
            const float holdR = domeR + Settings::Units(s.holdOutsideMeters);
            const float clearR = L.clearRadius + Settings::Units(size.footprintMarginMeters);
            if (player->IsInCombat() || AnyHostileWithin(player->GetPosition(), holdR)) {
                Notify("You can't raise a lair with enemies this close.");
                return;
            }

            // You stand at the entrance; the lair is built in front of you.
            const float  heading = player->GetAngleZ();
            const auto   ppos = player->GetPosition();
            const auto   center = Local(ppos, heading, 0.0f, -L.entranceY);
            auto*        tes = RE::TES::GetSingleton();
            const auto   land = [&](float a_x, float a_y, float& a_out) {
                float h = 0.0f;
                if (tes && tes->GetLandHeight(RE::NiPoint3{ a_x, a_y, ppos.z + 1500.0f }, h) && std::abs(h - ppos.z) < 1500.0f) {
                    a_out = h;
                    return true;
                }
                return false;
            };

            // Level the floor: high enough that no probe point is below the ground (edge probes keep the lair's
            // lift), but refuse if that would leave the floor edge standing too far above the lowest ground.
            float zOrigin = -std::numeric_limits<float>::infinity();
            float edgeLow = std::numeric_limits<float>::infinity();
            int   probes = 0;
            for (std::size_t i = 0; i < L.probeCount; ++i) {
                const auto& pr = L.probes[i];
                const auto  p = Local(center, heading, pr.x, pr.y);
                float       h = 0.0f;
                if (!land(p.x, p.y, h)) {
                    continue;
                }
                ++probes;
                zOrigin = std::max(zOrigin, h - pr.floorZ + (pr.edge ? L.lift : 2.0f));
                if (pr.edge) {
                    edgeLow = std::min(edgeLow, h);
                }
            }
            if (probes == 0) {
                zOrigin = ppos.z - L.domeZ + L.lift;
                edgeLow = ppos.z;
            }
            const float exposed = zOrigin + L.domeZ - edgeLow;
            if (exposed > s.maxUnevenUnits) {
                logger::info("Summon {}: refused, floor edge would stand {:.0f} units above the lowest ground (max {:.0f}; {} probes)", L.id, exposed, s.maxUnevenUnits, probes);
                Notify(std::format("The ground here is too uneven for the {}. Find flatter ground.", L.name));
                return;
            }

            auto dome = player->PlaceObjectAtMe(def.dome, true);
            if (!dome) {
                Notify("Hearthward: failed to place the lair.");
                return;
            }
            g = State{};
            g.lair = a_idx;
            g.center = RE::NiPoint3{ center.x, center.y, zOrigin + L.domeZ };
            g.radius = domeR;
            g.hold = holdR;
            g.clearRadius = clearR;
            dome->SetPosition(g.center);
            dome->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, heading });
            g.domeRef = dome->GetFormID();
            g.worldspace = player->GetWorldspace()->GetFormID();
            g.active = true;
            g.barrierUp = true;
            g.lastUpkeepHours = HoursNow();
            // Clear the footprint first so the new pieces aren't caught by it.
            g.flora = s.clearFlora ? Ground::ClearFlora(dome.get(), g.clearRadius) : std::vector<RE::FormID>{};
            g.lastGrass = {};

            auto* dh = RE::TESDataHandler::GetSingleton();
            int   placed = 0, missing = 0, skipped = 0;
            for (std::size_t i = 0; i < L.count; ++i) {
                const auto& it = L.items[i];
                auto        pos = Local(center, heading, it.x, it.y);
                if (it.role == Layouts::Role::kStone) {
                    float h = zOrigin + L.domeZ - L.lift;
                    land(pos.x, pos.y, h);
                    pos.z = h + it.z;  // standing stones stand on the ground outside the floor
                } else {
                    pos.z = zOrigin + it.z;
                }
                const RE::NiPoint3 angle{ 0.0f, 0.0f, heading + it.yaw * std::numbers::pi_v<float> / 180.0f };
                if (it.role == Layouts::Role::kChest) {
                    if (auto* chest = Ref(dh->LookupFormID(kChestRef, kPlugin))) {
                        DressChest(chest, L, false);
                        chest->MoveTo(dome.get());
                        chest->SetPosition(pos);
                        chest->SetAngle(angle);
                        chest->Disable();
                        chest->Enable(false);
                        auto* cc = chest->GetParentCell();
                        logger::info("Lair Storage moved in ({}): cell {:08X} at ({:.0f},{:.0f},{:.0f})", L.chestModel, cc ? cc->GetFormID() : 0, chest->GetPosition().x, chest->GetPosition().y, chest->GetPosition().z);
                        ++placed;
                    } else {
                        ++missing;
                    }
                    continue;
                }
                auto* base = LookupBase(it);
                if (!base) {
                    if (it.optional) {
                        logger::info("{}: optional {} ({} {:06X}) not loaded; skipped", L.id, it.editorID, it.plugin, it.id);
                        ++skipped;
                    } else {
                        logger::warn("{}: {} {:06X} ({}) not found; skipped", L.id, it.plugin, it.id, it.editorID);
                        ++missing;
                    }
                    continue;
                }
                auto ref = dome->PlaceObjectAtMe(base, false);
                if (!ref) {
                    ++missing;
                    continue;
                }
                ref->SetPosition(pos);
                ref->SetAngle(angle);
                if (it.scale != 1.0f) {
                    ref->SetScale(it.scale);
                }
                g.objects.push_back(ref->GetFormID());
                if (it.role == Layouts::Role::kBed) {
                    g.bedRef = ref->GetFormID();
                } else if (it.role == Layouts::Role::kCook) {
                    g.cookRef = ref->GetFormID();
                } else if (it.role == Layouts::Role::kShrine && s.verboseLog) {
                    logger::info("{}: shrine {} ({} {:06X}) placed", L.id, it.editorID, it.plugin, it.id);
                }
                ++placed;
            }
            logger::info("Summon {}: centre ({:.0f},{:.0f}) floor origin z {:.0f}, dome {:08X} rim z {:.0f} (edge {:.0f} above lowest ground, {} probes), heading {:.0f}, barrier {:.0f} hold {:.0f} clear {:.0f}; placed {} missing {} optional skipped {} flora {}",
                L.id, center.x, center.y, zOrigin, g.domeRef, g.center.z, exposed, probes, heading * 180.0f / std::numbers::pi_v<float>, g.radius, g.hold, g.clearRadius, placed, missing, skipped, g.flora.size());
            Notify(std::format("The {} rises before you.", L.name));
        }

        void RemovePlaced(const std::vector<RE::FormID>& a_objects)
        {
            for (const auto id : a_objects) {
                if (auto* ref = Ref(id)) {
                    ref->Disable();
                    ref->SetDelete(true);
                }
            }
        }

        void StowChest()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* chest = Ref(dh->LookupFormID(kChestRef, kPlugin));
            auto* marker = Ref(dh->LookupFormID(kHoldMarker, kPlugin));
            if (chest && marker) {
                chest->MoveTo(marker);
            }
        }

        void Dismiss(bool a_quiet = false)
        {
            const auto* def = Current();
            Ground::RestoreFlora(g.flora);
            if (Settings::Get().clearGrass) {
                Ground::CullGrass(g.center, g.clearRadius, true);
            }
            RemovePlaced(g.objects);
            StowChest();
            if (auto* dome = DomeRef()) {
                dome->Disable();
                dome->SetDelete(true);
            }
            logger::info("Dismiss {}: removed {} pieces, restored {} flora", def ? def->layout->id : "?", g.objects.size(), g.flora.size());
            const auto broken = g.brokenUntil;
            g = State{};
            g.brokenUntil = broken;
            g.lastToggle = clock::now();
            gp.dismissedAtHours = HoursNow();
            if (!a_quiet) {
                Notify(def ? std::format("The {} folds away. Lair Storage keeps your things.", def->layout->name) : "Your lair folds away.");
            }
        }

        void Toggle(std::int32_t a_idx)
        {
            const auto now = clock::now();
            if (now - g.lastToggle < 1s) {
                return;
            }
            g.lastToggle = now;
            if (g.active) {
                Dismiss();
            } else {
                Summon(a_idx);
            }
        }

        void ApplyBuff(const Def& a_def)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !a_def.buff) {
                return;
            }
            for (const auto& d : g_defs) {
                if (d.buff && player->HasSpell(d.buff)) {
                    player->RemoveSpell(d.buff);
                }
            }
            player->AddSpell(a_def.buff);
            gp.buffSpell = a_def.buff->GetFormID();
            gp.buffExpiresHours = HoursNow() + Settings::Get().buffDurationHours;
            logger::info("Blessing applied: {} ({:08X}) from the {}, has it {}, expires at {:.2f} h", a_def.layout->buffName, gp.buffSpell, a_def.layout->name,
                player->HasSpell(a_def.buff), gp.buffExpiresHours);
            Notify(std::format("{}: you wake rested in the {} ({:.0f} hours).", a_def.layout->buffName, a_def.layout->name, Settings::Get().buffDurationHours));
        }

        void CheckBuffExpiry()
        {
            if (!gp.buffSpell || HoursNow() < gp.buffExpiresHours) {
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(gp.buffSpell);
            if (player && spell && player->HasSpell(spell)) {
                player->RemoveSpell(spell);
                Notify(std::format("{} has faded.", spell->GetName()));
            }
            gp.buffSpell = 0;
        }

        void Upkeep(RE::PlayerCharacter* a_player)
        {
            auto& s = Settings::Get();
            const float now = HoursNow();
            const float hours = now - g.lastUpkeepHours;
            if (hours < 1.0f) {
                return;
            }
            const int whole = static_cast<int>(hours);
            g.lastUpkeepHours += static_cast<float>(whole);
            if (!s.upkeep || g.playerInside) {
                return;
            }
            auto*       av = a_player->AsActorValueOwner();
            const float maxM = av->GetPermanentActorValue(RE::ActorValue::kMagicka);
            const float floor = maxM * s.upkeepFloorPercent / 100.0f;
            const float cur = av->GetActorValue(RE::ActorValue::kMagicka);
            const float want = maxM * s.upkeepPercentPerHour / 100.0f * static_cast<float>(whole);
            const float take = std::min(want, std::max(0.0f, cur - floor));
            if (take > 0.0f) {
                av->DamageActorValue(RE::ActorValue::kMagicka, take);
                if (s.verboseLog) {
                    logger::info("Upkeep: {} game hour(s) away, -{:.1f} Magicka (floor {:.0f})", whole, take, floor);
                }
            }
        }

        void Collapse(RE::Actor* a_cause, RE::Actor* a_target)
        {
            const auto cd = Settings::Get().brokenCooldownSeconds;
            g.barrierUp = false;
            g.brokenUntil = clock::now() + std::chrono::milliseconds(static_cast<std::int64_t>(cd * 1000.0f));
            if (auto* dome = DomeRef()) {
                dome->Disable();
            }
            logger::info("Sanctuary Pact broken: {} hit {} from inside; cooldown {}s",
                a_cause ? a_cause->GetName() : "?", a_target ? a_target->GetName() : "?", cd);
            const auto secs = static_cast<int>(cd);
            Notify(std::format("Hearth Broken: violence from within shattered the ward ({}:{:02}).", secs / 60, secs % 60));
        }

        void Pushback(RE::PlayerCharacter* a_player)
        {
            const float hold = g.hold;
            int         pushed = 0;
            auto*       pl = RE::ProcessLists::GetSingleton();
            if (!pl) {
                return;
            }
            pl->ForEachHighActor([&](RE::Actor* a) {
                if (!a || a->IsInRagdollState() || !IsHostile(a, a_player)) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto pos = a->GetPosition();
                const float d = Dist2D(pos, g.center);
                if (d >= hold) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                float nx = 1.0f, ny = 0.0f;
                if (d > 1.0f) {
                    nx = (pos.x - g.center.x) / d;
                    ny = (pos.y - g.center.y) / d;
                }
                a->SetPosition(RE::NiPoint3{ g.center.x + nx * hold, g.center.y + ny * hold, pos.z }, true);
                ++pushed;
                return RE::BSContainer::ForEachResult::kContinue;
            });
            if (pushed && Settings::Get().verboseLog && clock::now() - g.lastPushLog > 2s) {
                g.lastPushLog = clock::now();
                logger::info("Barrier: held {} hostile(s) at {:.0f} units", pushed, hold);
            }
        }

        void Projectiles(RE::PlayerCharacter* a_player)
        {
            auto& s = Settings::Get();
            auto* tes = RE::TES::GetSingleton();
            auto* dome = DomeRef();
            if (!tes || !dome || (!s.projectileShield && !s.sanctuaryPact)) {
                return;
            }
            // Collect first, act after: killing a projectile can change the cell's reference set.
            std::vector<RE::NiPointer<RE::TESObjectREFR>> found;
            tes->ForEachReferenceInRange(dome, g.radius + 3000.0f, [&](RE::TESObjectREFR* ref) {
                if (ref) {
                    const auto t = static_cast<std::uint32_t>(ref->GetFormType());
                    if (t >= static_cast<std::uint32_t>(RE::FormType::ProjectileMissile) && t <= static_cast<std::uint32_t>(RE::FormType::ProjectileBarrier)) {
                        found.emplace_back(ref);
                    }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            for (auto& ref : found) {
                auto* proj = static_cast<RE::Projectile*>(ref.get());
                auto& rd = proj->GetProjectileRuntimeData();
                if (rd.flags.any(RE::Projectile::Flags::kDestroyed)) {
                    continue;
                }
                auto shooterRef = rd.shooter.get();
                auto* shooter = shooterRef ? shooterRef->As<RE::Actor>() : nullptr;
                if (!shooter) {
                    continue;
                }
                const float dProj = proj->GetPosition().GetDistance(g.center);
                const bool  shooterInside = Dist2D(shooter->GetPosition(), g.center) < g.radius;
                if (s.projectileShield && !shooterInside && dProj < g.radius && IsHostile(shooter, a_player)) {
                    proj->Kill();
                    if (s.verboseLog) {
                        logger::info("Barrier: stopped incoming projectile {:08X} from {}", proj->GetFormID(), shooter->GetName());
                    }
                } else if (s.sanctuaryPact && shooterInside && IsAlly(shooter, a_player) && dProj >= g.radius - 50.0f) {
                    const bool harmless = rd.spell && !rd.spell->IsHostile() && !rd.weaponSource && !rd.ammoSource;
                    if (!harmless) {
                        proj->Kill();
                        logger::info("Sanctuary Pact: outgoing projectile {:08X} from {} fizzled", proj->GetFormID(), shooter->GetName());
                        if (!g.pactWarned) {
                            g.pactWarned = true;
                            Notify("Sanctuary Pact: your attack fizzles at the ward.");
                        }
                    }
                }
            }
        }

        void CleanupLegacy()
        {
            if (!g_legacy) {
                return;
            }
            Ground::RestoreFlora(g_legacy->flora);
            Ground::CullGrass(g_legacy->center, g_legacy->clearRadius, true);
            if (auto* dome = Ref(g_legacy->domeRef)) {
                dome->Disable();
                dome->SetDelete(true);
            }
            logger::info("Cleaned up the old M0 test lair from this save (flora {})", g_legacy->flora.size());
            g_legacy.reset();
        }

        void Tick()
        {
            DrainQueue();
            CheckBuffExpiry();
            if (!g.active) {
                return;
            }
            auto& s = Settings::Get();
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            Upkeep(player);
            auto* ws = player->GetWorldspace();
            if (!ws || ws->GetFormID() != g.worldspace) {
                g.playerInside = false;
                return;
            }
            const auto now = clock::now();

            if (!g.barrierUp && now >= g.brokenUntil && !AnyHostileWithin(g.center, g.hold)) {
                g.barrierUp = true;
                g.pactWarned = false;
                if (auto* dome = DomeRef()) {
                    dome->Enable(false);
                }
                Notify("The hearth-ward rekindles.");
            }

            const float dPlayer = Dist2D(player->GetPosition(), g.center);
            const bool  inside = dPlayer < g.radius;
            if (s.instantWarmth && inside) {
                if (!g.playerInside) {
                    Warmth::Restore(true);
                    g.lastWarm = now;
                    Notify("Kindled Haven: warmth surrounds you.");
                } else if (now - g.lastWarm >= std::chrono::milliseconds(static_cast<std::int64_t>(s.warmthTopUpSeconds * 1000.0f))) {
                    Warmth::Restore(false);
                    g.lastWarm = now;
                }
            }
            g.playerInside = inside;

            if (s.clearGrass && dPlayer < 12000.0f && now - g.lastGrass >= 2s) {
                g.lastGrass = now;
                Ground::CullGrass(g.center, g.clearRadius, false);
            }

            if (g.barrierUp) {
                Pushback(player);
                Projectiles(player);
            }
        }

        struct PlayerUpdate
        {
            static void thunk(RE::PlayerCharacter* a_this, float a_delta)
            {
                func(a_this, a_delta);
                Tick();
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        struct Sinks :
            RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
            RE::BSTEventSink<RE::TESHitEvent>,
            RE::BSTEventSink<RE::TESSleepStartEvent>,
            RE::BSTEventSink<RE::TESSleepStopEvent>
        {
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
            {
                if (!a_event || !a_event->caster || a_event->caster.get() != RE::PlayerCharacter::GetSingleton()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (std::int32_t i = 0; i < static_cast<std::int32_t>(g_defs.size()); ++i) {
                    if (g_defs[i].effect && a_event->magicEffect == g_defs[i].effect->GetFormID()) {
                        QueueMain([i] { Toggle(i); });
                        break;
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            // 0.1.x queued this work to the next PlayerCharacter::Update, which doesn't run while you sleep:
            // start and stop were both evaluated after waking, so every sleep measured 0 hours. The clock and the
            // in-lair check are read here, when the event fires; only the spell change is queued.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent* a_event, RE::BSTEventSource<RE::TESSleepStartEvent>*) override
            {
                auto*       player = RE::PlayerCharacter::GetSingleton();
                const float now = HoursNow();
                const float dist = (g.active && player) ? Dist2D(player->GetPosition(), g.center) : -1.0f;
                auto*       bed = Ref(g.bedRef);
                const float bedDist = (bed && player) ? player->GetPosition().GetDistance(bed->GetPosition()) : -1.0f;
                gp.sleepInLair = g.active && player && dist >= 0.0f && dist < g.radius;
                gp.sleepStartHours = now;
                gp.sleepLair = gp.sleepInLair ? g.lair : -1;
                logger::info("Sleep start at {:.2f} h (event {:.2f}->{:.2f} days): lair {} active {}, {:.0f} units from centre (barrier {:.0f}), {:.0f} from the lair bed -> {}",
                    now, a_event ? a_event->startTime : 0.0f, a_event ? a_event->endTime : 0.0f, g.lair, g.active, dist, g.radius, bedDist,
                    gp.sleepInLair ? "counts for the blessing" : "outside any lair, no blessing");
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent* a_event, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
            {
                const bool  interrupted = a_event && a_event->interrupted;
                const float now = HoursNow();
                const float slept = now - gp.sleepStartHours;
                const float need = Settings::Get().sleepMinHours;
                logger::info("Sleep stop at {:.2f} h: slept {:.2f} h (need {:.1f}), interrupted {}, in lair {} ({})", now, slept, need, interrupted, gp.sleepInLair, gp.sleepLair);
                if (!gp.sleepInLair) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                gp.sleepInLair = false;
                const auto lair = gp.sleepLair;
                if (lair < 0 || lair >= static_cast<std::int32_t>(g_defs.size())) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (slept + 0.05f >= need) {
                    QueueMain([lair] { ApplyBuff(g_defs[lair]); });
                } else {
                    QueueMain([slept, need, lair] {
                        Notify(std::format("You slept {:.1f} hours. Sleep at least {:.0f} inside the {} for {}.", slept, need, g_defs[lair].layout->name, g_defs[lair].layout->buffName));
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                if (!a_event || !a_event->cause || !a_event->target || !Settings::Get().sanctuaryPact) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                RE::NiPointer<RE::TESObjectREFR> cause = a_event->cause;
                RE::NiPointer<RE::TESObjectREFR> target = a_event->target;
                QueueMain([cause, target] {
                    if (!g.active || !g.barrierUp) {
                        return;
                    }
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    auto* c = cause->As<RE::Actor>();
                    auto* t = target->As<RE::Actor>();
                    if (!c || !t || !IsAlly(c, player) || IsAlly(t, player)) {
                        return;
                    }
                    auto       tgt = t->GetActorRuntimeData().currentCombatTarget.get();
                    const bool hostileTarget = t->IsHostileToActor(player) || (tgt && IsAlly(tgt.get(), player));
                    if (hostileTarget && Dist2D(c->GetPosition(), g.center) < g.radius) {
                        Collapse(c, t);
                    }
                });
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // ---- co-save ----
        constexpr std::uint32_t kRecordLair = 'HWL1';
        constexpr std::uint32_t kRecordPersist = 'HWP1';
        constexpr std::uint32_t kRecordM0 = 'HWM0';
        constexpr std::uint32_t kVersion = 1;

        void WriteIds(SKSE::SerializationInterface* a_intfc, const std::vector<RE::FormID>& a_ids)
        {
            const auto n = static_cast<std::uint32_t>(a_ids.size());
            a_intfc->WriteRecordData(n);
            for (const auto id : a_ids) {
                a_intfc->WriteRecordData(id);
            }
        }
        std::vector<RE::FormID> ReadIds(SKSE::SerializationInterface* a_intfc)
        {
            std::vector<RE::FormID> out;
            std::uint32_t           n = 0;
            a_intfc->ReadRecordData(n);
            for (std::uint32_t i = 0; i < n && i < 100000; ++i) {
                RE::FormID id = 0, nid = 0;
                a_intfc->ReadRecordData(id);
                if (a_intfc->ResolveFormID(id, nid)) {
                    out.push_back(nid);
                }
            }
            return out;
        }
        RE::FormID ResolveId(SKSE::SerializationInterface* a_intfc, RE::FormID a_id)
        {
            RE::FormID nid = 0;
            return (a_id && a_intfc->ResolveFormID(a_id, nid)) ? nid : 0;
        }

        void OnSave(SKSE::SerializationInterface* a_intfc)
        {
            if (a_intfc->OpenRecord(kRecordLair, kVersion)) {
                const std::uint8_t active = g.active, up = g.barrierUp;
                const auto         now = clock::now();
                const float        cdLeft = g.brokenUntil > now ? std::chrono::duration<float>(g.brokenUntil - now).count() : 0.0f;
                a_intfc->WriteRecordData(active);
                a_intfc->WriteRecordData(up);
                a_intfc->WriteRecordData(g.lair);
                a_intfc->WriteRecordData(g.domeRef);
                a_intfc->WriteRecordData(g.worldspace);
                a_intfc->WriteRecordData(g.center);
                a_intfc->WriteRecordData(g.radius);
                a_intfc->WriteRecordData(g.hold);
                a_intfc->WriteRecordData(g.clearRadius);
                a_intfc->WriteRecordData(cdLeft);
                a_intfc->WriteRecordData(g.bedRef);
                a_intfc->WriteRecordData(g.cookRef);
                a_intfc->WriteRecordData(g.lastUpkeepHours);
                WriteIds(a_intfc, g.flora);
                WriteIds(a_intfc, g.objects);
            }
            if (a_intfc->OpenRecord(kRecordPersist, kVersion)) {
                a_intfc->WriteRecordData(gp.dismissedAtHours);
                a_intfc->WriteRecordData(gp.buffSpell);
                a_intfc->WriteRecordData(gp.buffExpiresHours);
            }
        }

        void OnLoad(SKSE::SerializationInterface* a_intfc)
        {
            std::uint32_t type, version, length;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type == kRecordLair && version == kVersion) {
                    std::uint8_t active = 0, up = 0;
                    float        cdLeft = 0;
                    State        s;
                    a_intfc->ReadRecordData(active);
                    a_intfc->ReadRecordData(up);
                    a_intfc->ReadRecordData(s.lair);
                    a_intfc->ReadRecordData(s.domeRef);
                    a_intfc->ReadRecordData(s.worldspace);
                    a_intfc->ReadRecordData(s.center);
                    a_intfc->ReadRecordData(s.radius);
                    a_intfc->ReadRecordData(s.hold);
                    a_intfc->ReadRecordData(s.clearRadius);
                    a_intfc->ReadRecordData(cdLeft);
                    a_intfc->ReadRecordData(s.bedRef);
                    a_intfc->ReadRecordData(s.cookRef);
                    a_intfc->ReadRecordData(s.lastUpkeepHours);
                    s.flora = ReadIds(a_intfc);
                    s.objects = ReadIds(a_intfc);
                    s.domeRef = ResolveId(a_intfc, s.domeRef);
                    s.worldspace = ResolveId(a_intfc, s.worldspace);
                    s.bedRef = ResolveId(a_intfc, s.bedRef);
                    s.cookRef = ResolveId(a_intfc, s.cookRef);
                    s.active = active && s.domeRef && s.lair >= 0 && s.lair < static_cast<std::int32_t>(g_defs.size());
                    s.barrierUp = up;
                    s.brokenUntil = clock::now() + std::chrono::milliseconds(static_cast<std::int64_t>(cdLeft * 1000.0f));
                    g = std::move(s);
                    logger::info("Co-save: lair {} active {} barrier {} dome {:08X} pieces {} flora {}", g.lair, g.active, g.barrierUp, g.domeRef, g.objects.size(), g.flora.size());
                } else if (type == kRecordPersist && version == kVersion) {
                    a_intfc->ReadRecordData(gp.dismissedAtHours);
                    a_intfc->ReadRecordData(gp.buffSpell);
                    a_intfc->ReadRecordData(gp.buffExpiresHours);
                    gp.buffSpell = ResolveId(a_intfc, gp.buffSpell);
                } else if (type == kRecordM0 && (version == 1 || version == 2)) {
                    // Older test builds: remember the test dome so it can be removed and its flora restored.
                    std::uint8_t active = 0, up = 0;
                    Legacy       l;
                    RE::FormID   ws = 0;
                    float        radius = 0, hold = 0, cd = 0;
                    a_intfc->ReadRecordData(active);
                    a_intfc->ReadRecordData(up);
                    a_intfc->ReadRecordData(l.domeRef);
                    a_intfc->ReadRecordData(ws);
                    a_intfc->ReadRecordData(l.center);
                    a_intfc->ReadRecordData(radius);
                    if (version == 2) {
                        a_intfc->ReadRecordData(hold);
                        a_intfc->ReadRecordData(l.clearRadius);
                    } else {
                        l.clearRadius = radius;
                    }
                    a_intfc->ReadRecordData(cd);
                    l.flora = ReadIds(a_intfc);
                    l.domeRef = ResolveId(a_intfc, l.domeRef);
                    if (active && l.domeRef) {
                        g_legacy = std::move(l);
                    }
                }
            }
        }

        void OnRevert(SKSE::SerializationInterface*)
        {
            g = State{};
            gp = Persist{};
            g_legacy.reset();
        }
    }

    bool Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (!dh) {
            return false;
        }
        g_m0Spell = dh->LookupForm<RE::SpellItem>(kM0Spell, kPlugin);
        g_defs.clear();
        for (const auto& L : Layouts::kLairs) {
            Def d;
            d.layout = &L;
            d.power = dh->LookupForm<RE::SpellItem>(L.power, kPlugin);
            d.effect = (d.power && !d.power->effects.empty() && d.power->effects[0]) ? d.power->effects[0]->baseEffect : nullptr;
            d.buff = dh->LookupForm<RE::SpellItem>(L.buff, kPlugin);
            d.dome = dh->LookupForm<RE::TESObjectSTAT>(L.dome, kPlugin);
            logger::info("Lair {}: power {} effect {} buff {} dome {} pieces {} (barrier {:.0f} units, clear {:.0f}, rim {:.0f} above the floor origin, lift {:.0f})",
                L.id, d.power != nullptr, d.effect != nullptr, d.buff != nullptr, d.dome != nullptr, L.count, L.rimRadius, L.clearRadius, L.domeZ, L.lift);
            g_defs.push_back(d);
        }
        if (std::ranges::any_of(g_defs, [](const Def& d) { return !d.power || !d.effect || !d.dome; })) {
            logger::error("{} not loaded or records missing; Hearthward disabled", kPlugin);
            return false;
        }
        SelfTest();
        Warmth::Detect();

        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESMagicEffectApplyEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESHitEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStartEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStopEvent>(Sinks::Get());

        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
        PlayerUpdate::func = vtbl.write_vfunc(0xAD, PlayerUpdate::thunk);
        logger::info("Installed: PlayerCharacter::Update hook; magic-effect, hit and sleep sinks");
        return true;
    }

    void OnGameReady()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return;
        }
        if (g_m0Spell && player->HasSpell(g_m0Spell)) {
            player->RemoveSpell(g_m0Spell);
            logger::info("Removed the retired M0 test power");
        }
        if (Settings::Get().giveTestPowers) {
            for (const auto& d : g_defs) {
                if (d.power && !player->HasSpell(d.power)) {
                    player->AddSpell(d.power);
                    logger::info("Test mode: gave {}", d.layout->name);
                }
            }
        }
        QueueMain([] {
            CleanupLegacy();
            // The chest's model swap lives in memory only: put the standing lair's chest model back after a load.
            if (const auto* def = Current(); def && g.active) {
                auto* dh = RE::TESDataHandler::GetSingleton();
                if (auto* chest = Ref(dh->LookupFormID(kChestRef, kPlugin))) {
                    DressChest(chest, *def->layout, true);
                    logger::info("Lair Storage model restored for the standing {}", def->layout->id);
                }
            }
        });
        g.lastGrass = {};
    }

    void InstallSerialization()
    {
        auto* s = SKSE::GetSerializationInterface();
        s->SetUniqueID('HWRD');
        s->SetSaveCallback(OnSave);
        s->SetLoadCallback(OnLoad);
        s->SetRevertCallback(OnRevert);
    }
}
