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

#include "WardFx.h"
#include "WardMath.h"

#include <array>
#include <chrono>
#include <unordered_map>
#include <vector>

namespace HW::WardFx
{
    namespace
    {
        using clock = std::chrono::steady_clock;
        constexpr float kModelR = 296.0f;  // the mesh's radius (tools/art/ward.py R)

        struct Layer
        {
            RE::BSEffectShaderMaterial* mat{ nullptr };
            float                       scale{ 1.0f };  // the mesh's own emissive multiple
        };
        struct Ripple
        {
            RE::NiAVObject*             node{ nullptr };
            RE::BSEffectShaderMaterial* mat{ nullptr };
            float                       scale{ 1.0f };
            clock::time_point           start{};
            bool                        live{ false };
        };
        struct Ward
        {
            RE::NiAVObject*                                  obj{ nullptr };
            std::vector<Layer>                               layers;  // the shell, the inside shell, the ring (and an old mesh's layers)
            Layer                                            wisps;
            std::array<Ripple, WardMath::kRipples>           ripples{};
            RE::NiAVObject*                                  base{ nullptr };
            float                                            scaleSet{ -1.0f };
            float                                            groundLocal{ 0.0f };  // the rune ring's height in the mesh (its rim's ground)
            WardMath::Colour                                 shown{ -1.0f, -1.0f, -1.0f };
            float                                            alphaShown{ -1.0f }, gainShown{ -1.0f }, alpha{ 0.0f }, gain{ 1.0f };
            WardMath::Colour                                 colour{};
            std::uint64_t                                    seenFrame{ 0 };
            clock::time_point                                seen{}, lastRipple{};
            std::unordered_map<std::uint32_t, clock::time_point> bySource;
        };
        std::unordered_map<RE::FormID, Ward> g_wards;
        std::uint64_t                        g_frame{ 1 };
        std::uint32_t                        g_logs{ 0 };
        clock::time_point                    g_t0{ clock::now() };

        struct Tracked
        {
            RE::NiPoint3      pos{};
            clock::time_point seen{};
        };
        std::unordered_map<RE::FormID, Tracked> g_proj;
        clock::time_point                       g_projScan{};

        RE::TESObjectREFR* Ref(RE::FormID a_id) { return a_id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id) : nullptr; }

