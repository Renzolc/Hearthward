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

#include "Arrange.h"
#include "Bundles.h"
#include "Lair.h"
#include "Settings.h"
#include "Sites.h"

#include <numbers>

// 0.27.0 camp-to-base, milestone 1: arrange mode (src/Arrange.h). Pieces are found through the placing modules
// (Bundles, Lair, Sites ForEachArrangeable) every half second; a piece seen for the first time stands at its layout
// spot, so that spot (owner, base form, layout x/y) is its key. A saved arrangement for the key is applied right
// away, so a rebuilt or re-pitched site gets its arrangement back. Only the player's moves are saved (HWA1); the
// registry of seen pieces is saved too, so a moved piece is not mistaken for a new one after a load.

namespace HW::Arrange
{
    namespace
    {
        using clock = std::chrono::steady_clock;
        constexpr float kPi = std::numbers::pi_v<float>;
        constexpr std::size_t kMaxOverrides = 4096;

        struct Reg  // a piece seen at its layout spot
        {
            std::uint32_t owner{ 0 };
            std::uint64_t key{ 0 };
            RE::NiPoint3  defPos{};  // layout spot (world)
            float         defYaw{ 0.0f };
            RE::NiPoint3  center{};  // the frame it was placed in
            float         heading{ 0.0f };
        };
        struct Ovr  // the player's arrangement of one spot, in the site's frame
        {
            float        dx{ 0.0f }, dy{ 0.0f }, dz{ 0.0f }, dyaw{ 0.0f };
            std::uint8_t floor{ 1 };  // set down on what is under it (snapped again after a rebuild)
            std::uint32_t owner{ 0 };
        };
        std::unordered_map<RE::FormID, Reg>    g_reg;
        std::unordered_map<std::uint64_t, Ovr> g_ovr;
        std::vector<std::pair<RE::FormID, clock::time_point>> g_snapQueue;  // re-applied pieces to set on the floor once their 3D is in
        clock::time_point                      g_scanAt{};

        struct Held
        {
            RE::FormID   ref{ 0 };
            RE::NiPoint3 fromPos{};
            RE::NiPoint3 fromAng{};
            float        dist{ 180.0f };
            float        yawOff{ 0.0f };  // piece yaw minus player heading
            float        raise{ 0.0f };   // above the floor under it
        };
        Held              g_held;
        std::atomic<bool> g_holding{ false };
        std::mutex        g_keyLock;
        std::vector<std::uint32_t> g_keys;  // key-down codes from the input sink, read on the main thread

