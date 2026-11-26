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
        LairSize*   size = &defaults;
        while (std::getline(in, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') {
                continue;
            }
            if (line[0] == '[') {
                auto sec = Trim(line.substr(1, line.find(']') == std::string::npos ? std::string::npos : line.find(']') - 1));
                std::transform(sec.begin(), sec.end(), sec.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                if (sec.rfind("lair:", 0) == 0) {
                    auto [it, _] = lairs.try_emplace(Trim(sec.substr(5)), defaults);
                    size = &it->second;
                } else {
                    size = &defaults;
                }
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
            if (key == "bgivetestpowers" || key == "bgivetestpower") giveTestPowers = b;
            else if (key == "btestmode") testMode = b;
            else if (key == "bblockinsettlements") blockInSettlements = b;
            else if (key == "brefuseunevenground") refuseUnevenGround = b;
            else if (key == "fresummoncooldowngamehours") resummonCooldownHours = std::clamp(f, 0.0f, 48.0f);
            else if (key == "fsleepminhours") sleepMinHours = std::clamp(f, 1.0f, 24.0f);
            else if (key == "fbuffdurationgamehours") buffDurationHours = std::clamp(f, 1.0f, 240.0f);
            else if (key == "bupkeep") upkeep = b;
            else if (key == "fupkeeppercentperhour") upkeepPercentPerHour = std::clamp(f, 0.0f, 50.0f);
            else if (key == "fupkeepfloorpercent") upkeepFloorPercent = std::clamp(f, 0.0f, 100.0f);
            else if (key == "fdomeradiusmeters") size->domeRadiusMeters = std::clamp(f, 3.0f, 40.0f);
            else if (key == "ffootprintradiusmeters") size->footprintRadiusMeters = std::clamp(f, 1.0f, 20.0f);
            else if (key == "ffootprintmarginmeters") size->footprintMarginMeters = std::clamp(f, 0.0f, 5.0f);
            else if (key == "fholdoutsidemeters") holdOutsideMeters = std::clamp(f, 1.0f, 10.0f);
            else if (key == "bprojectileshield") projectileShield = b;
            else if (key == "bsanctuarypact") sanctuaryPact = b;
            else if (key == "fbrokencooldownseconds") brokenCooldownSeconds = std::clamp(f, 0.0f, 3600.0f);
            else if (key == "bclearflora") clearFlora = b;
            else if (key == "bclearobjects") clearObjects = b;
            else if (key == "bclearlooseitems") clearLooseItems = b;
            else if (key == "bdomeblocksweather") domeBlocksWeather = b;
            else if (key == "bgateshrinesbyblessing") gateShrinesByBlessing = b;
            else if (key == "fobjectclearmarginunits") objectClearMarginUnits = std::clamp(f, 0.0f, 512.0f);
            else if (key == "fmaxclearobjectunits") maxClearObjectUnits = std::clamp(f, 256.0f, 8192.0f);
            else if (key == "bprepareuninstall") prepareUninstall = b;
            else if (key == "bcleargrass") clearGrass = b;
            else if (key == "binstantwarmth") instantWarmth = b;
            else if (key == "fwarmthtopupseconds") warmthTopUpSeconds = std::clamp(f, 1.0f, 60.0f);
            else if (key == "fcoldrestoreamount") coldRestoreAmount = std::max(f, 0.0f);
            else if (key == "bverboselog") verboseLog = b;
            else if (key == "fmaxunevenunits") maxUnevenUnits = std::clamp(f, 20.0f, 600.0f);
            else if (key == "bshapeterrain") shapeTerrain = b;
            else if (key == "fmaxearthworkunits") maxEarthworkUnits = std::clamp(f, 50.0f, 1500.0f);
            else if (key == "fterrainrampunits") terrainRampUnits = std::clamp(f, 128.0f, 1024.0f);
            else if (key == "blockobjects") lockObjects = b;
            else if (key == "brelockunearnedpowers") relockUnearnedPowers = b;
            else if (key == "bunlockdwemerwithoutdawnguard") unlockDwemerWithoutDawnguard = b;
            else if (key == "ftomedropchance") tomeDropChance = std::clamp(f, 0.0f, 100.0f);
            else if (key == "ftomevendorskill") tomeVendorSkill = std::clamp(f, 0.0f, 100.0f);
            else if (key.rfind("bforceunlock", 0) == 0 && key.size() > 12) {
                if (b) forceUnlock.insert(key.substr(12)); else forceUnlock.erase(key.substr(12));
            }
        }
        for (auto& [id, l] : lairs) {
            logger::info("Lair '{}': dome {}m footprint {}m + {}m", id, l.domeRadiusMeters, l.footprintRadiusMeters, l.footprintMarginMeters);
        }
        logger::info("Settings: test powers {} test mode {} settlements blocked {} cooldown {}h sleep {}h buff {}h upkeep {} {}%/h floor {}% max uneven {}u",
            giveTestPowers, testMode, blockInSettlements, resummonCooldownHours, sleepMinHours, buffDurationHours, upkeep, upkeepPercentPerHour, upkeepFloorPercent, maxUnevenUnits);
        logger::info("Settings: default dome {}m footprint {}m + {}m, hold +{}m shield {} pact {} cooldown {}s flora {} grass {} warmth {} ({} every {}s)",
            defaults.domeRadiusMeters, defaults.footprintRadiusMeters, defaults.footprintMarginMeters, holdOutsideMeters, projectileShield, sanctuaryPact, brokenCooldownSeconds,
            clearFlora, clearGrass, instantWarmth, coldRestoreAmount, warmthTopUpSeconds);
        logger::info("Settings: relock unearned {} tome drop {}% vendors at Conjuration {} force unlocks {} Dwemer without Dawnguard {}", relockUnearnedPowers, tomeDropChance,
            tomeVendorSkill, forceUnlock.size(), unlockDwemerWithoutDawnguard);
        logger::info("Settings: clearLooseItems {} domeBlocksWeather {} gateShrinesByBlessing {}", clearLooseItems, domeBlocksWeather, gateShrinesByBlessing);
        logger::info("Settings: clearObjects {} margin {:.0f} max size {:.0f} prepareUninstall {}", clearObjects, objectClearMarginUnits, maxClearObjectUnits, prepareUninstall);
        logger::info("Settings: shapeTerrain {} maxEarthwork {:.0f} ramp {:.0f} lockObjects {} refuseUnevenGround {} blockInSettlements {}", shapeTerrain, maxEarthworkUnits, terrainRampUnits, lockObjects, refuseUnevenGround, blockInSettlements);
    }
}
