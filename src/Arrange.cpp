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

#include "Arrange.h"
#include "ThreeTotems.h"
#include "FreeCraftMath.h"  // 0.53.17 (BuildKits.inl SyncFreeSlots)
#include "WardFx.h"
#include "WardMath.h"
#include "WellMath.h"
#include "TotemSlotMath.h"  // 0.53.0
#include "RingSlotMath.h"   // 0.53.3
#include "PlaceId.h"
#include "KeyMap.h"
#include "Sounds.h"
#include "Catalog.h"
#include "CampWell.h"
#include "Bundles.h"
#include "Lair.h"
#include "Settings.h"
#include "PlacementMath.h"
#include "LivePlace.h"
#include "Sites.h"
#include "DayNight.h"
#include "Warmth.h"
#include "FoundationMath.h"
#include "Ground.h"
#include "terrain/TerrainTool.h"  // SkyBuild terrain port (GPL-3.0-or-later): the plinth's stair sides are mowed
#include "BorrowLedger.h"
#include "Quota.h"
#include "BenchGuardMath.h"
#include "Shrines.h"
#include "Missives.h"
#include <random>
#include <filesystem>

#include <cstring>
#include <map>
#include <set>
#include <unordered_set>
#include <tuple>
#include <numbers>
#include <thread>
#include <unordered_map>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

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
            float        tx{ 0.0f }, ty{ 0.0f };  // 0.32.0: its lean (co-save v4)
            std::uint8_t tilted{ 0 };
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
        // ---- 0.28.0: built pieces ----
        struct Spot  // where a built piece stood, in its owner's frame
        {
            std::uint32_t owner{ 0 };
            float         x{ 0.0f }, y{ 0.0f }, z{ 0.0f }, yaw{ 0.0f };
            std::uint8_t  floor{ 1 };
        };
        struct Stashed
        {
            std::uint16_t piece{ 0 };  // Catalog::kPieces index, or kFormPiece (0.29.0: a style piece, see form)
            std::uint8_t  hasSpot{ 0 };
            Spot          spot{};
            RE::FormID    form{ 0 };   // kFormPiece: its base form
        };
        struct Free  // a built piece standing in the world
        {
            std::uint16_t piece{ 0 };
            std::uint8_t  placed{ 0 };  // set down at least once (a fresh one cancelled goes back into the stash)
            Spot          spot{};
            RE::FormID    form{ 0 };
            std::array<RE::FormID, 2> extras{};  // 0.29.0: its light and flame refs
        };
        struct Frame
        {
            RE::NiPoint3      center{};
            float             heading{ 0.0f };
            clock::time_point seen{};
        };
        constexpr std::size_t                     kMaxStash = 2048;
        std::vector<Stashed>                      g_stash;
        std::unordered_map<RE::FormID, Free>      g_free;
        std::unordered_map<std::uint32_t, Frame>  g_frames;  // owners seen by the scan (not saved)
        std::array<RE::FormID, 7>                 g_benches{};
        std::vector<std::uint16_t>                g_kitPending;  // 0.33.0: built at the workbench, held one after another (in the stash meanwhile)
        DebugCamp                                 g_debug;  // 0.32.2: debug menu, per save (HWD1)  // Hearthward.esp bench bases (0x870-0x876)
        std::unordered_map<std::uint32_t, float>  g_reach;    // 0.30.0: owners whose pieces may stand farther out (not saved)
        Change                                    g_change;   // 0.30.0

        float ReachOf(std::uint32_t a_owner, float a_default)
        {
            const auto it = g_reach.find(a_owner);
            return it != g_reach.end() ? std::max(a_default, it->second) : a_default;
        }
        void Changed(RE::TESObjectREFR* a_ref, const RE::NiPoint3* a_at = nullptr)
        {
            if (!a_ref) {
                return;
            }
            float size = 0.0f;
            if (auto* bo = a_ref->GetBaseObject() ? a_ref->GetBaseObject()->As<RE::TESBoundObject>() : nullptr) {
                const auto& bd = bo->boundData;
                size = static_cast<float>(std::max(bd.boundMax.x - bd.boundMin.x, bd.boundMax.y - bd.boundMin.y)) * a_ref->GetScale();
            }
            ++g_change.serial;
            g_change.pos = a_ref->GetPosition();
            g_change.from = a_at ? *a_at : g_change.pos;
            g_change.size = size;
            g_change.ref = a_ref->GetFormID();
        }

        bool IsCat(std::uint16_t a_piece) { return a_piece < Catalog::kPieces.size(); }
        float FoundFloorFor(RE::TESObjectREFR* a_ref, float a_x, float a_y, float a_groundZ);  // Foundation.inl
        void  SettleForget(RE::FormID a_id);                                                    // Settle.inl
        void  PinStatic(RE::TESObjectREFR* a_r);                                                // Settle.inl
        // 0.53.3 (Renzo, 3:56 PM: "blood chalice should go on a stand"): the camp's blood chalice stands on Skyrim.esm RuinsAltar (the stone
        // altar the Night Roost already sets it on) at 0.6: the altar's mesh is -50..41 (OBND), so at 0.6 it is 30 below its origin to 24.6
        // above it, 54.6 tall. The altar is the chalice's extra (placed, moved, turned and taken down with it; an older camp's chalice gets
        // it on the next scan) and the chalice's support level is 54.6 under its own bottom (KnownMeshZ), so every placer (a build, a
        // re-seat, the move key) stands the chalice's foot exactly on the altar's top and the altar's foot on the ground.
        constexpr std::uint32_t kChaliceStand = 0x0289DA;
        constexpr float         kStandScale = 0.6f, kStandTop = 41.0f * kStandScale, kStandBottom = 50.0f * kStandScale, kChaliceLift = kStandTop + kStandBottom;
        bool IsChaliceBase(const RE::TESForm* a_base)
        {
            static RE::FormID chalice = 0;
            if (!chalice) {
                if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                    chalice = ::HW::Integrations::LookupFormID(dh, 0xE15, "Hearthward.esp");
                }
            }
            return chalice && a_base && a_base->GetFormID() == chalice;
        }
        bool IsChaliceStand(const Catalog::Extra& a_e) { return a_e.id == kChaliceStand; }
        // ---- 0.29.0: a light piece's light and flame ----
        void RemoveExtras(Free& a_f)
        {
            for (auto& e : a_f.extras) {
                if (auto* r = e ? RE::TESForm::LookupByID<RE::TESObjectREFR>(e) : nullptr) {
                    r->Disable();
                    r->SetDelete(true);
                }
                e = 0;
            }
        }
        // 0.37.1: the standing brazier (WhiteRun's WRBrazier01) stands 80 below its origin to 41 above it. A mod in the load order
        // can rewrite the record's OBND (Renzo's showed a buried bowl with its flame several feet up: the record said 0..121 while
        // the mesh is still -80..41). A piece whose mesh we know takes its bottom and top from the vanilla mesh, not from the
        // record. tests/test_preset_overlap.py and hw_model_bounds.json agree with these numbers.
        bool KnownMeshZ(RE::TESForm* a_base, float& a_minZ, float& a_maxZ)
        {
            // 0.50.0: a camp shrine (a Divine's or a Wintersun shrine activator) stands where the lair's centre shrine does: its origin
            // kDeities z above the ground (a Divine's on its pedestal's foot: the shrine mesh starts at the pedestal's top, 55), whatever
            // its record's bound says (Molag Bal's altar: -198)
            if (float sc = 1.0f, z = 0.0f; [&] { bool ped = false; return Shrines::ShrineGeom(a_base, sc, z, ped); }()) {
                auto* bo = a_base->As<RE::TESBoundObject>();
                a_minZ = -z / std::max(sc, 0.01f);
                a_maxZ = bo ? std::max(static_cast<float>(bo->boundData.boundMax.z), a_minZ + 1.0f) : a_minZ + 1.0f;
                return true;
            }
            if (IsChaliceBase(a_base)) {  // 0.53.3: on its stand (the chalice mesh is 0..22: DLC01ChaliceBlood.nif, HW_BloodChalice's OBND)
                a_minZ = -kChaliceLift;
                a_maxZ = 22.0f;
                return true;
            }
            if (a_base && a_base->GetFormID() == 0x08278D) {
                a_minZ = -80.0f;
                a_maxZ = 41.0f;
                return true;
            }
            // 0.48.1 (GGMA-198 #3): the cooking spit's feet are its mesh's bottom (FireSpitCooking.nif z 0..105.2), whatever the record's
            // bound says
            if (a_base && a_base->GetFormID() == 0x068ADB) {
                a_minZ = 0.0f;
                a_maxZ = 105.2f;
                return true;
            }
            // 0.48.1 (GGMA-198 #3): the chopping block (WoodChoppingBlock.nif: the stump, the log pile, the split-wood stack, the stacked
            // firewood). The mesh is made for rough ground: its parts' lowest points lie between -12 and +4 (median -1, 80% within 0..-7), and
            // its bound is -12. Standing it on -12 left most of it about 11 above a flat floor (the platform's tiles). Its support level is
            // -1: the lowest parts go into the floor, which hides them; the highest few hang under 5.
            if (a_base && a_base->GetFormID() == 0x07022E) {
                a_minZ = -1.0f;
                a_maxZ = 40.0f;
                return true;
            }
            // 0.49.1 (Renzo, 2:17 PM: "the crafting bench also floats"): the Builder Workbench (HW_BuilderCamp, the Hearthfire carpenter's bench
            // _BYOH\Furniture\CraftingWorkbench01.nif) has its legs at z 0 and its top at 63.3, but its record's OBND says -34..64 (and the
            // wrong x/y). A pitch lays it with its origin on the floor (right), then the flush audit measured a 34-unit "penetration" from
            // the record's bottom and raised it 34 units off the floor. Its support level is the mesh's own: 0.
            static std::array<RE::FormID, 7> benches{};
            static bool                      benchesInit = false;
            if (!benchesInit) {
                if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                    constexpr std::uint32_t kIds[7] = { 0x870, 0x871, 0x872, 0x873, 0x874, 0x875, 0x876 };
                    for (std::size_t i = 0; i < 7; ++i) {
                        benches[i] = ::HW::Integrations::LookupFormID(dh, kIds[i], "Hearthward.esp");
                    }
                    benchesInit = true;
                }
            }
            if (a_base && std::ranges::any_of(benches, [id = a_base->GetFormID()](RE::FormID b) { return b && b == id; })) {
                a_minZ = 0.0f;
                a_maxZ = 63.3f;
                return true;
            }
            // 0.55.2 (Renzo): vanilla crafting station FURNs have legs/bases at z 0, but their records' OBND says -34/-33
            // (furniture marker depth), which lifted them 33-34 units off the foundation floor both when placed and while arranging.
            if (a_base) {
                switch (a_base->GetFormID()) {
                case 0x0D932F: a_minZ = 0.0f; a_maxZ = 69.0f;  return true;  // CraftingBlacksmithArmorWorkbench
                case 0x0727A1: a_minZ = 0.0f; a_maxZ = 120.0f; return true;  // CraftingTanningRackMarker
                case 0x0BAD0C: a_minZ = 0.0f; a_maxZ = 112.0f; return true;  // CraftingAlchemyWorkbench
                case 0x0BAD0D: a_minZ = 0.0f; a_maxZ = 166.0f; return true;  // CraftingEnchantingWorkbench
                case 0x01A2AD: a_minZ = 0.0f; a_maxZ = 65.0f;  return true;  // CraftingBlacksmithAnvil
                case 0x09C6CE: a_minZ = 0.0f; a_maxZ = 254.0f; return true;  // CraftingSmelterMarker1
                default: break;
                }
            }
            return false;
        }
        float PieceMinZ(RE::TESForm* a_base)
        {
            float lo = 0.0f, hi = 0.0f;
            if (KnownMeshZ(a_base, lo, hi)) {
                return lo;
            }
            auto* bo = a_base ? a_base->As<RE::TESBoundObject>() : nullptr;
            return bo ? static_cast<float>(bo->boundData.boundMin.z) : 0.0f;
        }
        float PieceMaxZ(RE::TESForm* a_base)
        {
            float lo = 0.0f, hi = 0.0f;
            if (KnownMeshZ(a_base, lo, hi)) {
                return hi;
            }
            auto* bo = a_base ? a_base->As<RE::TESBoundObject>() : nullptr;
            return bo ? static_cast<float>(bo->boundData.boundMax.z) : 0.0f;
        }
        RE::NiPoint3 ExtraPos(RE::TESObjectREFR* a_piece, float a_dz)
        {
            auto  p = a_piece->GetPosition();
            p.z += PieceMaxZ(a_piece->GetBaseObject()) * a_piece->GetScale() + a_dz;
            return p;
        }
        // 0.50.0: a camp shrine's pedestal (Skyrim.esm ShrineBaseStatic) stands on the ground under the shrine, turned with it
        constexpr std::uint32_t kShrinePedestal = 0x0D8277;
        bool IsShrinePedestal(const Catalog::Extra& a_e) { return a_e.id == kShrinePedestal; }
        RE::NiPoint3 ExtraPos(RE::TESObjectREFR* a_piece, const Catalog::Extra& a_e)
        {
            float sc = 1.0f, z = 0.0f;
            bool  ped = false;
            if (IsShrinePedestal(a_e) && Shrines::ShrineGeom(a_piece->GetBaseObject(), sc, z, ped)) {
                auto p = a_piece->GetPosition();
                p.z -= z * a_piece->GetScale() / std::max(sc, 0.01f);
                return p;
            }
            if (IsChaliceStand(a_e)) {  // 0.53.3: the altar's top (24.6 over its origin) is the chalice's foot (its origin: the mesh starts at 0)
                auto p = a_piece->GetPosition();
                p.z -= kStandTop;
                return p;
            }
            return ExtraPos(a_piece, a_e.dz);
        }
        // 0.32.1: TESObjectREFR::SetPosition and SetAngle only change the reference's stored position; a piece whose 3D is
        // loaded stays where it is drawn (and where its collision is) until the cell reloads. This is why a held piece
        // "did not move" in 0.31.x and 0.32.0. The engine's own move (Update3DPosition, warp) puts the 3D and its havok
        // body where the reference now is; if the 3D is still elsewhere afterwards the scene graph node is moved directly.
        std::uint32_t g_sync3DFallbacks{ 0 };
        void Sync3D(RE::TESObjectREFR* a_ref)
        {
            auto* root = a_ref ? a_ref->Get3D() : nullptr;
            if (!root) {
                return;
            }
            a_ref->Update3DPosition(true);
            const auto p = a_ref->GetPosition();
            if (root->world.translate.GetDistance(p) > 2.0f) {
                const auto a = a_ref->GetAngle();
                root->local.translate = p;
                root->local.rotate.SetEulerAnglesXYZ(-a.x, -a.y, -a.z);
                RE::NiUpdateData ud{};
                root->Update(ud);
                if (g_sync3DFallbacks++ < 3) {
                    logger::warn("Arrange: {:08X}'s 3D did not follow Update3DPosition (3D {:.0f},{:.0f},{:.0f}, reference {:.0f},{:.0f},{:.0f}); moved its node directly",
                        a_ref->GetFormID(), root->world.translate.x, root->world.translate.y, root->world.translate.z, p.x, p.y, p.z);
                }
            }
        }
        void MoveExtras(const Free& a_f, RE::TESObjectREFR* a_piece)
        {
            if (!IsCat(a_f.piece)) {
                return;
            }
            const auto& ex = Catalog::kPieces[a_f.piece].extras;
            for (std::size_t k = 0; k < ex.size(); ++k) {
                if (auto* r = a_f.extras[k] ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_f.extras[k]) : nullptr) {
                    if ((ex[k].id & Catalog::kHW) || IsShrinePedestal(ex[k]) || IsChaliceStand(ex[k])) {  // 0.40.0: a shaped extra (the route table's map) turns with its piece; lights need not
                        r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, a_piece->GetAngle().z });
                    }
                    r->SetPosition(ExtraPos(a_piece, ex[k]));
                    Sync3D(r);
                }
            }
        }
        // 0.53.9: the camp wayshrine uses the vanilla NocturnalBasin mesh, the square pedestal with a round bowl under the blue flame of
        // the Wayshrines of the Holds wayshrines. That mesh is drawn off its origin (its centre is about (4.75, 91) in its own x/y), so its
        // 3D and its collision are moved here so the pedestal's centre stands on the reference: the outer-ring spot, the footprint and the
        // flame stay where the piece is. The children carry the offset, so it holds when the root is moved or turned. The collision body
        // is kept from following the root (kSyncOnUpdate off) and put at the shifted place every tick. Nothing is written to the save: the
        // 3D is rebuilt from the mesh whenever the reference loads, and this runs again.
        constexpr float kBasinCX = 4.75f, kBasinCY = 91.0f, kWayshrineFlameScale = 0.52f;
        bool IsCampWayshrineBase(const RE::TESForm* a_base)
        {
            static RE::FormID id = 0;
            if (!id) {
                if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                    id = ::HW::Integrations::LookupFormID(dh, 0xE17, "Hearthward.esp");
                }
            }
            return id && a_base && a_base->GetFormID() == id;
        }
        void CentreWayshrine(RE::TESObjectREFR* a_ref)
        {
            if (!a_ref || !IsCampWayshrineBase(a_ref->GetBaseObject())) {
                return;
            }
            auto* root = a_ref->Get3D();
            auto* node = root ? root->AsNode() : nullptr;
            if (!node) {
                return;
            }
            const RE::NiPoint3 off{ -kBasinCX, -kBasinCY, 0.0f };
            bool changed = false;
            for (auto& child : node->GetChildren()) {
                if (child && child->local.translate.GetDistance(off) > 0.5f) {
                    child->local.translate = off;
                    changed = true;
                }
            }
            if (changed) {
                RE::NiUpdateData ud{};
                node->Update(ud);
            }
            const auto* co = node->collisionObject ? node->collisionObject->AsBhkNiCollisionObject() : nullptr;
            auto*       body = co && co->body ? co->body->AsBhkRigidBody() : nullptr;
            auto*       rb = body ? body->GetRigidBody() : nullptr;
            if (!rb) {
                return;
            }
            const auto  shift = node->world.rotate * (off * node->world.scale);
            const auto  want = node->world.translate + shift;
            const float sc = RE::bhkWorld::GetWorldScale();
            RE::hkVector4 cur;
            body->GetPosition(cur);
            float f[4];
            std::memcpy(f, &cur.quad, sizeof f);
            const RE::NiPoint3 have{ f[0] / sc, f[1] / sc, f[2] / sc };
            using Flag = RE::bhkNiCollisionObject::Flag;
            auto* mco = const_cast<RE::bhkNiCollisionObject*>(co);
            if (mco->flags.all(Flag::kSyncOnUpdate)) {
                mco->flags.reset(Flag::kSyncOnUpdate);
            }
            // Sync rotation as well as position: with kSyncOnUpdate off, rotating the wayshrine (e.g. while arranging)
            // left the Havok body at its spawn rotation while its off-origin shape sits at (+kBasinCX, +kBasinCY),
            // displacing the collision ~178 units away from the visible pedestal so crosshair raycasts missed it.
            RE::NiQuaternion q(node->world.rotate);
            const float      qlen = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
            if (qlen > 1e-6f) {
                q.w /= qlen;
                q.x /= qlen;
                q.y /= qlen;
                q.z /= qlen;
            } else {
                q = RE::NiQuaternion{ 1.0f, 0.0f, 0.0f, 0.0f };
            }
            RE::hkQuaternion wantRot{};
            wantRot.vec = RE::hkVector4(q.x, q.y, q.z, q.w);
            RE::hkQuaternion curRot{};
            body->GetRotation(curRot);
            float rf[4];
            std::memcpy(rf, &curRot.vec.quad, sizeof rf);
            const float rotDot = std::abs(rf[0] * q.x + rf[1] * q.y + rf[2] * q.z + rf[3] * q.w);
            if (have.GetDistance(want) > 1.0f || rotDot < 0.9999f) {
                RE::hkVector4 pos(want.x * sc, want.y * sc, want.z * sc, 0.0f);
                body->SetPositionAndRotation(pos, wantRot);
                if (!changed) {
                    changed = true;
                }
                static int logged = 0;
                if (logged++ < 3) {
                    logger::info("Arrange: camp wayshrine {:08X} centred on its spot (collision {:.0f},{:.0f} -> {:.0f},{:.0f}, rotDot {:.4f})", a_ref->GetFormID(), have.x, have.y, want.x, want.y, rotDot);
                }
            }
        }
        // places what is missing (a 0.28.0 lantern gets its light the first time it is seen)
        void EnsureExtras(Free& a_f, RE::TESObjectREFR* a_piece)
        {
            if (!IsCat(a_f.piece) || !a_piece) {
                return;
            }
            const auto& ex = Catalog::kPieces[a_f.piece].extras;
            auto*       dh = RE::TESDataHandler::GetSingleton();
            for (std::size_t k = 0; k < ex.size(); ++k) {
                if (!ex[k].id || !dh) {
                    continue;
                }
                auto* have = a_f.extras[k] ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_f.extras[k]) : nullptr;
                if (have && !have->IsDeleted()) {
                    continue;
                }
                auto* base = CatalogForm(ex[k].id);  // 0.40.0: kHW extras (the route table's map)
                auto  ref = base ? a_piece->PlaceObjectAtMe(base, true) : RE::NiPointer<RE::TESObjectREFR>{};
                if (ref) {
                    if (IsChaliceStand(ex[k])) {
                        // 0.53.3: an older camp's chalice still stands on the ground (no stand, its foot on the floor): it goes up onto the
                        // new altar. A chalice placed under 0.53.3 already stands 54.6 up (its support level) and stays where it is.
                        auto       cp = a_piece->GetPosition();
                        const auto before = cp;
                        const float floor = FoundFloorFor(a_piece, cp.x, cp.y, cp.z);
                        if (std::isfinite(floor) && cp.z - floor < kChaliceLift * 0.5f) {
                            cp.z = floor + kChaliceLift;
                            a_piece->SetPosition(cp);
                            SettleForget(a_piece->GetFormID());
                            Sync3D(a_piece);
                        }
                        ref->SetScale(kStandScale);
                        logger::info("Arrange: blood chalice {:08X} on its stand {:08X} (chalice foot {:.1f} -> {:.1f}, floor {:.1f}, stand top {:.1f})", a_piece->GetFormID(),
                            ref->GetFormID(), before.z, cp.z, floor, cp.z);
                    }
                    if ((ex[k].id & Catalog::kHW) || IsShrinePedestal(ex[k]) || IsChaliceStand(ex[k])) {  // 0.48.1: a shaped extra (the well's skirt) is turned with its piece from the start
                        ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, a_piece->GetAngle().z });
                    }
                    ref->SetPosition(ExtraPos(a_piece, ex[k]));
                    if (IsCampWayshrineBase(a_piece->GetBaseObject()) && ex[k].id == 0x000153C8) {  // 0.53.9: the hold wayshrines' flame size
                        ref->SetScale(kWayshrineFlameScale);
                    }
                    if (IsChaliceStand(ex[k])) {
                        PinStatic(ref.get());
                        Sync3D(ref.get());
                    }
                    a_f.extras[k] = ref->GetFormID();
                }
            }
        }
        RE::TESBoundObject* BaseOf(std::uint16_t a_piece, RE::FormID a_form)
        {
            if (IsCat(a_piece)) {
                return CatalogForm(Catalog::kPieces[a_piece].id);
            }
            return a_form ? RE::TESForm::LookupByID<RE::TESBoundObject>(a_form) : nullptr;
        }
        // a style piece's name: its own, else its model file ("WRTable01")
        std::string LabelOf(std::uint16_t a_piece, RE::FormID a_form)
        {
            if (IsCat(a_piece)) {
                return Catalog::kPieces[a_piece].label;
            }
            auto* base = BaseOf(a_piece, a_form);
            if (!base) {
                return std::format("piece {:08X}", a_form);
            }
            if (const char* n = base->GetName(); n && *n) {
                return n;
            }
            if (auto* m = base->As<RE::TESModel>(); m && m->GetModel() && *m->GetModel()) {
                std::string_view mp = m->GetModel();
                if (const auto sl = mp.find_last_of("\\/"); sl != std::string_view::npos) {
                    mp = mp.substr(sl + 1);
                }
                if (const auto dot = mp.rfind('.'); dot != std::string_view::npos) {
                    mp = mp.substr(0, dot);
                }
                return std::string(mp);
            }
            return std::format("piece {:08X}", a_form);
        }

        Held              g_held;
        bool              g_releaseFloor{ false };  // 0.48.0: the piece being let go stands on the floor
        std::atomic<bool> g_holding{ false };
        void              BeginLive(RE::TESObjectREFR* a_ref);  // 0.32.0 (ArrangeLive.inl)
        float             MinRaise();                           // 0.32.2 (ArrangeLive.inl)
        bool              OnFloorNow();
        void              InstallBenchHook();
        void              Release();
        void              SettleLater(RE::TESObjectREFR* a_r, bool a_floor, std::chrono::milliseconds a_delay);  // 0.48.0 Settle.inl
        void              SettleTick(clock::time_point a_now);
        void              SettleForget(RE::FormID a_id);  // 0.53.3 Settle.inl: a placer that moved a piece on purpose drops its old pin
        void              FlushTick(clock::time_point a_now);  // 0.48.1 Settle.inl
        bool              SurfacesReady(clock::time_point a_now);  // 0.48.2 Settle.inl
        float             GapFix(RE::TESObjectREFR* a_r);
        void              PinStatic(RE::TESObjectREFR* a_r);
        bool              IsFireCentredRef(RE::TESObjectREFR* a_r);
        bool              IsSpitRef(RE::TESObjectREFR* a_r);
        void              NoteSpitTurn(std::uint32_t a_owner, float a_rad);  // 0.48.0 Pitch.inl
        std::string       LiveHelp();
        std::size_t       LiveCollisionNodes();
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

        // Havok ray straight down, skipping the piece itself (as the 0.26.0 snap pass does); a_ground (0.36.3) also looks past every
        // other camp piece (built or laid by the layout), so a bedroll under the lean-to stands on the ground, not on its logs
        std::unordered_set<RE::FormID> g_rayIgnore;  // 0.53.6: refs a floor ray looks past (the totem's plinth and its dressing)
        bool RayDown(RE::TESObjectREFR* a_skip, RE::TESObjectCELL* a_cell, const RE::NiPoint3& a_from, float a_len, float& a_hitZ, bool a_ground = false)
        {
            auto* world = a_cell ? a_cell->GetbhkWorld() : nullptr;
            if (!world) {
                return false;
            }
            const float  sc = RE::bhkWorld::GetWorldScale();
            RE::NiPoint3 from = a_from;
            for (int tries = 0; tries < (a_ground ? 24 : 6); ++tries) {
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
                const bool campPiece = a_ground && hitRef && (g_free.contains(hitRef->GetFormID()) || g_reg.contains(hitRef->GetFormID()));
                const bool ignored = hitRef && g_rayIgnore.contains(hitRef->GetFormID());
                if ((!a_skip || hitRef != a_skip) && !campPiece && !ignored) {
                    a_hitZ = z;
                    return true;
                }
                from.z = z - 1.0f;
            }
            return false;
        }
        // 0.36.3: the crafted hide lean-to's frame has a deck of logs 17 to 30 units up; standing it on the ground put that deck
        // right over a bedroll lying under it. It is set this much into the ground, so the deck is buried and the posts and roof
        // stand on the ground (a layout lean-to keeps its own height). tests/test_preset_overlap.py reads this number.
        constexpr float kLeanToSink = 36.0f;
        constexpr RE::FormID kFirePitBase = 0x0C3D36;
        constexpr RE::FormID kCampfireHearthId = 0xE1E;  // esp/build_ids.json STAT:HW_CampfireHearth  // 0.37.3 legacy Skyrim.esm Whfirepit01 (replaced by HW_CampfireHearth STAT)
        constexpr float      kFirePitScale = 2.0f;     // legacy scale for vanilla Whfirepit01 (HW_CampfireHearth stands at 1.0)
        RE::TESBoundObject* CampfireHearthForm()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? AsBound(::HW::Integrations::LookupForm(dh, kCampfireHearthId, "Hearthward.esp")) : nullptr;
        }
        bool IsFirePitBase(RE::TESForm* a_b)
        {
            if (!a_b) {
                return false;
            }
            if (a_b->GetFormID() == kFirePitBase) {
                return true;
            }
            auto* ch = CampfireHearthForm();
            return ch && a_b->GetFormID() == ch->GetFormID();
        }
        // 0.36.3 the ward bubbles: the lair dome (Hearthward.esp HW_DomeRestoration, a sphere of radius 296 centred on its
        // origin) scaled to the tier's radius; the soul gem decides how wide. Radii in game units (70 = 1 m).
        constexpr float kDomeModelRadius = 296.0f;
        struct WardTier
        {
            const char* label;
            float       radius;
        };
        // 0.37.3: wards have no levels. The three labels stay (catalog indices are saved) but only "Ward bubble" has a
        // recipe; every bubble is scaled to the foundation it stands on (WardFitAt, Foundation.inl) and re-fitted when the
        // foundation changes. These radii only say "this is a ward bubble" now.
        constexpr WardTier kWardTiers[] = { { "Lesser ward bubble", 700.0f }, { "Ward bubble", 1000.0f }, { "Greater ward bubble", 1400.0f } };
        float WardFitAt(const RE::NiPoint3& a_pos);  // Foundation.inl
        float WardRadius(std::uint16_t a_piece)  // 0: not a ward bubble
        {
            if (a_piece >= Catalog::kPieces.size()) {
                return 0.0f;
            }
            const std::string_view label = Catalog::kPieces[a_piece].label;
            for (const auto& t : kWardTiers) {
                if (label == t.label) {
                    return t.radius;
                }
            }
            return 0.0f;
        }
        bool IsWardDome(RE::TESForm* a_base)
        {
            static RE::FormID dome = 0;
            if (!dome) {
                if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                    dome = ::HW::Integrations::LookupFormID(dh, 0x850, "Hearthward.esp");
                }
            }
            return dome && a_base && a_base->GetFormID() == dome;
        }
        float BottomOffset(RE::TESObjectREFR* a_ref)  // origin minus the bottom of the piece
        {
            auto* base = a_ref->GetBaseObject();
            if (IsWardDome(base)) {
                return 0.0f;  // a ward bubble is centred on the ground, not stood on it
            }
            if (IsFirePitBase(base)) {
                return 0.0f;  // the stone fire pit's origin is the campfire's floor
            }
            if (std::int32_t kind = -1; Bundles::CampfireKindOf(a_ref->GetFormID(), kind)) {
                return 0.0f;  // 0.48.0: a camp's fire stands with its origin on the floor (as a pitch lays it), held or set down
            }
            float off = base ? -PieceMinZ(base) * a_ref->GetScale() : 0.0f;
            if (base && base->GetFormID() == 0x054623 && !g_reg.contains(a_ref->GetFormID())) {
                off -= kLeanToSink * a_ref->GetScale();
            }
            // 0.55.2 (Renzo): flat rugs and fur pelts (OBND z=0) clip/z-fight into stone foundation tiles; lift +2.5u cleanly above the floor.
            if (base) {
                switch (base->GetFormID()) {
                case 0x05C015:  // PeltFloor01
                case 0x05C016:  // PeltFloor02
                case 0x05C017:  // PeltFloor03
                case 0x093D39:  // Rug01
                case 0x093D3F:  // Rug04
                case 0x0B7E3E:  // Rug09
                case 0x095498:  // RugRound01
                    return std::max(off, 2.5f);
                default:
                    break;
                }
            }
            return off - GapFix(a_ref);  // 0.48.0: less what it was measured to float
        }
        bool FoundTopAt(float a_x, float a_y, float& a_z);  // 0.37.0 Foundation.inl
        // the floor under (x, y) near z: what a piece set down there stands on
        float FloorAt(RE::TESObjectREFR* a_ref, float a_x, float a_y, float a_nearZ, bool a_ground = false)
        {
            float z = a_nearZ;
            // 0.37.0: on a raised camp foundation the walking surface is its top. A ray started inside the platform (a piece
            // sought from the camp's ground level) would pass through it to the land below, and a platform whose 3D is not
            // loaded yet has no collision; a piece well above the top (on a table) is still found by the ray.
            if (float top = 0.0f; FoundTopAt(a_x, a_y, top) && a_nearZ > top - 400.0f && a_nearZ < top + 30.0f) {
                // 0.48.1: checked against the foundation's own collision with a ray (other camp pieces looked past): the surface a
                // piece rests on is the one the ray meets, within a few units of the model's top
                if (auto* cell = a_ref ? a_ref->GetParentCell() : nullptr; cell && cell->GetbhkWorld()) {
                    if (float rz = 0.0f; RayDown(a_ref, cell, RE::NiPoint3{ a_x, a_y, top + 30.0f }, 60.0f, rz, true) && rz >= top - 1.5f && rz <= top + 3.0f) {
                        static int logged = 0;
                        if (std::abs(rz - top) > 0.75f && logged++ < 8) {
                            logger::info("Floor: the foundation's collision under ({:.0f},{:.0f}) is {:.1f} from its model's top; the ray's height is used", a_x, a_y, rz - top);
                        }
                        return rz;
                    }
                }
                return top;
            }
            auto* cell = a_ref->GetParentCell();
            if (!cell) {
                if (auto* p = RE::PlayerCharacter::GetSingleton()) {
                    cell = p->GetParentCell();
                }
            }
            // start a little above where the piece stands: high enough for a step or a dais, low enough to stay
            // under a tent roof or a table top above it
            if (RayDown(a_ref, cell, RE::NiPoint3{ a_x, a_y, a_nearZ + 48.0f }, 900.0f, z, a_ground)) {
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
            ang.x = 0.0f;
            ang.y = 0.0f;
            ang.z = a_r.defYaw + a_o.dyaw;
            a_ref->SetAngle(ang);
            Sync3D(a_ref);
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
        RE::TESObjectREFR* Spawn(std::uint16_t a_piece, RE::FormID a_form, const RE::NiPoint3& a_pos, float a_yaw);
        bool IsInvisiblePrayerMat(const Free& a_f, RE::TESObjectREFR* a_r)
        {
            if (!a_r || !IsCat(a_f.piece) || std::string_view(Catalog::kPieces[a_f.piece].label) != "Prayer mat") {
                return false;
            }
            const auto* b = a_r->GetBaseObject();
            return b && b->GetFormID() != Catalog::kPieces[a_f.piece].id && b->Is(RE::FormType::Furniture);
        }
        // 0.55.4: a Prayer mat built by 0.54.0-0.55.3 is Wintersun's invisible "Cancel Meditation" marker; put the rug in its place
        void SwapInvisiblePrayerMats()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->GetParentCell()) {
                return;
            }
            std::vector<std::pair<RE::FormID, Free>> bad;
            for (const auto& [id, f] : g_free) {
                auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
                const bool closeBy = r && (r->GetParentCell() == player->GetParentCell() ||
                                        (r->GetWorldspace() && r->GetWorldspace() == player->GetWorldspace() && r->GetPosition().GetDistance(player->GetPosition()) < 6000.0f));
                if (id != g_held.ref && closeBy && IsInvisiblePrayerMat(f, r)) {
                    bad.emplace_back(id, f);
                }
            }
            for (const auto& [id, f] : bad) {
                auto* old = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
                const auto pos = old->GetPosition();
                const float yaw = old->GetAngle().z;
                g_free.erase(id);
                if (auto* rug = Spawn(f.piece, f.form, pos, yaw)) {
                    auto& nf = g_free[rug->GetFormID()];
                    nf.spot = f.spot;
                    nf.placed = f.placed;
                    old->Disable();
                    old->SetDelete(true);
                    logger::info("Arrange: invisible Prayer mat {:08X} (Wintersun Cancel Meditation marker) replaced by the rug {:08X}", id, rug->GetFormID());
                } else {
                    g_free[id] = f;
                }
            }
        }
        // 0.55.8: swap existing ADLDogBedRedAct (ACTI) dog beds in camp to HW_CampDogBed (STAT) so no "E Activate Dog Bed" prompt shows
        void SwapActiDogBeds()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->GetParentCell()) {
                return;
            }
            std::vector<std::pair<RE::FormID, Free>> bad;
            for (const auto& [id, f] : g_free) {
                if (id == g_held.ref || LabelOf(f.piece, f.form) != "Dog bed") {
                    continue;
                }
                auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
                const bool closeBy = r && (r->GetParentCell() == player->GetParentCell() ||
                                        (r->GetWorldspace() && r->GetWorldspace() == player->GetWorldspace() && r->GetPosition().GetDistance(player->GetPosition()) < 6000.0f));
                if (closeBy && r->GetBaseObject() && r->GetBaseObject()->GetFormType() != RE::FormType::Static) {
                    bad.emplace_back(id, f);
                }
            }
            for (const auto& [id, f] : bad) {
                auto* old = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
                const auto pos = old->GetPosition();
                const float yaw = old->GetAngle().z;
                g_free.erase(id);
                if (auto* statBed = Spawn(f.piece, f.form, pos, yaw)) {
                    auto& nf = g_free[statBed->GetFormID()];
                    nf.spot = f.spot;
                    nf.placed = f.placed;
                    old->Disable();
                    old->SetDelete(true);
                    logger::info("Arrange: Dog bed {:08X} (ACTI) replaced by non-activatable STAT {:08X}", id, statBed->GetFormID());
                } else {
                    g_free[id] = f;
                }
            }
        }
        void Scan()
        {
            SwapInvisiblePrayerMats();  // 0.55.4
            SwapActiDogBeds();          // 0.55.8
            const auto  now = clock::now();
            const Visit v = [now](RE::FormID a_id, std::uint32_t a_owner, const RE::NiPoint3& a_c, float a_h) {
                g_frames[a_owner] = Frame{ a_c, a_h, now };
                Offer(a_id, a_owner, a_c, a_h);
            };
            Bundles::ForEachArrangeable(v);
            Lair::ForEachArrangeable(v);
            Sites::ForEachArrangeable(v);
            std::erase_if(g_reg, [](const auto& a_kv) { return a_kv.first != g_held.ref && !Ref(a_kv.first); });  // packed up or rebuilt
            std::erase_if(g_frames, [now](const auto& a_kv) { return now - a_kv.second.seen > 30s; });
            for (auto it = g_free.begin(); it != g_free.end();) {  // a built piece deleted by something else (console, cleanup mod)
                auto* r = it->first ? RE::TESForm::LookupByID<RE::TESObjectREFR>(it->first) : nullptr;
                if ((!r || r->IsDeleted()) && it->first != g_held.ref) {
                    logger::warn("Arrange: built piece {:08X} ({}) is gone; it goes back into the stash", it->first, LabelOf(it->second.piece, it->second.form));
                    RemoveExtras(it->second);
                    if (g_stash.size() < kMaxStash) {
                        g_stash.push_back(Stashed{ it->second.piece, 0, {}, it->second.form });
                    }
                    it = g_free.erase(it);
                } else {
                    if (r && r->Is3DLoaded() && it->first != g_held.ref) {
                        EnsureExtras(it->second, r);
                        CentreWayshrine(r);  // 0.53.9
                        if (IsCampWayshrineBase(r->GetBaseObject())) {  // 0.53.9: an older camp's flame takes the hold wayshrines' size
                            const auto& ex = Catalog::kPieces[it->second.piece].extras;
                            for (std::size_t k = 0; k < ex.size() && IsCat(it->second.piece); ++k) {
                                if (auto* fr = ex[k].id == 0x000153C8 && it->second.extras[k] ? RE::TESForm::LookupByID<RE::TESObjectREFR>(it->second.extras[k]) : nullptr;
                                    fr && std::abs(fr->GetScale() - kWayshrineFlameScale) > 0.01f) {
                                    fr->SetScale(kWayshrineFlameScale);
                                    Sync3D(fr);
                                }
                            }
                        }
                    }
                    ++it;
                }
            }
        }

        void SnapQueue()
        {
            const auto now = clock::now();
            std::erase_if(g_snapQueue, [&](const auto& a_e) {
                auto* r = Ref(a_e.first);
                if (!r || (now > a_e.second + 30s)) {
                    return true;
                }
                if (!r->Is3DLoaded()) {
                    return false;  // wait for its 3D
                }
                if (!SurfacesReady(now)) {
                    return false;  // 0.48.2: the ground's levelling and the foundation first (kept past its 10 s while waiting)
                }
                auto        p = r->GetPosition();
                const bool  built = g_free.contains(a_e.first) && !g_reg.contains(a_e.first);  // a crafted piece stands on the ground, not on camp pieces
                const float floor = FloorAt(r, p.x, p.y, p.z - BottomOffset(r), built);
                p.z = floor + BottomOffset(r);
                r->SetPosition(p);
                Sync3D(r);
                if (const auto fit = g_free.find(a_e.first); fit != g_free.end()) {
                    MoveExtras(fit->second, r);
                }
                SettleLater(r, true, 300ms);  // 0.48.0: measured on its own collision, kept still
                return true;
            });
        }

        // ---- holding ----
        RE::FormID g_testLook{ 0 };  // 0.31.5 test mode only: the piece the crosshair "rests on"
        RE::TESObjectREFR* LookedAt()
        {
            if (g_testLook) {
                return Ref(g_testLook);
            }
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
                Release();
                return;
            }
            const float h = a_player->GetAngleZ();
            const auto  pp = a_player->GetPosition();
            const float x = pp.x + std::sin(h) * g_held.dist, y = pp.y + std::cos(h) * g_held.dist;
            const float floor = FloorAt(r, x, y, pp.z);
            const RE::NiPoint3 pos{ x, y, floor + BottomOffset(r) + g_held.raise };
            r->SetPosition(pos);
            auto ang = r->GetAngle();
            ang.x = 0.0f;
            ang.y = 0.0f;
            ang.z = h + g_held.yawOff;
            r->SetAngle(ang);
            Sync3D(r);
            if (const auto fit = g_free.find(g_held.ref); fit != g_free.end()) {
                MoveExtras(fit->second, r);
            }
            (void)a_final;
        }
        bool IsBench(RE::TESObjectREFR* a_ref)
        {
            auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
            return base && std::ranges::find(g_benches, base->GetFormID()) != g_benches.end();
        }
        void Hold(RE::PlayerCharacter* a_player, RE::TESObjectREFR* r);
        // 0.31.5: the piece you are aiming at when the crosshair names nothing (a chest or workbench that sank into the ground
        // has no activation prompt, so the crosshair never finds it): the registered piece nearest along your line of sight
        // within 5.5 m whose bound the line passes through.
        std::uint32_t NearestOwner(const RE::NiPoint3& a_pos, float a_max);
        RE::TESObjectREFR* AimedAt(RE::PlayerCharacter* a_player)
        {
            const float az = a_player->GetAngleZ(), ax = a_player->GetAngleX();
            const RE::NiPoint3 dir{ std::sin(az) * std::cos(ax), std::cos(az) * std::cos(ax), -std::sin(ax) };
            auto               eye = a_player->GetPosition();
            eye.z += 120.0f;
            RE::TESObjectREFR* best = nullptr;
            float              bestT = 1e9f;
            const auto         test = [&](RE::FormID a_id) {
                auto* r = Ref(a_id);
                auto* base = r ? r->GetBaseObject() : nullptr;
                auto* bo = base ? base->As<RE::TESBoundObject>() : nullptr;
                if (!r || !bo || r->IsDisabled() || r->IsDeleted() || !r->GetParentCell()) {
                    return;
                }
                const float s = r->GetScale();
                const auto  p = r->GetPosition();
                const float cz = p.z + 0.5f * static_cast<float>(bo->boundData.boundMin.z + bo->boundData.boundMax.z) * s;
                const float hx = 0.5f * static_cast<float>(bo->boundData.boundMax.x - bo->boundData.boundMin.x) * s, hy = 0.5f * static_cast<float>(bo->boundData.boundMax.y - bo->boundData.boundMin.y) * s,
                            hz = 0.5f * static_cast<float>(bo->boundData.boundMax.z - bo->boundData.boundMin.z) * s;
                const float radius = std::max(45.0f, std::sqrt(hx * hx + hy * hy + hz * hz) * 0.8f);
                const RE::NiPoint3 v{ p.x - eye.x, p.y - eye.y, cz - eye.z };
                const float t = v.x * dir.x + v.y * dir.y + v.z * dir.z;
                if (t < 20.0f || t > 550.0f) {
                    return;
                }
                const RE::NiPoint3 q{ v.x - dir.x * t, v.y - dir.y * t, v.z - dir.z * t };
                if (std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z) <= radius && t < bestT) {
                    bestT = t;
                    best = r;
                }
            };
            for (const auto& kv : g_reg) {
                test(kv.first);
            }
            for (const auto& kv : g_free) {
                test(kv.first);
            }
            return best;
        }
        bool PinnedPiece(RE::FormID a_id, std::string& a_why);  // 0.37.0 Foundation.inl
        bool FoundIsPart(RE::FormID a_id);                      // 0.37.1 Foundation.inl
        bool FireMoveBegin(RE::TESObjectREFR* a_ref);            // 0.44.0 Foundation.inl: the move key on a camp's fire
        bool FireMoveFinish(RE::PlayerCharacter* a_player);      // 0.44.0: and again where you want it
        bool FireHeld();                                         // 0.47.0 Foundation.inl: the campfire is held like any piece
        void HeldCarry();                                        // 0.48.0 Foundation.inl
        void FireSetDown(bool a_restore, RE::TESObjectREFR* a_r);
        void Hold(RE::PlayerCharacter* a_player, RE::TESObjectREFR* r);
        void PickUp(RE::PlayerCharacter* a_player)
        {
            Scan();
            if (FireMoveFinish(a_player)) {  // 0.44.0: the campfire goes where you stand now
                return;
            }
            auto*      r = LookedAt();
            const bool crosshair = r != nullptr;
            if (!r) {
                r = AimedAt(a_player);
            }
            if (!r) {
                // the key stays free for other mods away from your camp; at your camp, say why nothing happens
                static clock::time_point told{};
                const auto               pp = a_player->GetPosition();
                if (NearestOwner(pp, 900.0f) && clock::now() - told > 3s) {
                    told = clock::now();
                    Notify(std::format("{}: look straight at one of your camp's pieces (the workbench opens the building menu).", "The move key"));
                }
                logger::info("Arrange: key pressed, nothing under the crosshair and no piece in your line of sight");
                return;
            }
            const bool ours = g_reg.contains(r->GetFormID()) || g_free.contains(r->GetFormID());
            logger::info("Arrange: key pressed on {:08X} ({}): ours {}, via {}", r->GetFormID(), r->GetBaseObject() ? r->GetBaseObject()->GetName() : "?", ours,
                crosshair ? "the crosshair" : "your line of sight");
            if (!ours && !r->IsDisabled() && FoundIsPart(r->GetFormID())) {  // 0.37.1: foundations are fixed under the camp
                Notify("The foundation is fixed under your camp. Swap or take it down at the Builder Workbench.");
                return;
            }
            if (!ours && !r->IsDisabled() && FireMoveBegin(r)) {  // 0.44.0: the campfire moves too (laid again where you want it)
                return;
            }
            if (!ours || r->IsDisabled()) {
                return;  // not one of Hearthward's pieces: leave the key alone
            }
            if (std::string why; PinnedPiece(r->GetFormID(), why)) {  // 0.37.0: the ward bubble stays centred on its camp
                Notify(why);
                return;
            }
            if (IsBench(r) && !Settings::Get().arrangeWorkbenchMenu) {  // 0.28.0: the bench opened its building menu on G
                Sites::OpenBuilding(r->GetFormID());
                return;
            }
            // 0.32.2: G only picks pieces up, the workbench too; activating the workbench (E) opens its building menu
            Hold(a_player, r);
        }
        void Hold(RE::PlayerCharacter* a_player, RE::TESObjectREFR* r)
        {
            g_held = {};
            g_held.ref = r->GetFormID();
            g_held.fromPos = r->GetPosition();
            g_held.fromAng = r->GetAngle();
            const auto pp = a_player->GetPosition();
            g_held.dist = std::clamp(std::hypot(pp.x - g_held.fromPos.x, pp.y - g_held.fromPos.y), 90.0f, 600.0f);
            g_held.yawOff = g_held.fromAng.z - a_player->GetAngleZ();
            const float floor = FloorAt(r, g_held.fromPos.x, g_held.fromPos.y, g_held.fromPos.z - BottomOffset(r));
            g_held.raise = std::max(MinRaise(), g_held.fromPos.z - (floor + BottomOffset(r)));
            if (std::abs(g_held.raise) < 6.0f) {
                g_held.raise = 0.0f;
            }
            if (r->Get3D()) {
                r->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);  // it must not fall or tumble while it follows you (bLockObjects keyframes pieces too)
            }
            BeginLive(r);
            g_holding = true;
            Sounds::Play(Sounds::Cue::Move);
            auto* base = r->GetBaseObject();
            if (Settings::Get().arrangeHint || !Settings::Get().arrangeLive) {
                Notify(std::format("Arranging the {}. {}", base && *base->GetName() ? base->GetName() : "piece", HelpText()));
            }
            logger::info("Arrange: holding {:08X} ({}), live {}, {} collision node(s) off while held", r->GetFormID(), base ? base->GetName() : "?", Settings::Get().arrangeLive,
                LiveCollisionNodes());
        }
        void ToStash(RE::FormID a_ref, const Spot* a_spot, bool a_quiet);
        // the standing camp, site or base nearest to a point (seen by the scan in the last few seconds)
        std::uint32_t NearestOwner(const RE::NiPoint3& a_pos, float a_max)
        {
            const auto    now = clock::now();
            std::uint32_t best = 0;
            float         bestD = a_max;
            for (const auto& [owner, f] : g_frames) {
                const float d = std::hypot(a_pos.x - f.center.x, a_pos.y - f.center.y);
                if (now - f.seen < 5s && d <= std::max(bestD, ReachOf(owner, a_max)) && (best == 0 || d <= bestD) && std::abs(a_pos.z - f.center.z) < 2000.0f) {
                    best = owner;
                    bestD = d;
                }
            }
            return best;
        }
        Spot SpotOf(RE::TESObjectREFR* a_ref, std::uint32_t a_owner, bool a_floor)
        {
            Spot        sp;
            const auto& f = g_frames[a_owner];
            const auto  pos = a_ref->GetPosition();
            sp.owner = a_owner;
            ToLocal(f.heading, pos.x - f.center.x, pos.y - f.center.y, sp.x, sp.y);
            sp.z = pos.z - f.center.z;
            sp.yaw = a_ref->GetAngle().z - f.heading;
            sp.floor = a_floor ? 1 : 0;
            return sp;
        }
        void LayoutRemember(RE::FormID a_id, const Free& a_f, float a_raise);  // 0.37.0 Foundation.inl
        bool LayoutResetPiece(RE::FormID a_id);                                // 0.37.0 Foundation.inl
        void SetDownFree(bool a_restore, Free& a_free, RE::TESObjectREFR* r)
        {
            const auto label = LabelOf(a_free.piece, a_free.form);
            if (a_restore) {
                if (!a_free.placed) {  // a fresh piece never set down: back into the stash
                    ToStash(g_held.ref, nullptr, true);
                    Sounds::Play(Sounds::Cue::Store);
                    Notify(std::format("The {} goes back into the stash.", label));
                    if (!g_kitPending.empty()) {  // 0.33.0: and the rest built with it stay there
                        Notify(std::format("{} more built piece{} wait in the stash.", g_kitPending.size(),
                            g_kitPending.size() == 1 ? "" : "s"));
                        g_kitPending.clear();
                    }
                } else {
                    r->SetPosition(g_held.fromPos);
                    r->SetAngle(g_held.fromAng);
                    Sync3D(r);
                    MoveExtras(a_free, r);
                    Notify("Put back where it was.");
                }
                Release();
                return;
            }
            const float maxDist = Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter;
            const auto  owner = NearestOwner(r->GetPosition(), maxDist);
            if (!owner) {
                Notify(std::format("Set it down at your camp, site or base (within {:.0f} m of it).", Settings::Get().arrangeMaxMeters));
                return;  // keep holding
            }
            if (IsSpitRef(r)) {  // 0.48.0 (GGMA-197 #15): the spit keeps the turn you gave it on its fire
                if (auto* fire = Bundles::CampfireRef()) {
                    NoteSpitTurn(owner, std::remainder(r->GetAngle().z - fire->GetAngle().z, 2.0f * kPi));
                }
            }
            a_free.spot = SpotOf(r, owner, OnFloorNow());
            a_free.placed = 1;
            LayoutRemember(g_held.ref, a_free, g_held.raise);  // 0.37.0: this spot's piece goes here from now on (re-crafted or re-pitched)
            g_releaseFloor = a_free.spot.floor;  // 0.48.0: set on the surface after the release
            Changed(r, &g_held.fromPos);  // where it stood before counts too (the navmesh there opens up)
            const auto pos = r->GetPosition();
            logger::info("Arrange: built {} {:08X} set down {:.0f},{:.0f},{:.0f} (owner {:08X}, local {:.0f},{:.0f})", label, g_held.ref, pos.x, pos.y, pos.z, owner,
                a_free.spot.x, a_free.spot.y);
            Notify(std::format("{} set down.", label));
            Release();
        }
        void SetDown(bool a_restore)
        {
            auto* r = Ref(g_held.ref);
            if (FireHeld()) {  // 0.47.0: laid again where it was set down
                FireSetDown(a_restore, r);
                Release();
                return;
            }
            if (const auto fit = g_free.find(g_held.ref); r && fit != g_free.end()) {
                SetDownFree(a_restore, fit->second, r);
                return;
            }
            const auto it = g_reg.find(g_held.ref);
            if (r && a_restore) {
                r->SetPosition(g_held.fromPos);
                r->SetAngle(g_held.fromAng);
                Sync3D(r);
                Notify("Put back where it was.");
            } else if (r && it != g_reg.end()) {
                const auto& reg = it->second;
                auto        pos = r->GetPosition();
                const float maxDist = ReachOf(reg.owner, Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter);
                if (std::hypot(pos.x - reg.center.x, pos.y - reg.center.y) > maxDist) {
                    Notify(std::format("Too far from its site (more than {:.0f} m); move it closer.", Settings::Get().arrangeMaxMeters));
                    return;  // keep holding
                }
                Ovr o;
                o.owner = reg.owner;
                ToLocal(reg.heading, pos.x - reg.defPos.x, pos.y - reg.defPos.y, o.dx, o.dy);
                o.dz = pos.z - reg.defPos.z;
                o.dyaw = r->GetAngle().z - reg.defYaw;
                const auto a3 = r->GetAngle();
                o.tilted = std::abs(a3.x) > 0.005f || std::abs(a3.y) > 0.005f ? 1 : 0;
                o.tx = o.tilted ? a3.x : 0.0f;
                o.ty = o.tilted ? a3.y : 0.0f;
                o.floor = OnFloorNow() && !o.tilted ? 1 : 0;  // a leaning piece keeps its exact height (the snap pass would stand it on its low edge)
                g_releaseFloor = o.floor != 0;  // 0.48.0
                if (std::abs(o.dx) < 2.0f && std::abs(o.dy) < 2.0f && std::abs(o.dz) < 2.0f && std::abs(std::remainder(o.dyaw, 2.0f * kPi)) < 0.01f) {
                    g_ovr.erase(reg.key);  // set down on its own spot: no arrangement
                } else if (g_ovr.size() < kMaxOverrides || g_ovr.contains(reg.key)) {
                    g_ovr[reg.key] = o;
                } else {
                    Notify("Too many arranged pieces are saved already; put some back with the reset key first.");
                }
                logger::info("Arrange: {:08X} set down {:.0f},{:.0f},{:.0f} (layout +{:.0f},{:.0f},{:.0f}, turn {:.0f} deg){}", g_held.ref, pos.x, pos.y, pos.z, o.dx,
                    o.dy, o.dz, o.dyaw * 180.0f / kPi, o.floor ? " on the floor" : "");
                Changed(r, &g_held.fromPos);
                Sounds::Play(Sounds::Cue::Place);
                Notify("Set down.");
            }
            Release();
        }
        void ResetHeld()
        {
            auto* r = Ref(g_held.ref);
            if (const auto fit = g_free.find(g_held.ref); r && fit != g_free.end() && LayoutResetPiece(g_held.ref)) {  // 0.37.0: back to its spot, layout forgotten
                Release();
                return;
            }
            if (const auto fit = g_free.find(g_held.ref); r && fit != g_free.end()) {  // 0.28.0: a built piece goes into the stash
                const auto label = LabelOf(fit->second.piece, fit->second.form);
                ToStash(g_held.ref, nullptr, false);
                Sounds::Play(Sounds::Cue::Store);
                Notify(std::format("The {} is stored in the stash.", label));
                Release();
                return;
            }
            const auto it = g_reg.find(g_held.ref);
            if (r && it != g_reg.end()) {
                g_ovr.erase(it->second.key);
                r->SetPosition(it->second.defPos);
                auto ang = r->GetAngle();
                ang.x = 0.0f;
                ang.y = 0.0f;
                ang.z = it->second.defYaw;
                r->SetAngle(ang);
                Sync3D(r);
                Changed(r);
                Notify("Back on its own spot.");
            }
            Release();
        }
        std::int32_t EmptyInto(RE::TESObjectREFR* a_from, RE::TESObjectREFR* a_to)  // a built storage piece's contents go to you
        {
            std::int32_t moved = 0;
            if (!a_from || !a_to || !a_from->GetBaseObject() || !a_from->GetBaseObject()->Is(RE::FormType::Container)) {
                return 0;
            }
            auto inv = a_from->GetInventory();
            for (auto& [obj, data] : inv) {
                auto& [count, entry] = data;
                std::int32_t left = count;
                if (left <= 0) {
                    continue;
                }
                if (entry && entry->extraLists) {
                    std::vector<RE::ExtraDataList*> lists(entry->extraLists->begin(), entry->extraLists->end());
                    for (auto* xl : lists) {
                        const auto n = xl ? std::min(xl->GetCount(), left) : 0;
                        if (n > 0) {
                            a_from->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, a_to);
                            left -= n;
                            moved += n;
                        }
                    }
                }
                if (left > 0) {
                    a_from->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_to);
                    moved += left;
                }
            }
            return moved;
        }
        RE::TESObjectREFR* StashContentsTo(std::uint16_t a_piece, std::uint32_t a_owner);  // 0.37.3 Storage.inl
        // 0.53.3 (Renzo, 3:52 PM: "the missives spawned and when i tore down the camp they were all added to my inventory ... they need to
        // stay isolated in the missive board"): the camp Missive Board's notes belong to the board. Taking the board down (packing the
        // camp, deleting or replacing it) no longer empties it into your pack: its notes go with it (the board posts fresh ones when it
        // stands again). A note in your pack is one you took from the board yourself.
        bool IsMissiveBoardPiece(std::uint16_t a_piece) { return IsCat(a_piece) && std::string_view(Catalog::kPieces[a_piece].label) == "Missive board"; }
        std::int32_t DiscardContents(RE::TESObjectREFR* a_from)
        {
            std::int32_t gone = 0;
            if (!a_from || !a_from->GetBaseObject() || !a_from->GetBaseObject()->Is(RE::FormType::Container)) {
                return 0;
            }
            auto inv = a_from->GetInventory();
            for (auto& [obj, data] : inv) {
                auto& [count, entry] = data;
                std::int32_t left = count;
                if (left <= 0) {
                    continue;
                }
                if (entry && entry->extraLists) {
                    std::vector<RE::ExtraDataList*> lists(entry->extraLists->begin(), entry->extraLists->end());
                    for (auto* xl : lists) {
                        const auto n = xl ? std::min(xl->GetCount(), left) : 0;
                        if (n > 0) {
                            a_from->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kRemove, xl, nullptr);
                            left -= n;
                            gone += n;
                        }
                    }
                }
                if (left > 0) {
                    a_from->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                    gone += left;
                }
            }
            return gone;
        }
        void ToStash(RE::FormID a_ref, const Spot* a_spot, bool a_quiet)
        {
            const auto it = g_free.find(a_ref);
            if (it == g_free.end()) {
                return;
            }
            const auto owner = (a_spot && a_spot->owner) ? a_spot->owner : it->second.spot.owner;
            Stashed st;
            st.piece = it->second.piece;
            st.form = it->second.form;
            RemoveExtras(it->second);
            if (a_spot && a_spot->owner) {
                st.hasSpot = 1;
                st.spot = *a_spot;
            }
            const bool wasPlaced = it->second.placed != 0;
            g_free.erase(it);
            if (auto* r = Ref(a_ref)) {
                if (wasPlaced) {
                    Changed(r);
                }
                auto* to = StashContentsTo(st.piece, owner);  // 0.37.3: a storage chest's things stay with the site
                const bool kept = to && !to->IsPlayerRef();
                if (IsMissiveBoardPiece(st.piece)) {  // 0.53.3: the board's notes go with the board, never into your pack
                    logger::info("Missives: the camp Missive Board {:08X} was taken down; its {} note(s) went with it", a_ref, DiscardContents(r));
                } else if (const auto n = EmptyInto(r, to); n > 0) {
                    logger::info("Storage: {} item(s) from the {} {:08X} into {} {:08X}", n, LabelOf(st.piece, st.form), a_ref, kept ? "site storage" : "your pack", to->GetFormID());
                    if (!a_quiet) {
                        Notify(kept ? std::format("The {}'s {} item{} stay in this site's storage.", LabelOf(st.piece, st.form), n, n == 1 ? "" : "s")
                                    : std::format("You take {} item{} out of the {}.", n, n == 1 ? "" : "s", LabelOf(st.piece, st.form)));
                    }
                }
                r->Disable();
                r->SetDelete(true);
            }
            if (g_stash.size() < kMaxStash) {
                g_stash.push_back(st);
            }
        }
        // a built piece placed at a point (empty: a container comes with nothing in it)
        RE::TESObjectREFR* Spawn(std::uint16_t a_piece, RE::FormID a_form, const RE::NiPoint3& a_pos, float a_yaw)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return nullptr;
            }
            auto* base = BaseOf(a_piece, a_form);
            if (!base) {
                logger::warn("Arrange: piece {} ({}) not found", a_piece, LabelOf(a_piece, a_form));
                return nullptr;
            }
            auto ref = player->PlaceObjectAtMe(base, true);  // persistent: it stands until you store it or the camp packs up
            if (!ref) {
                return nullptr;
            }
            ref->SetPosition(a_pos);
            auto ang = ref->GetAngle();
            ang.x = 0.0f, ang.y = 0.0f, ang.z = a_yaw;
            ref->SetAngle(ang);
            if (WardRadius(a_piece) > 0.0f) {
                ref->SetScale(WardFitAt(a_pos) / kDomeModelRadius);  // 0.37.3: as wide as the foundation under it
            }
            if (base->GetFormID() == kFirePitBase) {
                ref->SetScale(kFirePitScale);
            }
            if (IsCat(a_piece) && std::string_view(Catalog::kPieces[a_piece].label) == "Garden planter") {
                ref->SetScale(0.75f);  // 0.38.0: the Solitude planter (97 tall) at waist height (Garden.inl kSmallPlanterScale)
            }
            if (float sc = 1.0f, z = 0.0f; [&] { bool ped = false; return Shrines::ShrineGeom(base, sc, z, ped); }() && sc != 1.0f) {
                ref->SetScale(sc);  // 0.50.0: a camp shrine at the lair's centre-shrine size (kDeities: Azura's statue at 0.3, the Redguard bowls at 2)
            }
            Sync3D(ref.get());
            if (base->Is(RE::FormType::Container)) {
                auto inv = ref->GetInventory();
                for (auto& [obj, data] : inv) {
                    if (data.first > 0) {
                        ref->RemoveItem(obj, data.first, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                    }
                }
            }
            Free f;
            f.piece = a_piece;
            f.form = IsCat(a_piece) ? 0 : a_form;
            EnsureExtras(f, ref.get());
            g_free[ref->GetFormID()] = f;
            if (IsCat(a_piece) && a_piece < Catalog::kPieces.size()) {
                const std::string_view lbl = Catalog::kPieces[a_piece].label;
                const bool autoTotem = (lbl == "Ward totem" || lbl == "Wayfarer totem");
                if (!autoTotem) {
                    Sites::CampPieceBuilt(a_piece, Catalog::kPieces[a_piece].label);  // 0.37.2: +2 camp points the first time this kind of piece is built
                    ThreeTotems::OnCampPieceBuilt(lbl);
                }
                if (lbl == "Ward totem") {
                    ThreeTotems::SyncTotemVisuals(ref.get(), true);
                } else if (lbl == "Wayfarer totem") {
                    ThreeTotems::SyncTotemVisuals(ref.get(), false);
                } else if (lbl == "Dog bed") {
                    auto* ef = ref->extraList.GetByType<RE::ExtraFlags>();
                    if (!ef) {
                        ef = RE::BSExtraData::Create<RE::ExtraFlags>();
                        ref->extraList.Add(ef);
                    }
                    if (ef) {
                        ef->flags.set(RE::ExtraFlags::Flag::kBlockActivate,
                                      RE::ExtraFlags::Flag::kBlockPlayerActivate,
                                      RE::ExtraFlags::Flag::kBlockActivateText);
                    }
                }
            }
            return ref.get();
        }

        // 0.31.6: the menus that take the keyboard. 0.31.5 gated on UI::GameIsPaused() as well, which another mod (or
        // SkyrimSoulsRE's changed pausing) can leave true or flip while you play; an explicit list can't be wrong that way,
        // and the name of the menu that blocked a press goes to the log.
        const char* BlockedBy()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                return "no UI";
            }
            static const char* const kMenus[] = { "Console", "Console Native UI Menu", "Dialogue Menu", "MessageBoxMenu", "InventoryMenu", "MagicMenu",
                "ContainerMenu", "BarterMenu", "GiftMenu", "FavoritesMenu", "MapMenu", "Journal Menu", "TweenMenu", "Sleep/Wait Menu", "LevelUp Menu", "StatsMenu",
                "Lockpicking Menu", "Book Menu", "Crafting Menu", "Training Menu", "RaceSex Menu", "Loading Menu", "Main Menu", "Credits Menu", "Mist Menu", "TutorialMenu" };
            for (const auto* m : kMenus) {
                if (ui->IsMenuOpen(m)) {
                    return m;
                }
            }
            return nullptr;
        }
        bool InputBlocked() { return BlockedBy() != nullptr; }

        // ---- 0.31.6: the keyboard poll (a second way for a key to arrive, read straight from the keyboard) ----
        // 0.31.5's G never reached the handler in game (no log line at all). Hotkey Central re-promotes itself to the first
        // input sink every few seconds and can swallow keys, so the arrange keys are also read from the keyboard state
        // itself, edge-triggered, while the game window has the focus. A press seen by both goes through once.
        struct KeyApi
        {
            bool           tried{ false };
            SHORT(WINAPI* state)(int){ nullptr };
            UINT(WINAPI* mapKey)(UINT, UINT){ nullptr };
            HWND(WINAPI* foreground)(){ nullptr };
            DWORD(WINAPI* threadOf)(HWND, LPDWORD){ nullptr };
        };
        KeyApi g_api;
        const KeyApi& Api()
        {
            if (!g_api.tried) {
                g_api.tried = true;
                if (HMODULE u = ::LoadLibraryA("user32.dll")) {
                    const auto get = [&](const char* a_name) { return reinterpret_cast<void*>(::GetProcAddress(u, a_name)); };
                    g_api.state = reinterpret_cast<decltype(g_api.state)>(get("GetAsyncKeyState"));
                    g_api.mapKey = reinterpret_cast<decltype(g_api.mapKey)>(get("MapVirtualKeyW"));
                    g_api.foreground = reinterpret_cast<decltype(g_api.foreground)>(get("GetForegroundWindow"));
                    g_api.threadOf = reinterpret_cast<decltype(g_api.threadOf)>(get("GetWindowThreadProcessId"));
                }
                logger::info("Arrange: keyboard poll {} (GetAsyncKeyState {}, MapVirtualKey {}, focus check {})", Settings::Get().arrangeKeyPoll ? "on" : "off",
                    g_api.state ? "ok" : "missing", g_api.mapKey ? "ok" : "missing", g_api.foreground && g_api.threadOf ? "ok" : "missing");
            }
            return g_api;
        }
        bool GameHasFocus()
        {
            const auto& api = Api();
            if (!api.foreground || !api.threadOf) {
                return true;  // cannot tell: read the keys anyway
            }
            const HWND w = api.foreground();
            if (!w) {
                return false;
            }
            DWORD pid = 0;
            api.threadOf(w, &pid);
            return pid == ::GetCurrentProcessId();
        }
        // a DirectInput scan code held down right now (false when the key cannot be mapped)
        bool PolledDown(std::uint32_t a_dik)
        {
            const auto& api = Api();
            if (!api.state || !api.mapKey || a_dik == 0) {
                return false;
            }
            const UINT sc = PlacementMath::WindowsScanCode(a_dik);  // the extended keys (arrows, Page Up, Delete...) carry E0
            const UINT vk = api.mapKey(sc, 3);                                      // MAPVK_VSC_TO_VK_EX
            return vk != 0 && (api.state(static_cast<int>(vk)) & 0x8000) != 0;
        }

