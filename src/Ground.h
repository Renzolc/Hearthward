#pragma once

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
}
