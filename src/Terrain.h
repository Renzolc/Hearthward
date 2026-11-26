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

#pragma once

namespace HW::Terrain
{
    // Ground shaping under a lair (0.3.0). Technique learned from SkyBuild (Nexus 196275, GPL-3.0; no code
    // copied): the ground lives in three places that must agree - the LAND height grid (TES::GetLandHeight,
    // AI, placement), the rendered landscape quads (vertex buffers) and the cell's havok heightfield
    // (collision). Hearthward edits all three in memory, per 17x17 quad, only after checking that its
    // reading of each copy matches the others, and keeps the originals to put back on pack-up.
    // Nothing is written to the plugin or the save: a reloaded cell comes back from the game's own data.
    struct Footprint
    {
        RE::FormID            worldspace{ 0 };
        RE::NiPoint3          center{};      // lair centre (z unused)
        float                 heading{ 0 };  // radians, as GetAngleZ
        float                 targetZ{ 0 };  // ground height inside the floor outline
        float                 ramp{ 384 };   // width of the blended ring outside the outline
        std::array<float, 72> outline{};     // outline radius every 5 degrees clockwise from local +Y
    };

    // Shape the loaded ground (main thread). Returns the number of quads edited.
    std::size_t Apply(const Footprint& a_fp);
    // Put every edited quad back (heights, normals, render vertices, collision).
    void        Restore();
    // Keep the shaping on quads that stream in (or back in) while the lair stands. Cheap; call ~1/s.
    void        Tick();
    bool        Active();
    const Footprint* Current();
    // Where the ground would be after shaping (for planning; a_orig is the ground there now).
    float       Shaped(const Footprint& a_fp, float a_x, float a_y, float a_orig, float* a_weight = nullptr);
    std::string Summary();

    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void Revert();
    inline constexpr std::uint32_t kRecord = 'HWT1';
    inline constexpr std::uint32_t kVersion = 1;
}