        void Bind(Ward& w, RE::TESObjectREFR* a_ref, RE::NiAVObject* a_obj)
        {
            w = Ward{};
            w.obj = a_obj;
            int ripples = 0;
            RE::BSVisit::TraverseScenegraphGeometries(a_obj, [&](RE::BSGeometry* a_geom) {
                auto* prop = a_geom->GetGeometryRuntimeData().shaderProperty.get();
                auto* eff = prop ? netimmerse_cast<RE::BSEffectShaderProperty*>(prop) : nullptr;
                if (!eff || !eff->material) {
                    return RE::BSVisit::BSVisitControl::kContinue;
                }
                eff->SetMaterial(eff->material, true);  // this reference's own copy
                auto*             mat = static_cast<RE::BSEffectShaderMaterial*>(eff->material);
                const std::string name = a_geom->name.c_str();
                mat->baseColor.alpha = 0.0f;
                if (name == "HW_WardWisps") {
                    w.wisps = { mat, mat->baseColorScale };
                } else if (name.starts_with("HW_WardRipple")) {
                    const auto k = static_cast<std::size_t>(name[13] - '0');
                    if (k < w.ripples.size()) {
                        w.ripples[k] = { a_geom->parent, mat, mat->baseColorScale, {}, false };
                        ++ripples;
                    }
                } else {
                    w.layers.push_back({ mat, mat->baseColorScale });
                }
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            w.base = a_obj->GetObjectByName("HW_WardBase");
            if (g_logs++ < 40) {
                logger::info("Ward: {:08X} bound: {} layer(s), wisps {}, {} ripple slot(s), base {} (radius {:.0f})", a_ref->GetFormID(), w.layers.size(),
                    w.wisps.mat ? "yes" : "no", ripples, w.base ? "yes" : "no", a_ref->GetScale() * kModelR);
            }
        }

        // the rune ring on the ground under the rim, 3 units up: once per bind and when the ward is re-fitted (not per frame)
        void PlaceBase(Ward& w, RE::TESObjectREFR* a_ref)
        {
            const float s = a_ref->GetScale();
            if (!w.base || std::abs(s - w.scaleSet) < 0.001f) {
                return;
            }
            w.scaleSet = s;
            const auto c = a_ref->GetPosition();
            std::vector<float> zs;
            auto*              tes = RE::TES::GetSingleton();
            auto*              cell = a_ref->GetParentCell();
            if (tes && cell && !cell->IsInteriorCell()) {
                for (int k = 0; k < 12; ++k) {
                    const float a = static_cast<float>(k) * 0.5235988f;
                    float       h = 0.0f;
                    const float rr = s * kModelR * 0.99f;
                    if (tes->GetLandHeight(RE::NiPoint3{ c.x + rr * std::cos(a), c.y + rr * std::sin(a), c.z + 2000.0f }, h) && std::abs(h - c.z) < s * kModelR * 0.3f) {
                        zs.push_back(h);
                    }
                }
            }
            float zg = c.z;
            if (!zs.empty()) {
                std::nth_element(zs.begin(), zs.begin() + static_cast<std::ptrdiff_t>(zs.size() / 2), zs.end());
                zg = zs[zs.size() / 2];
            }
            const auto bp = WardMath::BasePlacement(zg - c.z, s, kModelR);
            w.groundLocal = bp.z;
            w.base->local.translate = RE::NiPoint3{ 0.0f, 0.0f, bp.z };
            w.base->local.scale = bp.scale;
            RE::NiUpdateData ud{};
            w.base->Update(ud);
            logger::info("Ward: {:08X} rune ring set on the ground under its rim ({:.0f} below its centre, {} of 12 samples; ring scale {:.3f})",
                a_ref->GetFormID(), c.z - zg, zs.size(), bp.scale);
        }

        void WriteLayers(Ward& w)
        {
            const auto  pale = WardMath::Pale(w.colour);
            const bool  colourChanged = std::abs(pale.r - w.shown.r) + std::abs(pale.g - w.shown.g) + std::abs(pale.b - w.shown.b) > 0.004f;
            const bool  alphaChanged = std::abs(w.alpha - w.alphaShown) > 0.002f;
            const bool  gainChanged = std::abs(w.gain - w.gainShown) > 0.01f;
            if (!colourChanged && !alphaChanged && !gainChanged) {
                return;  // the resting ward: nothing written
            }
            w.shown = pale, w.alphaShown = w.alpha, w.gainShown = w.gain;
            auto set = [&](const Layer& l) {
                if (!l.mat) {
                    return;
                }
                l.mat->baseColor.red = pale.r;
                l.mat->baseColor.green = pale.g;
                l.mat->baseColor.blue = pale.b;
                l.mat->baseColor.alpha = std::clamp(w.alpha, 0.0f, 1.0f);
                l.mat->baseColorScale = l.scale * w.gain;
            };
            for (const auto& l : w.layers) {
                set(l);
            }
            set(w.wisps);
        }

        void Start(Ward& w, RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_world, std::uint32_t a_source)
        {
            const auto now = clock::now();
            if (w.alpha < 0.05f || now - w.lastRipple < std::chrono::milliseconds(60)) {
                return;
            }
            if (a_source) {
                auto& t = w.bySource[a_source];
                if (now - t < std::chrono::milliseconds(500)) {
                    return;
                }
                t = now;
            }
            // the impact in the mesh's own frame
            const auto& wt = w.obj->world;
            const auto  local = wt.rotate.Transpose() * (a_world - wt.translate);
            const float len = local.Length();
            if (len < 1.0f) {
                return;
            }
            const RE::NiPoint3 d = local / len;
            if (d.z * kModelR < w.groundLocal - 4.0f) {
                return;  // under the ground there
            }
            // a free slot, else the oldest
            std::size_t k = 0;
            for (std::size_t i = 0; i < w.ripples.size(); ++i) {
                if (!w.ripples[i].live) {
                    k = i;
                    break;
                }
                if (w.ripples[i].start < w.ripples[k].start) {
                    k = i;
                }
            }
            auto& rp = w.ripples[k];
            if (!rp.node || !rp.mat) {
                return;
            }
            const auto m = WardMath::Basis(d.x, d.y, d.z);
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c) {
                    rp.node->local.rotate.entry[r][c] = m[static_cast<std::size_t>(r * 3 + c)];
                }
            }
            rp.node->local.translate = {};
            rp.node->local.scale = 1.0f;
            rp.node->SetAppCulled(false);
            RE::NiUpdateData ud{};
            rp.node->Update(ud);
            rp.start = now;
            rp.live = true;
            w.lastRipple = now;
            if (g_logs++ < 60) {
                logger::info("Ward: {:08X} struck at ({:.0f},{:.0f},{:.0f}); ripple {}", a_ref->GetFormID(), a_world.x, a_world.y, a_world.z, k);
            }
        }

        void Animate(Ward& w, clock::time_point a_now)
        {
            const float t = std::chrono::duration<float>(a_now - g_t0).count();
            if (w.wisps.mat) {
                w.wisps.mat->texCoordOffset[0].y = std::fmod(-WardMath::kWispsRise * t, 1.0f);  // continuous: the texture tiles
            }
            const auto pale = WardMath::Pale(w.colour);
            for (auto& rp : w.ripples) {
                if (!rp.live) {
                    continue;
                }
                const auto st = WardMath::RippleCurve(std::chrono::duration<float>(a_now - rp.start).count(), pale);
                if (st.alpha <= 0.0f) {
                    rp.live = false;
                    rp.node->SetAppCulled(true);
                    rp.mat->baseColor.alpha = 0.0f;
                    continue;
                }
                rp.mat->baseColor.red = st.colour.r;
                rp.mat->baseColor.green = st.colour.g;
                rp.mat->baseColor.blue = st.colour.b;
                rp.mat->baseColor.alpha = st.alpha * std::clamp(w.alpha, 0.0f, 1.0f);
                rp.mat->baseColorScale = rp.scale * w.gain;
                rp.mat->texCoordScale[0] = { st.uvScale, st.uvScale };
                rp.mat->texCoordOffset[0] = { 0.5f - 0.5f * st.uvScale, 0.5f - 0.5f * st.uvScale };
            }
        }

