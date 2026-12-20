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

#include "Ground.h"
#include "Arrange.h"
#include "ClearGuard.h"
#include "PlacementMath.h"
#include "Settings.h"

#include <atomic>
#include <cfloat>
#include <mutex>

namespace HW::Ground
{
    namespace
    {
        constexpr std::uint16_t kMarker = 0x4857;  // "HW" in the unused 16th halfword
        constexpr float         kSink = 30000.0f;
        constexpr std::int32_t  kCellsPerOrigin = 12;
        constexpr float         kCellSize = 4096.0f;

        std::string g_verdict{ "not run yet" };

        float HalfToFloat(std::uint16_t h)
        {
            const std::uint32_t sign = (h & 0x8000u) << 16;
            std::uint32_t       exp = (h >> 10) & 0x1F;
            std::uint32_t       man = h & 0x3FF;
            std::uint32_t       bits;
            if (exp == 0) {
                if (man == 0) {
                    bits = sign;
                } else {
                    exp = 127 - 15 + 1;
                    while ((man & 0x400) == 0) {
                        man <<= 1;
                        --exp;
                    }
                    man &= 0x3FF;
                    bits = sign | (exp << 23) | (man << 13);
                }
            } else if (exp == 31) {
                bits = sign | 0x7F800000u | (man << 13);
            } else {
                bits = sign | ((exp + 127 - 15) << 23) | (man << 13);
            }
            float f;
            std::memcpy(&f, &bits, 4);
            return f;
        }

        std::uint16_t FloatToHalf(float f)
        {
            std::uint32_t x;
            std::memcpy(&x, &f, 4);
            const std::uint32_t sign = (x >> 16) & 0x8000u;
            std::int32_t        exp = static_cast<std::int32_t>((x >> 23) & 0xFF) - 127 + 15;
            std::uint32_t       man = x & 0x7FFFFF;
            if (exp <= 0) {
                return static_cast<std::uint16_t>(sign);
            }
            if (exp >= 31) {
                return static_cast<std::uint16_t>(sign | 0x7BFF);  // clamp to max finite
            }
            std::uint32_t h = sign | (static_cast<std::uint32_t>(exp) << 10) | (man >> 13);
            if (man & 0x1000) {
                ++h;  // round half up
            }
            return static_cast<std::uint16_t>(h);
        }

        bool Upload(RE::BSGraphics::VertexBuffer* a_vb, CullStats& a_stats)
        {
            if (!a_vb->buffer) {
                ++a_stats.uploadFailed;
                return false;
            }
            // 0.0.1 took the context from Renderer runtime data; on 1.7.104 that offset is the device
            // ("forwarder"), so the upload never reached the GPU. Ask the buffer for its own device instead.
            REX::W32::ID3D11Device*        device = nullptr;
            REX::W32::ID3D11DeviceContext* context = nullptr;
            a_vb->buffer->GetDevice(&device);
            if (device) {
                device->GetImmediateContext(&context);
            }
            if (!context) {
                if (device) {
                    device->Release();
                }
                ++a_stats.uploadFailed;
                return false;
            }
            bool                         ok = false;
            REX::W32::D3D11_BUFFER_DESC desc{};
            a_vb->buffer->GetDesc(&desc);
            if (desc.usage == REX::W32::D3D11_USAGE_DEFAULT) {
                context->UpdateSubresource(a_vb->buffer, 0, nullptr, a_vb->m_data, 0, 0);
                ok = true;
            } else if (desc.usage == REX::W32::D3D11_USAGE_DYNAMIC) {
                REX::W32::D3D11_MAPPED_SUBRESOURCE mapped{};
                if (context->Map(a_vb->buffer, 0, REX::W32::D3D11_MAP_WRITE_DISCARD, 0, &mapped) >= 0 && mapped.data) {
                    std::memcpy(mapped.data, a_vb->m_data, std::min<std::size_t>(a_vb->byteWidth, desc.byteWidth));
                    context->Unmap(a_vb->buffer, 0);
                    ok = true;
                } else {
                    ++a_stats.uploadFailed;
                }
            } else {
                ++a_stats.immutable;
            }
            if (ok) {
                ++a_stats.uploads;
                a_stats.lastUsage = static_cast<std::uint32_t>(desc.usage);
            }
            context->Release();
            device->Release();
            return ok;
        }

        // Disable/enable exactly like the console command, which reliably drops the 3D of
        // trees and plants. Falls back to the raw vfunc if the script form can't be created.
        void ConsoleOnRef(RE::TESObjectREFR* a_ref, const char* a_cmd)
        {
            static RE::Script* script = [] {
                auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::Script>();
                return factory ? factory->Create() : nullptr;
            }();
            if (script) {
                script->SetCommand(a_cmd);
                script->CompileAndRun(a_ref);
            } else if (std::strcmp(a_cmd, "disable") == 0) {
                a_ref->Disable();
            } else {
                a_ref->Enable(false);
            }
        }

