#include "Settings.h"

namespace HW
{
    namespace
    {
        std::string Trim(std::string s)
        {
            const auto ws = " \t\r\n"sv;
            s.erase(0, s.find_first_not_of(ws));
            const auto e = s.find_last_not_of(ws);
            if (e != std::string::npos) {
                s.erase(e + 1);
            }
            return s;
        }
    }

    void Settings::Load()
    {
        const std::filesystem::path path{ "Data/SKSE/Plugins/Renzo-Hearthward.ini" };
        std::ifstream in(path);
        if (!in) {
            logger::info("No {} found, using defaults", path.string());
            return;
        }
        std::string line;
        while (std::getline(in, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            auto key = Trim(line.substr(0, eq));
            auto val = Trim(line.substr(eq + 1));
            if (const auto c = val.find(';'); c != std::string::npos) {
                val = Trim(val.substr(0, c));
            }
            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            const bool  b = (val == "1" || val == "true" || val == "True" || val == "TRUE");
            float       f = 0.0f;
            try {
                f = std::stof(val);
            } catch (...) {
            }
            if (key == "bgivetestpower") giveTestPower = b;
            else if (key == "fdomeradiusmeters") domeRadiusMeters = std::clamp(f, 6.0f, 40.0f);
            else if (key == "fholdoutsidemeters") holdOutsideMeters = std::clamp(f, 1.0f, 10.0f);
            else if (key == "bprojectileshield") projectileShield = b;
            else if (key == "bsanctuarypact") sanctuaryPact = b;
            else if (key == "fbrokencooldownseconds") brokenCooldownSeconds = std::clamp(f, 0.0f, 3600.0f);
            else if (key == "bclearflora") clearFlora = b;
            else if (key == "bcleargrass") clearGrass = b;
            else if (key == "binstantwarmth") instantWarmth = b;
            else if (key == "fwarmthtopupseconds") warmthTopUpSeconds = std::clamp(f, 1.0f, 60.0f);
            else if (key == "fcoldrestoreamount") coldRestoreAmount = std::max(f, 0.0f);
            else if (key == "bverboselog") verboseLog = b;
        }
        logger::info("Settings: radius {}m hold +{}m shield {} pact {} cooldown {}s flora {} grass {} warmth {} ({} every {}s)",
            domeRadiusMeters, holdOutsideMeters, projectileShield, sanctuaryPact, brokenCooldownSeconds,
            clearFlora, clearGrass, instantWarmth, coldRestoreAmount, warmthTopUpSeconds);
    }
}
