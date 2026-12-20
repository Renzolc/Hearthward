// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Renzo
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

namespace HW::ThreeTotems
{
    inline constexpr std::uint32_t kRunicRecord = 'HWRW';
    inline constexpr std::uint32_t kWayfarerRecord = 'HWWF';
    inline constexpr std::uint32_t kVersion = 1;

    // Runic Ward Totem ("Runes of the Ward") — 5 levels owning both alchemy & ward unlocks
    inline constexpr std::array<std::int32_t, 5> kRunicThresholds{ 0, 3, 6, 10, 15 };
    inline constexpr std::array<const char*, 5>  kRunicLevelNames{
        "Awakened Stone (Alchemy Lab, Ward Anchor, Brew Mastery I)",
        "Herbalist's Circle (Garden Planters, Brew Mastery II)",
        "Arcane Conduit (Arcane & Staff Enchanters, Ward Bubble)",
        "Sanctum of Sigils (Lair Hearts, Brew Mastery III)",
        "Archmage's Wardstone (Full Ward Mastery & +500g Twin Brews)"
    };

    // Wayfarer Totem ("Road of the Wayfarer") — 5 levels advancing via crafting
    inline constexpr std::array<std::int32_t, 5> kWayfarerThresholds{ 0, 4, 9, 15, 22 };
    inline constexpr std::array<const char*, 5>  kWayfarerLevelNames{
        "Milestone Lit (Hitching Post & Wayfarer Storage)",
        "Tinker's Bench (Smithing & Tanning Stations, Route Table)",
        "Bounty & Road (Camp Missives Board, Shrines & Lanterns)",
        "Waystone Network (Camp Wayshrine, Halls & Walls)",
        "Master Wayfarer (Wayfarer's Stride Capstone)"
    };

    struct State
    {
        bool         runicBuilt{ false };
        std::int32_t runicCount{ 0 };     // camp potions brewed / garden harvests / enchants
        std::int32_t runicLevel{ 0 };     // 0..5

        bool         wayfarerBuilt{ false };
        std::int32_t wayfarerCount{ 0 };  // camp items / gear crafted
        std::int32_t wayfarerLevel{ 0 };  // 0..5
    };

    inline State g_state{};

    inline std::int32_t ComputeLevel(bool a_built, std::int32_t a_count, const std::array<std::int32_t, 5>& a_thresh)
    {
        if (!a_built) {
            return 0;
        }
        std::int32_t lv = 1;
        for (std::int32_t i = 1; i < 5; ++i) {
            if (a_count >= a_thresh[static_cast<std::size_t>(i)]) {
                lv = i + 1;
            }
        }
        return lv;
    }

    inline std::int32_t RunicLevel() { return g_state.runicLevel; }
    inline std::int32_t RunicCount() { return g_state.runicCount; }
    inline std::int32_t RunicNextTarget()
    {
        return g_state.runicLevel >= 5 ? kRunicThresholds[4] : kRunicThresholds[static_cast<std::size_t>(std::max(1, g_state.runicLevel))];
    }

    inline std::int32_t WayfarerLevel() { return g_state.wayfarerLevel; }
    inline std::int32_t WayfarerCount() { return g_state.wayfarerCount; }
    inline std::int32_t WayfarerNextTarget()
    {
        return g_state.wayfarerLevel >= 5 ? kWayfarerThresholds[4] : kWayfarerThresholds[static_cast<std::size_t>(std::max(1, g_state.wayfarerLevel))];
    }

    inline void Revert()
    {
        g_state = State{};
    }

    inline void NotifyLevel(const char* a_msg)
    {
        RE::SendHUDMessage::ShowHUDMessage(a_msg);
        logger::info("ThreeTotems: {}", a_msg);
    }

    inline void OnRunicTotemBuilt()
    {
        if (!g_state.runicBuilt) {
            g_state.runicBuilt = true;
            g_state.runicLevel = ComputeLevel(true, g_state.runicCount, kRunicThresholds);
            NotifyLevel("Runes of the Ward (Level 1/5): Runic Ward Totem awakened — Alchemy Lab & Ward Anchor unlocked.");
        }
    }

    inline void OnRunicProgress(std::int32_t a_delta = 1)
    {
        if (a_delta <= 0) {
            return;
        }
        g_state.runicCount += a_delta;
        const auto prev = g_state.runicLevel;
        g_state.runicLevel = ComputeLevel(g_state.runicBuilt, g_state.runicCount, kRunicThresholds);
        if (g_state.runicLevel > prev && g_state.runicLevel >= 1 && g_state.runicLevel <= 5) {
            const auto msg = std::format("Runes of the Ward (Level {}/5): {}",
                g_state.runicLevel, kRunicLevelNames[static_cast<std::size_t>(g_state.runicLevel - 1)]);
            NotifyLevel(msg.c_str());
        }
    }

