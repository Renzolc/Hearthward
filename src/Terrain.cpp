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
// Hearthward's own files are also available under the MIT license (LICENSE-MIT).

#include "Terrain.h"
#include "Settings.h"

#include <cfloat>
#include <set>

// See Terrain.h. Layouts verified against SkyrimSE.exe 1.7.104 (disassembly of the heightfield shapes'
// getAabb/getHeightAt and of LAND quad loading), not taken from SkyBuild's code.
namespace HW::Terrain
{
    namespace
    {
        constexpr float kCell = 4096.0f;
        constexpr float kQuad = 2048.0f;
        constexpr float kStep = 128.0f;
        constexpr int   kN = 17;
        constexpr int   kVerts = kN * kN;

        // hkpCompressedSampledHeightFieldShape (1.7.104): resolution, compressed u16 samples and dequantisation.
        constexpr std::size_t kHfXRes = 0x20, kHfZRes = 0x24, kHfExtentsY = 0x64, kHfStorage = 0x70, kHfCount = 0x78,
                              kHfOffset = 0x84, kHfScale = 0x88;
        constexpr std::size_t kBvCollection = 0x30;                       // hkpTriSampledHeightFieldBvTreeShape -> collection
        constexpr std::size_t kCollHeightfield = 0x30, kCollWeldSize = 0x48;  // collection -> heightfield, welding info size

        template <class T>
        T& At(void* a_base, std::size_t a_off) { return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(a_base) + a_off); }

