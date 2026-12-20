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

// 0.33.1: short Skyrim-style descriptions for every catalog piece (the building menu and the crafting-menu card).
// Numbers below are only those the code actually applies. MISC kit tokens have no working DESC; the DLL shows this text.

    inline constexpr std::string_view DescOf(std::string_view a_label)
    {
        using namespace std::string_view_literals;
        // camp basics and early furniture
        if (a_label == "Bedroll"sv) {
            return "A traveller's roll of hide and straps. Rough tier: no sleep bonus of its own. Sleep here to rest at your camp, and to take a blessing if an add-on that grants one stands nearby."sv;
        }
        if (a_label == "Cooking pot"sv) {
            return "A cooking spit with two pots and a roast. It sets itself over your campfire, centred and square on it (you never place it by hand), and moves with the fire. Cook food at camp."sv;
        }
        if (a_label == "Storage chest"sv) {
            return "A sturdy chest for your camp's stores. Your camp keeps one store: every chest style (Storage chest, Hunter's chest, Caravan trunk, Chest of drawers, Supplies chest) opens the same contents, and building another style swaps it in with everything still inside (the old one's materials come back). Activate it to open it or to Store all supplies (every crafting material, ingredient and food you carry; favorites stay with you). Crafting at the camp's stations uses what it holds, and its contents stay with the camp when you break camp."sv;
        }
        if (a_label == "Firewood pile"sv) {
            return "Split logs stacked by the fire, so the camp looks lived-in."sv;
        }
        if (a_label == "Lantern"sv) {
            return "A hanging lantern to light a corner of your camp after dark. Lights share the camp's four corner spots."sv;
        }
        if (a_label == "Candle stand"sv) {
            return "A standing candle, a small light for a table or bedside."sv;
        }
        if (a_label == "Chair"sv) {
            return "A simple chair you can sit on at camp. Common tier."sv;
        }
        if (a_label == "Bench"sv) {
            return "A wooden bench, enough for two to sit. Common tier."sv;
        }
        if (a_label == "Square table"sv) {
            return "A square wooden table for meals or work. Common tier."sv;
        }
        if (a_label == "Round table"sv) {
            return "A round wooden table for meals or work. Common tier."sv;
        }
        if (a_label == "Small rug"sv) {
            return "A small rug to soften the ground underfoot."sv;
        }
        if (a_label == "Rug"sv) {
            return "A woven rug for the floor of your camp or hall."sv;
        }
        if (a_label == "Long runner"sv) {
            return "A long runner, for a path or the length of a hall."sv;
        }
        if (a_label == "Round rug"sv) {
            return "A round rug to mark a sitting place around the fire."sv;
        }
        if (a_label == "Fur rug"sv) {
            return "A hide laid on the ground, warm underfoot."sv;
        }
        if (a_label == "Fur rug, dark"sv) {
            return "A dark hide laid on the ground, warm underfoot."sv;
        }
        if (a_label == "Fur rug, large"sv) {
            return "A large hide, enough to cover a sleeping place."sv;
        }
        if (a_label == "Plank floor"sv) {
            return "A floor of wooden planks, a dry place to stand and to build on."sv;
        }
        if (a_label == "Crate"sv) {
            return "A wooden crate, for clutter and stores at camp."sv;
        }
        if (a_label == "Planter"sv) {
            return "A planter box (retired: the garden planters under Farming grow crops). One you built still stands and can be taken down."sv;
        }
        if (a_label == "Tanning rack"sv) {
            return "A frame for tanning hides. Use it as you would any tanning rack."sv;
        }
        if (a_label == "Grindstone"sv) {
            return "A grindstone for sharpening weapons at camp."sv;
        }
        if (a_label == "Workbench"sv) {
            return "A carpenter's workbench, for improving arms and armour."sv;
        }
        if (a_label == "Alchemy lab"sv) {
            return "An alchemy table, for brewing potions at camp."sv;
        }
        if (a_label == "Arcane enchanter"sv) {
            return "An enchanting table. Standing at camp, it also serves as an arcane add-on: sleep nearby for the arcane rest blessing."sv;
        }
        // 0.47.0 (GGMA-196 #12): more vanilla lights; all share the four corner spots
        if (a_label == "Lamp post"sv) {
            return "A Riften lamp post with its lamp lit, tall enough to light a path. Lights share the camp's four corner spots."sv;
        }
        if (a_label == "Standing sconce"sv) {
            return "An old Nordic sconce on its stone base, a fire burning in it. Lights share the camp's four corner spots."sv;
        }
        if (a_label == "Candelabra"sv) {
            return "An Imperial candelabra with its candles lit, a soft light for a table corner or a tent. Lights share the camp's four corner spots."sv;
        }
        if (a_label == "Tall candelabra"sv) {
            return "A tall Imperial candelabra with its candles lit. Lights share the camp's four corner spots."sv;
        }
        if (a_label == "Fire bowl"sv) {
            return "A low Whiterun fire bowl with a fire in it, warm light at ground level. Lights share the camp's four corner spots."sv;
        }
        if (a_label == "Windhelm brazier"sv) {
            return "A heavy Windhelm brazier on its stand, burning. Lights share the camp's four corner spots."sv;
        }
        if (a_label == "Brazier"sv) {
            return "A brazier, a warm light for the yard or hall."sv;
        }
        if (a_label == "Standing brazier"sv) {
            return "A tall iron brazier on its stand, lit, to light a path or a gate."sv;
        }
        if (a_label == "Nordic tent"sv) {
            return "A small Nordic tent. Stand inside it at camp and it keeps the cold out (if camp warmth is enabled)."sv;
        }
        if (a_label == "Imperial tent"sv) {
            return "A small Imperial tent. Stand inside it at camp and it keeps the cold out (if camp warmth is enabled)."sv;
        }
        if (a_label == "Wooden platform"sv) {
            return "A wooden platform, a foundation to build upon."sv;
        }
        if (a_label == "Wooden platform, open"sv) {
            return "An open wooden platform, a foundation to build upon."sv;
        }
        if (a_label == "Stone platform"sv) {
            return "A stone platform, a lasting foundation for a hall or yard."sv;
        }
        if (a_label == "Plank floor, worn"sv) {
            return "Worn wooden planks, a second floor or a weathered path."sv;
        }
        if (a_label == "Bed"sv) {
            return "A proper bed. Sleep here and wake Rested for 8 hours. Common tier. A double bed is needed before a spouse will live here; children's beds for the children."sv;
        }
        // 0.37.2 furniture tiers: Rough, Common, Fine, Noble (higher tiers cost more; the Noble tier opens once you own a house)
        if (a_label == "Stool"sv) {
            return "A rough wooden stool. Rough furniture is cheap and gives no sleep bonus."sv;
        }
        if (a_label == "Rough bench"sv) {
            return "A plain farm bench, enough for two. Rough tier."sv;
        }
        if (a_label == "Rough table"sv) {
            return "A low, rough table. Rough tier."sv;
        }
        if (a_label == "Rough shelf"sv) {
            return "An open rough shelf for pots and clutter. Rough tier."sv;
        }
        if (a_label == "Common shelf"sv) {
            return "A common wooden shelf for books, pots and clutter. Common tier."sv;
        }
        if (a_label == "Fine bed"sv) {
            return "A well-made bed. Sleep here and wake Well Rested for 8 hours. Fine tier."sv;
        }
        if (a_label == "Fine chair"sv) {
            return "A finer chair with a padded seat. Fine tier."sv;
        }
        if (a_label == "Fine bench"sv) {
            return "A finer bench with a padded seat. Fine tier."sv;
        }
        if (a_label == "Fine shelf"sv) {
            return "A fine shelf for books and keepsakes. Fine tier."sv;
        }
        if (a_label == "Noble bed"sv) {
            return "A noble's bed. Sleep here and wake Well Rested for 12 hours, with health, magicka and stamina restored. Noble tier: made once you own a house."sv;
        }
        if (a_label == "Noble chair"sv) {
            return "A carved noble chair. Noble tier: made once you own a house."sv;
        }
        if (a_label == "Noble bench"sv) {
            return "A carved noble bench. Noble tier: made once you own a house."sv;
        }
        if (a_label == "Noble table"sv) {
            return "A noble's table of dark wood. Noble tier: made once you own a house."sv;
        }
        if (a_label == "Noble shelf"sv) {
            return "A tall noble shelf for books, pots and clutter. Noble tier: made once you own a house."sv;
        }
        if (a_label == "Fine table"sv) {
            return "A finer table, fit for a hall."sv;
        }
        if (a_label == "Chest of drawers"sv) {
            return "A chest of drawers. Your camp keeps one store: every chest style (Storage chest, Hunter's chest, Caravan trunk, Chest of drawers, Supplies chest) opens the same contents, and building another style swaps it in with everything still inside (the old one's materials come back). Activate it to open it or to Store all supplies (every crafting material, ingredient and food you carry; favorites stay with you). Crafting at the camp's stations uses what it holds, and its contents stay with the camp when you break camp."sv;
        }
        if (a_label == "Anvil"sv) {
            return "A blacksmith's anvil, for forging at your camp or home."sv;
        }
        if (a_label == "Smelter"sv) {
            return "A smelter, for melting ore at your camp or home."sv;
        }
        if (a_label == "Jarl's chair"sv) {
            return "A high-backed chair, a seat of honour. Noble furniture; it takes a seat spot by the fire."sv;
        }
        if (a_label == "Plank fence"sv) {
            return "A section of plank fence, to mark a yard or line a path."sv;
        }
        if (a_label == "Plank fence gate"sv) {
            return "A gate in a plank fence. A gate or door is required, with walls and a hall, before family will live here."sv;
        }
        if (a_label == "Woven fence"sv) {
            return "A section of woven fence, to mark a yard."sv;
        }
        if (a_label == "Stake fence"sv) {
            return "A row of stakes, a rough palisade section."sv;
        }
        if (a_label == "Stake"sv) {
            return "A single defensive stake."sv;
        }
        if (a_label == "Large Imperial tent (hall)"sv) {
            return "A large Imperial tent. Used as a hall: it counts as the roofed shell of a house, and it keeps the cold out if you stand inside."sv;
        }
        if (a_label == "Large Nordic tent (hall)"sv) {
            return "A large Nordic tent. Used as a hall: it counts as the roofed shell of a house, and it keeps the cold out if you stand inside."sv;
        }
        if (a_label == "Long hall table"sv) {
            return "A long table, enough for a household to eat together. Noble furniture; it takes the table spot."sv;
        }
        if (a_label == "Imperial wall"sv) {
            return "A section of Imperial wall. Four walls, a door, a hall and beds make a house your family will live in."sv;
        }
        if (a_label == "Imperial wall gate"sv) {
            return "A gate in an Imperial wall. This is the door of your house until a dedicated door piece exists."sv;
        }
        if (a_label == "Stockade wall"sv) {
            return "A section of stockade wall, to enclose your home."sv;
        }
        if (a_label == "Stockade corner"sv) {
            return "A corner of stockade wall, to turn an enclosure."sv;
        }
        if (a_label == "Timber wall"sv) {
            return "A section of timber wall, to enclose your home."sv;
        }
        if (a_label == "Stockade tower"sv) {
            return "A stockade tower, for a watch over the walls."sv;
        }
        if (a_label == "Imperial gate tower"sv) {
            return "An Imperial gate tower, for a watch over the entrance."sv;
        }
        if (a_label == "Imperial keep tower"sv) {
            return "A keep tower, the capstone of a fully raised home."sv;
        }
        if (a_label == "Imperial banner"sv) {
            return "An Imperial banner, to hang from a hall, wall or keep."sv;
        }
        if (a_label == "Stormcloak banner"sv) {
            return "A Stormcloak banner, to hang from a hall, wall or keep."sv;
        }
        if (a_label == "Banner post"sv) {
            return "A post to hang a banner from."sv;
        }
        if (a_label == "Builder workbench"sv) {
            return "The Builder Workbench. Craft every camp and home piece here, and found a lasting base once your standing is sure."sv;
        }
        if (a_label == "Trophy board"sv) {
            return "Retired in 0.53.0: pelts are no longer offered. The Hunter's Totem at your camp holds the Hunter's Ledger."sv;
        }
        if (a_label == "Missive board"sv) {  // 0.51.0
            return "A Missive Board for your camp (needs Missives). Walk up to it and it posts bounty missives for the hold your camp is in: bandit and Forsworn leaders, beasts, giants, dragons, fugitives, thieves and vampires. Take a missive to take the job. It posts again after a day."sv;
        }
        if (a_label == "Camp wayshrine"sv) {  // 0.53.4
            return "A wayshrine for your camp (needs Wayshrines of the Holds). Use it to travel to any of the nine hold wayshrines for an Attunement Stone, or to receive Blessing of the Traveler (the hold wayshrines' own blessing). From any hold wayshrine, the Hearthward page takes you back to it."sv;
        }
        if (a_label == "Spinning wheel"sv) {  // 0.55.6
            return "A Spinning Wheel for your camp (needs Cloaks of Skyrim). Craft linen cloaks and capes here without needing Fryssa's Guide in your pack."sv;
        }
        if (a_label == "Hide lean-to"sv) {
            return "A hide lean-to. A little shelter; stand under it at camp and it helps keep the cold out (if camp warmth is enabled)."sv;
        }
        // 0.33.1 style add-ons
        if (a_label == "Drying rack"sv) {
            return "A rack for hanging meat. Use it at camp to dry raw meat into jerky; you are told when a batch is done."sv;
        }
        if (a_label == "Fletching bench"sv) {
            return "A work table for arrows (retired: no longer built). One you built still stands and can be taken down."sv;
        }
        if (a_label == "Weapon rack"sv) {
            return "A rack for the arms you keep at camp, a piece of decor that holds a few weapons. When you break camp, what it holds goes into your pack."sv;
        }
        if (a_label == "Training dummy"sv) {
            return "A practice dummy. Hits with a weapon teach a little One-Handed, Two-Handed or Archery, up to the dummy's skill cap, while it stands at your camp."sv;
        }
        if (a_label == "Blood chalice"sv) {
            return "A filled chalice. Drink from it at camp; while it stands, a tent at camp can keep the sun off a vampire, and sleep nearby grants the night's rest blessing."sv;
        }
        if (a_label == "Hitching post"sv) {
            return "A post to hitch your horse (Camp Utilities). Activate it: your last-ridden horse comes to the post and stays there (with A Horse's Life, it is told to wait) until you mount it; mounting it, or activating the post again, lets it go and it follows you again."sv;
        }
        if (a_label == "Cat's Eye totem"sv) {
            return "Retired: no longer crafted. Completing the Hunter's Path (every tier of the Hunter's Totem mounted) grants its night sight: with the Predator Vision mod, Night Vision and Predator Vision; without it, the Night Eye power."sv;
        }
        if (a_label == "Hunter's chest"sv) {
            return "A hunter's chest for pelts, arrows and tools. Your camp keeps one store: every chest style (Storage chest, Hunter's chest, Caravan trunk, Chest of drawers, Supplies chest) opens the same contents, and building another style swaps it in with everything still inside (the old one's materials come back). Activate it to open it or to Store all supplies (every crafting material, ingredient and food you carry; favorites stay with you). Crafting at the camp's stations uses what it holds, and its contents stay with the camp when you break camp."sv;
        }
        if (a_label == "Bow rack"sv) {
            return "A rack for bows, a piece of decor that holds a few bows. When you break camp, what it holds goes into your pack."sv;
        }
        if (a_label == "Caravan trunk"sv) {
            return "A travel trunk for the road's goods. Your camp keeps one store: every chest style (Storage chest, Hunter's chest, Caravan trunk, Chest of drawers, Supplies chest) opens the same contents, and building another style swaps it in with everything still inside (the old one's materials come back). Activate it to open it or to Store all supplies (every crafting material, ingredient and food you carry; favorites stay with you). Crafting at the camp's stations uses what it holds, and its contents stay with the camp when you break camp."sv;
        }
        if (a_label == "Supplies chest"sv) {  // 0.46.0
            return "The camp's large supply chest. Your camp keeps one store: every chest style (Storage chest, Hunter's chest, Caravan trunk, Chest of drawers, Supplies chest) opens the same contents, and building another style swaps it in with everything still inside (the old one's materials come back). Activate it to open it or to Store all supplies (every crafting material, ingredient and food you carry; favorites stay with you). Crafting at the camp's stations uses what it holds, and its contents stay with the camp when you break camp."sv;
        }
        if (a_label == "Arcane altar"sv) {
            return "A stone altar for study. While it stands at your camp, sleep nearby grants the arcane rest blessing."sv;
        }
        // 0.34.0 the lair as add-ons
        if (a_label == "Ward totem"sv) {
            return "The old lair ward as a standing stone (Wards). While it stands at your camp or base and you are there, hostiles are held at the edge of the place. It stands down while a home raid is fought, and counts as a defense."sv;
        }
        if (a_label == "Heart of Mercy"sv) {
            return "Lair Heart of Restoration (Mara). Attunes this camp or base: you and your allies mend 3 Health a second there, you sleep under Mara's blessing, and the Sanctuary fox and the Sanctuary's pieces come with it. One heart per place."sv;
        }
        if (a_label == "Heart of Stone"sv) {
            return "Lair Heart of Alteration. Attunes this camp or base: the ground holds hostiles back even without a ward (a ward reaches a quarter further), stamina returns, the Bastion's blessing, goat and pieces. One heart per place."sv;
        }
        if (a_label == "Heart of Sigils"sv) {
            return "Lair Heart of Conjuration. Attunes this camp or base: 3 Magicka a second, your summons mend, Oblivion's Pact when you sleep, the familiar and the Pocket Lair's pieces. One heart per place."sv;
        }
        if (a_label == "Tonal Heart"sv) {
            return "Lair Heart of the Dwemer. Attunes this camp or base: stamina and magicka hum back, Tonal Attunement when you sleep, the tamed spider and the Field Station's pieces. One heart per place."sv;
        }
        if (a_label == "Heart of Flame"sv) {
            return "Lair Heart of Destruction. Attunes this camp or base: hostiles inside burn for 6 Health a second, Kindled Will when you sleep, the ember hound and the Forgecamp's pieces. One heart per place."sv;
        }
        if (a_label == "Heart of Veils"sv) {
            return "Lair Heart of Illusion. Attunes this camp or base: hostiles more than 20 m from the heart lose your trail, the Veil of Quiet when you sleep, the pale fox and the Hollow's pieces. One heart per place."sv;
        }
        if (a_label == "Lesser ward bubble"sv || a_label == "Ward bubble"sv || a_label == "Greater ward bubble"sv) {
            return "A shimmering ward over your camp, charged by a filled Common Soul Gem. It always covers your foundation with room to spare (7, 11 or 16 m out for a small, medium or large one) and grows or shrinks when you swap the foundation. Glowing runes ring its base, and it ripples where something strikes it. Hostiles are held back at its edge while you are inside. Pick its color at the Builder Workbench, under Ward Colors. Inside it your camp keeps you warm: the cold eases off gradually while you stay. One bubble at a time."sv;
        }
        if (a_label == "Wood chopping block"sv) {
            return "A chopping block. Use it with a Woodcutter's Axe in your pack to split firewood; when you get up, what you chopped goes into a storage chest at this camp or lair (+N Firewood to camp storage), or stays in your pack if none stands here."sv;
        }
        if (a_label == "Stone fire pit"sv) {
            return "A ring of Windhelm stone laid round your campfire (Camp Utilities). The fire inside is the same campfire: it still lights, cooks, warms and keeps its blessings, and the ring follows the fire when you move it. Packs up and comes back with the camp; take it down at the bench for its materials back. Camp rank I."sv;
        }
        // 0.38.0 the Alchemy totem and the garden planters (Garden.inl)
        if (a_label == "Alchemy totem"sv) {
            return "A hagraven's pole hung with charms. While it stands at this site, the next 5 potions or poisons you brew at this camp's alchemy lab each gain 200-500 gold in value and as much Alchemy experience; then it rests 30 minutes of real time. Brews made elsewhere, and those you already carry, are unchanged. Packing up keeps it; only taking it down withdraws it. Camp rank II."sv;
        }
        if (a_label == "Garden planter"sv) {
            return "A stone planter of soil (Farming). Activate the soil: Plant crop lists the plantable ingredients and produce you carry, Fertilize soil takes Bone Meal (growth is quicker for a month). A planted crop is ready 12 in-game hours later (sooner on fertile soil), 3 to a harvest, even while the camp is packed up; activate it to harvest and it grows back. Clear planter gives back what was planted. Camp rank I."sv;
        }
        if (a_label == "Large garden planter"sv) {
            return "A long greenhouse bed of soil with room for three crops (Farming). Activate the soil: Plant crop lists the plantable ingredients and produce you carry (the list stays open until every row is planted), Fertilize soil takes Bone Meal (growth is quicker for a month). Each crop is ready 12 in-game hours after planting (sooner on fertile soil), 3 to a harvest, even while the camp is packed up. Taking it down gives back what was planted. Camp rank II."sv;
        }
        // 0.40.0 the Route Planning Table (Bundles.cpp)
        if (a_label == "Route planning table"sv) {
            return "A war-room table with a campaign map. With your own horse nearby, plan a route: the world map opens and you can fast travel from it, even in Survival Mode. Your horse comes along; the trip costs one Horsefeed (cook it at any cooking pot from vegetables or fruit) and the travel time, and you break camp as you ride out. Camp rank II."sv;
        }
        // 0.41.0 the camp well (CampWell.cpp)
        if (a_label == "Camp well"sv) {
            return "A farmstead well with its bucket and winch. With Tears of Kyne, draw water to refill your waterskins and bottles and drink your fill, the same as at that mod's town wells. Without it you draw a Jug of Water (CACO) or just drink. Packs up and comes back with the camp; take it down at the bench for its materials back. No camp rank needed."sv;
        }
        // 0.50.0 Wintersun camp shrines and the prayer mat (Shrines.cpp)
        if (a_label == "Prayer mat"sv) {
            return "A narrow woven mat to kneel on (Wintersun). Stand on it at your camp and pray (Wintersun's prayer power, or at a camp shrine): the favor that prayer earns is multiplied, 10x by default (Mod Support page). Wintersun's own limits still apply. Unlocked by your first prayer at a shrine. Camp rank I."sv;
        }
        if (a_label.starts_with("Shrine of "sv)) {
            return "The deity's own shrine, raised at your camp (Wintersun). It works exactly like the shrine in the world: worship, blessings and favor all go through Wintersun. Unlocked once you have prayed at that deity's shrine somewhere in Skyrim; needs Wintersun loaded. Camp rank I."sv;
        }
        return "A piece for your camp or home."sv;
    }

    inline std::string_view DescOf(const Piece& a_p) { return DescOf(a_p.label); }
