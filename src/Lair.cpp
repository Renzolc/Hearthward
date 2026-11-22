#include "Lair.h"
#include "Ground.h"
#include "Settings.h"
#include "Warmth.h"

namespace HW::Lair
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        constexpr std::string_view kPlugin = "Renzo-Hearthward.esp"sv;
        constexpr RE::FormID       kMGEF = 0x800;
        constexpr RE::FormID       kSPEL = 0x801;
        constexpr RE::FormID       kSTAT = 0x802;
        constexpr float            kDomeMeshRadius = 296.0f;  // ruse\necrosphere.nif bound

        RE::EffectSetting* g_effect{ nullptr };
        RE::SpellItem*     g_spell{ nullptr };
        RE::TESObjectSTAT* g_domeBase{ nullptr };

        struct State
        {
            bool                    active{ false };
            bool                    barrierUp{ false };
            RE::FormID              domeRef{ 0 };
            RE::FormID              worldspace{ 0 };
            RE::NiPoint3            center{};
            float                   radius{ 0.0f };       // dome
            float                   hold{ 0.0f };         // dome + hold-off
            float                   clearRadius{ 0.0f };  // footprint + margin
            std::vector<RE::FormID> flora;
            clock::time_point       brokenUntil{};
            bool                    playerInside{ false };
            bool                    pactWarned{ false };
            clock::time_point       lastWarm{};
            clock::time_point       lastGrass{};
            clock::time_point       lastPushLog{};
            clock::time_point       lastToggle{};
        };
        State g;

        // Event sinks and SKSE tasks can run off the main thread (0.0.1 log: Toggle ran on job threads,
        // so Disable and the D3D upload happened there). Everything that touches refs, 3D or the GPU
        // is queued here and run from PlayerCharacter::Update on the main thread.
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

        RE::TESObjectREFR* DomeRef()
        {
            return g.domeRef ? RE::TESForm::LookupByID<RE::TESObjectREFR>(g.domeRef) : nullptr;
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

        void Summon()
        {
            auto& s = Settings::Get();
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* cell = player ? player->GetParentCell() : nullptr;
            if (!player || !g_domeBase) {
                return;
            }
            if (!cell || cell->IsInteriorCell() || !player->GetWorldspace()) {
                Notify("Hearthward (M0): the test lair can only be raised outdoors.");
                return;
            }
            if (const auto now = clock::now(); now < g.brokenUntil) {
                const auto left = std::chrono::duration_cast<std::chrono::seconds>(g.brokenUntil - now).count();
                Notify(std::format("Hearth Broken: the ward will not answer for {}:{:02}.", left / 60, left % 60));
                return;
            }
            const auto& size = s.Size("Test");
            const float domeR = Settings::Units(size.domeRadiusMeters);
            const float holdR = Settings::Units(size.domeRadiusMeters + s.holdOutsideMeters);
            const float clearR = Settings::Units(size.footprintRadiusMeters + size.footprintMarginMeters);
            if (player->IsInCombat() || AnyHostileWithin(player->GetPosition(), holdR)) {
                Notify("Hearthward (M0): you can't raise a lair with enemies this close.");
                return;
            }
            auto dome = player->PlaceObjectAtMe(g_domeBase, true);
            if (!dome) {
                Notify("Hearthward (M0): failed to place the test dome.");
                return;
            }
            g.center = player->GetPosition();
            g.radius = domeR;
            g.hold = holdR;
            g.clearRadius = clearR;
            dome->SetPosition(g.center);
            dome->SetScale(g.radius / kDomeMeshRadius);
            g.domeRef = dome->GetFormID();
            g.worldspace = player->GetWorldspace()->GetFormID();
            g.active = true;
            g.barrierUp = true;
            g.playerInside = false;
            g.pactWarned = false;
            g.flora = s.clearFlora ? Ground::ClearFlora(dome.get(), g.clearRadius) : std::vector<RE::FormID>{};
            g.lastGrass = {};  // Tick culls the footprint grass on this same frame
            logger::info("Summon: dome {:08X} at ({:.0f},{:.0f},{:.0f}) dome {:.0f} hold {:.0f} clear {:.0f} ws {:08X}",
                g.domeRef, g.center.x, g.center.y, g.center.z, g.radius, g.hold, g.clearRadius, g.worldspace);
            Notify("Hearthward (M0): test lair raised.");
        }

        void Dismiss()
        {
            Ground::RestoreFlora(g.flora);
            if (Settings::Get().clearGrass) {
                Ground::CullGrass(g.center, g.clearRadius, true);
            }
            if (auto* dome = DomeRef()) {
                dome->Disable();
                dome->SetDelete(true);
            }
            const auto broken = g.brokenUntil;
            g = State{};
            g.brokenUntil = broken;
            g.lastToggle = clock::now();
            Notify("Hearthward (M0): test lair dismissed.");
        }

        void Toggle()
        {
            const auto now = clock::now();
            if (now - g.lastToggle < 1s) {
                return;
            }
            g.lastToggle = now;
            if (g.active) {
                Dismiss();
            } else {
                Summon();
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

        void Tick()
        {
            DrainQueue();
            if (!g.active) {
                return;
            }
            auto& s = Settings::Get();
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ws = player ? player->GetWorldspace() : nullptr;
            if (!ws || ws->GetFormID() != g.worldspace) {
                g.playerInside = false;
                return;
            }
            const auto now = clock::now();

            // Hearth Broken cooldown end: rekindle only when no hostile stands inside the hold ring.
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
                Ground::CullGrass(g.center, g.clearRadius, false);  // footprint only; also catches grass that streams in later
            }

            if (g.barrierUp) {
                Pushback(player);
                Projectiles(player);
            }
        }

        // ---- per-frame hook: PlayerCharacter::Update (vfunc 0xAD) ----
        struct PlayerUpdate
        {
            static void thunk(RE::PlayerCharacter* a_this, float a_delta)
            {
                func(a_this, a_delta);
                Tick();
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        // ---- events ----
        struct Sinks :
            RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
            RE::BSTEventSink<RE::TESHitEvent>
        {
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
            {
                if (a_event && g_effect && a_event->magicEffect == g_effect->GetFormID() &&
                    a_event->caster && a_event->caster.get() == RE::PlayerCharacter::GetSingleton()) {
                    QueueMain([] { Toggle(); });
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
                    // Killing blows arrive after death, so also accept "was fighting us" via the combat target.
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
        constexpr std::uint32_t kRecord = 'HWM0';
        constexpr std::uint32_t kVersion = 2;

        void OnSave(SKSE::SerializationInterface* a_intfc)
        {
            if (!a_intfc->OpenRecord(kRecord, kVersion)) {
                return;
            }
            const std::uint8_t active = g.active, up = g.barrierUp;
            const auto         now = clock::now();
            const float        cdLeft = g.brokenUntil > now ? std::chrono::duration<float>(g.brokenUntil - now).count() : 0.0f;
            const auto         n = static_cast<std::uint32_t>(g.flora.size());
            a_intfc->WriteRecordData(active);
            a_intfc->WriteRecordData(up);
            a_intfc->WriteRecordData(g.domeRef);
            a_intfc->WriteRecordData(g.worldspace);
            a_intfc->WriteRecordData(g.center);
            a_intfc->WriteRecordData(g.radius);
            a_intfc->WriteRecordData(g.hold);
            a_intfc->WriteRecordData(g.clearRadius);
            a_intfc->WriteRecordData(cdLeft);
            a_intfc->WriteRecordData(n);
            for (const auto id : g.flora) {
                a_intfc->WriteRecordData(id);
            }
        }

        void OnLoad(SKSE::SerializationInterface* a_intfc)
        {
            std::uint32_t type, version, length;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type != kRecord || version != kVersion) {
                    continue;
                }
                std::uint8_t active = 0, up = 0;
                float        cdLeft = 0;
                std::uint32_t n = 0;
                State s;
                a_intfc->ReadRecordData(active);
                a_intfc->ReadRecordData(up);
                a_intfc->ReadRecordData(s.domeRef);
                a_intfc->ReadRecordData(s.worldspace);
                a_intfc->ReadRecordData(s.center);
                a_intfc->ReadRecordData(s.radius);
                a_intfc->ReadRecordData(s.hold);
                a_intfc->ReadRecordData(s.clearRadius);
                a_intfc->ReadRecordData(cdLeft);
                a_intfc->ReadRecordData(n);
                for (std::uint32_t i = 0; i < n && i < 100000; ++i) {
                    RE::FormID id = 0, nid = 0;
                    a_intfc->ReadRecordData(id);
                    if (a_intfc->ResolveFormID(id, nid)) {
                        s.flora.push_back(nid);
                    }
                }
                RE::FormID nid = 0;
                s.domeRef = (s.domeRef && a_intfc->ResolveFormID(s.domeRef, nid)) ? nid : 0;
                s.worldspace = (s.worldspace && a_intfc->ResolveFormID(s.worldspace, nid)) ? nid : 0;
                s.active = active && s.domeRef;
                s.barrierUp = up;
                s.brokenUntil = clock::now() + std::chrono::milliseconds(static_cast<std::int64_t>(cdLeft * 1000.0f));
                g = std::move(s);
                logger::info("Co-save: active {} barrier {} dome {:08X} flora {} cooldown {:.0f}s", g.active, g.barrierUp, g.domeRef, g.flora.size(), cdLeft);
            }
        }

        void OnRevert(SKSE::SerializationInterface*)
        {
            g = State{};
        }
    }

    bool Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        g_effect = dh ? dh->LookupForm<RE::EffectSetting>(kMGEF, kPlugin) : nullptr;
        g_spell = dh ? dh->LookupForm<RE::SpellItem>(kSPEL, kPlugin) : nullptr;
        g_domeBase = dh ? dh->LookupForm<RE::TESObjectSTAT>(kSTAT, kPlugin) : nullptr;
        logger::info("Forms: MGEF {} SPEL {} STAT {}", g_effect != nullptr, g_spell != nullptr, g_domeBase != nullptr);
        if (!g_effect || !g_spell || !g_domeBase) {
            logger::error("{} not loaded or records missing; Hearthward M0 disabled", kPlugin);
            return false;
        }
        Warmth::Detect();

        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESMagicEffectApplyEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESHitEvent>(Sinks::Get());

        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
        PlayerUpdate::func = vtbl.write_vfunc(0xAD, PlayerUpdate::thunk);
        logger::info("Installed: PlayerCharacter::Update hook, magic-effect and hit sinks");
        return true;
    }

    void OnGameReady()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (Settings::Get().giveTestPower && g_spell && player && !player->HasSpell(g_spell)) {
            player->AddSpell(g_spell);
            logger::info("Gave the player the M0 test power");
        }
        g.lastGrass = {};  // re-cull grass on next tick after a load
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
