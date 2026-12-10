# Supported mods (optional) - HearthWard 0.51.0 Nexus requirements

Each entry is an optional Nexus mod requirement for mod 202181 (note text starts with `OPTIONAL -`). Found at run time, never masters. Source: `LookupModByName` / `GetModuleHandle` / editor-ID lookups in `src/`.

| Mod | URL | Note |
|---|---|---|
| SKSE Menu Framework | https://www.nexusmods.com/skyrimspecialedition/mods/120352 | OPTIONAL - Shows HearthWard's settings pages and key rebinding in the game menu (everything is also in the INI). |
| Constructible Object Custom Keyword System (Crafting Categories for SkyUI) | https://www.nexusmods.com/skyrimspecialedition/mods/81409 | OPTIONAL - Puts the camp workbench list under a HEARTHWARD section with tidy categories. |
| Campfire 2026 | https://www.nexusmods.com/skyrimspecialedition/mods/193929 | OPTIONAL - The camp fire is Campfire's own with all its functions, plus Camping XP and camp sounds; without it the fire is laid cold and costs 1 Firewood to light. |
| Tentapalooza for Campfire | https://www.nexusmods.com/skyrimspecialedition/mods/652 | OPTIONAL - Sleeping in its Conjure Lair or Memory of Spring at a camp also gives Campfire Camping XP. |
| Predator Vision - Night Eye and Thermal Vision Overhaul | https://www.nexusmods.com/skyrimspecialedition/mods/2777 | OPTIONAL - The Cat's Eye totem grants its night vision and predator (thermal) vision toggles. |
| Predator Vision - Sense Dead add-on | https://www.nexusmods.com/skyrimspecialedition/mods/23092 | OPTIONAL - With Predator Vision, the Cat's Eye totem also gives Sense Dead. |
| Wintersun - Faiths of Skyrim | https://www.nexusmods.com/skyrimspecialedition/mods/22506 | OPTIONAL - Adds 32 more deities as centre shrines; praying at a shrine unlocks it for crafting at camp, and the Prayer mat multiplies favor gains. |
| Missives | https://www.nexusmods.com/skyrimspecialedition/mods/17576 | OPTIONAL - The craftable camp Missive Board posts Missives bounty jobs for the hold your camp is in. |
| A Horse's Life | https://www.nexusmods.com/skyrimspecialedition/mods/146675 | OPTIONAL - The hitching post knows your horses; a hitched horse is told to wait through the mod's own function. |
| Survival Mode Improved - SKSE | https://www.nexusmods.com/skyrimspecialedition/mods/78244 | OPTIONAL - Camp warmth and shelter work with its cold needs, and the Route Planning Table's fast travel follows Survival rules. |
| Gourmet - A Cooking Overhaul | https://www.nexusmods.com/skyrimspecialedition/mods/96876 | OPTIONAL - Its cooking recipes show at the camp cooking pot and its ingredients count as camp supplies. |
| Complete Alchemy and Cooking Overhaul | https://www.nexusmods.com/skyrimspecialedition/mods/19924 | OPTIONAL - Its cooking recipes show at the camp cooking pot and its ingredients count as camp supplies. |
| Tears of Kyne - Water Need Mod | https://www.nexusmods.com/skyrimspecialedition/mods/181212 | OPTIONAL - The camp well becomes one of its wells: refill waterskins and fill empty bottles. |
| Simple Hunting Overhaul | https://www.nexusmods.com/skyrimspecialedition/mods/95943 | OPTIONAL - Skinning takes half the time while you are inside the camp. |
| Better Vampires 9.2 | https://www.nexusmods.com/skyrimspecialedition/mods/1925 | OPTIONAL - The Night Roost tent shelters you from its sun weakness and burning, and the blood chalice works with its feeding. |
| Seasons of Skyrim SKSE | https://www.nexusmods.com/skyrimspecialedition/mods/62861 | OPTIONAL - The camp's seasonal rested effect follows its month map instead of the calendar. |
| Seasonal Landscapes | https://www.nexusmods.com/skyrimspecialedition/mods/66903 | OPTIONAL - Recognised next to Seasons of Skyrim and shown on the Status page (the season itself comes from Seasons of Skyrim). |
| Crafting Pulls Resources From Containers | https://www.nexusmods.com/skyrimspecialedition/mods/135613 | OPTIONAL - HearthWard's own crafting from camp storage steps aside so the two do not double up. |
| Linked Crafting Storage | https://www.nexusmods.com/skyrimspecialedition/mods/64772 | OPTIONAL - HearthWard's own crafting from camp storage steps aside so the two do not double up. |
| SCIE - Skyrim Crafting Inventory Extender | https://www.nexusmods.com/skyrimspecialedition/mods/170497 | OPTIONAL - HearthWard's own crafting from camp storage steps aside so the two do not double up. |
| SkyBuild - Real Building In Skyrim | https://www.nexusmods.com/skyrimspecialedition/mods/196275 | OPTIONAL - If installed, HearthWard's copy of its terrain and navmesh code switches itself off (HearthWard's terrain and navmesh code is based on SkyBuild). |

Not on Nexus: Creation Club Survival Mode (`ccqdrsse001-survivalmode.esl`).

Nexus's API (v3, openapi.yaml) has no endpoint to edit mod-level requirements or their notes (only `toggle-legacy-mod-requirements` and file-to-file dependency ranges), so these are entered on the mod page's Requirements tab.
