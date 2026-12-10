// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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

    // 0.42.0: the mod is "Hearthward" now: Hearthward.ini first, the old Hearthward.ini when only that one is there
    // (read and written in place, so a hardlinked deployment stays linked)
    std::filesystem::path Settings::IniPath()
    {
        const std::filesystem::path cur{ "Data/SKSE/Plugins/Hearthward.ini" };
        const std::filesystem::path legacy{ "Data/SKSE/Plugins/Renzo-Hearthward.ini" };  // kLegacyIni
        std::error_code             ec;
        if (std::filesystem::exists(cur, ec) || !std::filesystem::exists(legacy, ec)) {
            return cur;
        }
        return legacy;
    }

    void Settings::Load()
    {
        const std::filesystem::path path = IniPath();
        logger::info("Settings: reading {}", path.string());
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
            else if (key == "fcampmaxslopedegrees") campMaxSlopeDeg = std::clamp(f, 0.0f, 45.0f);
            else if (key == "fobjectclearmarginunits") objectClearMarginUnits = std::clamp(f, 0.0f, 512.0f);
            else if (key == "fmaxclearobjectunits") maxClearObjectUnits = std::clamp(f, 256.0f, 8192.0f);
            else if (key == "bprepareuninstall") prepareUninstall = b;
            else if (key == "bcleargrass") clearGrass = b;
            else if (key == "bautolightcampfire") autoLightCampfire = b;
            else if (key == "brespectcampfirelegality") respectCampfireLegality = b;
            else if (key == "bloancarrylimit") loanCarryLimit = b;
            else if (key == "bsupplieschestmenu") suppliesChestMenu = b;
            else if (key == "binstantwarmth") instantWarmth = b;
            else if (key == "bcampingxp") campingXP = b;
            else if (key == "fwarmthtopupseconds") warmthTopUpSeconds = std::clamp(f, 1.0f, 60.0f);
            else if (key == "fcoldrestoreamount") coldRestoreAmount = std::max(f, 0.0f);
            else if (key == "bcampwarmth") campWarmth = b;
            else if (key == "fcampwarmthpersecond") campWarmthPerSecond = std::clamp(f, 0.5f, 1000.0f);
            else if (key == "bverboselog") verboseLog = b;
            else if (key == "fmaxunevenunits") maxUnevenUnits = std::clamp(f, 20.0f, 600.0f);
            else if (key == "bshapeterrain") shapeTerrain = b;
            else if (key == "fmaxearthworkunits") maxEarthworkUnits = std::clamp(f, 50.0f, 1500.0f);
            else if (key == "fterrainrampunits") terrainRampUnits = std::clamp(f, 128.0f, 1024.0f);
            else if (key == "blockobjects") lockObjects = b;
            else if (key == "blairfollowerassist") lairFollowerAssist = b;
            else if (key == "brelockunearnedpowers") relockUnearnedPowers = b;
            else if (key == "bunlockdwemerwithoutdawnguard") unlockDwemerWithoutDawnguard = b;
            else if (key == "ftomedropchance") tomeDropChance = std::clamp(f, 0.0f, 100.0f);
            else if (key == "ftomevendorskill") tomeVendorSkill = std::clamp(f, 0.0f, 100.0f);
            else if (key == "fbundlerampunits") bundleRampUnits = std::clamp(f, 64.0f, 768.0f);
            else if (key == "ifollowerbedrolls") followerBedrolls = std::clamp(static_cast<int>(f), 0, 2);
            else if (key == "fcampradiusmeters") campRadiusMeters = std::clamp(f, 3.0f, 30.0f);
            else if (key == "fpitchhostileradius") pitchHostileRadius = std::clamp(f, 0.0f, 4096.0f);
            else if (key == "binteriorcamps") interiorCamps = b;
            else if (key == "fhunterskintimemult") hunterSkinTimeMult = std::clamp(f, 0.1f, 1.0f);
            else if (key == "bwolffollow") wolfFollow = b;
            else if (key == "bhunterquests") hunterQuests = b;
            else if (key == "bsiteledgers") siteLedgers = b;
            else if (key == "bsitecompanionsfollow") siteCompanionsFollow = b;
            else if (key == "bsitestudyscaled") siteStudyScaled = b;
            else if (key == "bsitebounties") siteBounties = b;
            else if (key == "bsiteupkeep") siteUpkeep = b;
            else if (key == "bsitedaynight") siteDayNight = b;
            else if (key == "bsitecosmetics") siteCosmetics = b;
            else if (key == "bsiteraids") siteRaids = b;
            else if (key == "fsiteraidchance") siteRaidChance = std::clamp(f, 0.0f, 1.0f);
            else if (key == "bsitecompanionlife") siteCompanionLife = b;
            else if (key == "bsitetrophies") siteTrophies = b;
            else if (key == "bsitedreams") siteDreams = b;
            else if (key == "bsiteseasons") siteSeasons = b;
            else if (key == "bsiterecipes") siteRecipes = b;
            else if (key == "bsiteinstances") siteInstances = b;
            else if (key == "imaxsites") maxSites = std::clamp(static_cast<int>(f), 1, 20);
            else if (key == "imaxlairs") maxLairs = std::clamp(static_cast<int>(f), 0, 20);
            else if (key == "bpermanentbases") permanentBases = b;
            else if (key == "imaxpermanent") maxPermanent = std::clamp(static_cast<int>(f), 0, 3);
            else if (key == "bbaselocations") baseLocations = b;
            else if (key == "fbasetickmeters") baseTickMeters = std::clamp(f, 100.0f, 1000.0f);
            else if (key == "bportalstones") portalStones = b;
            else if (key == "fportalcooldownhours") portalCooldownHours = std::clamp(f, 0.0f, 168.0f);
            else if (key == "blinearprogression") linearProgression = b;
            else if (key == "bsitestaff") siteStaff = b;
            else if (key == "bsitepets") sitePets = b;
            else if (key == "bhorserest") horseRest = b;
            else if (key == "bsitewanderers") siteWanderers = b;
            else if (key == "fwandererdays") wandererDays = std::clamp(f, 1.0f, 14.0f);
            else if (key == "bgoldcosts") goldCosts = b;
            else if (key == "fgrindmultiplier") grindMultiplier = std::clamp(f, 0.25f, 4.0f);
            else if (key == "bprogressiongates") progressionGates = b;
            else if (key == "bpetsearned") petsEarned = b;
            else if (key == "bsitedecor") siteDecor = b;
            else if (key == "isleepbuffstack") sleepBuffStack = std::clamp(static_cast<int>(f), 1, 6);
            else if (key == "bsnappieces") snapPieces = b;
            else if (key == "bcampbasiconly") campBasicOnly = b;
            else if (key == "bcampstorage") campStorage = b;
            else if (key == "bcraftfromstorage") craftFromStorage = b;
            else if (key == "balchemytotem") alchemyTotem = b;
            else if (key == "falchemytotembonus") alchemyTotemBonus = std::clamp(f, 0.0f, 4.0f);
            else if (key == "ialchemytotemgoldmin") alchemyTotemGoldMin = std::clamp(static_cast<int>(f), 0, 5000);
            else if (key == "ialchemytotemgoldmax") alchemyTotemGoldMax = std::clamp(static_cast<int>(f), 0, 5000);
            else if (key == "falchemytotemxpmult") alchemyTotemXPMult = std::clamp(f, 0.0f, 5.0f);
            else if (key == "ialchemytotemxpminpct") alchemyTotemXPMinPct = std::clamp(static_cast<int>(f), 0, 1000);
            else if (key == "ialchemytotemxpmaxpct") alchemyTotemXPMaxPct = std::clamp(static_cast<int>(f), 0, 1000);
            else if (key == "ialchemytotempotions") alchemyTotemPotions = std::clamp(static_cast<int>(f), 0, 100);
            else if (key == "falchemytotemcooldownminutes") alchemyTotemCooldownMinutes = std::clamp(f, 0.0f, 1440.0f);
            else if (key == "fplanterhours") planterHours = std::clamp(f, 1.0f, 240.0f);
            else if (key == "iplanteryield") planterYield = std::clamp(static_cast<int>(f), 1, 20);
            else if (key == "imovekey") arrangeKey = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imovecancelkey") arrangeCancel = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imoveownspotkey") arrangeReset = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imoveturnleftkey") arrangeTurnLeft = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imoveturnrightkey") arrangeTurnRight = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imoveraisekey") arrangeRaise = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imovelowerkey") arrangeLower = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imovenearerkey") arrangeNearer = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imovefartherkey") arrangeFarther = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imovesnapkey") arrangeSnap = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "imoveleankey") arrangeAlignKey = std::clamp(static_cast<int>(f), 0, 0xFF);
            else if (key == "bmoveactivateplace") arrangeActivatePlace = b;
            else if (key == "bmovedeletekeys") arrangeDeleteKeys = b;
            else if (key == "iwardbubblecolour") wardBubbleColour = std::clamp(static_cast<int>(f), 0, 7);
            else if (key == "bcampsounds") campSounds = b;
            else if (key == "fcampsoundvolume") campSoundVolume = std::clamp(f, 0.0f, 1.0f);
            else if (key == "blegacysites") legacySites = b;
            else if (key == "bhomeraids") homeRaids = b;
            else if (key == "fhomeraiddays") homeRaidDays = std::clamp(f, 1.0f, 60.0f);
            else if (key == "fhomeraidchance") homeRaidChance = std::clamp(f, 0.0f, 1.0f);
            else if (key == "fhomeraidcooldownhours") homeRaidCooldownHours = std::clamp(f, 24.0f, 720.0f);
            else if (key == "fhomeraidwarnhours") homeRaidWarnHours = std::clamp(f, 2.0f, 72.0f);
            else if (key == "fhomeraidsafemeters") homeRaidSafeMeters = std::clamp(f, 0.0f, 1000.0f);
            else if (key == "bhomeraidconsequences") homeRaidConsequences = b;
            else if (key == "ispouseraidmode") spouseRaidMode = std::clamp(static_cast<int>(f), 0, 1);
            else if (key == "bspousecandie") spouseCanDie = b;
            else if (key == "sresidentignore") residentIgnore = val;
            else if (key == "shorsefactions") horseFactions = val;
            else if (key == "bdevautoshots") devAutoShots = b;
            else if (key == "bautotest") autoTest = b;
            else if (key == "sautotestsave") autoTestSave = val;
            else if (key == "iautotestsettleseconds") autoTestSettleSeconds = std::clamp(static_cast<int>(f), 5, 300);
            else if (key == "bautotestreapply") autoTestReapply = b;
            else if (key == "bautotestroundtrip") autoTestRoundTrip = b;
            else if (key == "bautotestspawnsite") autoTestSpawnSite = b;
            else if (key == "bautotestquit") autoTestQuit = b;
            else if (key == "bautotestcamp") autoTestCamp = b;  // 0.31.6
            else if (key == "bautotestflatsite") autoTestFlatSite = b;  // 0.31.3
            else if (key == "fautotestflatx") autoTestFlatX = f;
            else if (key == "fautotestflaty") autoTestFlatY = f;
            else if (key.size() >= 15 && key.rfind("ihunterrank", 0) == 0 && key.back() >= '1' && key.back() <= '5')
                hunterRankPoints[key.back() - '0'] = std::clamp(static_cast<int>(f), 1, 10000);
            else if (key.size() >= 16 && key.rfind("fhunterskintime", 0) == 0 && key.back() >= '0' && key.back() <= '5')
                hunterSkinTime[key.back() - '0'] = std::clamp(f, 0.1f, 1.0f);
            else if (key.size() >= 16 && key.rfind("fhunterextrahide", 0) == 0 && key.back() >= '0' && key.back() <= '5')
                hunterExtraHide[key.back() - '0'] = std::clamp(f, 0.0f, 1.0f);
            else if (key.size() >= 13 && key.rfind("fhunterbowdmg", 0) == 0 && key.back() >= '1' && key.back() <= '5')
                hunterBowDmg[key.back() - '0'] = std::clamp(f, 0.0f, 50.0f);
            else if (key.size() >= 14 && key.rfind("fhunterstamina", 0) == 0 && key.back() >= '1' && key.back() <= '5')
                hunterStamina[key.back() - '0'] = std::clamp(f, 0.0f, 50.0f);
            else if (key.size() >= 12 && key.rfind("fhunterdraw", 0) == 0 && key.back() >= '2' && key.back() <= '5')
                hunterDraw[key.back() - '0'] = std::clamp(f, 0.0f, 50.0f);
            else if (key == "fjerkyhours") jerkyHours = std::clamp(f, 0.5f, 72.0f);
            else if (key == "idryingrackcapacity") dryingRackCapacity = std::clamp(static_cast<int>(f), 1, 50);
            else if (key == "fbundlecampbuffhours") bundleCampBuffHours = std::clamp(f, 1.0f, 240.0f);
            else if (key == "fhunterleantoyaw") hunterLeanToYaw = std::clamp(f, -180.0f, 180.0f);
            else if (key == "iwartentstyle") warTentStyle = std::clamp(static_cast<int>(f), 0, 1);
            else if (key == "fwartentyaw") warTentYaw = std::clamp(f, -180.0f, 180.0f);
            else if (key == "bwarrackdisplay") warRackDisplay = b;
            else if (key == "froosttentyaw") roostTentYaw = std::clamp(f, -180.0f, 180.0f);
            else if (key == "broostsunshelter") roostSunShelter = b;
            else if (key == "fcaravantentyaw") caravanTentYaw = std::clamp(f, -180.0f, 180.0f);
            else if (key == "fcellsperfeed") cellsPerFeed = std::clamp(f, 1.0f, 100.0f);
            else if (key == "banyfoodasfeed") anyFoodAsFeed = b;
            else if (key == "bsummonhorsetopost") summonHorseToPost = b;
            else if (key == "ftravelfatigue") travelFatigue = std::clamp(f, 0.0f, 10.0f);
            else if (key == "fhorsecooldownhours") horseCooldownHours = std::clamp(f, 0.0f, 168.0f);
            else if (key == "froadwearyhours") roadWearyHours = std::clamp(f, 0.0f, 48.0f);
            else if (key == "fdummyxp") dummyXP = std::clamp(f, 0.0f, 20.0f);
            else if (key == "idummymaxskill") dummyMaxSkill = std::clamp(static_cast<int>(f), 15, 100);
            else if (key == "idummyhitsperhour") dummyHitsPerHour = std::clamp(static_cast<int>(f), 0, 500);
            else if (key == "idummylevelups") dummyLevelUps = std::clamp(static_cast<int>(f), 0, 100);
            else if (key == "fdummycooldownminutes") dummyCooldownMinutes = std::clamp(f, 0.0f, 1440.0f);
            else if (key == "broutetable") routeTable = b;
            else if (key == "bpredatorvisioncastfix") pvCastFix = b;
            else if (key == "froutecellsperfeed") routeCellsPerFeed = std::clamp(f, 1.0f, 100.0f);
            else if (key == "bwintersuncampshrines") wintersunShrines = b;
            else if (key == "bwintersunprayermat") wintersunMat = b;
            else if (key == "fwintersunmatfavormult") wintersunMatMult = std::clamp(f, 1.0f, 50.0f);
            else if (key == "imissivebountychance") missiveChance = std::clamp(static_cast<int>(f), 0, 100);
            else if (key == "imissiveboardmax") missiveMax = std::clamp(static_cast<int>(f), 1, 12);
            else if (key == "fmissiveboardrefreshdays") missiveRefreshDays = std::clamp(f, 0.1f, 14.0f);
            else if (key.rfind("bmod", 0) == 0 && key.size() > 4) {  // 0.50.0 [Integrations] bMod<Key>
                for (const auto& d : Integrations::Defs()) {
                    std::string k = d.key;
                    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                    if (key.substr(4) == k) {
                        integration[static_cast<std::size_t>(d.mod)] = b;
                    }
                }
            }
            else if (key.rfind("bforceunlock", 0) == 0 && key.size() > 12) {
                if (b) forceUnlock.insert(key.substr(12)); else forceUnlock.erase(key.substr(12));
            }
        }
        // 0.47.0 (GGMA-196 #15): Delete and Backspace delete the held piece; an older INI's put-back / own-spot keys on them move to
        // Insert and /
        if (arrangeDeleteKeys) {
            if (arrangeCancel == 0xD3 || arrangeCancel == 0x0E) {
                logger::info("Settings: iMoveCancelKey {} is a delete key now (bMoveDeleteKeys=1); put back is Insert (and Esc)", arrangeCancel);
                arrangeCancel = 0xD2;
            }
            if (arrangeReset == 0xD3 || arrangeReset == 0x0E) {
                logger::info("Settings: iMoveOwnSpotKey {} is a delete key now (bMoveDeleteKeys=1); own spot is /", arrangeReset);
                arrangeReset = 0x35;
            }
        }
        if (kShelved) {
            sitePets = siteRaids = homeRaids = siteBounties = siteStaff = siteCompanionLife = siteWanderers = portalStones = siteUpkeep = permanentBases = false;
            progressionGates = false;  // ranks follow points alone; no kill, place or night objectives
            linearProgression = false;
            logger::info("Settings: shelved for now (Settings.h kShelved): pets, site and home raids, bounties, staff, companions, wanderers, portal stones, site upkeep, bases, objectives, the Road");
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
        logger::info("Settings: clearObjects {} margin {:.0f} max size {:.0f} prepareUninstall {} lairFollowerAssist {}", clearObjects, objectClearMarginUnits, maxClearObjectUnits, prepareUninstall, lairFollowerAssist);
        logger::info("Settings: bundle ramp {:.0f} follower bedrolls {} camp radius {}m skin x{} jerky {}h rack {} camp buff {}h", bundleRampUnits,
            followerBedrolls, campRadiusMeters, hunterSkinTimeMult, jerkyHours, dryingRackCapacity, bundleCampBuffHours);
        logger::info("Settings: pitch hostile radius {:.0f} interior camps {}", pitchHostileRadius, interiorCamps);
        logger::info("Settings: lean-to turn {} war tent style {} turn {} rack display {} dummy xp {} max skill {} hits/hour {}", hunterLeanToYaw, warTentStyle, warTentYaw,
            warRackDisplay, dummyXP, dummyMaxSkill, dummyHitsPerHour);
        logger::info("Settings: shapeTerrain {} maxEarthwork {:.0f} ramp {:.0f} lockObjects {} refuseUnevenGround {} blockInSettlements {}", shapeTerrain, maxEarthworkUnits, terrainRampUnits, lockObjects, refuseUnevenGround, blockInSettlements);
    }

    // 0.7.0: the Menu Framework page writes its values back here. Each key's value is replaced in place (the
    // comment after it and the line layout are kept); keys the file doesn't have yet are added to their section.
    // The file is rewritten through the same inode, so a hardlinked deployment stays linked.
    bool Settings::Save() const
    {
        const std::filesystem::path path = IniPath();
        auto fb = [](bool v) { return std::string(v ? "1" : "0"); };
        auto ff = [](float v) {
            auto s = std::format("{:.2f}", v);
            while (s.ends_with('0')) s.pop_back();
            if (s.ends_with('.')) s.pop_back();
            return s;
        };
        auto fi = [](int v) { return std::to_string(v); };
        std::vector<std::array<std::string, 3>> values = {
            { "General", "bTestMode", fb(testMode) },
            { "General", "bBlockInSettlements", fb(blockInSettlements) },
            { "General", "fResummonCooldownGameHours", ff(resummonCooldownHours) },
            { "General", "bVerboseLog", fb(verboseLog) },
            { "Barrier", "fHoldOutsideMeters", ff(holdOutsideMeters) },
            { "Barrier", "bProjectileShield", fb(projectileShield) },
            { "Barrier", "bSanctuaryPact", fb(sanctuaryPact) },
            { "Barrier", "fBrokenCooldownSeconds", ff(brokenCooldownSeconds) },
            { "Ground", "bClearObjects", fb(clearObjects) },
            { "Ground", "bClearLooseItems", fb(clearLooseItems) },
            { "Ground", "bDomeBlocksWeather", fb(domeBlocksWeather) },
            { "Ground", "bGateShrinesByBlessing", fb(gateShrinesByBlessing) },
            { "Ground", "bClearGrass", fb(clearGrass) },
            { "Ground", "bShapeTerrain", fb(shapeTerrain) },
            { "Ground", "fTerrainRampUnits", ff(terrainRampUnits) },
            { "Ground", "bLockObjects", fb(lockObjects) },
            { "Ground", "bLairNavmesh", fb(lairNavmesh) },
            { "Ground", "bLairFollowerAssist", fb(lairFollowerAssist) },
            { "Ground", "bPrepareUninstall", fb(prepareUninstall) },
            { "Survival", "bInstantWarmth", fb(instantWarmth) },
            { "Survival", "bCampingXP", fb(campingXP) },
            { "Survival", "fWarmthTopUpSeconds", ff(warmthTopUpSeconds) },
            { "Survival", "bCampWarmth", fb(campWarmth) },
            { "Survival", "fCampWarmthPerSecond", ff(campWarmthPerSecond) },
            { "Survival", "fSleepMinHours", ff(sleepMinHours) },
            { "Survival", "fBuffDurationGameHours", ff(buffDurationHours) },
            { "Survival", "bUpkeep", fb(upkeep) },
            { "Survival", "fUpkeepPercentPerHour", ff(upkeepPercentPerHour) },
            { "Survival", "fUpkeepFloorPercent", ff(upkeepFloorPercent) },
            { "Bundles", "fBundleRampUnits", ff(bundleRampUnits) },
            { "Bundles", "iFollowerBedrolls", fi(followerBedrolls) },
            { "Bundles", "fCampRadiusMeters", ff(campRadiusMeters) },
            { "Bundles", "fHunterSkinTimeMult", ff(hunterSkinTimeMult) },
            { "Bundles", "bWolfFollow", fb(wolfFollow) },
            { "Bundles", "bHunterQuests", fb(hunterQuests) },
            { "Bundles", "bSiteLedgers", fb(siteLedgers) },
            { "Bundles", "bSiteCompanionsFollow", fb(siteCompanionsFollow) },
            { "Bundles", "bSiteStudyScaled", fb(siteStudyScaled) },
            { "Bundles", "bSiteBounties", fb(siteBounties) },
            { "Bundles", "bSiteUpkeep", fb(siteUpkeep) },
            { "Bundles", "bSiteDayNight", fb(siteDayNight) },
            { "Bundles", "bSiteCosmetics", fb(siteCosmetics) },
            { "Bundles", "bSiteRaids", fb(siteRaids) },
            { "Bundles", "fSiteRaidChance", ff(siteRaidChance) },
            { "Bundles", "bSiteCompanionLife", fb(siteCompanionLife) },
            { "Bundles", "bSiteTrophies", fb(siteTrophies) },
            { "Bundles", "bSiteDreams", fb(siteDreams) },
            { "Bundles", "bSiteSeasons", fb(siteSeasons) },
            { "Bundles", "bSiteRecipes", fb(siteRecipes) },
            { "Bundles", "bSiteInstances", fb(siteInstances) },
            { "Bundles", "iMaxSites", fi(maxSites) },
            { "Bundles", "iMaxLairs", fi(maxLairs) },
            { "Bundles", "bPermanentBases", fb(permanentBases) },
            { "Bundles", "iMaxPermanent", fi(maxPermanent) },
            { "Bundles", "bBaseLocations", fb(baseLocations) },
            { "Bundles", "fBaseTickMeters", ff(baseTickMeters) },
            { "Bundles", "bPortalStones", fb(portalStones) },
            { "Bundles", "fPortalCooldownHours", ff(portalCooldownHours) },
            { "Bundles", "bLinearProgression", fb(linearProgression) },
            { "Bundles", "bSiteStaff", fb(siteStaff) },
            { "Bundles", "bSitePets", fb(sitePets) },
            { "Bundles", "bHorseRest", fb(horseRest) },
            { "Bundles", "bSiteWanderers", fb(siteWanderers) },
            { "Bundles", "fWandererDays", ff(wandererDays) },
            { "Bundles", "bGoldCosts", fb(goldCosts) },
            { "Bundles", "fGrindMultiplier", ff(grindMultiplier) },
            { "Bundles", "bProgressionGates", fb(progressionGates) },
            { "Bundles", "bPetsEarned", fb(petsEarned) },
            { "Bundles", "bSiteDecor", fb(siteDecor) },
            { "Bundles", "iSleepBuffStack", fi(sleepBuffStack) },
            { "Bundles", "bSnapPieces", fb(snapPieces) },
            { "Camp", "bCampBasicOnly", fb(campBasicOnly) },
            { "Camp", "bCampStorage", fb(campStorage) },
            { "Camp", "bAutoLightCampfire", fb(autoLightCampfire) },
            { "Camp", "bRespectCampfireLegality", fb(respectCampfireLegality) },
            { "Camp", "bCraftFromStorage", fb(craftFromStorage) },
            { "Camp", "bLoanCarryLimit", fb(loanCarryLimit) },
            { "Camp", "bSuppliesChestMenu", fb(suppliesChestMenu) },
            { "Camp", "bAlchemyTotem", fb(alchemyTotem) },
            { "Camp", "fAlchemyTotemBonus", ff(alchemyTotemBonus) },
            { "Camp", "iAlchemyTotemGoldMin", fi(alchemyTotemGoldMin) },
            { "Camp", "iAlchemyTotemGoldMax", fi(alchemyTotemGoldMax) },
            { "Camp", "fAlchemyTotemXPMult", ff(alchemyTotemXPMult) },
            { "Camp", "iAlchemyTotemXPMinPct", fi(alchemyTotemXPMinPct) },
            { "Camp", "iAlchemyTotemXPMaxPct", fi(alchemyTotemXPMaxPct) },
            { "Camp", "iAlchemyTotemPotions", fi(alchemyTotemPotions) },
            { "Camp", "fAlchemyTotemCooldownMinutes", ff(alchemyTotemCooldownMinutes) },
            { "Camp", "fPlanterHours", ff(planterHours) },
            { "Camp", "iPlanterYield", fi(planterYield) },
            { "Camp", "iMoveKey", fi(arrangeKey) },
            { "Camp", "iMoveCancelKey", fi(arrangeCancel) },
            { "Camp", "iMoveOwnSpotKey", fi(arrangeReset) },
            { "Camp", "bMoveDeleteKeys", fb(arrangeDeleteKeys) },
            { "Camp", "iMoveTurnLeftKey", fi(arrangeTurnLeft) },
            { "Camp", "iMoveTurnRightKey", fi(arrangeTurnRight) },
            { "Camp", "iMoveRaiseKey", fi(arrangeRaise) },
            { "Camp", "iMoveLowerKey", fi(arrangeLower) },
            { "Camp", "iMoveNearerKey", fi(arrangeNearer) },
            { "Camp", "iMoveFartherKey", fi(arrangeFarther) },
            { "Camp", "iMoveSnapKey", fi(arrangeSnap) },
            { "Camp", "iMoveLeanKey", fi(arrangeAlignKey) },
            { "Camp", "bMoveActivatePlace", fb(arrangeActivatePlace) },
            { "Camp", "iWardBubbleColour", fi(wardBubbleColour) },
            { "Camp", "bCampSounds", fb(campSounds) },
            { "Camp", "fCampSoundVolume", ff(campSoundVolume) },
            { "CampToBase", "bLegacySites", fb(legacySites) },
            { "HomeDefense", "bHomeRaids", fb(homeRaids) },
            { "HomeDefense", "fHomeRaidDays", ff(homeRaidDays) },
            { "HomeDefense", "fHomeRaidChance", ff(homeRaidChance) },
            { "HomeDefense", "fHomeRaidCooldownHours", ff(homeRaidCooldownHours) },
            { "HomeDefense", "fHomeRaidWarnHours", ff(homeRaidWarnHours) },
            { "HomeDefense", "fHomeRaidSafeMeters", ff(homeRaidSafeMeters) },
            { "HomeDefense", "bHomeRaidConsequences", fb(homeRaidConsequences) },
            { "HomeDefense", "iSpouseRaidMode", fi(spouseRaidMode) },
            { "HomeDefense", "bSpouseCanDie", fb(spouseCanDie) },
            { "Bundles", "sResidentIgnore", residentIgnore },
            { "Bundles", "sHorseFactions", horseFactions },
            { "Bundles", "iHunterRank1", fi(hunterRankPoints[1]) },
            { "Bundles", "iHunterRank2", fi(hunterRankPoints[2]) },
            { "Bundles", "iHunterRank3", fi(hunterRankPoints[3]) },
            { "Bundles", "iHunterRank4", fi(hunterRankPoints[4]) },
            { "Bundles", "iHunterRank5", fi(hunterRankPoints[5]) },
            { "Bundles", "fHunterSkinTime0", ff(hunterSkinTime[0]) },
            { "Bundles", "fHunterExtraHide0", ff(hunterExtraHide[0]) },
            { "Bundles", "fHunterSkinTime1", ff(hunterSkinTime[1]) },
            { "Bundles", "fHunterExtraHide1", ff(hunterExtraHide[1]) },
            { "Bundles", "fHunterSkinTime2", ff(hunterSkinTime[2]) },
            { "Bundles", "fHunterExtraHide2", ff(hunterExtraHide[2]) },
            { "Bundles", "fHunterSkinTime3", ff(hunterSkinTime[3]) },
            { "Bundles", "fHunterExtraHide3", ff(hunterExtraHide[3]) },
            { "Bundles", "fHunterSkinTime4", ff(hunterSkinTime[4]) },
            { "Bundles", "fHunterExtraHide4", ff(hunterExtraHide[4]) },
            { "Bundles", "fHunterSkinTime5", ff(hunterSkinTime[5]) },
            { "Bundles", "fHunterExtraHide5", ff(hunterExtraHide[5]) },
            { "Bundles", "fHunterBowDmg1", ff(hunterBowDmg[1]) },
            { "Bundles", "fHunterStamina1", ff(hunterStamina[1]) },
            { "Bundles", "fHunterBowDmg2", ff(hunterBowDmg[2]) },
            { "Bundles", "fHunterStamina2", ff(hunterStamina[2]) },
            { "Bundles", "fHunterBowDmg3", ff(hunterBowDmg[3]) },
            { "Bundles", "fHunterStamina3", ff(hunterStamina[3]) },
            { "Bundles", "fHunterBowDmg4", ff(hunterBowDmg[4]) },
            { "Bundles", "fHunterStamina4", ff(hunterStamina[4]) },
            { "Bundles", "fHunterBowDmg5", ff(hunterBowDmg[5]) },
            { "Bundles", "fHunterStamina5", ff(hunterStamina[5]) },
            { "Bundles", "fHunterDraw2", ff(hunterDraw[2]) },
            { "Bundles", "fHunterDraw3", ff(hunterDraw[3]) },
            { "Bundles", "fHunterDraw4", ff(hunterDraw[4]) },
            { "Bundles", "fHunterDraw5", ff(hunterDraw[5]) },
            { "Bundles", "fJerkyHours", ff(jerkyHours) },
            { "Bundles", "iDryingRackCapacity", fi(dryingRackCapacity) },
            { "Bundles", "fBundleCampBuffHours", ff(bundleCampBuffHours) },
            { "Bundles", "fHunterLeanToYaw", ff(hunterLeanToYaw) },
            { "Bundles", "iWarTentStyle", fi(warTentStyle) },
            { "Bundles", "fWarTentYaw", ff(warTentYaw) },
            { "Bundles", "bWarRackDisplay", fb(warRackDisplay) },
            { "Bundles", "fRoostTentYaw", ff(roostTentYaw) },
            { "Bundles", "bRoostSunShelter", fb(roostSunShelter) },
            { "Bundles", "fCaravanTentYaw", ff(caravanTentYaw) },
            { "Bundles", "fCellsPerFeed", ff(cellsPerFeed) },
            { "Bundles", "bAnyFoodAsFeed", fb(anyFoodAsFeed) },
            { "Bundles", "bSummonHorseToPost", fb(summonHorseToPost) },
            { "Bundles", "fTravelFatigue", ff(travelFatigue) },
            { "Bundles", "fHorseCooldownHours", ff(horseCooldownHours) },
            { "Bundles", "fRoadWearyHours", ff(roadWearyHours) },
            { "Bundles", "fDummyXP", ff(dummyXP) },
            { "Bundles", "iDummyMaxSkill", fi(dummyMaxSkill) },
            { "Bundles", "iDummyHitsPerHour", fi(dummyHitsPerHour) },
            { "Bundles", "iDummyLevelUps", fi(dummyLevelUps) },
            { "Bundles", "fDummyCooldownMinutes", ff(dummyCooldownMinutes) },
            { "Bundles", "bRouteTable", fb(routeTable) },
            { "Bundles", "bPredatorVisionCastFix", fb(pvCastFix) },
            { "Bundles", "fRouteCellsPerFeed", ff(routeCellsPerFeed) },
        };
        // 0.50.0 the Mod Support page
        for (const auto& d : Integrations::Defs()) {
            values.push_back({ "Integrations", std::string("bMod") + d.key, fb(integration[static_cast<std::size_t>(d.mod)]) });
        }
        values.push_back({ "Integrations", "bWintersunCampShrines", fb(wintersunShrines) });
        values.push_back({ "Integrations", "bWintersunPrayerMat", fb(wintersunMat) });
        values.push_back({ "Integrations", "fWintersunMatFavorMult", ff(wintersunMatMult) });
        values.push_back({ "Integrations", "iMissiveBountyChance", fi(missiveChance) });
        values.push_back({ "Integrations", "iMissiveBoardMax", fi(missiveMax) });
        values.push_back({ "Integrations", "fMissiveBoardRefreshDays", ff(missiveRefreshDays) });
        auto lower = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            return s;
        };
        std::vector<std::string> lines;
        {
            std::ifstream in(path);
            for (std::string l; std::getline(in, l);) {
                if (!l.empty() && l.back() == '\r') {
                    l.pop_back();
                }
                lines.push_back(l);
            }
        }
        std::vector<bool> done(values.size(), false);
        std::string       section;
        for (auto& l : lines) {
            const auto t = Trim(l);
            if (t.empty() || t[0] == ';' || t[0] == '#') {
                continue;
            }
            if (t[0] == '[') {
                section = lower(Trim(t.substr(1, t.find(']') == std::string::npos ? std::string::npos : t.find(']') - 1)));
                continue;
            }
            const auto eq = l.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            const auto key = lower(Trim(l.substr(0, eq)));
            for (std::size_t i = 0; i < values.size(); ++i) {
                if (done[i] || lower(values[i][0]) != section || lower(values[i][1]) != key) {
                    continue;
                }
                const auto semi = l.find(';', eq);
                std::string rest = semi == std::string::npos ? std::string{} : l.substr(semi);
                std::string head = l.substr(0, eq + 1) + values[i][2];
                if (!rest.empty()) {
                    const auto col = semi;  // keep the comment in its column when there is room
                    head += head.size() < col ? std::string(col - head.size(), ' ') : std::string(" ");
                }
                l = head + rest;
                done[i] = true;
            }
        }
        // Missing keys: append to the end of their section (or a new section at the end of the file).
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (done[i]) {
                continue;
            }
            const auto want = lower(values[i][0]);
            std::size_t insertAt = std::string::npos;
            std::string sec;
            for (std::size_t k = 0; k < lines.size(); ++k) {
                const auto t = Trim(lines[k]);
                if (!t.empty() && t[0] == '[') {
                    if (sec == want) {
                        break;
                    }
                    sec = lower(Trim(t.substr(1, t.find(']') == std::string::npos ? std::string::npos : t.find(']') - 1)));
                    if (sec == want) {
                        insertAt = k + 1;
                    }
                    continue;
                }
                if (sec == want && !t.empty() && t[0] != ';') {
                    insertAt = k + 1;
                }
            }
            const auto entry = values[i][1] + "=" + values[i][2];
            if (insertAt == std::string::npos) {
                lines.push_back("");
                lines.push_back("[" + values[i][0] + "]");
                lines.push_back(entry);
            } else {
                lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insertAt), entry);
            }
        }
        std::ofstream out(path, std::ios::in | std::ios::out | std::ios::trunc);  // same file (hardlink kept)
        if (!out) {
            logger::error("Settings: could not write {}", path.string());
            return false;
        }
        for (const auto& l : lines) {
            out << l << "\n";
        }
        logger::info("Settings: saved {} values to {}", values.size(), path.string());
        return true;
    }
}