        float Half(std::uint16_t h)
        {
            const std::uint32_t sign = (h & 0x8000u) << 16;
            std::uint32_t       exp = (h >> 10) & 0x1F, man = h & 0x3FF, bits;
            if (exp == 0) {
                if (man == 0) {
                    bits = sign;
                } else {
                    exp = 127 - 15 + 1;
                    while ((man & 0x400) == 0) {
                        man <<= 1;
                        --exp;
                    }
                    bits = sign | (exp << 23) | ((man & 0x3FF) << 13);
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
        std::uint16_t ToHalf(float f)
        {
            std::uint32_t x;
            std::memcpy(&x, &f, 4);
            const std::uint32_t sign = (x >> 16) & 0x8000u;
            const std::int32_t  exp = static_cast<std::int32_t>((x >> 23) & 0xFF) - 127 + 15;
            const std::uint32_t man = x & 0x7FFFFF;
            if (exp <= 0) {
                return static_cast<std::uint16_t>(sign);
            }
            if (exp >= 31) {
                return static_cast<std::uint16_t>(sign | 0x7BFF);
            }
            std::uint32_t h = sign | (static_cast<std::uint32_t>(exp) << 10) | (man >> 13);
            if (man & 0x1000) {
                ++h;
            }
            return static_cast<std::uint16_t>(h);
        }

        struct Collision
        {
            RE::NiPointer<RE::bhkRigidBody> body;
            void*                           hf{ nullptr };
            void*                           coll{ nullptr };
            std::vector<std::uint16_t>      samples;   // original compressed samples
            float                           offset{ 0 }, scale{ 0 }, extentsY{ 0 };
            std::int32_t                    weld{ 0 };
            std::array<int, kVerts>         map{};     // heightfield sample index for each LAND vertex
            float                           a{ 0 }, b{ 0 };  // sample = a * landHeight + b
        };

        struct Render
        {
            RE::NiPointer<RE::BSTriShape>  geom;
            RE::BSGraphics::TriShape*      rd{ nullptr };
            std::vector<std::uint8_t>      raw;          // original CPU vertex bytes
            REX::W32::ID3D11Buffer*        original{ nullptr };  // the game's buffer (when we swapped in our own)
            REX::W32::ID3D11Buffer*        ours{ nullptr };
            std::array<int, kVerts>        vert{};       // vertex index for each LAND vertex (-1: none)
            std::uint32_t                  stride{ 0 }, count{ 0 }, normalOff{ 0 };
            bool                           full{ false }, normals{ false };
            float                          zoff{ 0 };    // vertex z = absolute height + zoff
        };

        struct Quad
        {
            RE::FormID                          cell{ 0 };
            int                                 q{ 0 };
            RE::TESObjectLAND::LoadedLandData*  data{ nullptr };
            std::array<float, kVerts>           heights{};
            std::array<RE::CHAR_NORM, kVerts>   normals{};
            std::optional<Render>               render;
            std::optional<Collision>            collision;
            float                               maxCut{ 0 }, maxFill{ 0 };
        };

        std::optional<Footprint> g_fp;
        std::vector<Quad>        g_quads;
        std::uint32_t            g_skipped{ 0 }, g_renderEdits{ 0 }, g_collisionEdits{ 0 }, g_reapplied{ 0 };
        std::string              g_last{ "not used yet" };

        float Smooth(float t)
        {
            t = std::clamp(t, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        float OutlineAt(const Footprint& a_fp, float a_deg)
        {
            a_deg = std::fmod(std::fmod(a_deg, 360.0f) + 360.0f, 360.0f);
            const float f = a_deg / 5.0f;
            const int   i = static_cast<int>(f) % 72;
            const float t = f - std::floor(f);
            return a_fp.outline[i] * (1.0f - t) + a_fp.outline[(i + 1) % 72] * t;
        }

        void CellsNear(const Footprint& a_fp, float a_r, std::vector<RE::TESObjectCELL*>& a_out)
        {
            auto* tes = RE::TES::GetSingleton();
            auto* grid = tes ? tes->gridCells : nullptr;
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ws = player ? player->GetWorldspace() : nullptr;
            if (!grid || !ws || ws->GetFormID() != a_fp.worldspace) {
                return;
            }
            for (std::uint32_t gx = 0; gx < grid->length; ++gx) {
                for (std::uint32_t gy = 0; gy < grid->length; ++gy) {
                    auto* cell = grid->GetCell(gx, gy);
                    if (!cell || !cell->IsExteriorCell() || !cell->IsAttached()) {
                        continue;
                    }
                    auto* c = cell->GetCoordinates();
                    if (!c) {
                        continue;
                    }
                    const float x0 = c->cellX * kCell, y0 = c->cellY * kCell;
                    const float dx = std::max({ x0 - a_fp.center.x, 0.0f, a_fp.center.x - (x0 + kCell) });
                    const float dy = std::max({ y0 - a_fp.center.y, 0.0f, a_fp.center.y - (y0 + kCell) });
                    if (dx * dx + dy * dy <= a_r * a_r) {
                        a_out.push_back(cell);
                    }
                }
            }
        }

        // LAND vertex (i, j) of quad q: x = cellX*4096 + (q&1)*2048 + i*128, y = cellY*4096 + (q>>1)*2048 + j*128,
        // heights[q][j*17 + i]. Checked at runtime against TES::GetLandHeight before anything is edited.
        RE::NiPoint2 VertexXY(const RE::EXTERIOR_DATA* a_c, int a_q, int a_i, int a_j)
        {
            return { a_c->cellX * kCell + (a_q & 1) * kQuad + a_i * kStep, a_c->cellY * kCell + (a_q >> 1) * kQuad + a_j * kStep };
        }

        bool QuadTouches(const Footprint& a_fp, const RE::EXTERIOR_DATA* a_c, int a_q, float a_r)
        {
            const auto  o = VertexXY(a_c, a_q, 0, 0);
            const float dx = std::max({ o.x - a_fp.center.x, 0.0f, a_fp.center.x - (o.x + kQuad) });
            const float dy = std::max({ o.y - a_fp.center.y, 0.0f, a_fp.center.y - (o.y + kQuad) });
            return dx * dx + dy * dy <= a_r * a_r;
        }

        // ---- render ----
        std::optional<Render> MatchRender(RE::BSTriShape* a_geom, const RE::EXTERIOR_DATA* a_c, int a_q, const float* a_heights)
        {
            if (!a_geom) {
                return std::nullopt;
            }
            auto* rd = a_geom->GetGeometryRuntimeData().rendererData;
            if (!rd || !rd->rawVertexData || !rd->vertexBuffer) {
                return std::nullopt;
            }
            Render r;
            r.geom.reset(a_geom);
            r.rd = rd;
            const auto desc = *reinterpret_cast<const std::uint64_t*>(&rd->vertexDesc);
            r.stride = static_cast<std::uint32_t>(desc & 0xF) * 4;
            r.full = rd->vertexDesc.HasFlag(RE::BSGraphics::Vertex::VF_FULLPREC);
            r.normals = rd->vertexDesc.HasFlag(RE::BSGraphics::Vertex::VF_NORMAL);
            r.normalOff = rd->vertexDesc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_NORMAL);
            REX::W32::D3D11_BUFFER_DESC bd{};
            rd->vertexBuffer->GetDesc(&bd);
            if (!r.stride || bd.byteWidth < r.stride) {
                return std::nullopt;
            }
            r.count = bd.byteWidth / r.stride;
            if (r.count < kVerts || r.count > 4 * kVerts) {
                return std::nullopt;
            }
            const auto& w = a_geom->world;
            if (std::abs(w.scale - 1.0f) > 1e-3f) {
                return std::nullopt;
            }
            // 0.3.1 matched world positions (vertex + geometry translate) against the LAND grid and found 0 of
            // 289 on this setup (Terrain Helper / Community Shaders landscape). 0.3.2 matches the vertex grid by
            // its own layout instead: the 17x17 vertices sit kStep apart from the quad's corner vertex, and their
            // z differs from the LAND heights by one constant offset, whatever space the mesh is in.
            r.vert.fill(-1);
            struct V { float x, y, z; };
            std::vector<V> vs(r.count);
            float          minx = FLT_MAX, miny = FLT_MAX;
            for (std::uint32_t v = 0; v < r.count; ++v) {
                const auto* p = rd->rawVertexData + static_cast<std::size_t>(v) * r.stride;
                if (r.full) {
                    std::memcpy(&vs[v].x, p, 4);
                    std::memcpy(&vs[v].y, p + 4, 4);
                    std::memcpy(&vs[v].z, p + 8, 4);
                } else {
                    std::uint16_t h[3];
                    std::memcpy(h, p, 6);
                    vs[v] = { Half(h[0]), Half(h[1]), Half(h[2]) };
                }
                minx = std::min(minx, vs[v].x);
                miny = std::min(miny, vs[v].y);
            }
            const float tol = r.full ? 1.0f : 4.0f;
            std::vector<float> dz;
            std::array<float, kVerts> vz{};
            for (std::uint32_t v = 0; v < r.count; ++v) {
                const int i = static_cast<int>(std::lround((vs[v].x - minx) / kStep));
                const int j = static_cast<int>(std::lround((vs[v].y - miny) / kStep));
                if (i < 0 || j < 0 || i >= kN || j >= kN || std::abs(vs[v].x - (minx + i * kStep)) > tol || std::abs(vs[v].y - (miny + j * kStep)) > tol) {
                    continue;
                }
                const int idx = j * kN + i;
                if (r.vert[idx] < 0) {
                    r.vert[idx] = static_cast<int>(v);
                    vz[idx] = vs[v].z;
                    dz.push_back(vs[v].z - a_heights[idx]);
                }
            }
            int matched = 0;
            if (!dz.empty()) {
                auto sorted = dz;
                std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
                r.zoff = sorted[sorted.size() / 2];
                for (int k = 0; k < kVerts; ++k) {
                    if (r.vert[k] >= 0 && std::abs(vz[k] - a_heights[k] - r.zoff) <= (r.full ? 2.0f : 8.0f)) {
                        ++matched;
                    } else {
                        r.vert[k] = -1;
                    }
                }
            }
            if (matched < kVerts - 2) {
                const auto o = VertexXY(a_c, a_q, 0, 0);
                logger::info("Terrain: render quad not matched ({} of {} vertices, stride {}, full {}, {} verts; v0 local ({:.0f},{:.0f},{:.0f}) geom at ({:.0f},{:.0f},{:.0f}) quad corner ({:.0f},{:.0f}) h0 {:.0f})",
                    matched, kVerts, r.stride, r.full, r.count, vs.empty() ? 0.f : vs[0].x, vs.empty() ? 0.f : vs[0].y, vs.empty() ? 0.f : vs[0].z,
                    w.translate.x, w.translate.y, w.translate.z, o.x, o.y, a_heights[0]);
                return std::nullopt;
            }
            r.raw.assign(rd->rawVertexData, rd->rawVertexData + static_cast<std::size_t>(r.count) * r.stride);
            return r;
        }

        bool Upload(Render& a_r, const std::uint8_t* a_bytes)
        {
            auto* vb = a_r.rd->vertexBuffer;
            REX::W32::ID3D11Device*        device = nullptr;
            REX::W32::ID3D11DeviceContext* context = nullptr;
            vb->GetDevice(&device);
            if (!device) {
                return false;
            }
            device->GetImmediateContext(&context);
            REX::W32::D3D11_BUFFER_DESC desc{};
            vb->GetDesc(&desc);
            bool ok = false;
            if (desc.usage == REX::W32::D3D11_USAGE_DEFAULT && context) {
                context->UpdateSubresource(vb, 0, nullptr, a_bytes, 0, 0);
                ok = true;
            } else {
                // Immutable/dynamic land buffer: make our own copy and swap it in (the original is kept for restore).
                REX::W32::D3D11_SUBRESOURCE_DATA init{};
                init.sysMem = a_bytes;
                desc.usage = REX::W32::D3D11_USAGE_DEFAULT;
                desc.cpuAccessFlags = 0;
                REX::W32::ID3D11Buffer* nb = nullptr;
                if (device->CreateBuffer(&desc, &init, &nb) >= 0 && nb) {
                    if (!a_r.original) {
                        a_r.original = vb;
                    } else if (a_r.ours) {
                        a_r.ours->Release();
                    }
                    a_r.ours = nb;
                    a_r.rd->vertexBuffer = nb;
                    ok = true;
                }
            }
            if (context) {
                context->Release();
            }
            device->Release();
            return ok;
        }

        void RestoreRender(Render& a_r)
        {
            if (!a_r.rd) {
                return;
            }
            std::memcpy(a_r.rd->rawVertexData, a_r.raw.data(), a_r.raw.size());
            if (a_r.original) {
                a_r.rd->vertexBuffer = a_r.original;
                if (a_r.ours) {
                    a_r.ours->Release();
                }
                a_r.original = a_r.ours = nullptr;
            } else {
                Upload(a_r, a_r.raw.data());
            }
        }

        // ---- collision ----
        std::uintptr_t Vtbl(const REL::VariantID& a_id) { return REL::Relocation<std::uintptr_t>{ a_id }.address(); }

        std::optional<Collision> MatchCollision(RE::TESObjectCELL* a_cell, int a_q, const float* a_heights)
        {
            auto* xh = a_cell->extraList.GetByType<RE::ExtraHavok>();
            auto* mopp = xh ? xh->cellMopp.get() : nullptr;
            if (!mopp) {
                return std::nullopt;
            }
            static const auto bvVt = Vtbl(RE::VTABLE_hkpTriSampledHeightFieldBvTreeShape[0]);
            static const auto collVt = Vtbl(RE::VTABLE_hkpTriSampledHeightFieldCollection[0]);
            static const auto hfVt = Vtbl(RE::VTABLE_hkpCompressedSampledHeightFieldShape[0]);
            std::optional<Collision> best;
            double                   bestErr = 1e30;
            for (auto& bodyPtr : mopp->rigidBodies) {
                auto* body = bodyPtr.get();
                auto* hk = body ? static_cast<RE::hkpWorldObject*>(body->referencedObject.get()) : nullptr;
                auto* shape = hk ? const_cast<RE::hkpShape*>(hk->collidable.shape) : nullptr;
                if (!shape || *reinterpret_cast<std::uintptr_t*>(shape) != bvVt) {
                    continue;
                }
                void* coll = At<void*>(shape, kBvCollection);
                if (!coll || *reinterpret_cast<std::uintptr_t*>(coll) != collVt) {
                    continue;
                }
                void* hf = At<void*>(coll, kCollHeightfield);
                if (!hf || *reinterpret_cast<std::uintptr_t*>(hf) != hfVt) {
                    continue;
                }
                const int xr = At<std::int32_t>(hf, kHfXRes), zr = At<std::int32_t>(hf, kHfZRes);
                auto*     st = At<std::uint16_t*>(hf, kHfStorage);
                const int n = At<std::int32_t>(hf, kHfCount);
                // One heightfield per quad (17x17) or per cell (33x33); anything else is not LAND collision.
                const bool whole = xr == 2 * kN - 1 && zr == 2 * kN - 1;
                if (!((xr == kN && zr == kN) || whole) || !st || n < xr * zr) {
                    continue;
                }
                const int ox = whole ? (a_q & 1) * (kN - 1) : 0, oz = whole ? (a_q >> 1) * (kN - 1) : 0;
                const float off = At<float>(hf, kHfOffset), sc = At<float>(hf, kHfScale);
                // Try the four grid orientations; keep the one where the samples are an exact linear map of the heights.
                static int s_learnedM = 0;  // grid orientation seen on a non-flat quad; flat quads can't tell
                for (int mi = 0; mi < 4; ++mi) {
                    const int m = (s_learnedM + mi) % 4;
                    std::array<int, kVerts> map{};
                    for (int j = 0; j < kN; ++j) {
                        for (int i = 0; i < kN; ++i) {
                            const int gx = i + ox, gz0 = j + oz;
                            const int gz = (m & 1) ? (zr - 1 - gz0) : gz0;
                            map[j * kN + i] = (m & 2) ? (gx * zr + gz) : (gz * xr + gx);
                        }
                    }
                    // Fit on interior vertices only: edge vertices are shared with a neighbouring quad that may
                    // already be shaped in the same heightfield.
                    const auto interior = [](int k) { const int i = k % kN, j = k / kN; return i > 0 && j > 0 && i < kN - 1 && j < kN - 1; };
                    constexpr int kInner = (kN - 2) * (kN - 2);
                    double sh = 0, ss = 0, shh = 0, shs = 0;
                    for (int k = 0; k < kVerts; ++k) {
                        if (!interior(k)) {
                            continue;
                        }
                        const double h = a_heights[k], s = st[map[k]] * static_cast<double>(sc) + off;
                        sh += h;
                        ss += s;
                        shh += h * h;
                        shs += h * s;
                    }
                    const double var = shh - sh * sh / kInner;
                    static double s_learnedA = 0.0142875;  // havok units per game unit; refined from any non-flat quad
                    double       a = s_learnedA, b = 0;
                    if (var > 1.0) {
                        a = (shs - sh * ss / kInner) / var;
                    }
                    b = (ss - a * sh) / kInner;
                    if (a <= 0) {
                        continue;
                    }
                    double err = 0;
                    for (int k = 0; k < kVerts; ++k) {
                        if (!interior(k)) {
                            continue;
                        }
                        const double s = st[map[k]] * static_cast<double>(sc) + off;
                        err = std::max(err, std::abs((s - b) / a - a_heights[k]));  // in game units
                    }
                    if (err < 4.0 && var > 1.0 && a > 0) {
                        s_learnedA = a;
                        s_learnedM = m;
                    }
                    if (err < 4.0 && err + 1e-3 < bestErr) {
                        bestErr = err;
                        Collision c;
                        c.body.reset(body);
                        c.hf = hf;
                        c.coll = coll;
                        c.map = map;
                        c.a = static_cast<float>(a);
                        c.b = static_cast<float>(b);
                        best = std::move(c);
                    }
                }
            }
            if (best) {
                auto* st = At<std::uint16_t*>(best->hf, kHfStorage);
                const int n = At<std::int32_t>(best->hf, kHfCount);
                best->samples.assign(st, st + n);
                best->offset = At<float>(best->hf, kHfOffset);
                best->scale = At<float>(best->hf, kHfScale);
                best->extentsY = At<float>(best->hf, kHfExtentsY);
                best->weld = At<std::int32_t>(best->coll, kCollWeldSize);
            }
            return best;
        }

        void Reinsert(RE::TESObjectCELL* a_cell, RE::bhkRigidBody* a_body)
        {
            auto* world = a_cell->GetbhkWorld();
            if (!world || !a_body) {
                return;
            }
            a_body->RemoveFromCurrentWorld();  // virtual
            a_body->MoveToWorld(world);        // virtual: re-added with a fresh broadphase AABB
        }

        void WriteCollision(Collision& a_c, const float* a_heights)
        {
            auto*      st = At<std::uint16_t*>(a_c.hf, kHfStorage);
            const int  n = static_cast<int>(a_c.samples.size());
            std::vector<float> s(n);
            for (int k = 0; k < n; ++k) {
                s[k] = a_c.samples[k] * a_c.scale + a_c.offset;
            }
            for (int k = 0; k < kVerts; ++k) {
                s[a_c.map[k]] = a_c.a * a_heights[k] + a_c.b;
            }
            float off = a_c.offset, sc = a_c.scale;
            const auto [lo, hi] = std::minmax_element(s.begin(), s.end());
            if (*lo < off || *hi > off + sc * 65535.0f) {
                off = *lo;
                sc = std::max((*hi - *lo) / 65535.0f, 1e-6f);
            }
            for (int k = 0; k < n; ++k) {
                st[k] = static_cast<std::uint16_t>(std::clamp(std::lround((s[k] - off) / sc), 0L, 65535L));
            }
            At<float>(a_c.hf, kHfOffset) = off;
            At<float>(a_c.hf, kHfScale) = sc;
            At<float>(a_c.hf, kHfExtentsY) = -1.0f;      // getAabb recomputes the height range from the samples
            At<std::int32_t>(a_c.coll, kCollWeldSize) = 0;  // stale welding info would refer to the old triangles
        }

        void RestoreCollision(Collision& a_c)
        {
            auto* st = At<std::uint16_t*>(a_c.hf, kHfStorage);
            std::memcpy(st, a_c.samples.data(), a_c.samples.size() * 2);
            At<float>(a_c.hf, kHfOffset) = a_c.offset;
            At<float>(a_c.hf, kHfScale) = a_c.scale;
            At<float>(a_c.hf, kHfExtentsY) = a_c.extentsY;
            At<std::int32_t>(a_c.coll, kCollWeldSize) = a_c.weld;
        }

        // ---- heights ----
        RE::CHAR_NORM NormalFrom(const float* a_h, int a_i, int a_j)
        {
            const auto H = [&](int i, int j) { return a_h[std::clamp(j, 0, kN - 1) * kN + std::clamp(i, 0, kN - 1)]; };
            const float dx = (H(a_i + 1, a_j) - H(a_i - 1, a_j)) / ((a_i > 0 && a_i < kN - 1) ? 2.0f : 1.0f);
            const float dy = (H(a_i, a_j + 1) - H(a_i, a_j - 1)) / ((a_j > 0 && a_j < kN - 1) ? 2.0f : 1.0f);
            float       nx = -dx, ny = -dy, nz = kStep;
            const float l = std::sqrt(nx * nx + ny * ny + nz * nz);
            nx /= l;
            ny /= l;
            nz /= l;
            return { static_cast<std::int8_t>(std::lround(nx * 127)), static_cast<std::int8_t>(std::lround(ny * 127)), static_cast<std::int8_t>(std::lround(nz * 127)) };
        }

        // LAND heights are stored relative to a per-cell base: the engine's own height interpolation (1.7.104
        // ID 18763, also read by SkyBuild) adds the float at LoadedLandData+0x49C0. 0.3.0 compared the raw
        // samples with GetLandHeight and so rejected every quad. Read the base, then confirm it against
        // GetLandHeight; if the two disagree, take the offset GetLandHeight itself implies (when consistent).
        float StoredBase(RE::TESObjectLAND::LoadedLandData* a_data)
        {
            float base = 0.0f;
            std::memcpy(&base, &a_data->unk49C0, sizeof(base));
            return std::isfinite(base) ? base : 0.0f;
        }

        std::optional<float> VerifyMapping(const RE::EXTERIOR_DATA* a_c, int a_q, const float* a_raw, float a_base)
        {
            auto* tes = RE::TES::GetSingleton();
            if (!tes) {
                return std::nullopt;
            }
            std::vector<float> diffs;
            for (const auto [i, j] : { std::pair{ 1, 1 }, std::pair{ 15, 2 }, std::pair{ 3, 14 }, std::pair{ 12, 12 }, std::pair{ 8, 8 }, std::pair{ 5, 9 } }) {
                const auto p = VertexXY(a_c, a_q, i, j);
                float      h = 0;
                if (tes->GetLandHeight(RE::NiPoint3{ p.x, p.y, a_raw[j * kN + i] + a_base + 2000.0f }, h) && std::isfinite(h)) {
                    diffs.push_back(h - a_raw[j * kN + i]);
                }
            }
            if (diffs.size() < 3) {
                return std::nullopt;
            }
            std::sort(diffs.begin(), diffs.end());
            const float med = diffs[diffs.size() / 2];
            const auto  agree = std::ranges::count_if(diffs, [&](float d) { return std::abs(d - med) < 2.0f; });
            if (agree < static_cast<std::ptrdiff_t>(diffs.size()) - 1) {
                logger::warn("Terrain: cell ({},{}) quad {}: GetLandHeight offsets disagree ({:.1f}..{:.1f}, stored base {:.1f})", a_c->cellX, a_c->cellY, a_q,
                    diffs.front(), diffs.back(), a_base);
                return std::nullopt;
            }
            if (std::abs(med - a_base) > 2.0f) {
                logger::info("Terrain: cell ({},{}) quad {}: using the height base GetLandHeight implies ({:.1f}) instead of the stored {:.1f}", a_c->cellX,
                    a_c->cellY, a_q, med, a_base);
            }
            return med;
        }

        std::set<std::tuple<RE::FormID, int, const void*>> g_failed;  // quads already reported unusable (no log spam)

        bool ApplyQuad(const Footprint& a_fp, RE::TESObjectCELL* a_cell, const RE::EXTERIOR_DATA* a_c, int a_q, bool a_reapply)
        {
            auto* land = a_cell->GetRuntimeData().cellLand;
            auto* data = land ? land->loadedData : nullptr;
            if (!data) {
                return false;
            }
            const auto key = std::tuple{ a_cell->GetFormID(), a_q, static_cast<const void*>(data) };
            if (g_failed.contains(key)) {
                return false;
            }
            float*     raw = data->heights[a_q];
            const auto base = VerifyMapping(a_c, a_q, raw, StoredBase(data));
            if (!base) {
                ++g_skipped;
                g_failed.insert(key);
                logger::warn("Terrain: cell ({},{}) quad {}: height grid does not match GetLandHeight; left alone", a_c->cellX, a_c->cellY, a_q);
                return false;
            }
            std::array<float, kVerts> abs{};
            for (int k = 0; k < kVerts; ++k) {
                abs[k] = raw[k] + *base;
            }
            const float* h = abs.data();
            Quad q;
            q.cell = a_cell->GetFormID();
            q.q = a_q;
            q.data = data;
            std::copy_n(raw, kVerts, q.heights.begin());
            std::copy_n(data->normals[a_q], kVerts, q.normals.begin());

            std::array<float, kVerts> nh{};
            bool                      any = false;
            for (int j = 0; j < kN; ++j) {
                for (int i = 0; i < kN; ++i) {
                    const auto p = VertexXY(a_c, a_q, i, j);
                    float      w = 0;
                    nh[j * kN + i] = Shaped(a_fp, p.x, p.y, h[j * kN + i], &w);
                    const float d = nh[j * kN + i] - h[j * kN + i];
                    if (std::abs(d) > 0.05f) {
                        any = true;
                        q.maxCut = std::max(q.maxCut, -d);
                        q.maxFill = std::max(q.maxFill, d);
                    }
                }
            }
            if (!any) {
                return false;
            }
            // All three copies must be understood before any of them is changed.
            q.render = MatchRender(data->geom[a_q].get(), a_c, a_q, h);
            q.collision = MatchCollision(a_cell, a_q, h);
            if (!q.collision) {
                ++g_skipped;
                g_failed.insert(key);
                logger::warn("Terrain: cell ({},{}) quad {}: no matching heightfield; left alone (would leave ground you can't stand on)", a_c->cellX, a_c->cellY, a_q);
                return false;
            }
            for (int k = 0; k < kVerts; ++k) {
                raw[k] = nh[k] - *base;
            }
            h = nh.data();
            for (int j = 0; j < kN; ++j) {
                for (int i = 0; i < kN; ++i) {
                    data->normals[a_q][j * kN + i] = NormalFrom(h, i, j);
                }
            }
            if (q.render) {
                auto&      r = *q.render;
                for (int k = 0; k < kVerts; ++k) {
                    if (r.vert[k] < 0) {
                        continue;
                    }
                    auto*       p = r.rd->rawVertexData + static_cast<std::size_t>(r.vert[k]) * r.stride;
                    const float z = h[k] + r.zoff;
                    if (r.full) {
                        std::memcpy(p + 8, &z, 4);
                    } else {
                        const auto hz = ToHalf(z);
                        std::memcpy(p + 4, &hz, 2);
                    }
                    if (r.normals && r.normalOff + 3 <= r.stride) {
                        const auto n = data->normals[a_q][k];
                        p[r.normalOff + 0] = static_cast<std::uint8_t>(std::clamp(std::lround(n.x / 127.0f * 127.5f + 127.5f), 0L, 255L));
                        p[r.normalOff + 1] = static_cast<std::uint8_t>(std::clamp(std::lround(n.y / 127.0f * 127.5f + 127.5f), 0L, 255L));
                        p[r.normalOff + 2] = static_cast<std::uint8_t>(std::clamp(std::lround(n.z / 127.0f * 127.5f + 127.5f), 0L, 255L));
                    }
                }
                if (Upload(r, r.rd->rawVertexData)) {
                    ++g_renderEdits;
                } else {
                    logger::warn("Terrain: cell ({},{}) quad {}: render upload failed (collision and heights still shaped)", a_c->cellX, a_c->cellY, a_q);
                }
            } else {
                logger::warn("Terrain: cell ({},{}) quad {}: rendered quad not matched; ground shaped for collision/heights only", a_c->cellX, a_c->cellY, a_q);
            }
            {
                auto* world = a_cell->GetbhkWorld();
                if (world) {
                    RE::BSWriteLockGuard lock(world->worldLock);
                    WriteCollision(*q.collision, h);
                } else {
                    WriteCollision(*q.collision, h);
                }
                Reinsert(a_cell, q.collision->body.get());
                ++g_collisionEdits;
            }
            if (a_reapply) {
                ++g_reapplied;
            }
            logger::info("Terrain: cell ({},{}) quad {} shaped: cut {:.0f} fill {:.0f} (render {}, collision a={:.5f})", a_c->cellX, a_c->cellY, a_q,
                q.maxCut, q.maxFill, q.render.has_value(), q.collision->a);
            g_quads.push_back(std::move(q));
            return true;
        }

        void RestoreQuad(Quad& a_q, bool a_attached)
        {
            auto* cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(a_q.cell);
            auto* land = cell ? cell->GetRuntimeData().cellLand : nullptr;
            if (!a_attached || !land || land->loadedData != a_q.data) {
                // The cell was unloaded since: the game has rebuilt (or will rebuild) it from its own data.
                if (a_q.render) {
                    a_q.render->original = nullptr;  // owned by the freed geometry now
                    if (a_q.render->ours) {
                        a_q.render->ours = nullptr;  // released with the geometry's renderer data
                    }
                }
                return;
            }
            std::copy(a_q.heights.begin(), a_q.heights.end(), a_q.data->heights[a_q.q]);
            std::copy(a_q.normals.begin(), a_q.normals.end(), a_q.data->normals[a_q.q]);
            if (a_q.render) {
                RestoreRender(*a_q.render);
            }
            if (a_q.collision) {
                auto* world = cell->GetbhkWorld();
                if (world) {
                    RE::BSWriteLockGuard lock(world->worldLock);
                    RestoreCollision(*a_q.collision);
                } else {
                    RestoreCollision(*a_q.collision);
                }
                Reinsert(cell, a_q.collision->body.get());
            }
        }

        bool StillLoaded(const Quad& a_q)
        {
            auto* cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(a_q.cell);
            auto* land = cell && cell->IsAttached() ? cell->GetRuntimeData().cellLand : nullptr;
            return land && land->loadedData == a_q.data;
        }
    }

    float Shaped(const Footprint& a_fp, float a_x, float a_y, float a_orig, float* a_weight)
    {
        // Lair-local polar position: angle clockwise from the lair's +Y (heading), like the layouts.
        const float dx = a_x - a_fp.center.x, dy = a_y - a_fp.center.y;
        const float c = std::cos(a_fp.heading), s = std::sin(a_fp.heading);
        const float lx = dx * c - dy * s, ly = dx * s + dy * c;
        const float r = std::sqrt(lx * lx + ly * ly);
        const float deg = std::atan2(lx, ly) * 180.0f / std::numbers::pi_v<float>;
        const float R = OutlineAt(a_fp, deg) + 16.0f;
        const float w = r <= R ? 1.0f : 1.0f - Smooth((r - R) / a_fp.ramp);
        if (a_weight) {
            *a_weight = w;
        }
        return a_orig + (a_fp.targetZ - a_orig) * w;
    }

    std::size_t Apply(const Footprint& a_fp)
    {
        Restore();
        g_fp = a_fp;
        g_failed.clear();
        g_skipped = g_renderEdits = g_collisionEdits = g_reapplied = 0;
        const float reach = *std::max_element(a_fp.outline.begin(), a_fp.outline.end()) + 16.0f + a_fp.ramp;
        std::vector<RE::TESObjectCELL*> cells;
        CellsNear(a_fp, reach, cells);
        std::size_t n = 0;
        for (auto* cell : cells) {
            const auto* c = cell->GetCoordinates();
            for (int qd = 0; qd < 4; ++qd) {
                if (QuadTouches(a_fp, c, qd, reach)) {
                    n += ApplyQuad(a_fp, cell, c, qd, false);
                }
            }
        }
        g_last = std::format("shaped {} quads in {} cells to z {:.0f} (render {}, collision {}, skipped {})", n, cells.size(), a_fp.targetZ, g_renderEdits,
            g_collisionEdits, g_skipped);
        logger::info("Terrain: {}", g_last);
        return n;
    }

    void Restore()
    {
        if (g_quads.empty() && !g_fp) {
            return;
        }
        std::size_t back = 0, gone = 0;
        for (auto it = g_quads.rbegin(); it != g_quads.rend(); ++it) {
            const bool loaded = StillLoaded(*it);
            RestoreQuad(*it, loaded);
            loaded ? ++back : ++gone;
        }
        logger::info("Terrain: restored {} quads in place; {} had been unloaded (the game reloads them unshaped)", back, gone);
        g_quads.clear();
        g_fp.reset();
    }

    void Tick()
    {
        if (!g_fp) {
            return;
        }
        // Drop quads whose cell unloaded (the game owns them again); shape quads that streamed in.
        std::erase_if(g_quads, [](Quad& q) {
            if (StillLoaded(q)) {
                return false;
            }
            RestoreQuad(q, false);
            return true;
        });
        const float reach = *std::max_element(g_fp->outline.begin(), g_fp->outline.end()) + 16.0f + g_fp->ramp;
        std::vector<RE::TESObjectCELL*> cells;
        CellsNear(*g_fp, reach, cells);
        for (auto* cell : cells) {
            const auto* c = cell->GetCoordinates();
            for (int qd = 0; qd < 4; ++qd) {
                const bool have = std::ranges::any_of(g_quads, [&](const Quad& q) { return q.cell == cell->GetFormID() && q.q == qd; });
                if (!have && QuadTouches(*g_fp, c, qd, reach)) {
                    ApplyQuad(*g_fp, cell, c, qd, true);
                }
            }
        }
    }

    bool Active() { return g_fp.has_value(); }

    const Footprint* Current() { return g_fp ? &*g_fp : nullptr; }

    std::string Summary() { return g_last; }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        const std::uint8_t on = g_fp.has_value();
        a_intfc->WriteRecordData(on);
        if (g_fp) {
            a_intfc->WriteRecordData(g_fp->worldspace);
            a_intfc->WriteRecordData(g_fp->center);
            a_intfc->WriteRecordData(g_fp->heading);
            a_intfc->WriteRecordData(g_fp->targetZ);
            a_intfc->WriteRecordData(g_fp->ramp);
            a_intfc->WriteRecordData(g_fp->outline);
            // The shaped quads and their original heights, for the log on load (the game supplies the originals itself).
            const auto n = static_cast<std::uint32_t>(g_quads.size());
            a_intfc->WriteRecordData(n);
            for (const auto& q : g_quads) {
                a_intfc->WriteRecordData(q.cell);
                a_intfc->WriteRecordData(q.q);
                a_intfc->WriteRecordData(q.heights);
            }
        }
    }

    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        g_quads.clear();
        g_fp.reset();
        std::uint8_t on = 0;
        if (a_version != kVersion || !a_intfc->ReadRecordData(on) || !on) {
            return;
        }
        Footprint fp;
        a_intfc->ReadRecordData(fp.worldspace);
        a_intfc->ReadRecordData(fp.center);
        a_intfc->ReadRecordData(fp.heading);
        a_intfc->ReadRecordData(fp.targetZ);
        a_intfc->ReadRecordData(fp.ramp);
        a_intfc->ReadRecordData(fp.outline);
        RE::FormID ws = 0;
        a_intfc->ResolveFormID(fp.worldspace, ws);
        fp.worldspace = ws;
        std::uint32_t n = 0;
        a_intfc->ReadRecordData(n);
        for (std::uint32_t i = 0; i < n && i < 4096; ++i) {
            RE::FormID                 cell = 0;
            int                        qd = 0;
            std::array<float, kVerts>  hs{};
            a_intfc->ReadRecordData(cell);
            a_intfc->ReadRecordData(qd);
            a_intfc->ReadRecordData(hs);
        }
        g_failed.clear();
        g_fp = fp;  // Tick re-shapes the freshly loaded (original) ground
        logger::info("Co-save: terrain shaping for the standing lair ({} quads at save time) will be re-applied as cells load", n);
    }

    void Revert()
    {
        g_quads.clear();  // a new game/load replaces all loaded cells: nothing to put back by hand
        g_failed.clear();
        g_fp.reset();
    }
}
