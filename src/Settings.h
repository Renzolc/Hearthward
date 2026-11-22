#pragma once

namespace HW
{
    // Size of one lair. Each theme's final size is fitted to its built contents later; for now
    // every lair falls back to the [M0] defaults unless it has its own [Lair:<Id>] section.
    struct LairSize
    {
        float domeRadiusMeters{ 7.0f };       // barrier dome covering the shelter
        float footprintRadiusMeters{ 3.5f };  // floor, bed, hearth, stations
        float footprintMarginMeters{ 0.5f };  // extra clearing around the footprint
    };

    // Settings from Data/SKSE/Plugins/Renzo-Hearthward.ini. 1 metre is about 70 game units.
    struct Settings
    {
        static Settings& Get()
        {
            static Settings s;
            return s;
        }
        void Load();

        bool  giveTestPower{ true };
        float holdOutsideMeters{ 3.0f };
        bool  projectileShield{ true };
        bool  sanctuaryPact{ true };
        float brokenCooldownSeconds{ 180.0f };
        bool  clearFlora{ true };
        bool  clearGrass{ true };
        bool  instantWarmth{ true };
        float warmthTopUpSeconds{ 5.0f };
        float coldRestoreAmount{ 10000.0f };
        bool  verboseLog{ true };

        LairSize                                  defaults;
        std::unordered_map<std::string, LairSize> lairs;  // key: lowercase lair id

        const LairSize& Size(std::string_view a_lairId) const
        {
            std::string k(a_lairId);
            std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            const auto it = lairs.find(k);
            return it != lairs.end() ? it->second : defaults;
        }

        static constexpr float kUnitsPerMeter = 70.0f;
        static float Units(float a_meters) { return a_meters * kUnitsPerMeter; }
    };
}
