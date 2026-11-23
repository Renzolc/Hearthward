#pragma once
#include "Terrain.h"

namespace HW::Ground
{
    // Flora: disable TREE/FLOR references inside the footprint, remember them, re-enable on dismiss.
    // Must run on the main thread.
    std::vector<RE::FormID> ClearFlora(RE::TESObjectREFR* a_center, float a_radius);
    void                    RestoreFlora(const std::vector<RE::FormID>& a_refs);

    // Grass cull prototype. Walks the loaded cells' ExtraCellGrassData instance groups and moves every
    // grass instance inside the footprint 30000 units underground (CPU copy + GPU buffer upload).
    // Culled instances carry a marker in an unused halfword, so restore and re-apply never need to
    // remember buffer pointers (cells unload and reload grass freely).
    struct CullStats
    {
        std::uint32_t cells{ 0 };
        std::uint32_t groupsNear{ 0 };
        std::uint32_t culled{ 0 };
        std::uint32_t restored{ 0 };
        std::uint32_t noCpuCopy{ 0 };
        std::uint32_t immutable{ 0 };
        std::uint32_t uploadFailed{ 0 };
        std::uint32_t paddingNonZero{ 0 };
        std::uint32_t uploads{ 0 };
        std::uint32_t lastUsage{ 0 };
    };
    CullStats CullGrass(const RE::NiPoint3& a_center, float a_radius, bool a_restore);
    const char* GrassVerdict();

    // 0.3.0 grass: Community Shaders' grass path keeps its own copy of each instance group, captured when
    // the engine adds the group, so editing the engine's buffer in place (CullGrass) can't reach what is
    // drawn. Learned from SkyBuild (Nexus 196275), technique only: re-register the group. Hearthward
    // removes each group that overlaps the lair and adds it back through the shape's own AddGroup with
    // the instances under the floor left out and those on the blend ring moved to the shaped ground;
    // the original instance data is kept and re-added the same way on pack-up.
    bool        InstallGrassHook();  // call at plugin load, before any grass exists
    std::size_t RegroupGrass(const Terrain::Footprint& a_fp);
    std::size_t RestoreGrass();
    void        TickGrass(const Terrain::Footprint& a_fp);  // after a load with a lair standing: filter + reload once
    void        ClearGrassFilter();                         // on load: no lair until the co-save says so  // regroup grass that streamed in while the lair stands
}