        // projectiles (arrows, bolts, spells) crossing a shown ward's shell: a ripple where they cross. Collected every 100 ms,
        // followed every frame.
        void Projectiles(clock::time_point a_now)
        {
            auto* tes = RE::TES::GetSingleton();
            if (!tes) {
                return;
            }
            if (a_now - g_projScan >= std::chrono::milliseconds(100)) {
                g_projScan = a_now;
                for (const auto& [id, w] : g_wards) {
                    auto* ref = w.seenFrame == g_frame ? Ref(id) : nullptr;
                    if (!ref) {
                        continue;
                    }
                    tes->ForEachReferenceInRange(ref, ref->GetScale() * kModelR + 4000.0f, [&](RE::TESObjectREFR* r) {
                        const auto t = r ? static_cast<std::uint32_t>(r->GetFormType()) : 0u;
                        if (t >= static_cast<std::uint32_t>(RE::FormType::ProjectileMissile) && t <= static_cast<std::uint32_t>(RE::FormType::ProjectileBarrier) &&
                            !g_proj.contains(r->GetFormID())) {
                            g_proj[r->GetFormID()] = { r->GetPosition(), a_now };
                        }
                        return RE::BSContainer::ForEachResult::kContinue;
                    });
                }
            }
            std::erase_if(g_proj, [&](auto& kv) {
                auto* r = Ref(kv.first);
                if (!r || r->IsDeleted() || a_now - kv.second.seen > std::chrono::seconds(10)) {
                    return true;
                }
                const auto p1 = r->GetPosition();
                const auto p0 = kv.second.pos;
                kv.second.pos = p1;
                for (auto& [id, w] : g_wards) {
                    auto* ward = w.seenFrame == g_frame ? Ref(id) : nullptr;
                    if (!ward) {
                        continue;
                    }
                    RE::NiPoint3 hit;
                    const auto   c = ward->GetPosition();
                    if (WardMath::SegmentCrossesSphere(p0.x - c.x, p0.y - c.y, p0.z - c.z, p1.x - c.x, p1.y - c.y, p1.z - c.z, ward->GetScale() * kModelR, hit.x, hit.y, hit.z)) {
                        Start(w, ward, hit + c, kv.first);
                    }
                }
                return false;
            });
        }
    }

    void Show(RE::TESObjectREFR* a_ward, const Look& a_look, float a_alpha)
    {
        auto* obj = a_ward && !a_ward->IsDisabled() ? a_ward->Get3D() : nullptr;
        if (!obj) {
            return;
        }
        auto& w = g_wards[a_ward->GetFormID()];
        if (w.obj != obj) {
            Bind(w, a_ward, obj);
        }
        PlaceBase(w, a_ward);
        w.colour = { a_look.r, a_look.g, a_look.b };
        w.alpha = a_alpha;
        w.gain = a_look.gain;
        w.seenFrame = g_frame;
        w.seen = clock::now();
        WriteLayers(w);
    }

    void Impact(RE::TESObjectREFR* a_ward, const RE::NiPoint3& a_world, std::uint32_t a_source)
    {
        const auto it = a_ward ? g_wards.find(a_ward->GetFormID()) : g_wards.end();
        if (it == g_wards.end() || !it->second.obj || a_ward->Get3D() != it->second.obj) {
            return;
        }
        Start(it->second, a_ward, a_world, a_source);
    }

    void ImpactToward(RE::TESObjectREFR* a_ward, const RE::NiPoint3& a_at, std::uint32_t a_source)
    {
        if (!a_ward) {
            return;
        }
        const auto  c = a_ward->GetPosition();
        auto        d = a_at - c;
        const float len = d.Length();
        if (len < 1.0f) {
            return;
        }
        Impact(a_ward, c + d * (a_ward->GetScale() * kModelR / len), a_source);
    }

    void Tick()
    {
        const auto now = clock::now();
        for (auto it = g_wards.begin(); it != g_wards.end();) {
            auto& w = it->second;
            auto* ref = Ref(it->first);
            if (!ref || now - w.seen > std::chrono::seconds(2) || ref->Get3D() != w.obj) {
                it = g_wards.erase(it);  // not shown lately, or its 3D is gone: bound again when it shows
                continue;
            }
            if (w.seenFrame == g_frame) {
                Animate(w, now);
            }
            ++it;
        }
        if (!g_wards.empty()) {
            Projectiles(now);
        } else {
            g_proj.clear();
        }
        ++g_frame;
    }

    void Reset()
    {
        g_wards.clear();
        g_proj.clear();
    }

    float Radius(RE::FormID a_ward)
    {
        auto* r = Ref(a_ward);
        return r && g_wards.contains(a_ward) ? r->GetScale() * kModelR : 0.0f;
    }
}