        void CollectCells(const RE::NiPoint3& a_center, float a_radius, std::vector<RE::TESObjectCELL*>& a_out)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ws = player ? player->GetWorldspace() : nullptr;
            if (!ws) {
                return;
            }
            const auto minX = static_cast<std::int32_t>(std::floor((a_center.x - a_radius) / kCellSize));
            const auto maxX = static_cast<std::int32_t>(std::floor((a_center.x + a_radius) / kCellSize));
            const auto minY = static_cast<std::int32_t>(std::floor((a_center.y - a_radius) / kCellSize));
            const auto maxY = static_cast<std::int32_t>(std::floor((a_center.y + a_radius) / kCellSize));
            auto* tes = RE::TES::GetSingleton();
            auto* grid = tes ? tes->gridCells : nullptr;
            if (!grid) {
                return;
            }
            const auto len = grid->length;
            for (std::uint32_t gx = 0; gx < len; ++gx) {
                for (std::uint32_t gy = 0; gy < len; ++gy) {
                    auto* cell = grid->GetCell(gx, gy);
                    if (!cell || !cell->IsExteriorCell() || !cell->IsAttached()) {
                        continue;
                    }
                    auto* c = cell->GetCoordinates();
                    if (c && c->cellX >= minX && c->cellX <= maxX && c->cellY >= minY && c->cellY <= maxY) {
                        a_out.push_back(cell);
                    }
                }
            }
        }
    }

    const char* GrassVerdict() { return g_verdict.c_str(); }

    namespace
    {
        // Statics worth clearing: rocks, boulders, bushes, plants, stumps, logs and small clutter. Matched on
        // the model path (Bethesda and most mods keep these under landscape\, plants\, clutter\, rocks\ ...).
        bool ClearableModel(std::string_view a_model) { return PlacementMath::IsRockLike(a_model); }

        std::unordered_set<RE::FormID> g_leftOnPurpose;  // 0.31.6: rock-like refs the clearing pass saw and deliberately kept (scripted, quest, owned...)

        // 0.31.6: the names of the scripts attached to a ref (for the log line that explains why a rock stays)
        std::string ScriptNames(RE::TESObjectREFR* a_ref)
        {
            std::string out;
            auto*       vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto*       policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!policy) {
                return out;
            }
            const auto          handle = policy->GetHandleForObject(a_ref->GetFormType(), a_ref);
            RE::BSSpinLockGuard lock(vm->attachedScriptsLock);
            if (auto it = vm->attachedScripts.find(handle); it != vm->attachedScripts.end()) {
                for (auto& sc : it->second) {
                    auto* obj = sc.get();
                    auto* ti = obj ? obj->GetTypeInfo() : nullptr;
                    out += std::format("{}{}", out.empty() ? "" : ", ", ti && ti->GetName() ? ti->GetName() : "?");
                }
            }
            return out;
        }

        // 0.31.6: a real script is one that is not the engine's bare "ObjectReference" type. The VM keeps an ObjectReference entry for
        // any ref that some script has looked at or registered on (0.31.6c read that as "scripted" and left RockShelf01 standing).
        bool HasScripts(RE::TESObjectREFR* a_ref)
        {
            std::string names = ScriptNames(a_ref);
            if (names.empty()) {
                return false;
            }
            std::size_t pos = 0;
            while (pos <= names.size()) {
                auto end = names.find(", ", pos);
                if (end == std::string::npos) {
                    end = names.size();
                }
                const auto one = std::string_view(names).substr(pos, end - pos);
                if (one != "ObjectReference") {
                    return true;
                }
                pos = end + 2;
            }
            return false;
        }

        float HalfExtent(RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_base)
        {
            const auto& bd = a_base->boundData;
            const float ex = std::max({ std::abs(static_cast<float>(bd.boundMin.x)), std::abs(static_cast<float>(bd.boundMax.x)),
                std::abs(static_cast<float>(bd.boundMin.y)), std::abs(static_cast<float>(bd.boundMax.y)) });
            return ex * a_ref->GetScale();
        }
    }

    // 0.3.2: 0.3.1 walked TES::ForEachReferenceInRange around the freshly placed dome and found nothing ("flora 0"
    // 0.55.2: Skyrim's Disable() is a no-op on refs that carry an ExtraEnableStateParent (common on modded pine trees,
    // shrubs and seasonal/LOD foliage). Hide those refs reversibly via 3D cull + collision off, and restore them in RestoreFlora.
    bool SetParentedHidden(RE::TESObjectREFR* a_ref, bool a_hide)
    {
        if (!a_ref) {
            return false;
        }
        auto* root = a_ref->Get3D();
        if (!root || root->GetAppCulled() == a_hide) {
            return false;
        }
        root->SetAppCulled(a_hide);
        a_ref->SetCollision(!a_hide);
        return true;
    }

    // on every raise, a tree through the shrine). Walk the loaded cells' own reference lists instead, and clear
    // trees, plants, rocks/boulders, bushes and clutter statics too.
    std::vector<RE::FormID> ClearFlora(RE::TESObjectREFR* a_center, float a_radius)
    {
        std::vector<RE::FormID> out;
        if (!a_center) {
            return out;
        }
        const auto  c = a_center->GetPosition();
        const float hugeLimit = std::max(1024.0f, a_radius);
        std::vector<RE::TESObjectCELL*> cells;
        CollectCells(c, a_radius + hugeLimit, cells);
        std::size_t skippedHuge = 0, skippedRule = 0;
        for (auto* cell : cells) {
            cell->ForEachReference([&](RE::TESObjectREFR* ref) {
                if (!ref || ref == a_center || ref->IsDisabled() || ref->IsDeleted() || ref->GetFormID() >= 0xFF000000) {
                    return RE::BSContainer::ForEachResult::kContinue;  // temporary refs include every Hearthward piece
                }
                auto* base = ref->GetBaseObject();
                if (!base) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto type = base->GetFormType();
                const bool plant = type == RE::FormType::Tree || type == RE::FormType::Flora;
                const bool stat = type == RE::FormType::Static || type == RE::FormType::MovableStatic;
                if (!plant && !stat) {
                    return RE::BSContainer::ForEachResult::kContinue;  // actors, doors, containers, furniture, items...
                }
                auto*       bound = base->As<RE::TESBoundObject>();
                const float ext = bound ? HalfExtent(ref, bound) : 0.0f;
                const auto  p = ref->GetPosition();
                const float d = std::hypot(p.x - c.x, p.y - c.y);
                if (d - 0.6f * ext > a_radius) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                if (stat) {
                    auto* model = base->As<RE::TESModel>();
                    if (!model || !ClearableModel(model->GetModel())) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                }
                if (ext > hugeLimit) {
                    ++skippedHuge;
                    auto* model = base->As<RE::TESModel>();
                    logger::info("Clear: left {:08X} ({}) alone: {:.0f} units across, far bigger than the footprint", ref->GetFormID(),
                        model ? model->GetModel() : "?", 2 * ext);
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const bool hasParent = ref->extraList.HasType(RE::ExtraDataType::kEnableStateParent);
                if (hasParent && plant) {
                    if (auto* r3d = ref->Get3D(); r3d && r3d->GetAppCulled()) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                }
                if ((!plant && (ref->IsPersistent() || hasParent)) || ref->HasQuestObject() || ref->GetOwner() ||
                    ref->extraList.HasType(RE::ExtraDataType::kAliasInstanceArray) || HasScripts(ref)) {
                    ++skippedRule;
                    return RE::BSContainer::ForEachResult::kContinue;  // quest, owned, scripted or non-tree enable-parented
                }
                out.push_back(ref->GetFormID());
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        std::ranges::sort(out);
        out.erase(std::unique(out.begin(), out.end()), out.end());
        for (const auto id : out) {  // disable after the walk, not during it
            if (auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id)) {
                if (ref->extraList.HasType(RE::ExtraDataType::kEnableStateParent)) {
                    SetParentedHidden(ref, true);
                } else {
                    ConsoleOnRef(ref, "disable");
                }
            }
        }
        logger::info("Clear: disabled {} refs (trees, plants, rocks, bushes, clutter) within {:.0f} units in {} cells; left {} huge and {} quest/owned/scripted refs",
            out.size(), a_radius, cells.size(), skippedHuge, skippedRule);
        return out;
    }

    // ---- 0.31.6: what is actually under a point, asked of the physics world ----
    // The camp stood on a rock slab 0.31.5 never cleared and placed its pieces by the land mesh alone, which lies under
    // the slab. These casts see what the player sees: statics, rocks, planks, as well as land.
    // 0.53.18: rays on COL_LAYER::kLOS also collide with kCharController, kBiped and HDT-SMP / FSMP physics bodies
    // whose FindCollidableRef() is nullptr. Only kTerrain and kGround are reference-less landscape.
    bool IsTerrainLayer(RE::COL_LAYER a_layer)
    {
        return a_layer == RE::COL_LAYER::kTerrain || a_layer == RE::COL_LAYER::kGround;
    }
    bool IsNonGroundLayer(RE::COL_LAYER a_layer)
    {
        switch (a_layer) {
        case RE::COL_LAYER::kBiped:
        case RE::COL_LAYER::kCharController:
        case RE::COL_LAYER::kBipedNoCC:
        case RE::COL_LAYER::kDeadBip:
        case RE::COL_LAYER::kWeapon:
        case RE::COL_LAYER::kProjectile:
        case RE::COL_LAYER::kSpell:
        case RE::COL_LAYER::kTrigger:
        case RE::COL_LAYER::kNonCollidable:
        case RE::COL_LAYER::kWater:
        case RE::COL_LAYER::kCameraSphere:
        case RE::COL_LAYER::kActorZone:
        case RE::COL_LAYER::kProjectileZone:
        case RE::COL_LAYER::kAvoidBox:
        case RE::COL_LAYER::kInvisibleWall:
            return true;
        default:
            return false;
        }
    }

    std::vector<SurfaceHit> CastDown(const RE::NiPoint3& a_from, float a_length, int a_maxHits)
    {
        std::vector<SurfaceHit> out;
        auto*                   tes = RE::TES::GetSingleton();
        auto*                   player = RE::PlayerCharacter::GetSingleton();
        auto*                   cell = tes ? tes->GetCell(a_from) : nullptr;
        if (!cell && player) {
            cell = player->GetParentCell();
        }
        auto* world = cell ? cell->GetbhkWorld() : nullptr;
        if (!world) {
            return out;
        }
        const float  sc = RE::bhkWorld::GetWorldScale();
        const float  endZ = a_from.z - a_length;
        RE::NiPoint3 from = a_from;
        for (int tries = 0; tries < a_maxHits + 6 && static_cast<int>(out.size()) < a_maxHits && from.z > endZ + 1.0f; ++tries) {
            RE::bhkPickData pick;
            pick.rayInput.from = RE::hkVector4(from.x * sc, from.y * sc, from.z * sc, 0.0f);
            pick.rayInput.to = RE::hkVector4(from.x * sc, from.y * sc, endZ * sc, 0.0f);
            pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
            {
                RE::BSReadLockGuard lock(world->worldLock);
                world->PickObject(pick);
            }
            if (!pick.rayOutput.HasHit()) {
                break;
            }
            const float z = from.z - (from.z - endZ) * pick.rayOutput.hitFraction;
            const auto  layer = pick.rayOutput.rootCollidable ? pick.rayOutput.rootCollidable->GetCollisionLayer() : RE::COL_LAYER::kUnidentified;
            auto*       hitRef = pick.rayOutput.rootCollidable ? RE::TESHavokUtilities::FindCollidableRef(*pick.rayOutput.rootCollidable) : nullptr;
            if (!hitRef) {  // 0.53.18: only kTerrain/kGround is reference-less land; char controllers & SMP bodies have null ref too
                if (IsTerrainLayer(layer)) {
                    out.push_back({ z, 0, true });
                    break;
                }
                from.z = z - 1.0f;
                continue;
            }
            // actors, run-time refs (the camp's own pieces and the player's drops), disabled refs and non-surface layers are not the ground
            if (!IsNonGroundLayer(layer) && !hitRef->As<RE::Actor>() && !ClearGuard::IsRuntime(hitRef->GetFormID()) && !hitRef->IsDisabled() && !hitRef->IsDeleted()) {
                out.push_back({ z, hitRef->GetFormID(), false });
            }
            from.z = z - 1.0f;
        }
        return out;
    }

    bool CastSegment(const RE::NiPoint3& a_from, const RE::NiPoint3& a_to, float& a_frac)
    {
        a_frac = 1.0f;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* cell = player ? player->GetParentCell() : nullptr;
        auto* world = cell ? cell->GetbhkWorld() : nullptr;
        if (!world) {
            return false;
        }
        const float  sc = RE::bhkWorld::GetWorldScale();
        const auto   d = a_to - a_from;
        const float  len = d.Length();
        if (len < 1.0f) {
            return false;
        }
        float start = 0.0f;  // fraction of the whole segment already walked
        for (int tries = 0; tries < 8 && start < 1.0f; ++tries) {
            const RE::NiPoint3 from = a_from + d * start;
            RE::bhkPickData    pick;
            pick.rayInput.from = RE::hkVector4(from.x * sc, from.y * sc, from.z * sc, 0.0f);
            pick.rayInput.to = RE::hkVector4(a_to.x * sc, a_to.y * sc, a_to.z * sc, 0.0f);
            pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
            {
                RE::BSReadLockGuard lock(world->worldLock);
                world->PickObject(pick);
            }
            if (!pick.rayOutput.HasHit()) {
                return false;
            }
            const float at = start + (1.0f - start) * pick.rayOutput.hitFraction;
            const auto  layer = pick.rayOutput.rootCollidable ? pick.rayOutput.rootCollidable->GetCollisionLayer() : RE::COL_LAYER::kUnidentified;
            auto*       hitRef = pick.rayOutput.rootCollidable ? RE::TESHavokUtilities::FindCollidableRef(*pick.rayOutput.rootCollidable) : nullptr;
            if (!hitRef) {
                if (IsTerrainLayer(layer)) {
                    a_frac = at;
                    return true;
                }
                start = at + 2.0f / len;
                continue;
            }
            if (!IsNonGroundLayer(layer) && !hitRef->As<RE::Actor>() && !ClearGuard::IsRuntime(hitRef->GetFormID()) && !hitRef->IsDisabled() && !hitRef->IsDeleted()) {
                a_frac = at;
                return true;
            }
            start = at + 2.0f / len;  // past the actor or the camp piece
        }
        return false;
    }

    float SurfaceAbove(float a_x, float a_y, float a_landZ, float a_maxRise)
    {
        float best = a_landZ;
        for (const auto& h : CastDown(RE::NiPoint3{ a_x, a_y, a_landZ + a_maxRise }, a_maxRise + 300.0f, 3)) {
            if (!h.terrain && h.z > best && h.z <= a_landZ + a_maxRise + 0.5f) {
                best = h.z;
            }
        }
        // 0.37.0: a raised camp foundation is a run-time ref (the rays look past those): its top is the ground to stand on
        if (float top = 0.0f; Arrange::FoundationTopAt(a_x, a_y, top) && top >= a_landZ - 10.0f && top <= a_landZ + 400.0f) {
            best = std::max(best, top);
        }
        return best;
    }

    std::vector<RE::FormID> ClearObjects(const RE::NiPoint3& a_center, float a_radius, float a_zLow, float a_zHigh, float a_maxHalf, bool a_items,
        const std::unordered_set<RE::FormID>* a_keep)
    {
        std::vector<RE::FormID>         out;
        std::vector<RE::TESObjectCELL*> cells;
        CollectCells(a_center, a_radius + a_maxHalf, cells);
        auto*       player = RE::PlayerCharacter::GetSingleton();
        auto*       playerBase = player ? player->GetActorBase() : nullptr;
        auto*       playerFaction = RE::TESForm::LookupByID<RE::TESFaction>(0x000DB1);
        std::size_t skipped = 0, huge = 0, logged = 0, noted = 0, fromRays = 0;
        const auto  skip = [&](RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_base, const char* a_why) {
            ++skipped;
            auto* model = a_base->As<RE::TESModel>();
            if (model && model->GetModel() && PlacementMath::IsRockLike(model->GetModel())) {
                g_leftOnPurpose.insert(a_ref->GetFormID());
            }
            if (logged++ < 40) {
                logger::info("Clear: left {:08X} {} ({}) alone: {}", a_ref->GetFormID(), RE::FormTypeToString(a_base->GetFormType()),
                    model ? model->GetModel() : a_base->GetName(), a_why);
            }
        };
        // 0.31.6: every large piece that passes within reach of the lair and is left alone says why (capped), so a rock
        // that stays standing is explained in the log. Small clutter and far refs stay quiet.
        const auto note = [&](RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_base, float a_dist, const char* a_why) {
            if (noted++ < 120) {
                auto* model = a_base->As<RE::TESModel>();
                logger::info("Clear: considered {:08X} {} base {:08X} ({}) {:.0f} units from the centre: not cleared, {}", a_ref->GetFormID(), RE::FormTypeToString(a_base->GetFormType()),
                    a_base->GetFormID(), model && model->GetModel() ? model->GetModel() : a_base->GetName(), a_dist, a_why);
            }
        };
        std::unordered_set<std::uint64_t> seen;  // (ref, pass): the ray pass may judge a ref the cell walk skipped
        // a_ray: the physics world put this ref under the lair (a rock slab to stand on): only rock-like models by path, and
        // the footprint test is not needed (the ray already proved the ref is under the disk)
        const auto consider = [&](RE::TESObjectREFR* ref, bool a_ray) {
            if (!ref || ref == player || !seen.insert((static_cast<std::uint64_t>(ref->GetFormID()) << 1) | (a_ray ? 1u : 0u)).second) {
                return;
            }
            // 0.6.0: the hard rule - nothing the lair placed (run-time refs, the owned set) is ever a candidate.
            if (!ClearGuard::MayClear(ref->GetFormID(), a_keep)) {
                return;  // run-time refs: the player's drops, Hearthward's pieces
            }
            auto* base = ref->GetBaseObject();
            auto* bound = base ? base->As<RE::TESBoundObject>() : nullptr;
            if (!bound) {
                return;
            }
            const auto type = base->GetFormType();
            using FT = RE::FormType;
            // Bounds in the ref's own frame (yaw only; tilted pieces get the full extent vertically).
            const auto&  bd = bound->boundData;
            const float  sc = ref->GetScale();
            const float  minX = bd.boundMin.x * sc, maxX = bd.boundMax.x * sc, minY = bd.boundMin.y * sc, maxY = bd.boundMax.y * sc;
            const float  minZ = bd.boundMin.z * sc, maxZ = bd.boundMax.z * sc;
            const auto   p = ref->GetPosition();
            const auto   a = ref->GetAngle();
            const float  half = 0.5f * std::max({ maxX - minX, maxY - minY, maxZ - minZ });
            const float  reach = std::max({ std::abs(minX), std::abs(maxX), std::abs(minY), std::abs(maxY), std::abs(minZ), std::abs(maxZ) });
            const float  dist = std::hypot(p.x - a_center.x, p.y - a_center.y);
            const bool   scenery = type == FT::Static || type == FT::MovableStatic || type == FT::Tree || type == FT::Flora || type == FT::Furniture || type == FT::Activator;
            const bool   loud = scenery && half >= 100.0f && dist <= a_radius + reach + 700.0f;  // worth a log line when it stays
            if (ref->IsDisabled() || ref->IsDeleted()) {
                if (loud) {
                    note(ref, bound, dist, "it is disabled");
                }
                return;
            }
            if (ref->extraList.HasType(RE::ExtraDataType::kEnableStateParent)) {
                if (auto* r3d = ref->Get3D(); r3d && r3d->GetAppCulled()) {
                    return;  // already hidden by SetParentedHidden
                }
            }
            // 0.5.2: loose world items too (books, notes, misc clutter, ingredients, potions, gear...).
            const bool item = type == FT::Misc || type == FT::Book || type == FT::Ingredient || type == FT::AlchemyItem || type == FT::Weapon ||
                              type == FT::Armor || type == FT::Ammo || type == FT::Scroll || type == FT::SoulGem || type == FT::Note ||
                              type == FT::Light;
            if (item && (!a_items || (type == FT::Light && !static_cast<RE::TESObjectLIGH*>(base)->CanBeCarried()))) {
                return;  // fixed light sources stay
            }
            const bool visual = type == FT::Static || type == FT::MovableStatic || type == FT::Tree || type == FT::Flora;
            if (!item && !visual && type != FT::Furniture && type != FT::Activator) {
                return;  // actors, doors, containers, keys, markers...
            }
            if (!a_ray) {
                if (dist > a_radius + reach + 1.0f) {
                    return;
                }
                const bool  tilted = std::abs(a.x) > 0.2f || std::abs(a.y) > 0.2f;
                const float slack = tilted ? 0.3f * reach : 0.0f;
                if (!PlacementMath::FootprintTouchesDisk(p.x, p.y, a.z, minX, maxX, minY, maxY, a_center.x, a_center.y, a_radius, slack)) {
                    if (loud) {
                        note(ref, bound, dist, "its footprint misses the lair disk");
                    }
                    return;
                }
                const float zLo = tilted ? p.z - reach : p.z + minZ, zHi = tilted ? p.z + reach : p.z + maxZ;
                if (zHi < a_zLow || zLo > a_zHigh) {
                    if (loud) {
                        note(ref, bound, dist, std::format("outside the height range ({:.0f}..{:.0f} against {:.0f}..{:.0f})", zLo, zHi, a_zLow, a_zHigh).c_str());
                    }
                    return;  // far below or above
                }
            }
            auto*       model = base->As<RE::TESModel>();
            std::string m = model && model->GetModel() ? model->GetModel() : "";
            std::ranges::transform(m, m.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            // 0.5.2: markers (XMarker, COC heading, current markers...) and FX are never touched. 0.5.1 matched only
            // "markers\\" and disabled marker_current01.nif and markercocheading.nif.
            if (PlacementMath::IsMarkerOrFx(m) || (m.empty() && !item)) {
                if (loud) {
                    note(ref, bound, dist, "a marker, water or effect model");
                }
                return;
            }
            // 0.5.2: only true landscape-scale pieces are protected, by model path (cliffs, mountains, roads, glaciers,
            // rock walls). Trees and anything log/trunk/stump-like is cleared at any size (a fallen trunk across the
            // dome is several hundred units long). Size alone protects only other statics bigger than a_maxHalf.
            const bool landscape = PlacementMath::IsLandscapeScale(m);
            bool       woody = type == FT::Tree || type == FT::Flora;
            for (const char* k : { "log", "trunk", "stump", "fallen", "tree", "branch", "driftwood", "root", "pine", "shrub", "bush", "fern", "foliage" }) {
                woody = woody || m.find(k) != std::string::npos;
            }
            if (landscape || (half > a_maxHalf && !woody && !item)) {
                ++huge;
                skip(ref, bound, "landscape-sized (cliff, mountain, road)");
                return;
            }
            if (a_ray && (!visual || !ClearableModel(m))) {  // the ray pass takes rock-like scenery only; buildings and dungeon pieces stay
                if (loud) {
                    note(ref, bound, dist, "under the lair but not a rock-like model");
                }
                return;
            }
            // 0.5.2: "persistent" alone no longer protects scenery or loose items. Landscape and tree mods flag
            // ordinary trees, logs and stumps persistent (0.5.1 left TreePineForestCutLog01 and pine_cut_stump01
            // standing for that). Quest items and alias refs are still protected, and persistent furniture and
            // activators still are (AI and quests use them).
            if (const auto* file = ref->GetFile(0); file && file->GetFilename() == "Hearthward.esp") {
                return;  // our own records (Lair Storage)
            }
            if (ref->HasQuestObject() || ref->extraList.HasType(RE::ExtraDataType::kAliasInstanceArray)) {
                skip(ref, bound, "quest");
                return;
            }
            if (ref->IsPersistent() && (type == FT::Furniture || type == FT::Activator)) {
                skip(ref, bound, "persistent furniture/activator");
                return;
            }
            // 0.55.2: modded trees and foliage frequently carry enable parents/children (seasonal/LOD/overhaul mods).
            // Keep the guard for non-woody scenery, but clear trees/flora cleanly (via 3D cull + collision off if parented).
            if ((ref->extraList.HasType(RE::ExtraDataType::kEnableStateParent) || ref->extraList.HasType(RE::ExtraDataType::kEnableStateChildren)) && !woody) {
                skip(ref, bound, "enable parent/child of other refs");
                return;
            }
            if (ref->extraList.HasType(RE::ExtraDataType::kPrimitive)) {
                return;  // trigger volumes
            }
            if (auto* owner = ref->GetOwner(); owner && (owner == playerBase || owner == playerFaction)) {
                skip(ref, bound, "the player's own");
                return;
            }
            if ((type == FT::Furniture || type == FT::Activator || a_ray) && HasScripts(ref)) {
                skip(ref, bound, std::format("scripted furniture/activator/rock (scripts: {})", ScriptNames(ref)).c_str());
                return;
            }
            if (std::ranges::find(out, ref->GetFormID()) != out.end()) {
                return;  // the cell walk already took it
            }
            out.push_back(ref->GetFormID());
            if (a_ray) {
                ++fromRays;
            }
            if (Settings::Get().verboseLog || out.size() <= 40) {
                logger::info("Clear: {:08X} {} base {:08X} ({}) {} the lair{}", ref->GetFormID(), RE::FormTypeToString(type), base->GetFormID(), m.empty() ? base->GetName() : m,
                    a_ray ? "stands under" : "intersects", a_ray ? " (found by the ground cast)" : "");
            }
        };
        for (auto* cell : cells) {
            cell->ForEachReference([&](RE::TESObjectREFR* ref) {
                consider(ref, false);
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        // 0.31.6 engine-truth pass: whatever the physics world holds under the disk, found by rays, by model path and bounds
        // and not by base FormID (a seasonal or object-swap mod changes the base under the ref). 0.31.5's walk of the cells
        // left the rock slab under the camp standing without a word.
        {
            const float startZ = std::min(a_zHigh, a_center.z + 320.0f);
            const float endZ = std::max(a_zLow, a_center.z - 320.0f);
            const float step = 80.0f;
            int         rays = 0;
            for (float dx = -a_radius; dx <= a_radius && rays < 900; dx += step) {
                for (float dy = -a_radius; dy <= a_radius && rays < 900; dy += step) {
                    if (std::hypot(dx, dy) > a_radius) {
                        continue;
                    }
                    ++rays;
                    for (const auto& h : CastDown(RE::NiPoint3{ a_center.x + dx, a_center.y + dy, startZ }, startZ - endZ, 4)) {
                        if (h.ref) {
                            consider(RE::TESForm::LookupByID<RE::TESObjectREFR>(h.ref), true);
                        }
                    }
                }
            }
            logger::info("Clear: ground cast over the disk: {} rays, {} more refs found", rays, fromRays);
        }
        std::ranges::sort(out);
        out.erase(std::unique(out.begin(), out.end()), out.end());
        for (const auto id : out) {  // disable after the walk, not during it
            if (auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id)) {
                if (ref->extraList.HasType(RE::ExtraDataType::kEnableStateParent)) {
                    SetParentedHidden(ref, true);
                } else {
                    ConsoleOnRef(ref, "disable");
                }
            }
        }
        logger::info("Clear: disabled {} refs intersecting the lair (radius {:.0f}, z {:.0f}..{:.0f}) in {} cells; left {} alone ({} landscape-sized); {} large refs explained above", out.size(),
            a_radius, a_zLow, a_zHigh, cells.size(), skipped, huge, noted);
        return out;
    }

    bool LeftOnPurpose(RE::FormID a_ref)
    {
        return g_leftOnPurpose.contains(a_ref);
    }

    std::vector<RE::FormID> RestoreFlora(const std::vector<RE::FormID>& a_refs, bool a_quiet)
    {
        std::size_t             n = 0;
        std::vector<RE::FormID> later;
        for (const auto id : a_refs) {
            auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
            if (!ref) {
                later.push_back(id);  // its cell isn't loaded: re-enable when it is
                continue;
            }
            if (ref->IsDisabled()) {
                ConsoleOnRef(ref, "enable");
                ++n;
            } else if (ref->extraList.HasType(RE::ExtraDataType::kEnableStateParent)) {
                if (SetParentedHidden(ref, false)) {
                    ++n;
                }
            }
        }
        if (!a_refs.empty() && (!a_quiet || n > 0)) {
            logger::info("Clear: restored {} refs ({} recorded, {} waiting for their cell to load)", n, a_refs.size(), later.size());
        }
        return later;
    }

    CullStats CullGrass(const RE::NiPoint3& a_center, float a_radius, bool a_restore)
    {
        CullStats                         stats;
        std::vector<RE::TESObjectCELL*>   cells;
        CollectCells(a_center, a_radius, cells);
        stats.cells = static_cast<std::uint32_t>(cells.size());
        const float r2 = a_radius * a_radius;
        bool        loggedSample = false;

        for (auto* cell : cells) {
            auto* extra = cell->extraList.GetByType<RE::ExtraCellGrassData>();
            if (!extra) {
                continue;
            }
            auto* coords = cell->GetCoordinates();
            if (!coords) {
                continue;
            }
            const float originX = static_cast<float>(kCellsPerOrigin * (coords->cellX / kCellsPerOrigin)) * kCellSize;
            const float originY = static_cast<float>(kCellsPerOrigin * (coords->cellY / kCellsPerOrigin)) * kCellSize;

            for (auto* handle : extra->grassHandles) {
                if (!handle || !handle->triShape) {
                    continue;
                }
                auto& rd = handle->triShape->GetMultiStreamTrishapeRuntimeData();
                const auto shorts = rd.instanceSize ? rd.instanceSize / 2 : 16u;  // instanceSize in bytes
                if (shorts != 16) {
                    if (!loggedSample) {
                        logger::warn("Grass: unexpected instanceSize {} bytes, skipping shape", rd.instanceSize);
                        loggedSample = true;
                    }
                    continue;
                }
                for (const auto idx : handle->instanceGroupIndicies) {
                    if (idx >= rd.instanceGroups.size()) {
                        continue;
                    }
                    auto* group = rd.instanceGroups[idx];
                    if (!group || !group->vertexBuffer) {
                        continue;
                    }
                    // Cheap AABB reject (group bound is world-space center + half-size).
                    const float dx = std::max(0.0f, std::abs(group->center.x - a_center.x) - group->size.x);
                    const float dy = std::max(0.0f, std::abs(group->center.y - a_center.y) - group->size.y);
                    if (dx * dx + dy * dy > r2) {
                        continue;
                    }
                    ++stats.groupsNear;
                    auto* vb = group->vertexBuffer;
                    if (!vb->m_data) {
                        ++stats.noCpuCopy;
                        continue;
                    }
                    auto*      data = static_cast<std::uint16_t*>(vb->m_data);
                    const auto count = std::min<std::size_t>(group->instanceCount, vb->byteWidth / 32);
                    bool       changed = false;
                    for (std::size_t i = 0; i < count; ++i) {
                        auto* inst = data + i * 16;
                        if (!loggedSample && Settings::Get().verboseLog) {
                            logger::info("Grass sample: cell ({},{}) group center ({:.0f},{:.0f}) inst0 world ({:.0f},{:.0f},{:.0f}) pad [{:04X} {:04X}]",
                                coords->cellX, coords->cellY, group->center.x, group->center.y,
                                HalfToFloat(inst[0]) + originX, HalfToFloat(inst[1]) + originY, HalfToFloat(inst[2]), inst[14], inst[15]);
                            loggedSample = true;
                        }
                        if (a_restore) {
                            if (inst[15] == kMarker) {
                                inst[2] = FloatToHalf(HalfToFloat(inst[2]) + kSink);
                                inst[15] = 0;
                                ++stats.restored;
                                changed = true;
                            }
                            continue;
                        }
                        if (inst[15] == kMarker) {
                            continue;  // already culled
                        }
                        if (inst[15] != 0) {
                            ++stats.paddingNonZero;  // halfword is in use by this data; do not touch it
                            continue;
                        }
                        const float x = HalfToFloat(inst[0]) + originX - a_center.x;
                        const float y = HalfToFloat(inst[1]) + originY - a_center.y;
                        if (x * x + y * y <= r2) {
                            inst[2] = FloatToHalf(HalfToFloat(inst[2]) - kSink);
                            inst[15] = kMarker;
                            ++stats.culled;
                            changed = true;
                        }
                    }
                    if (changed) {
                        Upload(vb, stats);
                    }
                }
            }
        }

        if (!a_restore && stats.groupsNear) {
            if (stats.immutable || stats.noCpuCopy == stats.groupsNear) {
                g_verdict = "NOT FEASIBLE on this setup (no CPU copy or immutable GPU buffer)";
            } else if (stats.culled || stats.paddingNonZero == 0) {
                g_verdict = "FEASIBLE: instances moved and GPU buffers updated";
            } else {
                g_verdict = "UNCERTAIN: padding halfword in use, nothing culled";
            }
        }
        if (stats.culled || stats.restored || stats.noCpuCopy || stats.immutable || stats.uploadFailed || stats.paddingNonZero) {
            logger::info("Grass {}: cells {} groupsNear {} culled {} restored {} noCpu {} immutable {} uploadFail {} padInUse {} -> {}",
                a_restore ? "restore" : "cull", stats.cells, stats.groupsNear, stats.culled, stats.restored,
                stats.noCpuCopy, stats.immutable, stats.uploadFailed, stats.paddingNonZero, g_verdict);
            logger::info("Grass upload: {} buffer updates via the buffer's own device context (usage {})", stats.uploads, stats.lastUsage);
        }
        return stats;
    }

    namespace
    {
        // 0.3.2 grass. 0.3.0 re-registered groups and 0.3.1 edited them in place and asked for a same-index
        // refresh; the log shows both ran (70 groups, 318 blades sunk, 70 refreshes) yet the grass stayed. On this
        // setup (Grass Cache .cgid files + NGIO + Community Shaders Grass Optimizations) whatever is drawn is
        // built from the instance data when the group is created, and later edits to the engine's copy never reach
        // it. So Hearthward now removes the blades at creation time: the detour on the native AddGroup drops (sinks)
        // every blade inside the lair from the instance data before the group exists, and raising or packing up a
        // lair asks the game to unload and reload the grass of the cells it touches. Whatever wraps AddGroup or
        // reads the group afterwards only ever sees the filtered data. Cells that stream in later go through the
        // same filter, and pack-up reloads them unfiltered.
        using AddGroupFn = std::uint32_t (*)(RE::BSMultiStreamInstanceTriShape*, std::uint32_t, std::uint16_t*, std::uint32_t, float);
        AddGroupFn                                g_addGroup = nullptr;
        std::mutex                                g_filterLock;
        std::shared_ptr<const Terrain::Footprint> g_filter;
        std::atomic<std::uint32_t>                g_seen{ 0 }, g_groupsCut{ 0 }, g_bladesCut{ 0 }, g_offsetMiss{ 0 };
        std::uint32_t                             g_seenAtRegen{ 0 };
        int                                       g_reportIn{ -1 };
        constexpr float                           kCutWeight = 0.5f;  // floor plus the inner half of the blend ring

        std::shared_ptr<const Terrain::Footprint> Filter()
        {
            std::lock_guard l(g_filterLock);
            return g_filter;
        }

        void SetFilter(const Terrain::Footprint* a_fp)
        {
            std::lock_guard l(g_filterLock);
            g_filter = a_fp ? std::make_shared<const Terrain::Footprint>(*a_fp) : nullptr;
        }

        float Reach(const Terrain::Footprint& a_fp)
        {
            return *std::max_element(a_fp.outline.begin(), a_fp.outline.end()) + 16.0f + a_fp.ramp;
        }

        std::uint32_t AddGroupThunk(RE::BSMultiStreamInstanceTriShape* a_this, std::uint32_t a_num, std::uint16_t* a_data, std::uint32_t a_stride, float a_arg4)
        {
            ++g_seen;
            const auto fp = Filter();
            if (!fp || !a_this || !a_data || !a_num || a_stride != 16) {
                return g_addGroup(a_this, a_num, a_data, a_stride, a_arg4);
            }
            // Blade x/y are relative to the grass shape's origin (verified below against the group's own bound).
            const float ox = a_this->world.translate.x, oy = a_this->world.translate.y;
            const float reach = Reach(*fp);
            std::uint32_t cut = 0;
            float         minx = FLT_MAX, maxx = -FLT_MAX, miny = FLT_MAX, maxy = -FLT_MAX;
            for (std::uint32_t i = 0; i < a_num; ++i) {
                auto*       in = a_data + static_cast<std::size_t>(i) * 16;
                const float lx = HalfToFloat(in[0]), ly = HalfToFloat(in[1]);
                minx = std::min(minx, lx), maxx = std::max(maxx, lx), miny = std::min(miny, ly), maxy = std::max(maxy, ly);
                const float x = lx + ox, y = ly + oy;
                if (std::abs(x - fp->center.x) > reach || std::abs(y - fp->center.y) > reach) {
                    continue;
                }
                float w = 0;
                Terrain::Shaped(*fp, x, y, 0.0f, &w);
                if (w >= kCutWeight) {
                    in[2] = FloatToHalf(HalfToFloat(in[2]) - kSink);
                    ++cut;
                }
            }
            const auto idx = g_addGroup(a_this, a_num, a_data, a_stride, a_arg4);
            if (cut) {
                ++g_groupsCut;
                g_bladesCut += cut;
                auto& rd = a_this->GetMultiStreamTrishapeRuntimeData();
                if (idx < rd.instanceGroups.size() && rd.instanceGroups[idx]) {
                    const auto* group = rd.instanceGroups[idx];
                    const float mx = (minx + maxx) * 0.5f + ox, my = (miny + maxy) * 0.5f + oy;
                    if (std::abs(group->center.x - mx) > 512.0f || std::abs(group->center.y - my) > 512.0f) {
                        ++g_offsetMiss;  // reported on the main thread
                    }
                }
            }
            return idx;
        }

        // Unload and reload the grass of the loaded cells around the lair (main thread). The reload is the game's
        // own grass task (cache file or generation), which creates every group through the filtered AddGroup.
        std::size_t RegenCells(const Terrain::Footprint& a_fp)
        {
            auto* mgr = RE::BGSGrassManager::GetSingleton();
            if (!mgr) {
                logger::warn("Grass: no grass manager; nothing reloaded");
                return 0;
            }
            std::vector<RE::TESObjectCELL*> cells;
            CollectCells(a_fp.center, Reach(a_fp), cells);
            std::size_t n = 0;
            for (auto* cell : cells) {
                if (!cell->extraList.GetByType<RE::ExtraCellGrassData>()) {
                    continue;  // no grass loaded there (yet): it will come through the filter when it does
                }
                mgr->RemoveCellGrass(cell);
                RE::AddCellGrassTask::CreateGrassLoadTaskForCell(cell);
                ++n;
            }
            g_seenAtRegen = g_seen.load();
            g_reportIn = 5;
            return n;
        }
    }

    bool InstallGrassHook()
    {
        REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(74595, 76323) };
        const auto                      addr = target.address();
        // mov rax,rsp / push rsi / push rdi: position-independent, so the 5 bytes run unchanged from the gateway.
        constexpr std::array<std::uint8_t, 5> kPrologue{ 0x48, 0x8B, 0xC4, 0x56, 0x57 };
        if (std::memcmp(reinterpret_cast<const void*>(addr), kPrologue.data(), kPrologue.size()) != 0) {
            const auto* b = reinterpret_cast<const std::uint8_t*>(addr);
            logger::error("Grass hook: AddGroup prologue is {:02X} {:02X} {:02X} {:02X} {:02X}, not the expected one; grass under lairs cannot be removed",
                b[0], b[1], b[2], b[3], b[4]);
            return false;
        }
        SKSE::AllocTrampoline(64);
        auto& tr = SKSE::GetTrampoline();
        auto* gw = static_cast<std::uint8_t*>(tr.allocate(kPrologue.size() + 14));
        std::memcpy(gw, kPrologue.data(), kPrologue.size());
        gw[5] = 0xFF;
        gw[6] = 0x25;
        const std::uint32_t zero = 0;
        std::memcpy(gw + 7, &zero, 4);
        const std::uint64_t resume = addr + kPrologue.size();
        std::memcpy(gw + 11, &resume, 8);
        g_addGroup = reinterpret_cast<AddGroupFn>(gw);
        tr.write_branch<5>(addr, AddGroupThunk);
        logger::info("Grass hook: native AddGroup detoured at +{:X} (blades inside a standing lair are dropped when grass loads)", addr - REL::Module::get().base());
        return true;
    }

    std::size_t RegroupGrass(const Terrain::Footprint& a_fp)
    {
        if (!g_addGroup) {
            logger::warn("Grass: hook not installed; grass under the lair stays");
            return 0;
        }
        SetFilter(&a_fp);
        g_groupsCut = 0;
        g_bladesCut = 0;
        g_offsetMiss = 0;
        const auto n = RegenCells(a_fp);
        logger::info("Grass: filter on for the lair; reloading grass in {} cells", n);
        return n;
    }

    void TickGrass(const Terrain::Footprint& a_fp)
    {
        if (!Filter() && g_addGroup) {
            // After a load with a lair standing: grass may have loaded before the footprint was known.
            SetFilter(&a_fp);
            const auto n = RegenCells(a_fp);
            logger::info("Grass: lair standing after load; filter on, reloading grass in {} cells", n);
        }
        if (g_reportIn > 0 && --g_reportIn == 0) {
            logger::info("Grass: {} groups created since the reload, {} with blades cut, {} blades removed{}", g_seen.load() - g_seenAtRegen, g_groupsCut.load(),
                g_bladesCut.load(), g_offsetMiss.load() ? fmt::format(" ({} groups whose bound disagreed with the shape origin)", g_offsetMiss.load()) : std::string{});
        }
    }

    std::size_t RestoreGrass()
    {
        const auto fp = Filter();
        if (!fp) {
            return 0;
        }
        SetFilter(nullptr);
        const auto n = RegenCells(*fp);
        g_reportIn = -1;
        logger::info("Grass: filter off; reloading the original grass in {} cells", n);
        return n;
    }

    void ClearGrassFilter()
    {
        SetFilter(nullptr);
    }
}
