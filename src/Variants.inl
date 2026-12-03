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


// 0.24.1 per-piece variants. A group lists pieces of one kind that can stand in for each other (esp/variant_groups.json,
// src/VariantDefs.inl). A variant v > 0 swaps a piece for the group member v places after it (wrapping) and rescales it
// so its footprint (or its height, for tall thin pieces) matches the original. Stations, chests and anything whose
// function is bound to its form (the plugin's own HW_ pieces, workbenches, furniture you sit or sleep at except beds)
// are never swapped.
struct VMember
{
    Form        form;
    const char* label;
    float       w, z;  // horizontal extent and height from the masters' bounds
};
struct VGroup
{
    const char*    label;
    const VMember* m;
    std::size_t    n;
    bool           byHeight;
};
#include "VariantDefs.inl"

bool VFind(const Form& a_f, std::size_t& a_g, std::size_t& a_k)
{
    for (std::size_t g = 0; g < kVGroupCount; ++g) {
        for (std::size_t k = 0; k < kVGroups[g].n; ++k) {
            const auto& f = kVGroups[g].m[k].form;
            if (f.id == a_f.id && f.plugin && a_f.plugin && std::string_view(f.plugin) == a_f.plugin) {
                a_g = g, a_k = k;
                return true;
            }
        }
    }
    return false;
}
// the swapped piece (the same piece when v is 0 or its form is not in a group)
Piece ApplyV(Piece p, std::uint8_t a_v)
{
    std::size_t g = 0, k = 0;
    if (a_v == 0 || !VFind(p.base, g, k)) {
        return p;
    }
    const auto& grp = kVGroups[g];
    const auto& to = grp.m[(k + a_v) % grp.n];
    const auto& from = grp.m[k];
    const float ratio = grp.byHeight ? from.z / std::max(to.z, 1.0f) : from.w / std::max(to.w, 1.0f);
    p.base = to.form;
    p.scale *= std::clamp(ratio, 0.5f, 2.5f);
    return p;
}
// how many variants (beyond 0) a piece has; 0 when it has none
std::uint8_t VCount(const Form& a_f)
{
    std::size_t g = 0, k = 0;
    return VFind(a_f, g, k) ? static_cast<std::uint8_t>(kVGroups[g].n - 1) : 0;
}
std::string VLabel(const Form& a_f, std::uint8_t a_v)
{
    std::size_t g = 0, k = 0;
    if (!VFind(a_f, g, k)) {
        return "-";
    }
    return a_v == 0 ? std::string("as built") : std::string(kVGroups[g].m[(k + a_v) % kVGroups[g].n].label);
}

// the variants that passed tools/sites_layout.py --variants (overlap and area checks, one change at a time); the menus offer only these
struct SafeRow
{
    const char*  key;
    std::uint8_t light, box;
    std::uint8_t up[12];
};
#include "VariantSafe.inl"
const SafeRow* SafeFor(const char* a_key)
{
    for (const auto& r : kSafe) {
        if (std::string_view(r.key) == a_key) {
            return &r;
        }
    }
    return nullptr;
}
bool SafeLight(const char* a_key, std::uint8_t a_n) { const auto* r = SafeFor(a_key); return a_n == 0 || (r && ((r->light >> a_n) & 1u)); }
bool SafeBox(const char* a_key, std::uint8_t a_n) { const auto* r = SafeFor(a_key); return a_n == 0 || (r && ((r->box >> a_n) & 1u)); }
bool SafeUp(const char* a_key, std::size_t a_up, std::uint8_t a_v)
{
    const auto* r = SafeFor(a_key);
    return a_v == 0 || (r && a_up < 12 && ((r->up[a_up] >> a_v) & 1u));
}
#include "VariantSafeBase.inl"
