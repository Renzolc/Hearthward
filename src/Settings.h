#pragma once

namespace HW
{
    // M0 test settings, read from Data/SKSE/Plugins/Renzo-Hearthward.ini.
    // 1 metre is about 70 game units.
    struct Settings
    {
        static Settings& Get()
        {
            static Settings s;
            return s;
        }
        void Load();

        bool  giveTestPower{ true };
        float domeRadiusMeters{ 18.0f };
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

        static constexpr float kUnitsPerMeter = 70.0f;
        float Radius() const { return domeRadiusMeters * kUnitsPerMeter; }
        float HoldRadius() const { return (domeRadiusMeters + holdOutsideMeters) * kUnitsPerMeter; }
    };
}