    inline void OnWayfarerTotemBuilt()
    {
        if (!g_state.wayfarerBuilt) {
            g_state.wayfarerBuilt = true;
            g_state.wayfarerLevel = ComputeLevel(true, g_state.wayfarerCount, kWayfarerThresholds);
            NotifyLevel("Road of the Wayfarer (Level 1/5): Wayfarer Totem lit — Hitching Post & Wayfarer Storage unlocked.");
        }
    }

    inline void OnCraftProgress(std::int32_t a_delta = 1)
    {
        if (a_delta <= 0) {
            return;
        }
        g_state.wayfarerCount += a_delta;
        const auto prev = g_state.wayfarerLevel;
        g_state.wayfarerLevel = ComputeLevel(g_state.wayfarerBuilt, g_state.wayfarerCount, kWayfarerThresholds);
        if (g_state.wayfarerLevel > prev && g_state.wayfarerLevel >= 1 && g_state.wayfarerLevel <= 5) {
            const auto msg = std::format("Road of the Wayfarer (Level {}/5): {}",
                g_state.wayfarerLevel, kWayfarerLevelNames[static_cast<std::size_t>(g_state.wayfarerLevel - 1)]);
            NotifyLevel(msg.c_str());
        }
    }

    inline void OnPieceBuilt(std::string_view a_label)
    {
        if (a_label == "Ward totem" || a_label == "Runic ward totem") {
            OnRunicTotemBuilt();
        } else if (a_label == "Wayfarer totem") {
            OnWayfarerTotemBuilt();
        } else {
            OnCraftProgress(1);
        }
    }

    inline void SetRunicLevelDebug(std::int32_t a_level)
    {
        a_level = std::clamp(a_level, 0, 5);
        g_state.runicBuilt = a_level > 0;
        g_state.runicLevel = a_level;
        g_state.runicCount = a_level > 0 ? kRunicThresholds[static_cast<std::size_t>(a_level - 1)] : 0;
    }

    inline void SetWayfarerLevelDebug(std::int32_t a_level)
    {
        a_level = std::clamp(a_level, 0, 5);
        g_state.wayfarerBuilt = a_level > 0;
        g_state.wayfarerLevel = a_level;
        g_state.wayfarerCount = a_level > 0 ? kWayfarerThresholds[static_cast<std::size_t>(a_level - 1)] : 0;
    }

    inline void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (!a_intfc) {
            return;
        }
        if (a_intfc->OpenRecord(kRunicRecord, kVersion)) {
            const std::uint8_t built = g_state.runicBuilt ? 1 : 0;
            a_intfc->WriteRecordData(built);
            a_intfc->WriteRecordData(g_state.runicCount);
            a_intfc->WriteRecordData(g_state.runicLevel);
        }
        if (a_intfc->OpenRecord(kWayfarerRecord, kVersion)) {
            const std::uint8_t built = g_state.wayfarerBuilt ? 1 : 0;
            a_intfc->WriteRecordData(built);
            a_intfc->WriteRecordData(g_state.wayfarerCount);
            a_intfc->WriteRecordData(g_state.wayfarerLevel);
        }
    }

    inline bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t /*a_ver*/)
    {
        if (a_type == kRunicRecord) {
            std::uint8_t built = 0;
            if (a_intfc->ReadRecordData(built) && a_intfc->ReadRecordData(g_state.runicCount) && a_intfc->ReadRecordData(g_state.runicLevel)) {
                g_state.runicBuilt = built != 0;
                g_state.runicLevel = ComputeLevel(g_state.runicBuilt, g_state.runicCount, kRunicThresholds);
            }
            return true;
        }
        if (a_type == kWayfarerRecord) {
            std::uint8_t built = 0;
            if (a_intfc->ReadRecordData(built) && a_intfc->ReadRecordData(g_state.wayfarerCount) && a_intfc->ReadRecordData(g_state.wayfarerLevel)) {
                g_state.wayfarerBuilt = built != 0;
                g_state.wayfarerLevel = ComputeLevel(g_state.wayfarerBuilt, g_state.wayfarerCount, kWayfarerThresholds);
            }
            return true;
        }
        return false;
    }
}
