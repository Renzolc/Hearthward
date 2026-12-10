// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// 0.49.0: the ward (the ward bubble and the lair dome share meshes\Renzo\Hearthward\HearthwardDome.nif, tools/art/ward.py):
// one calm shell, a rune ring on the ground at its base with faint rising wisps, and hex ripples where something strikes it.
// Nothing here moves, scales, disables, re-enables or re-spawns the reference, and the shell's material is written only when
// what it shows changes (its colour, its fade, the night's gain); the only things that animate every frame are the wisps'
// slow upward scroll and a ripple while it plays (at most four per ward, each gone within a second).
#include <cstdint>

namespace HW::WardFx
{
    struct Look
    {
        float r{ 0.35f }, g{ 0.65f }, b{ 1.0f };  // the chosen colour (shown 35% toward white: a pale ward)
        float gain{ 1.0f };                       // DayNight::DomeGain
    };
    // Every frame for each standing ward that should show (a_alpha 0..1: its fade). Binds its 3D the first time (or after a
    // reload), sets the rune ring on the ground under its rim once, and writes materials only on a change.
    void Show(RE::TESObjectREFR* a_ward, const Look& a_look, float a_alpha);
    // A hit at a_world (on or near the shell): a ripple there. a_source (a projectile, an actor) is rate-limited to one ripple
    // per 0.5 s, the ward to one per 60 ms.
    void Impact(RE::TESObjectREFR* a_ward, const RE::NiPoint3& a_world, std::uint32_t a_source);
    // Something held back or stopped at the ward: a ripple on the shell where the line from its centre to a_at meets it.
    void ImpactToward(RE::TESObjectREFR* a_ward, const RE::NiPoint3& a_at, std::uint32_t a_source);
    // Once a frame after the Show calls: ripples, the wisps, projectiles crossing a shell; forgets wards not shown lately.
    void Tick();
    void Reset();  // a new game or load: every bound 3D is gone
    // the shell's radius in world units (0: not bound)
    float Radius(RE::FormID a_ward);
}