bool FoundDeckClamp(std::uint32_t a_owner, float& a_x, float& a_y, float& a_topZ);
#include "ArrangeLive.inl"
#include "FoundationState.inl"
#include "Pitch.inl"  // 0.45.0 the pitch sequence and the fire pit on the campfire
#include "Settle.inl"  // 0.48.0 set-down: static, on the surface; Re-snap camp
#include "BuildKits.inl"
#include "Slots.inl"
#include "Foundation.inl"
#include "Storage.inl"
#include "Garden.inl"  // 0.38.0 the Alchemy totem and the garden planters
#include "Supplies.inl"  // 0.46.0 the Supplies Chest
#include "BenchGuard.inl"  // 0.40.2 the bench exit guard, hold sanity, the menu-key diagnostic

        std::atomic<std::uint32_t>                                 g_sinkDowns{ 0 };  // key-down events the sink has seen in all
        std::atomic<std::uint32_t>                                 g_keyLogs{ 0 };
        std::mutex                                                 g_pollLock;
        std::vector<std::uint32_t>                                 g_pollKeys;         // key-down edges seen by the poll thread
        std::unordered_map<std::uint32_t, clock::time_point>       g_pollAccepted, g_sinkAccepted;
        std::uint32_t                                              g_pollOnlyLogs{ 0 };
        bool                                                       g_sinkFirstLogged{ false };

        // The poll runs on its own thread every 4 ms: a frame can be longer than a quick key press (a 60 ms press was missed
        // when the main thread polled once per frame), and a latch of the edge costs nothing.
        void PollThread()
        {
            std::unordered_map<std::uint32_t, bool> down;
            for (;;) {
                std::this_thread::sleep_for(4ms);
                const auto& st = Settings::Get();
                if (!st.arrange || !st.arrangeKeyPoll) {
                    down.clear();
                    continue;
                }
                if (g_holding && !g_hookOn) {  // 0.32.0: without the dispatch hook a left click still sets the piece down
                    static bool lmb = false;
                    const bool  d = Down(0x01);
                    if (d && !lmb && GameHasFocus()) {
                        PushAct(Act::kConfirm);
                    }
                    lmb = d;
                }
                for (const int k : { st.arrangeKey, st.arrangeTurnLeft, st.arrangeTurnRight, st.arrangeRaise, st.arrangeLower, st.arrangeNearer, st.arrangeFarther, st.arrangeCancel,
                         st.arrangeReset, st.arrangeSnap, st.arrangeAlignKey, st.arrangeDeleteKeys && g_holding ? 0xD3 : 0, st.arrangeDeleteKeys && g_holding ? 0x0E : 0 }) {
                    if (k <= 0) {
                        continue;
                    }
                    const auto code = static_cast<std::uint32_t>(k);
                    const bool d = PolledDown(code);
                    bool&      prev = down[code];
                    if (d && !prev && GameHasFocus()) {
                        std::scoped_lock l(g_pollLock);
                        g_pollKeys.push_back(code);
                    }
                    prev = d;
                }
            }
        }

        bool IsOurs(std::uint32_t a_code)
        {
            const auto& st = Settings::Get();
            const auto  is = [&](int a_k) { return a_k > 0 && a_code == static_cast<std::uint32_t>(a_k); };
            return is(st.arrangeKey) || (g_holding && (is(st.arrangeTurnLeft) || is(st.arrangeTurnRight) || is(st.arrangeRaise) || is(st.arrangeLower) || is(st.arrangeNearer) ||
                                                        is(st.arrangeFarther) || is(st.arrangeCancel) || is(st.arrangeReset) || is(st.arrangeSnap) || is(st.arrangeAlignKey) ||
                                                        (st.arrangeDeleteKeys && (a_code == 0xD3 || a_code == 0x0E))));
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
                if (!a_ev || !Settings::Get().arrange) {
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
                    const auto n = ++g_sinkDowns;
                    if (n == 1) {
                        logger::info("Arrange: the input sink receives key events (first key {:02X})", code);
                    }
                    if (IsOurs(code) && !g_hookOn) {  // 0.32.0: with the dispatch hook the key was taken before any sink
                        std::scoped_lock l(g_keyLock);
                        g_keys.push_back(code);  // the main thread checks the menus and logs the outcome in Tick
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // 0.32.0: set down only where it fits (live placement); the old follow mode sets down anywhere as before
        void Confirm()
        {
            auto* r = Ref(g_held.ref);
            if (r && Settings::Get().arrangeLive) {
                LiveSettle();  // 0.32.1: where it was headed, not where the glide has got to
                const auto f = FitNow(r);
                if (f != LivePlace::Fit::kOk) {
                    SayFit(true);
                    logger::info("Arrange: set-down refused: {}{}", LivePlace::FitText(f), g_live.fitWhy.empty() ? "" : " (" + g_live.fitWhy + ")");
                    return;
                }
            }
            SetDown(false);
        }
        void HandleAct(RE::PlayerCharacter* a_player, Act a_a)
        {
            if (!g_holding) {
                return;
            }
            const auto& st = Settings::Get();
            switch (a_a) {
            case Act::kConfirm: Confirm(); break;
            case Act::kCancel: SetDown(true); break;
            case Act::kWheelUp:
            case Act::kWheelDown:
                {
                    LivePlace::HeldState hs{ g_held.yawOff, g_held.dist, g_held.raise };
                    const auto           mode = LivePlace::WheelMode(Down(0x10), Down(0x11), Down(0x12));
                    LivePlace::ApplyWheel(hs, mode, a_a == Act::kWheelUp ? 1 : -1, st.arrangeTurnStep, st.arrangeFineStep, 20.0f, 4.0f, MinRaise());
                    g_held.yawOff = hs.yawOff, g_held.dist = hs.dist, g_held.raise = hs.raise;
                    break;
                }
            default: break;
            }
        }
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
            const float step = (Down(0x10) ? st.arrangeFineStep : st.arrangeTurnStep) * kPi / 180.0f;  // Shift: fine
            if (st.arrangeDeleteKeys && (a_code == 0xD3 || a_code == 0x0E)) {
                DeleteHeldPiece();  // 0.47.0 (GGMA-196 #15) Slots.inl
            } else if (is(st.arrangeKey)) {
                Confirm();
            } else if (is(st.arrangeSnap)) {
                g_live.snap = !g_live.snap;
                Notify(g_live.snap ? std::format("Snap on ({:.0f} units, {:.0f} degrees).", st.arrangeGrid, st.arrangeSnapAngle) : std::string("Snap off."));
            } else if (is(st.arrangeAlignKey)) {
                g_live.align = !g_live.align;
                Notify(g_live.align ? "Small props lean with the ground." : "Upright.");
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
                g_held.raise = std::max(g_held.raise - 6.0f, MinRaise());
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
        ThreeTotems::SetSyncVisualsCallback([] {
            ThreeTotems::SyncAllVisuals(BuiltRefs("Ward totem"), BuiltRefs("Wayfarer totem"));
        });
        if (auto* dh = RE::TESDataHandler::GetSingleton()) {
            for (std::size_t i = 0; i < g_benches.size(); ++i) {
                g_benches[i] = ::HW::Integrations::LookupFormID(dh, static_cast<RE::FormID>(0x870 + i), "Hearthward.esp");
            }
        }
        // 0.37.0: the move key is back (Fallout 4 style: the piece follows your view, turn it, set it down where it shows).
        // A crafted piece still builds itself into its own spot (Slots.inl); moving it is remembered in the camp's layout.
        if (auto* dev = RE::BSInputDeviceManager::GetSingleton()) {
            dev->AddEventSink<RE::InputEvent*>(InputSink::Get());
            logger::info("Arrange: input sink installed (move key {:02X})", Settings::Get().arrangeKey);
        }
        Api();                  // map the keyboard functions here, on the main thread, before the poll thread uses them
        InstallDispatchHook();  // the wheel, the mouse buttons and Esc while holding
        InstallBenchHook();     // activating a builder workbench opens camp crafting
        InstallKits();          // the camp crafting list's recipes
        SlotsInstall();
        StorageInstall();  // 0.37.3
        GardenInstall();   // 0.38.0
        SuppliesInstall(); // 0.46.0
        BenchGuardInstall();  // 0.40.2
        std::thread(PollThread).detach();
    }

    void Tick(RE::PlayerCharacter* a_player)
    {
        if (!a_player) {
            return;
        }
        const auto now = clock::now();
        if (now >= g_scanAt) {
            g_scanAt = now + 500ms;
            Scan();
        }
        for (const auto& [wid, wf] : g_free) {  // 0.53.9: the wayshrine's collision stays centred (it is not synced to its root any more)
            if (auto* wr = RE::TESForm::LookupByID<RE::TESObjectREFR>(wid); wr && wr->Is3DLoaded() && IsCampWayshrineBase(wr->GetBaseObject())) {
                CentreWayshrine(wr);
            }
        }
        KitTick(a_player);    // crafted kit tokens become pieces in their spots
        SlotsTick(a_player);  // 0.36.0: redeploy after a pitch, old saves' stashed pieces, the retired workbench storage
        StorageTick(a_player);  // 0.37.3: storage chests' fronts, a crafting loan to settle
        BrewTick(a_player, now);    // 0.38.0: Alchemy totems built, camp brews
        BenchGuardTick(a_player, now);  // 0.40.2: leave a bench the game did not, let go of a vanished piece, log a menu key that did nothing
        GardenTick(a_player, now);  // 0.38.0: the planters' plants
        {
            static auto s_totemSyncAt = clock::now() - 2s;
            if (now - s_totemSyncAt >= 1s) {
                s_totemSyncAt = now;
                const auto rwRefs = BuiltRefs("Ward totem");
                const auto wfRefs = BuiltRefs("Wayfarer totem");
                ThreeTotems::SyncAllVisuals(rwRefs, wfRefs);
                if (a_player && !wfRefs.empty()) {
                    if (auto* loc = a_player->GetCurrentLocation()) {
                        auto* cur = loc;
                        while (cur && cur->parentLoc && cur->parentLoc->parentLoc) {
                            cur = cur->parentLoc;
                        }
                        ThreeTotems::OnCampHoldVisited(cur ? cur->GetFormID() : loc->GetFormID());
                    }
                }
            }
        }
        if (!g_snapQueue.empty()) {
            SnapQueue();
        }
        SettleTick(now);  // 0.48.0
        FlushTick(now);   // 0.48.1: every piece on a surface audited after each spawn
        // ---- 0.37.0 the move key (as 0.35.1, without the workshop) ----
        std::vector<std::uint32_t> fromSink;
        {
            std::scoped_lock l(g_keyLock);
            fromSink.swap(g_keys);
        }
        std::vector<std::uint32_t> polled;
        {
            std::scoped_lock l(g_pollLock);
            polled.swap(g_pollKeys);
        }
        std::vector<Act> acts;
        {
            std::scoped_lock l(g_actLock);
            acts.swap(g_acts);
        }
        if (!Settings::Get().arrange) {
            if (g_holding) {
                SetDown(true);
            }
            return;
        }
        const char* blockedBy = BlockedBy();
        const bool  blocked = blockedBy != nullptr;
        std::vector<std::uint32_t> keys;
        const auto                 logKey = [&](std::uint32_t a_code, const char* a_via, const char* a_what) {
            if (g_keyLogs++ < 80) {
                logger::info("Arrange: key {:02X} from the {}: {}", a_code, a_via, a_what);
            }
        };
        for (const auto k : fromSink) {
            g_sinkAccepted[k] = now;
            if (const auto it = g_pollAccepted.find(k); it != g_pollAccepted.end() && now - it->second < 300ms) {
                continue;  // the poll already sent this press
            }
            if (blocked) {
                logKey(k, "input sink", std::format("ignored, {} is open", blockedBy).c_str());
            } else {
                logKey(k, "input sink", "accepted");
                keys.push_back(k);
            }
        }
        for (const auto k : polled) {
            if (!IsOurs(k) || !Settings::Get().arrangeKeyPoll) {  // the turn keys only count while a piece is held
                continue;
            }
            const auto sinkSeen = g_sinkAccepted.find(k);
            if (std::ranges::find(fromSink, k) != fromSink.end() || (sinkSeen != g_sinkAccepted.end() && now - sinkSeen->second < 300ms)) {
                continue;  // the sink delivered it too: once is enough
            }
            if (const auto it = g_pollAccepted.find(k); it != g_pollAccepted.end() && now - it->second < 150ms) {
                continue;  // contact bounce
            }
            if (g_pollOnlyLogs++ < 6) {
                logger::info("Arrange: key {:02X} was pressed but never reached the input sink ({} key presses seen by it so far): another mod handles input first. Using the keyboard poll.", k,
                    g_sinkDowns.load());
            }
            if (blocked) {
                logKey(k, "keyboard poll", std::format("ignored, {} is open", blockedBy).c_str());
            } else {
                g_pollAccepted[k] = now;
                logKey(k, "keyboard poll", "accepted");
                keys.push_back(k);
            }
        }
        for (const auto k : keys) {
            HandleKey(a_player, k);
        }
        if (!blocked) {  // a click or wheel notch that opened a menu does nothing here
            for (const auto a : acts) {
                HandleAct(a_player, a);
            }
        }
        if (g_holding && !blocked) {
            if (a_player->IsInCombat() || a_player->IsDead()) {
                SetDown(true);
                return;
            }
            if (Settings::Get().arrangeLive) {
                LiveFollow(a_player);  // Fallout 4 style
            } else {
                Follow(a_player, false);
            }
            HeldCarry();  // 0.48.0: a held campfire carries its parts; a held spit turns on its fire
        }
    }

    void GiveGuideOnce()
    {
        g_guideWanted = true;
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
    // 0.46.0: take from a site's storage (its storage chests, then its holding container); how many were taken
    std::int32_t TakeFromCampStores(std::uint32_t a_owner, RE::TESBoundObject* a_obj, std::int32_t a_n) { return TakeFromStores(a_owner, a_obj, a_n); }
    // 0.48.0 (GGMA-197 #9/#11): horse feed (Horsefeed, A Horse's Life's sacks and horse foods) and what of it a site's storage holds
    bool IsHorseFeedItem(RE::TESBoundObject* a_obj) { return IsHorseFeed(a_obj); }
    std::int32_t CampFeedCount(std::uint32_t a_owner)
    {
        std::int32_t n = 0;
        for (const auto& [obj, k] : FeedInStores(a_owner)) {
            n += k;
        }
        return n;
    }
    std::int32_t TakeCampFeed(std::uint32_t a_owner, std::int32_t a_n, std::string& a_what)
    {
        std::int32_t taken = 0;
        for (const auto& [obj, k] : FeedInStores(a_owner)) {
            if (taken >= a_n) {
                break;
            }
            const auto got = TakeFromStores(a_owner, obj, std::min(k, a_n - taken));
            if (got > 0) {
                a_what += std::format("{}{} {}", a_what.empty() ? "" : ", ", got, obj->GetName());
                taken += got;
            }
        }
        return taken;
    }

    // ---- 0.28.0: the stash and built pieces ----
    std::vector<StashLine> StashSummary()
    {
        std::vector<StashLine> out;
        for (const auto& st : g_stash) {
            auto it = std::ranges::find_if(out, [&](const StashLine& l) { return l.piece == st.piece && l.form == st.form; });
            if (it == out.end()) {
                out.push_back(StashLine{ st.piece, 0, 0, st.form, LabelOf(st.piece, st.form) });
                it = out.end() - 1;
            }
            ++it->count;
            it->spotted += st.hasSpot;
        }
        std::ranges::sort(out, [](const StashLine& a, const StashLine& b) { return a.piece != b.piece ? a.piece < b.piece : a.label < b.label; });
        return out;
    }
    std::size_t StashCount() { return g_stash.size(); }
    std::size_t FreeCount() { return g_free.size(); }
    std::size_t RememberedReady()
    {
        Scan();
        const auto now = clock::now();
        return static_cast<std::size_t>(std::ranges::count_if(g_stash, [&](const Stashed& st) {
            const auto it = g_frames.find(st.spot.owner);
            return st.hasSpot && it != g_frames.end() && now - it->second.seen < 5s;
        }));
    }
    bool TakeFromStash(std::uint16_t a_piece)
    {
        auto it = std::ranges::find_if(g_stash, [&](const Stashed& st) { return st.piece == a_piece && !st.hasSpot; });
        if (it == g_stash.end()) {
            it = std::ranges::find_if(g_stash, [&](const Stashed& st) { return st.piece == a_piece; });
        }
        if (it == g_stash.end() || !IsCat(a_piece)) {
            return false;
        }
        g_stash.erase(it);
        return true;
    }
    void AddToStash(std::uint16_t a_piece)
    {
        if (a_piece < Catalog::kPieces.size() && g_stash.size() < kMaxStash) {
            g_stash.push_back(Stashed{ a_piece, 0, {} });
        }
    }
    void StashForm(RE::FormID a_base, std::uint32_t a_owner, float a_x, float a_y, float a_z, float a_yaw)
    {
        if (!a_base || g_stash.size() >= kMaxStash) {
            return;
        }
        Stashed st;
        st.piece = kFormPiece;
        st.form = a_base;
        // a catalog form becomes that catalog piece (a migrated lantern gets its light)
        if (auto* dh = RE::TESDataHandler::GetSingleton()) {
            for (std::size_t i = 0; i < Catalog::kPieces.size(); ++i) {
                auto* f = CatalogForm(Catalog::kPieces[i].id);
                if (f && f->GetFormID() == a_base) {
                    st.piece = static_cast<std::uint16_t>(i);
                    st.form = 0;
                    break;
                }
            }
        }
        if (a_owner && std::isfinite(a_x) && std::isfinite(a_y) && std::isfinite(a_z) && std::isfinite(a_yaw)) {
            st.hasSpot = 1;
            st.spot = Spot{ a_owner, a_x, a_y, a_z, a_yaw, 1 };
        }
        g_stash.push_back(st);
    }
    std::size_t PlacedInCat(std::size_t a_cat)
    {
        return static_cast<std::size_t>(std::ranges::count_if(g_free, [&](const auto& kv) {
            return kv.second.placed && IsCat(kv.second.piece) && Catalog::kPieces[kv.second.piece].cat == a_cat;
        }));
    }
    std::size_t PlacedTotal()
    {
        return static_cast<std::size_t>(std::ranges::count_if(g_free, [](const auto& kv) { return kv.second.placed != 0; }));
    }
    bool PlaceFromStash(std::uint16_t a_piece, RE::FormID a_form)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || g_holding) {
            return false;
        }
        // a piece without a remembered spot first (a remembered one is kept for "put back as they were")
        auto same = [&](const Stashed& st) { return st.piece == a_piece && (IsCat(a_piece) || st.form == a_form); };
        auto it = std::ranges::find_if(g_stash, [&](const Stashed& st) { return same(st) && !st.hasSpot; });
        if (it == g_stash.end()) {
            it = std::ranges::find_if(g_stash, same);
        }
        if (it == g_stash.end()) {
            return false;
        }
        const float h = player->GetAngleZ();
        const auto  pp = player->GetPosition();
        auto*       r = Spawn(a_piece, it->form, RE::NiPoint3{ pp.x + std::sin(h) * 180.0f, pp.y + std::cos(h) * 180.0f, pp.z }, h + kPi);
        if (!r) {
            Notify("That piece cannot be placed here.");
            return false;
        }
        g_stash.erase(it);
        Hold(player, r);
        g_held.dist = 180.0f;
        g_held.raise = 0.0f;
        g_held.yawOff = kPi;  // facing you
        return true;
    }
    // 0.36.2: the camp's builder bench is part of the basic camp; a bench crafted in 0.36.0/0.36.1 (stashed or standing) is retired
    std::size_t RetireCraftedBenches()
    {
        const auto isBench = [](std::uint16_t a_piece) { return a_piece < Catalog::kPieces.size() && Catalog::kPieces[a_piece].id == 0x80000874u; };
        std::size_t n = std::erase_if(g_stash, [&](const Stashed& st) { return st.piece != kFormPiece && isBench(st.piece); });
        for (auto it = g_free.begin(); it != g_free.end();) {
            if (it->second.piece != kFormPiece && isBench(it->second.piece)) {
                if (auto* r = Ref(it->first)) {
                    r->Disable();
                    r->SetDelete(true);
                }
                it = g_free.erase(it);
                ++n;
            } else {
                ++it;
            }
        }
        if (n > 0) {
            logger::info("Arrange: {} crafted builder bench(es) retired (the basic camp has its own)", n);
        }
        return n;
    }
    std::int32_t PutBackRemembered()
    {
        RetireCraftedBenches();
        Scan();
        const auto   now = clock::now();
        std::int32_t n = 0;
        // 0.45.0 (pitch sequence): structures first, then floors, stations and furniture, lights and decor, the fire pit last
        std::stable_sort(g_stash.begin(), g_stash.end(), [](const Stashed& a, const Stashed& b) { return PitchRank(a) < PitchRank(b); });
        std::set<std::uint32_t> pitOwners;
        for (auto it = g_stash.begin(); it != g_stash.end();) {
            const auto fit = it->hasSpot ? g_frames.find(it->spot.owner) : g_frames.end();
            if (fit == g_frames.end() || now - fit->second.seen >= 5s) {
                ++it;
                continue;
            }
            const auto& f = fit->second;
            float       wx = 0.0f, wy = 0.0f;
            ToWorld(f.heading, it->spot.x, it->spot.y, wx, wy);
            const RE::NiPoint3 pos{ f.center.x + wx, f.center.y + wy, f.center.z + it->spot.z };
            auto*              r = Spawn(it->piece, it->form, pos, f.heading + it->spot.yaw);
            if (!r) {
                ++it;
                continue;
            }
            auto& fr = g_free[r->GetFormID()];
            fr.placed = 1;
            fr.spot = it->spot;
            Changed(r);
            if (IsFireCentredRef(r)) {
                pitOwners.insert(it->spot.owner);
            } else if (it->spot.floor) {
                g_snapQueue.emplace_back(r->GetFormID(), clock::now() + 10s);
            }
            PitchCheckQueue(r->GetFormID());
            it = g_stash.erase(it);
            ++n;
        }
        for (const auto owner : pitOwners) {
            CentrePitsOnFire(owner, "put back after the pitch");
        }
        logger::info("Arrange: {} built piece(s) put back where they stood (in pitch order; each is checked against its spot)", n);
        return n;
    }
    std::size_t ForgetCampPieces()
    {
        const auto camp = OwnerId('C', "4");
        const auto n = std::erase_if(g_stash, [camp](const Stashed& st) { return !st.hasSpot || st.spot.owner == camp; });  // no spot: SlotsTick would build it in
        logger::info("Arrange: {} packed camp piece(s) forgotten (reset camp to basic)", n);
        return n;
    }
    // 0.53.5 remote break-down (Bundles::RemoteBreakDown): every reference this owner's camp holds (built pieces and their lights and
    // flames, the foundation's parts); true for a storage container (its contents go to your pack if it is taken down later)
    std::vector<std::pair<RE::FormID, bool>> OwnedRefs(std::uint32_t a_owner)
    {
        std::vector<std::pair<RE::FormID, bool>> v;
        for (const auto& [id, f] : g_free) {
            if (!f.placed || f.spot.owner != a_owner) {
                continue;
            }
            auto*      b = BaseOf(f.piece, f.form);
            const bool chest = b && b->Is(RE::FormType::Container) && !IsMissiveBoardPiece(f.piece);  // the board's notes go with it
            v.emplace_back(id, chest);
            for (const auto e : f.extras) {
                if (e) {
                    v.emplace_back(e, false);
                }
            }
        }
        if (const auto it = g_found.find(a_owner); it != g_found.end()) {
            for (const auto id : it->second.parts) {
                v.emplace_back(id, false);
            }
            for (const auto id : it->second.dress) {
                v.emplace_back(id, false);
            }
        }
        return v;
    }
    // built pieces of this owner whose references are not in memory (their cell unloaded): into the stash with their spots, as
    // OwnerGone does for the ones it can see (it needs their position)
    std::size_t OwnerGoneUnloaded(std::uint32_t a_owner)
    {
        std::vector<std::pair<RE::FormID, Spot>> go;
        for (const auto& [id, f] : g_free) {
            if (f.placed && f.spot.owner == a_owner && !Ref(id)) {
                go.emplace_back(id, f.spot);
            }
        }
        for (const auto& [id, sp] : go) {
            ToStash(id, &sp, true);
        }
        if (!go.empty()) {
            logger::info("Arrange: {} built piece(s) of an unloaded camp stashed with their spots (remote break-down)", go.size());
        }
        return go.size();
    }
    void OwnerGone(const RE::NiPoint3& a_center, float a_radius, std::uint32_t a_newOwner)
    {
        std::vector<std::pair<RE::FormID, Spot>> go;
        for (const auto& [id, f] : g_free) {
            auto* r = Ref(id);
            if (!r || (g_holding && id == g_held.ref)) {
                continue;
            }
            const auto pos = r->GetPosition();
            if (std::hypot(pos.x - a_center.x, pos.y - a_center.y) <= a_radius) {
                auto sp = f.placed ? f.spot : Spot{};
                if (a_newOwner && sp.owner) {
                    sp.owner = a_newOwner;
                }
                go.emplace_back(id, sp);
            }
        }
        for (const auto& [id, sp] : go) {
            ToStash(id, &sp, true);
        }
        if (!go.empty()) {
            Notify(std::format("{} built piece{} packed up; {}.", go.size(), go.size() == 1 ? "" : "s",
                "they stand again where they were when you pitch the camp"));
            logger::info("Arrange: {} built piece(s) stashed with their spots (site packed up)", go.size());
        }
    }
    // 0.32.2: the workbench's own recipes (style dedications, base upgrades, a lair's upgrades): how many you can make now,
    // and the game's crafting menu for them (the activation passes through the hook once)
    std::int32_t BenchRecipesReady()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* kw = dh ? ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, 0x880, "Hearthward.esp") : nullptr;
        if (!kw || !player) {
            return 0;
        }
        std::int32_t n = 0;
        for (auto* co : dh->GetFormArray<RE::BGSConstructibleObject>()) {
            if (co && co->benchKeyword == kw && co->createdItem && co->conditions.IsTrue(player, player)) {
                ++n;
            }
        }
        return n;
    }
    void OpenBenchRecipes(RE::FormID a_bench)
    {
        SKSE::GetTaskInterface()->AddTask([a_bench] {
            auto* r = Ref(a_bench);
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!r || !player) {
                return;
            }
            g_benchPass = a_bench;
            r->ActivateRef(player, 0, nullptr, 1, false);
            g_benchPass = 0;
        });
    }

    bool HoldRef(RE::FormID a_ref)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* r = Ref(a_ref);
        if (!player || !r || g_holding || !(g_reg.contains(a_ref) || g_free.contains(a_ref))) {
            return false;
        }
        Hold(player, r);
        return g_holding;
    }

    // 0.50.0: a built Prayer mat (Rug12, 66 x 153, flat) under this point: within its outline (in its own frame, a hand's width of slack) and
    // close to its surface. Wintersun's prayer furniture is put down where you stand, so its position is where you pray.
    RE::TESBoundObject* CatalogForm(std::uint32_t a_id)
    {
        if (a_id & Catalog::kMS) {
            return Missives::BoardBase();  // custom compact HW_CampMissiveBoard CONT when Missives is active
        }
        if (a_id & Catalog::kCOS) {
            if (!::HW::Integrations::On(::HW::Integrations::Mod::kCloaks)) {
                return nullptr;
            }
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh) {
                return nullptr;
            }
            const auto lid = Catalog::LocalOf(a_id);
            for (const char* plug : { "Cloaks - No Imperial.esp", "Cloaks.esp" }) {
                if (auto* f = AsBound(::HW::Integrations::LookupForm(dh, lid, plug))) {
                    return f;
                }
            }
            return nullptr;
        }
        if (a_id == kFirePitBase) {
            if (auto* ch = CampfireHearthForm()) {
                return ch;  // custom Nordic CampfireHearth.nif STAT at 1:1 scale
            }
        }
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (a_id == 0x000BD06Eu && dh) {  // Ward totem -> interactive 5-layer RunicWardTotem.nif ACTI (fallback STAT)
            if (auto* rwa = AsBound(::HW::Integrations::LookupForm(dh, ThreeTotems::kRunicWardTotemActi, "Hearthward.esp"))) {
                return rwa;
            }
            if (auto* rw = AsBound(::HW::Integrations::LookupForm(dh, kRunicWardTotemStat, "Hearthward.esp"))) {
                return rw;
            }
        }
        if (a_id == 0x80000F88u && dh) {  // Wayfarer totem -> interactive 5-layer WayfarerTotem.nif ACTI (fallback STAT)
            if (auto* wfa = AsBound(::HW::Integrations::LookupForm(dh, ThreeTotems::kWayfarerTotemActi, "Hearthward.esp"))) {
                return wfa;
            }
            if (auto* wf = AsBound(::HW::Integrations::LookupForm(dh, kWayfarerTotemStat, "Hearthward.esp"))) {
                return wf;
            }
        }
        if (a_id == 0x0008074Cu && dh) {  // 0.55.8: Dog bed -> HW_CampDogBed STAT (never shows "E Activate"), soft-copying ADLDogBedRed.nif from ADogsLife.esp
            if (auto* bedStat = ::HW::Integrations::LookupForm<RE::TESObjectSTAT>(dh, kCampDogBedStat, "Hearthward.esp")) {
                static bool s_dogBedModelCopied = false;
                if (!s_dogBedModelCopied) {
                    s_dogBedModelCopied = true;
                    if (auto* db = ::HW::Integrations::LookupForm<RE::TESObjectACTI>(dh, 0x0B1C32u, "ADogsLife.esp")) {
                        const char* m = db->GetModel();
                        if (m && m[0]) {
                            bedStat->SetModel(m);
                            bedStat->boundData = db->boundData;
                            logger::info("Arrange: HW_CampDogBed STAT using A Dog's Life mesh '{}'", m);
                        }
                    }
                }
                return bedStat;
            }
        }
        // 0.55.4 (Renzo: "prayer mat wont place"): the Prayer mat is the Rug12 STAT itself. 0.54.0 swapped it for Wintersun's
        // FURN WSN F943, which is "Cancel Meditation", a marker with no mesh: the mat was built and set down invisible, and every
        // later craft was refused as "already stands". Wintersun puts its own prayer furniture down where you pray; the mat
        // only has to be under you (PrayerMatUnder). Old invisible mats are swapped for the rug in Scan (SwapInvisiblePrayerMats).
        return dh ? AsBound(::HW::Integrations::LookupForm(dh, Catalog::LocalOf(a_id), Catalog::PluginOf(a_id))) : nullptr;
    }
    std::vector<RE::TESObjectREFR*> BuiltRefs(std::string_view a_label)
    {
        std::vector<RE::TESObjectREFR*> out;
        for (const auto& [id, f] : g_free) {
            if (IsCat(f.piece) && std::string_view(Catalog::kPieces[f.piece].label) == a_label) {
                if (auto* r = Ref(id); r && !r->IsDisabled() && !r->IsDeleted()) {
                    out.push_back(r);
                }
            }
        }
        return out;
    }
    bool PrayerMatUnder(const RE::NiPoint3& a_pos)
    {
        constexpr float kHalfX = 33.0f + 24.0f, kHalfY = 77.0f + 24.0f, kDz = 64.0f;
        for (const auto& [id, f] : g_free) {
            if (!IsCat(f.piece) || std::string_view(Catalog::kPieces[f.piece].label) != "Prayer mat") {
                continue;
            }
            auto* r = Ref(id);
            if (!r || r->IsDisabled() || r->IsDeleted()) {
                continue;
            }
            const auto  c = r->GetPosition();
            const float yaw = r->GetAngleZ(), dx = a_pos.x - c.x, dy = a_pos.y - c.y;
            const float lx = dx * std::cos(yaw) - dy * std::sin(yaw), ly = dx * std::sin(yaw) + dy * std::cos(yaw);
            if (std::abs(lx) <= kHalfX && std::abs(ly) <= kHalfY && std::abs(a_pos.z - c.z) <= kDz) {
                logger::info("Prayer mat {:08X} under the prayer (local {:.0f}, {:.0f}, dz {:.0f})", id, lx, ly, a_pos.z - c.z);
                return true;
            }
        }
        return false;
    }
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
                ang.x = 0.0f;
                ang.y = 0.0f;
                ang.z = r.defYaw;
                ref->SetAngle(ang);
                Sync3D(ref);
                Changed(ref);
            }
            ++n;
        }
        logger::info("Arrange: {} piece(s) put back on their layout spots", n);
        return n;
    }

    // ---- 0.30.0 ----
    Change LastChange() { return g_change; }
    void   SetReach(std::uint32_t a_owner, float a_units) { g_reach[a_owner] = a_units; }
    std::vector<RE::FormID> FreeRefsWithin(const RE::NiPoint3& a_center, float a_radius)
    {
        std::vector<RE::FormID> out;
        for (const auto& [id, f] : g_free) {
            auto* r = f.placed ? Ref(id) : nullptr;
            if (r && !r->IsDisabled() && std::hypot(r->GetPositionX() - a_center.x, r->GetPositionY() - a_center.y) <= a_radius) {
                out.push_back(id);
            }
        }
        return out;
    }
    std::array<std::uint16_t, 8> RolesWithin(const RE::NiPoint3& a_center, float a_radius)
    {
        std::array<std::uint16_t, 8> n{};
        for (const auto id : FreeRefsWithin(a_center, a_radius)) {
            const auto& f = g_free[id];
            if (IsCat(f.piece) && Catalog::kPieces[f.piece].role < n.size()) {
                ++n[Catalog::kPieces[f.piece].role];
            }
        }
        return n;
    }
    float FarthestWithin(const RE::NiPoint3& a_center, float a_radius)
    {
        float far_ = 0.0f;
        for (const auto id : FreeRefsWithin(a_center, a_radius)) {
            if (auto* r = Ref(id)) {
                far_ = std::max(far_, std::hypot(r->GetPositionX() - a_center.x, r->GetPositionY() - a_center.y));
            }
        }
        return far_;
    }
    std::vector<RE::FormID> PlacedBases()
    {
        std::vector<RE::FormID> out;
        for (const auto& [id, f] : g_free) {
            if (!f.placed) {
                continue;
            }
            if (auto* b = BaseOf(f.piece, f.form)) {
                out.push_back(b->GetFormID());
            }
        }
        return out;
    }
    bool        IsFree(RE::FormID a_ref) { return g_free.contains(a_ref); }
    std::size_t CountForm(RE::FormID a_base)
    {
        std::size_t n = 0;
        for (const auto& st : g_stash) {
            auto* b = BaseOf(st.piece, st.form);
            n += b && b->GetFormID() == a_base;
        }
        for (const auto& [id, f] : g_free) {
            auto* b = BaseOf(f.piece, f.form);
            n += b && b->GetFormID() == a_base;
        }
        return n;
    }
    std::string KitDescription(RE::FormID a_kit)
    {
        return KitDescText(a_kit);
    }
    std::vector<std::array<std::string, 3>> TestSlots() { return SlotTests(); }
    std::vector<std::array<std::string, 3>> TestGarden() { return GardenTests(); }  // 0.38.0
    std::vector<std::array<std::string, 3>> TestWell()  // 0.41.0 the camp well: its forms and Tears of Kyne's path (CampWell.cpp), its piece and spot
    {
        auto       out = CampWell::Tests();
        const auto wi = PieceByLabel("Camp well");
        const auto* g = IsCat(wi) ? SlotGroupOf(wi) : nullptr;
        out.push_back({ IsCat(wi) && g ? "PASS" : "FAIL", "the camp well is a catalog piece with its own spot",
            IsCat(wi) ? std::format("rank {}, spot group '{}' ({} spot{})", Catalog::kCats[Catalog::kPieces[wi].cat].rank, g ? g->name : "none", g ? g->spots.size() : 0,
                            g && g->spots.size() == 1 ? "" : "s") :
                        std::string("missing from the catalog") });
        out.push_back({ "INFO", "the camp well's water", CampWell::StatusLine() });
        return out;
    }
    std::vector<std::string>                GardenStatus()
    {
        std::scoped_lock lk(g_gardenLineLock);
        return g_gardenLines;
    }
    void RenameOwner(std::uint32_t a_from, std::uint32_t a_to)
    {
        std::size_t n = 0;
        for (auto& [id, f] : g_free) {
            if (f.spot.owner == a_from) {
                f.spot.owner = a_to;
                ++n;
            }
        }
        for (auto& st : g_stash) {
            if (st.hasSpot && st.spot.owner == a_from) {
                st.spot.owner = a_to;
                ++n;
            }
        }
        if (const auto it = g_frames.find(a_from); it != g_frames.end()) {
            g_frames[a_to] = it->second;
        }
        GardenRenameOwner(a_from, a_to);  // 0.38.0: the planters' plots and the Alchemy totem follow
        logger::info("Arrange: {} piece(s) now belong to owner {:08X} (was {:08X})", n, a_to, a_from);
    }
    RE::FormID PlaceFreeAt(std::uint16_t a_piece, RE::FormID a_form, const RE::NiPoint3& a_pos, float a_yaw)
    {
        Scan();
        const auto owner = NearestOwner(a_pos, Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter);
        if (!owner) {
            return 0;
        }
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* r = Spawn(a_piece, a_form, a_pos, a_yaw);
        if (!r || !player) {
            return 0;
        }
        const float floor = FloorAt(r, a_pos.x, a_pos.y, a_pos.z);
        r->SetPosition(RE::NiPoint3{ a_pos.x, a_pos.y, floor + BottomOffset(r) });
        auto& f = g_free[r->GetFormID()];
        f.placed = 1;
        f.spot = SpotOf(r, owner, true);
        MoveExtras(f, r);
        Changed(r);
        return r->GetFormID();
    }
    bool FreeInfo(RE::FormID a_ref, std::uint16_t& a_piece, RE::FormID& a_form, bool& a_extras)
    {
        const auto it = g_free.find(a_ref);
        if (it == g_free.end() || !it->second.placed) {
            return false;
        }
        a_piece = it->second.piece;
        a_form = it->second.form;
        a_extras = it->second.extras[0] || it->second.extras[1] || (it->second.piece < Catalog::kPieces.size() && Catalog::kPieces[it->second.piece].extras[0].id);
        return true;
    }
    bool MoveFreeTo(RE::FormID a_ref, const RE::NiPoint3& a_pos)
    {
        auto* r = Ref(a_ref);
        const auto it = g_free.find(a_ref);
        if (!r || it == g_free.end()) {
            return false;
        }
        const auto from = r->GetPosition();
        const float floor = FloorAt(r, a_pos.x, a_pos.y, a_pos.z);
        r->SetPosition(RE::NiPoint3{ a_pos.x, a_pos.y, floor + BottomOffset(r) });
        if (const auto owner = NearestOwner(r->GetPosition(), Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter)) {
            it->second.spot = SpotOf(r, owner, true);
        }
        MoveExtras(it->second, r);
        Changed(r, &from);
        return true;
    }

    // 0.31.3 test mode: a key press through the same handler the input sink uses (no input is sent)
    void TestKey(std::uint32_t a_code)
    {
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            HandleKey(player, a_code);
        }
    }
    void TestLook(RE::FormID a_ref) { g_testLook = a_ref; }
    std::string TestKeyPoll(bool& a_ok)
    {
        const auto& api = Api();
        const auto  vk = api.mapKey ? api.mapKey(0x22, 3) : 0u;        // G
        const auto  pgup = api.mapKey ? api.mapKey(0xE000u | 0x49u, 3) : 0u;  // Page Up (0xC9 - 0x80 = 0x49 with the extended prefix)
        a_ok = api.state && api.mapKey && vk == 0x47 && PlacementMath::WindowsScanCode(0xC9) == (0xE000u | 0x49u);
        return std::format("GetAsyncKeyState {}, MapVirtualKey G -> {:#x} (want 0x47), Page Up -> {:#x}, focus {}, sink key-downs seen {}, menu block now: {}", api.state ? "ok" : "missing", vk, pgup,
            GameHasFocus(), g_sinkDowns.load(), BlockedBy() ? BlockedBy() : "none");
    }

    bool TestRegistered(RE::FormID a_ref)
    {
        Scan();
        return g_reg.contains(a_ref) || g_free.contains(a_ref);
    }
    bool TestHeld(RE::FormID& a_ref, float& a_yawOff, float& a_raise, float& a_dist)
    {
        a_ref = g_holding ? g_held.ref : 0;
        a_yawOff = g_held.yawOff;
        a_raise = g_held.raise;
        a_dist = g_held.dist;
        return g_holding;
    }

    void TestAim(const RE::NiPoint3* a_eye, const RE::NiPoint3* a_dir)
    {
        g_testAim = a_eye && a_dir;
        if (g_testAim) {
            g_testEye = *a_eye;
            g_testDir = *a_dir;
        }
    }
    void TestSetHeld(float a_dist, float a_raise, float a_yawOff)
    {
        g_held.dist = a_dist;
        g_held.raise = a_raise;
        g_held.yawOff = a_yawOff;
    }
    LiveProbe TestLiveFrame()
    {
        LiveProbe pr;
        pr.hook = g_hookOn;
        pr.leanSigns = std::format("forward {}{}, side {}{}", g_tiltSign.x, g_tiltSign.xKnown ? " (seen in game)" : "", g_tiltSign.y, g_tiltSign.yKnown ? " (seen in game)" : "");
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!g_holding || !player) {
            return pr;
        }
        LiveFollow(player);
        auto* r = Ref(g_held.ref);
        pr.holding = g_holding;
        if (!r) {
            return pr;
        }
        pr.pos = r->GetPosition();
        const auto a = r->GetAngle();
        pr.yaw = a.z, pr.tiltX = a.x, pr.tiltY = a.y;
        pr.fit = static_cast<int>(g_live.fit);
        pr.why = g_live.fitWhy;
        pr.collision = !CollisionOff();
        if (const auto* root = r->Get3D()) {
            pr.drawnGap = root->world.translate.GetDistance(pr.pos);
        }
        RayHit     down;
        const auto skip = SkipOf(g_held.ref);
        if (CastRay(r->GetParentCell(), { pr.pos.x, pr.pos.y, pr.pos.z + 200.0f }, { pr.pos.x, pr.pos.y, pr.pos.z - 1400.0f }, skip, down)) {
            pr.bottomGap = pr.pos.z - BottomOffset(r) - down.p.z;
        } else {
            pr.bottomGap = 9999.0f;
        }
        return pr;
    }
    int TestFitAt(const RE::NiPoint3& a_pos, float a_yaw, std::string& a_why)
    {
        auto* r = g_holding ? Ref(g_held.ref) : nullptr;
        if (!r) {
            a_why = "nothing held";
            return -1;
        }
        return static_cast<int>(CheckFit(r, a_pos, a_yaw, true, 0.0f, a_why));
    }
    void TestAct(int a_act)
    {
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            HandleAct(player, static_cast<Act>(std::clamp(a_act, 0, 3)));
        }
    }
    void        TestToggleSnap() { g_live.snap = !g_live.snap; }
    const char* TestFitText(int a_fit) { return a_fit < 0 ? "-" : LivePlace::FitText(static_cast<LivePlace::Fit>(a_fit)); }

    std::string HelpText()
    {
        if (Settings::Get().arrangeLive) {
            return LiveHelp();
        }
        const auto& st = Settings::Get();
        auto        k = [](int a_code) -> std::string { return KeyMap::Name(a_code); };
        return std::format("{}: set down. {} {}: turn. {} {}: height. {} {}: distance. {}: cancel. {}: own spot (a built piece: into the stash).", k(st.arrangeKey), k(st.arrangeTurnLeft),
            k(st.arrangeTurnRight), k(st.arrangeRaise), k(st.arrangeLower), k(st.arrangeNearer), k(st.arrangeFarther), k(st.arrangeCancel), k(st.arrangeReset));
    }

    // ---- co-save HWA1 v3: overrides, the registry, then (v2) the stash and the built pieces, (v3) their forms and lights ----
    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (g_holding) {  // a save while holding keeps the piece where it was picked up
            if (auto* r = Ref(g_held.ref)) {
                r->SetPosition(g_held.fromPos);
                r->SetAngle(g_held.fromAng);
                if (const auto fit = g_free.find(g_held.ref); fit != g_free.end()) {
                    MoveExtras(fit->second, r);
                }
            }
            Release();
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
        // v2: the stash, then the built pieces standing in the world
        auto wSpot = [&](const Spot& a_s) {
            a_intfc->WriteRecordData(a_s.owner);
            a_intfc->WriteRecordData(a_s.x), a_intfc->WriteRecordData(a_s.y), a_intfc->WriteRecordData(a_s.z), a_intfc->WriteRecordData(a_s.yaw);
            a_intfc->WriteRecordData(a_s.floor);
        };
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_stash.size()));
        for (const auto& st : g_stash) {
            a_intfc->WriteRecordData(st.piece);
            a_intfc->WriteRecordData(st.hasSpot);
            wSpot(st.spot);
            a_intfc->WriteRecordData(st.form);  // v3
        }
        std::vector<std::pair<RE::FormID, Free>> freeLive;
        for (const auto& kv : g_free) {
            if (Ref(kv.first)) {
                freeLive.push_back(kv);
            }
        }
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(freeLive.size()));
        for (const auto& [id, f] : freeLive) {
            a_intfc->WriteRecordData(id);
            a_intfc->WriteRecordData(f.piece);
            a_intfc->WriteRecordData(f.placed);
            wSpot(f.spot);
            a_intfc->WriteRecordData(f.form);  // v3
            a_intfc->WriteRecordData(f.extras[0]), a_intfc->WriteRecordData(f.extras[1]);
        }
        // v4 (0.32.0): the lean of arranged spots set down leaning with the surface
        std::uint32_t nt = 0;
        for (const auto& kv : g_ovr) {
            nt += kv.second.tilted ? 1 : 0;
        }
        a_intfc->WriteRecordData(nt);
        for (const auto& [key, o] : g_ovr) {
            if (o.tilted) {
                a_intfc->WriteRecordData(key);
                a_intfc->WriteRecordData(o.tx), a_intfc->WriteRecordData(o.ty);
            }
        }
        logger::info("Co-save: HWA1 v{}: {} arranged spot(s) ({} leaning), {} known piece(s), {} in the stash, {} built piece(s) placed", kVersion, n, nt, live.size(), g_stash.size(),
            freeLive.size());
        // 0.32.2: the debug menu's camp options, this save only (written only when one is on)
        if ((g_debug.freeCost || g_debug.freeRank || g_debug.rank >= 0 || g_debug.road > 0) && a_intfc->OpenRecord(kDebugRecord, 2)) {
            const std::uint8_t fc = g_debug.freeCost ? 1 : 0, fr = g_debug.freeRank ? 1 : 0;
            a_intfc->WriteRecordData(fc), a_intfc->WriteRecordData(fr), a_intfc->WriteRecordData(g_debug.rank), a_intfc->WriteRecordData(g_debug.road);
            logger::info("Co-save: HWD1 debug: free cost {}, no rank gates {}, camp rank override {}, road steps forced {}", g_debug.freeCost, g_debug.freeRank, g_debug.rank, g_debug.road);
        }
        FoundSave(a_intfc);  // 0.37.0 HWF1
        StorageSave(a_intfc);  // 0.37.3 HWQ1
        GardenSave(a_intfc);   // 0.38.0 HWN1 (planted plots), HWX1 (Alchemy totems, camp brews)
    }
    DebugCamp& Debug() { return g_debug; }
    float FoundationLift(std::uint32_t a_owner)
    {
        const auto it = g_found.find(a_owner);
        return it != g_found.end() && it->second.up ? FoundLiftOf(it->second) : 0.0f;
    }
    void FoundationPitched(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws, bool a_leveled)
    {
        FoundPitchedImpl(a_owner, a_center, a_heading, a_ws, a_leveled);
    }
    std::string FoundationCheck(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws, bool a_leveled)
    {
        return FoundCheckImpl(a_owner, a_center, a_heading, a_ws, a_leveled);
    }
    void FoundationPacked(std::uint32_t a_owner) { FoundPackedImpl(a_owner); }
    std::string FoundationClearAt(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws)
    {
        return FoundClearAtImpl(a_owner, a_center, a_heading, a_ws);
    }
    bool FoundationTopAt(float a_x, float a_y, float& a_z) { return FoundTopAt(a_x, a_y, a_z); }
    bool IsFoundationPart(RE::FormID a_ref) { return FoundIsPart(a_ref); }
    bool CampfireTurn(std::uint32_t a_owner, float& a_rad)
    {
        const auto it = g_fireTurn.find(a_owner);
        if (it == g_fireTurn.end()) {
            return false;
        }
        a_rad = it->second;
        return true;
    }
    bool CampfireSpot(std::uint32_t a_owner, float& a_x, float& a_y)
    {
        const auto it = g_fireAt.find(a_owner);
        if (it == g_fireAt.end()) {
            return false;
        }
        a_x = it->second.first, a_y = it->second.second;
        return true;
    }
    // 0.37.4: a stone fire pit stands (a built piece of its base that is up and enabled)
    bool FirePitStanding()
    {
        for (const auto& [id, f] : g_free) {
            auto* r = f.placed ? Ref(id) : nullptr;
            auto* b = r ? r->GetBaseObject() : nullptr;
            if (IsFirePitBase(b) && !r->IsDeleted() && !r->IsDisabled()) {
                return true;
            }
        }
        return false;
    }
    void FoundationFit(std::uint32_t a_owner, float& a_flat, float& a_clear)
    {
        const auto it = g_found.find(a_owner);
        const int  tier = it != g_found.end() ? it->second.tier : 0;
        const float r = FM::Radius(tier);
        // 0.43.0: every foundation is a raised plinth: the ground is levelled well past its wall (where its stairs meet the
        // ground) and cleared just past it (its stair sides are cleared by the plinth itself)
        a_flat = r + Plinth::kLevelMargin, a_clear = r + Plinth::kClearMargin;
    }
    bool SettleTotem(std::uint32_t a_owner, RE::FormID a_ref)
    {
        if (!SurfacesReady(clock::now())) {
            return false;  // the ground's levelling and the foundation first, as the well and the hitching post
        }
        return TotemSettleOne(a_owner, a_ref);
    }
    void        TotemForget() { g_totemSettled.clear(); }
    std::string TotemSpotNote() { return g_totemNote; }
    float FoundationRadius(std::uint32_t a_owner)
    {
        const auto it = g_found.find(a_owner);
        return FM::Radius(it != g_found.end() ? it->second.tier : 0);
    }
    std::size_t ResetCampLayout() { return ResetLayoutImpl(); }
    std::size_t ResnapCamp() { return ResnapCampImpl(); }  // 0.48.0 (GGMA-197 #6)
    float       MeshMinZ(RE::TESForm* a_base) { return PieceMinZ(a_base); }
    RE::TESBoundObject* Horsefeed()
    {
        auto* f = HWForm(kHorsefeed);
        return f ? f->As<RE::TESBoundObject>() : nullptr;
    }
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type == kGardenRecord) {  // 0.38.0 (absent in older saves: no planters yet)
            if (!GardenLoad(a_intfc, a_version)) {
                logger::warn("Co-save: HWN1 version {} not understood; planters skipped", a_version);
            }
            return true;
        }
        if (a_type == kBrewRecord) {  // 0.38.0 (absent in older saves: a standing Alchemy totem is picked up on the next tick)
            if (!BrewLoad(a_intfc, a_version)) {
                logger::warn("Co-save: HWX1 version {} not understood; Alchemy totems skipped", a_version);
            }
            return true;
        }
        if (a_type == kStorageRecord) {  // 0.37.3
            if (!StorageLoad(a_intfc, a_version)) {
                logger::warn("Co-save: HWQ1 version {} not understood; storage skipped", a_version);
            }
            return true;
        }
        if (a_type == kFoundRecord) {  // 0.37.0
            if (!FoundLoad(a_intfc, a_version)) {
                logger::warn("Co-save: HWF1 version {} not understood; foundations and layouts skipped", a_version);
            }
            return true;
        }
        if (a_type == kDebugRecord) {
            std::uint8_t fc = 0, fr = 0;
            std::int32_t rk = -1, rd = 0;
            if (a_version >= 1 && a_version <= 2 && a_intfc->ReadRecordData(fc) && a_intfc->ReadRecordData(fr) && a_intfc->ReadRecordData(rk)) {
                g_debug.freeCost = fc != 0, g_debug.freeRank = fr != 0, g_debug.rank = std::clamp(rk, -1, 5);
                if (a_version >= 2) {
                    a_intfc->ReadRecordData(rd);
                    g_debug.road = std::max(0, rd);
                }
                logger::info("Co-save: HWD1 debug: free cost {}, no rank gates {}, camp rank override {}, road steps forced {}", g_debug.freeCost, g_debug.freeRank, g_debug.rank, g_debug.road);
            }
            return true;
        }
        if (a_type != kRecord) {
            return false;
        }
        if (a_version < 1 || a_version > kVersion) {
            logger::warn("Co-save: HWA1 version {} not understood; arrangements skipped", a_version);
            return true;
        }
        g_ovr.clear();
        g_reg.clear();
        g_stash.clear();
        g_free.clear();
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
        if (a_version < 2) {
            return true;  // 0.27.0: no stash and no built pieces yet (v2 = 0.28.0, v3 = 0.29.0)
        }
        auto rSpot = [&](Spot& a_s) {
            a_intfc->ReadRecordData(a_s.owner);
            a_intfc->ReadRecordData(a_s.x), a_intfc->ReadRecordData(a_s.y), a_intfc->ReadRecordData(a_s.z), a_intfc->ReadRecordData(a_s.yaw);
            a_intfc->ReadRecordData(a_s.floor);
            const bool ok = std::isfinite(a_s.x) && std::isfinite(a_s.y) && std::isfinite(a_s.z) && std::isfinite(a_s.yaw);
            if (!ok) {
                a_s = {};
            }
            return ok;
        };
        std::uint32_t ns = 0;
        a_intfc->ReadRecordData(ns);
        for (std::uint32_t i = 0; i < ns && i < kMaxStash * 2; ++i) {
            Stashed st;
            a_intfc->ReadRecordData(st.piece);
            a_intfc->ReadRecordData(st.hasSpot);
            if (!rSpot(st.spot)) {
                st.hasSpot = 0;
            }
            if (a_version >= 3) {
                RE::FormID raw = 0;
                a_intfc->ReadRecordData(raw);
                if (raw && !(a_intfc->ResolveFormID(raw, st.form) && st.form)) {
                    st.form = 0;
                }
            }
            const bool ok = IsCat(st.piece) || (st.piece == kFormPiece && st.form && BaseOf(st.piece, st.form));
            if (ok && g_stash.size() < kMaxStash) {
                g_stash.push_back(st);
            } else if (!ok) {
                logger::warn("Co-save: HWA1: a stashed piece ({}) no longer resolves; skipped", st.piece);
            }
        }
        std::uint32_t nf = 0, keptF = 0;
        a_intfc->ReadRecordData(nf);
        for (std::uint32_t i = 0; i < nf && i < 65536; ++i) {
            RE::FormID id = 0;
            Free       f;
            a_intfc->ReadRecordData(id);
            a_intfc->ReadRecordData(f.piece);
            a_intfc->ReadRecordData(f.placed);
            rSpot(f.spot);
            if (a_version >= 3) {
                RE::FormID raw = 0, e0 = 0, e1 = 0;
                a_intfc->ReadRecordData(raw);
                a_intfc->ReadRecordData(e0), a_intfc->ReadRecordData(e1);
                if (raw && !(a_intfc->ResolveFormID(raw, f.form) && f.form)) {
                    f.form = 0;
                }
                f.extras[0] = e0 && a_intfc->ResolveFormID(e0, e0) ? e0 : 0;
                f.extras[1] = e1 && a_intfc->ResolveFormID(e1, e1) ? e1 : 0;
            }
            RE::FormID now = 0;
            if (!IsCat(f.piece) && !(f.piece == kFormPiece && f.form)) {
                continue;
            }
            if (a_intfc->ResolveFormID(id, now) && now) {
                g_free[now] = f;
                ++keptF;
            } else if (g_stash.size() < kMaxStash) {  // its ref did not survive the load: the piece is not lost
                g_stash.push_back(Stashed{ f.piece, 0, {}, f.form });
            }
        }
        logger::info("Co-save: HWA1 v{}: {} in the stash, {} of {} built piece(s) standing", a_version, g_stash.size(), keptF, nf);
        if (a_version >= 4) {
            std::uint32_t nt = 0, keptT = 0;
            a_intfc->ReadRecordData(nt);
            for (std::uint32_t i = 0; i < nt && i < kMaxOverrides * 2; ++i) {
                std::uint64_t key = 0;
                float         tx = 0.0f, ty = 0.0f;
                a_intfc->ReadRecordData(key);
                a_intfc->ReadRecordData(tx), a_intfc->ReadRecordData(ty);
                if (const auto it = g_ovr.find(key); it != g_ovr.end() && std::isfinite(tx) && std::isfinite(ty)) {
                    it->second.tilted = 1, it->second.tx = tx, it->second.ty = ty;
                    ++keptT;
                }
            }
            logger::info("Co-save: HWA1 v{}: {} of {} arranged spot(s) leaning", a_version, keptT, nt);
        }
        return true;
    }
    void Revert()
    {
        g_debug = {};
        g_ovr.clear();
        g_reg.clear();
        g_snapQueue.clear();
        g_stash.clear();
        g_free.clear();
        g_frames.clear();
        g_reach.clear();
        g_held = {};
        g_holding = false;
        g_live = {};
        SlotsRevert();  // 0.36.0
        FoundRevert();  // 0.37.0
        StorageRevert();  // 0.37.3
        GardenRevert();   // 0.38.0
        {
            std::scoped_lock la(g_actLock);
            g_acts.clear();
        }
        std::scoped_lock l(g_keyLock);
        g_keys.clear();
        g_pollAccepted.clear();
        g_sinkAccepted.clear();
    }

    bool DogBedPos(RE::NiPoint3& a_out)
    {
        for (const auto& [id, f] : g_free) {
            if (!f.placed) {
                continue;
            }
            if (LabelOf(f.piece, f.form) == "Dog bed") {
                if (auto* r = Ref(id); r && !r->IsDisabled() && !r->IsDeleted() && r->Is3DLoaded()) {
                    auto* ef = r->extraList.GetByType<RE::ExtraFlags>();
                    if (!ef) {
                        ef = RE::BSExtraData::Create<RE::ExtraFlags>();
                        r->extraList.Add(ef);
                    }
                    if (ef && !ef->flags.all(RE::ExtraFlags::Flag::kBlockActivateText)) {
                        ef->flags.set(RE::ExtraFlags::Flag::kBlockActivate,
                                      RE::ExtraFlags::Flag::kBlockPlayerActivate,
                                      RE::ExtraFlags::Flag::kBlockActivateText);
                    }
                    a_out = r->GetPosition();
                    return true;
                }
            }
        }
        return false;
    }
}
