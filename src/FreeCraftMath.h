// Hearthward - Copyright (C) 2026 Renzo. GPL-3.0-or-later (see LICENSE).
// 0.53.17: debug free crafting for the recipes that have no free twin (the Wintersun camp shrines and the prayer mat: their
// ids ran out in 0.50.0, so the esp gives them one material recipe only). While free crafting is on, such a recipe's required
// item count is set to 0 (the array stays, so nothing is freed); switched off, its own count comes back. Pure, host-testable.
#pragma once
#include <cstdint>

namespace HW::FreeCraft
{
    struct Slot
    {
        std::uint32_t* count{ nullptr };  // the recipe's live requiredItems.numContainerObjects
        std::uint32_t  normal{ 0 };       // its own count, read once when first seen
        bool           hasTwin{ false };  // conditioned on HW_BuildFree: its free twin covers it, never touched
    };
    // returns true when the count changed
    inline bool Apply(Slot& a_s, bool a_free)
    {
        if (!a_s.count || a_s.hasTwin) {
            return false;
        }
        const std::uint32_t want = a_free ? 0u : a_s.normal;
        if (*a_s.count == want) {
            return false;
        }
        *a_s.count = want;
        return true;
    }
}