        RE::TESObjectREFR* Ref(RE::FormID a_id)
        {
            auto* r = a_id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id) : nullptr;
            return r && !r->IsDeleted() ? r : nullptr;
        }
        void Notify(const std::string& a_text)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_text.c_str());
            logger::info("HUD: {}", a_text);
        }
        std::uint64_t Fnv(std::uint64_t h, std::uint64_t v)
        {
            for (int i = 0; i < 8; ++i) {
                h ^= (v >> (8 * i)) & 0xFF;
                h *= 1099511628211ull;
            }
            return h;
        }
        // world offset -> the frame's local x/y (inverse of Sites/Bundles/Lair Local())
        void ToLocal(float a_heading, float a_wx, float a_wy, float& a_x, float& a_y)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            a_x = a_wx * c - a_wy * s;
            a_y = a_wx * s + a_wy * c;
        }
        void ToWorld(float a_heading, float a_x, float a_y, float& a_wx, float& a_wy)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            a_wx = a_x * c + a_y * s;
            a_wy = -a_x * s + a_y * c;
        }
        std::uint64_t KeyOf(std::uint32_t a_owner, RE::FormID a_base, const RE::NiPoint3& a_center, float a_heading, const RE::NiPoint3& a_pos)
        {
            float lx = 0.0f, ly = 0.0f;
            ToLocal(a_heading, a_pos.x - a_center.x, a_pos.y - a_center.y, lx, ly);
            std::uint64_t h = 14695981039346656037ull;
            h = Fnv(h, a_owner);
            h = Fnv(h, a_base);
            h = Fnv(h, static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(lx / 8.0f))));
            h = Fnv(h, static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(ly / 8.0f))));
            return h ? h : 1;
        }

        // Havok ray straight down, skipping the piece itself (as the 0.26.0 snap pass does)
        bool RayDown(RE::TESObjectREFR* a_skip, RE::TESObjectCELL* a_cell, const RE::NiPoint3& a_from, float a_len, float& a_hitZ)
        {
            auto* world = a_cell ? a_cell->GetbhkWorld() : nullptr;
            if (!world) {
                return false;
            }
            const float  sc = RE::bhkWorld::GetWorldScale();
            RE::NiPoint3 from = a_from;
            for (int tries = 0; tries < 6; ++tries) {
                RE::bhkPickData pick;
                pick.rayInput.from = RE::hkVector4(from.x * sc, from.y * sc, from.z * sc, 0.0f);
                pick.rayInput.to = RE::hkVector4(from.x * sc, from.y * sc, (a_from.z - a_len) * sc, 0.0f);
                pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
                {
                    RE::BSReadLockGuard lock(world->worldLock);
                    world->PickObject(pick);
                }
                if (!pick.rayOutput.HasHit()) {
                    return false;
                }
                const float z = from.z - (from.z - (a_from.z - a_len)) * pick.rayOutput.hitFraction;
                auto*       hitRef = pick.rayOutput.rootCollidable ? RE::TESHavokUtilities::FindCollidableRef(*pick.rayOutput.rootCollidable) : nullptr;
                if (!a_skip || hitRef != a_skip) {
                    a_hitZ = z;
                    return true;
                }
                from.z = z - 1.0f;
            }
            return false;
        }
        float BottomOffset(RE::TESObjectREFR* a_ref)  // origin minus the bottom of the piece
        {
            auto* base = a_ref->GetBaseObject();
            auto* bo = base ? base->As<RE::TESBoundObject>() : nullptr;
            return bo ? -static_cast<float>(bo->boundData.boundMin.z) * a_ref->GetScale() : 0.0f;
        }
        // the floor under (x, y) near z: what a piece set down there stands on
        float FloorAt(RE::TESObjectREFR* a_ref, float a_x, float a_y, float a_nearZ)
        {
            float z = a_nearZ;
            auto* cell = a_ref->GetParentCell();
            if (!cell) {
                if (auto* p = RE::PlayerCharacter::GetSingleton()) {
                    cell = p->GetParentCell();
                }
            }
            // start a little above where the piece stands: high enough for a step or a dais, low enough to stay
            // under a tent roof or a table top above it
            if (RayDown(a_ref, cell, RE::NiPoint3{ a_x, a_y, a_nearZ + 48.0f }, 900.0f, z)) {
                return z;
            }
            if (cell && !cell->IsInteriorCell()) {
                if (auto* tes = RE::TES::GetSingleton()) {
                    float h = 0.0f;
                    if (tes->GetLandHeight(RE::NiPoint3{ a_x, a_y, a_nearZ + 1500.0f }, h) && std::abs(h - a_nearZ) < 2500.0f) {
                        return h;
                    }
                }
            }
            return a_nearZ;
        }

        void Apply(RE::TESObjectREFR* a_ref, const Reg& a_r, const Ovr& a_o)
        {
            float wx = 0.0f, wy = 0.0f;
            ToWorld(a_r.heading, a_o.dx, a_o.dy, wx, wy);
            const RE::NiPoint3 pos{ a_r.defPos.x + wx, a_r.defPos.y + wy, a_r.defPos.z + a_o.dz };
            a_ref->SetPosition(pos);
            auto ang = a_ref->GetAngle();
            ang.z = a_r.defYaw + a_o.dyaw;
            a_ref->SetAngle(ang);
            if (a_o.floor) {
                g_snapQueue.emplace_back(a_ref->GetFormID(), clock::now() + 10s);
            }
        }

        // one piece offered by a module
        void Offer(RE::FormID a_id, std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading)
        {
            if (g_reg.contains(a_id) || a_id == g_held.ref) {
                return;
            }
            auto* r = Ref(a_id);
            auto* base = r ? r->GetBaseObject() : nullptr;
            if (!r || !base) {
                return;
            }
            Reg reg;
            reg.owner = a_owner;
            reg.defPos = r->GetPosition();
            reg.defYaw = r->GetAngle().z;
            reg.center = a_center;
            reg.heading = a_heading;
            reg.key = KeyOf(a_owner, base->GetFormID(), a_center, a_heading, reg.defPos);
            g_reg[a_id] = reg;
            if (const auto it = g_ovr.find(reg.key); it != g_ovr.end()) {
                Apply(r, reg, it->second);
                logger::info("Arrange: {:08X} ({}) put where you arranged it", a_id, base->GetName());
            }
        }
        void Scan()
        {
            const Visit v = [](RE::FormID a_id, std::uint32_t a_owner, const RE::NiPoint3& a_c, float a_h) { Offer(a_id, a_owner, a_c, a_h); };
            Bundles::ForEachArrangeable(v);
            Lair::ForEachArrangeable(v);
            Sites::ForEachArrangeable(v);
            std::erase_if(g_reg, [](const auto& a_kv) { return a_kv.first != g_held.ref && !Ref(a_kv.first); });  // packed up or rebuilt
        }

        void SnapQueue()
        {
            const auto now = clock::now();
            std::erase_if(g_snapQueue, [&](const auto& a_e) {
                auto* r = Ref(a_e.first);
                if (!r || now > a_e.second) {
                    return true;
                }
                if (!r->Is3DLoaded()) {
                    return false;  // wait for its 3D
                }
                auto        p = r->GetPosition();
                const float floor = FloorAt(r, p.x, p.y, p.z - BottomOffset(r));
                p.z = floor + BottomOffset(r);
                r->SetPosition(p);
                return true;
            });
        }

        // ---- holding ----
        RE::TESObjectREFR* LookedAt()
        {
            auto* pick = RE::CrosshairPickData::GetSingleton();
            if (!pick) {
                return nullptr;
            }
            auto p = pick->GetActiveTarget().get();
            return p ? p.get() : nullptr;
        }
        void Follow(RE::PlayerCharacter* a_player, bool a_final)
        {
            auto* r = Ref(g_held.ref);
            if (!r) {
                g_held = {};
                g_holding = false;
                return;
            }
            const float h = a_player->GetAngleZ();
            const auto  pp = a_player->GetPosition();
            const float x = pp.x + std::sin(h) * g_held.dist, y = pp.y + std::cos(h) * g_held.dist;
            const float floor = FloorAt(r, x, y, pp.z);
            const RE::NiPoint3 pos{ x, y, floor + BottomOffset(r) + g_held.raise };
            r->SetPosition(pos);
            auto ang = r->GetAngle();
            ang.z = h + g_held.yawOff;
            r->SetAngle(ang);
            (void)a_final;
        }
        void PickUp(RE::PlayerCharacter* a_player)
        {
            auto* r = LookedAt();
            if (!r) {
                return;  // the key is free for anything else when you look at nothing
            }
            Scan();
            const auto it = g_reg.find(r->GetFormID());
            if (it == g_reg.end()) {
                return;  // not one of Hearthward's pieces: leave the key alone
            }
            if (r->IsDisabled()) {
                return;
            }
            g_held = {};
            g_held.ref = r->GetFormID();
            g_held.fromPos = r->GetPosition();
            g_held.fromAng = r->GetAngle();
            const auto pp = a_player->GetPosition();
            g_held.dist = std::clamp(std::hypot(pp.x - g_held.fromPos.x, pp.y - g_held.fromPos.y), 90.0f, 600.0f);
            g_held.yawOff = g_held.fromAng.z - a_player->GetAngleZ();
            const float floor = FloorAt(r, g_held.fromPos.x, g_held.fromPos.y, g_held.fromPos.z - BottomOffset(r));
            g_held.raise = std::max(0.0f, g_held.fromPos.z - (floor + BottomOffset(r)));
            if (g_held.raise < 6.0f) {
                g_held.raise = 0.0f;
            }
            if (r->Get3D()) {
                r->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);  // it must not fall or tumble while it follows you (bLockObjects keyframes pieces too)
            }
            g_holding = true;
            auto* base = r->GetBaseObject();
            Notify(std::format("Arranging the {}. {}", base && *base->GetName() ? base->GetName() : "piece", HelpText()));
        }
        void SetDown(bool a_restore)
        {
            auto* r = Ref(g_held.ref);
            const auto it = g_reg.find(g_held.ref);
            if (r && a_restore) {
                r->SetPosition(g_held.fromPos);
                r->SetAngle(g_held.fromAng);
                Notify("Put back where it was.");
            } else if (r && it != g_reg.end()) {
                const auto& reg = it->second;
                auto        pos = r->GetPosition();
                const float maxDist = Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter;
                if (std::hypot(pos.x - reg.center.x, pos.y - reg.center.y) > maxDist) {
                    Notify(std::format("Too far from its site (more than {:.0f} m); move it closer.", Settings::Get().arrangeMaxMeters));
                    return;  // keep holding
                }
                Ovr o;
                o.owner = reg.owner;
                ToLocal(reg.heading, pos.x - reg.defPos.x, pos.y - reg.defPos.y, o.dx, o.dy);
                o.dz = pos.z - reg.defPos.z;
                o.dyaw = r->GetAngle().z - reg.defYaw;
                o.floor = g_held.raise < 1.0f ? 1 : 0;
                if (std::abs(o.dx) < 2.0f && std::abs(o.dy) < 2.0f && std::abs(o.dz) < 2.0f && std::abs(std::remainder(o.dyaw, 2.0f * kPi)) < 0.01f) {
                    g_ovr.erase(reg.key);  // set down on its own spot: no arrangement
                } else if (g_ovr.size() < kMaxOverrides || g_ovr.contains(reg.key)) {
                    g_ovr[reg.key] = o;
                } else {
                    Notify("Too many arranged pieces are saved already; put some back with the reset key first.");
                }
                logger::info("Arrange: {:08X} set down {:.0f},{:.0f},{:.0f} (layout +{:.0f},{:.0f},{:.0f}, turn {:.0f} deg){}", g_held.ref, pos.x, pos.y, pos.z, o.dx,
                    o.dy, o.dz, o.dyaw * 180.0f / kPi, o.floor ? " on the floor" : "");
                Notify("Set down.");
            }
            g_held = {};
            g_holding = false;
        }
        void ResetHeld()
        {
            auto*      r = Ref(g_held.ref);
            const auto it = g_reg.find(g_held.ref);
            if (r && it != g_reg.end()) {
                g_ovr.erase(it->second.key);
                r->SetPosition(it->second.defPos);
                auto ang = r->GetAngle();
                ang.z = it->second.defYaw;
                r->SetAngle(ang);
                Notify("Back on its own spot.");
            }
            g_held = {};
            g_holding = false;
        }
        bool InputBlocked()
        {
            auto* ui = RE::UI::GetSingleton();
            return !ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME) || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) ||
                   ui->IsMenuOpen(RE::MessageBoxMenu::MENU_NAME);
        }

        class InputSink : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            static InputSink* Get()
            {
                static InputSink s;
                return &s;
            }
            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_ev || !Settings::Get().arrange || InputBlocked()) {  // typing in the console or a menu never arranges
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (auto* e = *a_ev; e; e = e->next) {
                    if (e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton || e->GetDevice() != RE::INPUT_DEVICE::kKeyboard) {
                        continue;
                    }
                    auto* b = e->AsButtonEvent();
                    if (!b || !b->IsDown()) {
                        continue;
                    }
                    const auto code = b->GetIDCode();
                    const auto& st = Settings::Get();
                    const bool  ours = code == static_cast<std::uint32_t>(st.arrangeKey) ||
                                      (g_holding && (code == static_cast<std::uint32_t>(st.arrangeTurnLeft) || code == static_cast<std::uint32_t>(st.arrangeTurnRight) ||
                                                        code == static_cast<std::uint32_t>(st.arrangeRaise) || code == static_cast<std::uint32_t>(st.arrangeLower) ||
                                                        code == static_cast<std::uint32_t>(st.arrangeNearer) || code == static_cast<std::uint32_t>(st.arrangeFarther) ||
                                                        code == static_cast<std::uint32_t>(st.arrangeCancel) || code == static_cast<std::uint32_t>(st.arrangeReset)));
                    if (ours) {
                        std::scoped_lock l(g_keyLock);
                        g_keys.push_back(code);
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        void HandleKey(RE::PlayerCharacter* a_player, std::uint32_t a_code)
        {
            const auto& st = Settings::Get();
            const auto  is = [&](int a_k) { return a_k > 0 && a_code == static_cast<std::uint32_t>(a_k); };
            if (!g_holding) {
                if (is(st.arrangeKey)) {
                    PickUp(a_player);
                }
                return;
            }
            const float step = st.arrangeTurnStep * kPi / 180.0f;
            if (is(st.arrangeKey)) {
                SetDown(false);
            } else if (is(st.arrangeCancel)) {
                SetDown(true);
            } else if (is(st.arrangeReset)) {
                ResetHeld();
            } else if (is(st.arrangeTurnLeft)) {
                g_held.yawOff -= step;
            } else if (is(st.arrangeTurnRight)) {
                g_held.yawOff += step;
            } else if (is(st.arrangeRaise)) {
                g_held.raise = std::min(g_held.raise + 6.0f, 400.0f);
            } else if (is(st.arrangeLower)) {
                g_held.raise = std::max(g_held.raise - 6.0f, 0.0f);
            } else if (is(st.arrangeNearer)) {
                g_held.dist = std::max(g_held.dist - 20.0f, 60.0f);
            } else if (is(st.arrangeFarther)) {
                g_held.dist = std::min(g_held.dist + 20.0f, 800.0f);
            }
        }
    }

    std::uint32_t OwnerId(char a_kind, std::string_view a_key)
    {
        std::uint32_t h = 2166136261u;
        auto          mix = [&](unsigned char c) {
            h ^= c;
            h *= 16777619u;
        };
        mix(static_cast<unsigned char>(a_kind));
        mix(':');
        for (const char c : a_key) {
            mix(static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return h ? h : 1;
    }

    void Install()
    {
        if (auto* dev = RE::BSInputDeviceManager::GetSingleton()) {
            dev->AddEventSink<RE::InputEvent*>(InputSink::Get());
            logger::info("Arrange: input sink installed (key {:02X})", Settings::Get().arrangeKey);
        }
    }

    void Tick(RE::PlayerCharacter* a_player)
    {
        if (!a_player) {
            return;
        }
        std::vector<std::uint32_t> keys;
        {
            std::scoped_lock l(g_keyLock);
            keys.swap(g_keys);
        }
        const bool blocked = InputBlocked();
        if (!Settings::Get().arrange) {
            if (g_holding) {
                SetDown(true);
            }
            return;
        }
        if (!blocked) {
            for (const auto k : keys) {
                HandleKey(a_player, k);
            }
        }
        const auto now = clock::now();
        if (now >= g_scanAt) {
            g_scanAt = now + 500ms;
            Scan();
        }
        if (!g_snapQueue.empty()) {
            SnapQueue();
        }
        if (g_holding && !blocked) {
            if (a_player->IsInCombat() || a_player->IsDead()) {
                SetDown(true);
                return;
            }
            Follow(a_player, false);
        }
    }

    bool IsArranged(RE::FormID a_ref)
    {
        if (a_ref == g_held.ref && g_holding) {
            return true;
        }
        const auto it = g_reg.find(a_ref);
        return it != g_reg.end() && g_ovr.contains(it->second.key);
    }
    bool Holding() { return g_holding; }

    std::int32_t CountWithin(const RE::NiPoint3& a_center, float a_radius)
    {
        std::int32_t n = 0;
        for (const auto& [id, r] : g_reg) {
            if (g_ovr.contains(r.key) && std::hypot(r.center.x - a_center.x, r.center.y - a_center.y) <= a_radius) {
                ++n;
            }
        }
        return n;
    }
    std::int32_t ResetWithin(const RE::NiPoint3& a_center, float a_radius)
    {
        std::int32_t n = 0;
        for (const auto& [id, r] : g_reg) {
            if (!g_ovr.contains(r.key) || std::hypot(r.center.x - a_center.x, r.center.y - a_center.y) > a_radius) {
                continue;
            }
            g_ovr.erase(r.key);
            if (auto* ref = Ref(id)) {
                ref->SetPosition(r.defPos);
                auto ang = ref->GetAngle();
                ang.z = r.defYaw;
                ref->SetAngle(ang);
            }
            ++n;
        }
        logger::info("Arrange: {} piece(s) put back on their layout spots", n);
        return n;
    }

    std::string HelpText()
    {
        const auto& st = Settings::Get();
        auto        k = [](int a_code) -> std::string {
            switch (a_code) {
            case 0x22: return "G";
            case 0x1A: return "[";
            case 0x1B: return "]";
            case 0xC9: return "PgUp";
            case 0xD1: return "PgDn";
            case 0xC7: return "Home";
            case 0xCF: return "End";
            case 0x0E: return "Backspace";
            case 0xD3: return "Del";
            default: return std::format("key {:02X}", a_code);
            }
        };
        return std::format("{}: set down. {} {}: turn. {} {}: height. {} {}: distance. {}: cancel. {}: own spot.", k(st.arrangeKey), k(st.arrangeTurnLeft),
            k(st.arrangeTurnRight), k(st.arrangeRaise), k(st.arrangeLower), k(st.arrangeNearer), k(st.arrangeFarther), k(st.arrangeCancel), k(st.arrangeReset));
    }

    // ---- co-save HWA1 v1: overrides, then the registry ----
    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (g_holding) {  // a save while holding keeps the piece where it was picked up
            if (auto* r = Ref(g_held.ref)) {
                r->SetPosition(g_held.fromPos);
                r->SetAngle(g_held.fromAng);
            }
            g_held = {};
            g_holding = false;
        }
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        const auto n = static_cast<std::uint32_t>(g_ovr.size());
        a_intfc->WriteRecordData(n);
        for (const auto& [key, o] : g_ovr) {
            a_intfc->WriteRecordData(key);
            a_intfc->WriteRecordData(o.owner);
            a_intfc->WriteRecordData(o.dx), a_intfc->WriteRecordData(o.dy), a_intfc->WriteRecordData(o.dz), a_intfc->WriteRecordData(o.dyaw);
            a_intfc->WriteRecordData(o.floor);
        }
        std::vector<std::pair<RE::FormID, Reg>> live;
        for (const auto& kv : g_reg) {
            if (Ref(kv.first)) {
                live.push_back(kv);
            }
        }
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(live.size()));
        for (const auto& [id, r] : live) {
            a_intfc->WriteRecordData(id);
            a_intfc->WriteRecordData(r.owner);
            a_intfc->WriteRecordData(r.key);
            a_intfc->WriteRecordData(r.defPos);
            a_intfc->WriteRecordData(r.defYaw);
            a_intfc->WriteRecordData(r.center);
            a_intfc->WriteRecordData(r.heading);
        }
        logger::info("Co-save: HWA1 v{}: {} arranged spot(s), {} known piece(s)", kVersion, n, live.size());
    }
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type != kRecord) {
            return false;
        }
        if (a_version != kVersion) {
            logger::warn("Co-save: HWA1 version {} not understood; arrangements skipped", a_version);
            return true;
        }
        g_ovr.clear();
        g_reg.clear();
        std::uint32_t n = 0;
        a_intfc->ReadRecordData(n);
        for (std::uint32_t i = 0; i < n && i < kMaxOverrides * 2; ++i) {
            std::uint64_t key = 0;
            Ovr           o;
            a_intfc->ReadRecordData(key);
            a_intfc->ReadRecordData(o.owner);
            a_intfc->ReadRecordData(o.dx), a_intfc->ReadRecordData(o.dy), a_intfc->ReadRecordData(o.dz), a_intfc->ReadRecordData(o.dyaw);
            a_intfc->ReadRecordData(o.floor);
            if (std::isfinite(o.dx) && std::isfinite(o.dy) && std::isfinite(o.dz) && std::isfinite(o.dyaw)) {
                g_ovr[key] = o;
            }
        }
        std::uint32_t m = 0;
        a_intfc->ReadRecordData(m);
        std::uint32_t kept = 0;
        for (std::uint32_t i = 0; i < m && i < 65536; ++i) {
            RE::FormID id = 0;
            Reg        r;
            a_intfc->ReadRecordData(id);
            a_intfc->ReadRecordData(r.owner);
            a_intfc->ReadRecordData(r.key);
            a_intfc->ReadRecordData(r.defPos);
            a_intfc->ReadRecordData(r.defYaw);
            a_intfc->ReadRecordData(r.center);
            a_intfc->ReadRecordData(r.heading);
            RE::FormID now = 0;
            if (a_intfc->ResolveFormID(id, now) && now) {
                g_reg[now] = r;
                ++kept;
            }
        }
        logger::info("Co-save: HWA1 v{}: {} arranged spot(s), {} of {} known piece(s)", a_version, g_ovr.size(), kept, m);
        return true;
    }
    void Revert()
    {
        g_ovr.clear();
        g_reg.clear();
        g_snapQueue.clear();
        g_held = {};
        g_holding = false;
        std::scoped_lock l(g_keyLock);
        g_keys.clear();
    }
}
