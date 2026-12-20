"""0.37.2: the data tables the Camper's Guide book is written from (esp/build_menu_records.py builds the BOOK record).
One place for the facts the guide states, so the book never drifts from the code's tables:
  TIERS      furniture tiers: family -> (Rough, Common, Fine, Noble) piece labels (src/CatalogDefs.inl labels)
  SLEEP      what sleeping on a Hearthward bed of each tier does (src/Bundles.cpp BedRest, same numbers)
  CONTROLS   the move key and the craft-then-place hold (src/Arrange.cpp)
The guide's other tables (gates, foundations, categories, ward colors) are read from build_menu_records.py itself."""

TIER_NAMES = ['Rough', 'Common', 'Fine', 'Noble']
TIERS = {
    'beds': ['Bedroll', 'Bed', 'Fine bed', 'Noble bed'],
    'chairs': ['Stool', 'Chair', 'Fine chair', 'Noble chair'],
    'benches': ['Rough bench', 'Bench', 'Fine bench', 'Noble bench'],
    'tables': ['Rough table', 'Square table', 'Fine table', 'Noble table'],
    'shelves': ['Rough shelf', 'Common shelf', 'Fine shelf', 'Noble shelf'],
}
EXTRA_COMMON = ['Round table']
SLEEP = {
    0: None,
    1: ('Rested', 0x0FB981, 8.0, None),
    2: ('WellRested', 0x0FB984, 8.0, None),
    3: ('WellRested', 0x0FB984, 12.0, 'restore'),
}
CONTROLS = [
    ('K', 'pick up the piece you are looking at (the move key)'),
    ('Mouse wheel, or Z / X', 'turn it'),
    ('Alt + wheel, or Page Up / Down', 'raise or lower it'),
    ('Ctrl + wheel, or Home / End', 'bring it nearer or push it away'),
    ('Click, E or K', 'set it down'),
    ('Insert, Tab or Esc', 'put it back where it was'),
    ('/', 'send it back to its own spot'),
    ('Delete or Backspace', 'delete it: materials and contents back'),
]
PAGE_LIMIT = 760  # characters a book page holds comfortably


def pages(ctx):
    """ctx: folder_names [(key, name)], foundations [(tier, label, cost)], gates {key: (plugin, quest, stage, edid, did)},
    gate_of {label: key}, ward_colours [names], noble_did, found_sizes [m]. Returns the list of page strings."""
    P = []
    P.append("Hearthward: A Camper's Guide\n\nEverything your camp can do and how to unlock every feature, in a few pages.\n\nThe first Camp Kit in your pack teaches the lesser power Set up / Break Down Camp (Magic menu, Powers); a Camp Kit is crafted at any tanning rack. Cast it outdoors, or in a cave, mine, ruin or fort (never in a town, inn or home), to pitch a camp: a campfire, a builder workbench and a dirt pad under both. Cast it again while your camp stands to break camp, from any distance.\n\nWith Campfire installed, light the campfire with Campfire's own fire lighting. Without Campfire, cast Set up Camp at camp or use a Supplies Chest to light it for 1 Firewood.")
    P.append("The Builder Workbench\n\nWalk up to the workbench and use it. Every camp piece is a recipe; crafting one puts it in your hands so you can place it where you like, or press / to snap it to its spot.\n\nTake down entries return all materials. 'Take down: (everything)' clears every built piece while keeping the fire, workbench and foundation.\n\nBench categories: " + ', '.join(n for _, n in ctx['folder_names'] if n not in ("Take down",)) + ".")
    c = "Placing and moving pieces\n\n" + '\n'.join(f"{k}: {v}." for k, v in CONTROLS) + "\n\nRebind any hotkey in the Hearthward menu (SKSE Menu Framework): Camp and Building -> Hotkeys.\n\nWhere you set a piece down is remembered across pack-ups. Use 'Reset camp layout' in the Hearthward menu to forget saved spots."
    P.append(c)
    sz = ctx['found_sizes']
    P.append("Foundations and clearing\n\nEvery camp stands on a round foundation (small " + f"{sz[0]} m, medium {sz[1]} m, or large {sz[2]} m) in dirt, wood plank, flagstone, dressed stone, or Nordic carved stone. Swapping refunds the old materials and keeps your pieces standing.\n\nGrass, shrubs, flora, loose rocks and clutter across the entire camp and its perimeter are completely hidden while pitched and restored cleanly when you pack up. Move the campfire with the move key; its cooking spit and stone fire pit follow it.")
    P.append("Storage, crafting and sleeping\n\nStorage chests keep their contents across pack-ups, and camp crafting stations pull materials straight from camp storage. The Supplies Chest offers 'Store all supplies' (keeping favorited items).\n\nSleeping in a Hearthward bed grants:\nRough (Bedroll): no bonus.\nCommon (Bed): Rested, 8 hours.\nFine bed: Well Rested, 8 hours.\nNoble bed: Well Rested, 12 hours, plus full health, magicka and stamina.")
    t = ["Furniture tiers\n\nBeds, chairs, benches, tables and shelves come in four tiers (Rough, Common, Fine, Noble):"]
    for fam, labs in TIERS.items():
        t.append(f"{fam.capitalize()}: " + ', '.join(labs) + ".")
    t.append("Round table is Common. The Noble tier unlocks after you " + ctx['noble_did'] + ".")
    P.append('\n'.join(t))
    P.append("The Three Totems\n\nHearthward's progression is anchored by three camp totems, each with its own dedicated quest and 5 levels of unlocks:\n\n1. Hunting Totem (Hunter's Ledger) — wilderness hunting, Predator Vision, and your camp wolf pup.\n2. Runic Ward Totem (Runes of the Ward) — camp alchemy, garden planters, enchanting, and arcane ward bubbles.\n3. Wayfarer Totem (Road of the Wayfarer) — crafting progression unlocking travel, campcraft, storage, Missives, and wayshrines.\n\nActivate any totem at camp, or open the Hearthward menu (SKSE Menu Framework), to view its quest progress and all 5 levels.")
    P.append("1. Hunting Totem (Levels 1-5)\n\nStands at your camp and runs the Hunter's Ledger questline in order:\nLevel 1 (First Hunt): Camp hunting basics & Stag's Blessing at camp.\nLevel 2 (Orphans of the Pack): Befriend and raise the camp wolf pup. Build a Dog bed at the workbench so the pup rests cozily at camp. With A Dog's Life installed, once grown the wolf works just like an A Dog's Life companion (follow, stay, fetch, feed, play, and home packages).\nLevel 3 (Stalker's Cache): Hunter's Chest & Bow Rack.\nLevel 4 (Wilds Master): Predator's Boon & wilderness camp mastery.\nLevel 5 (Apex Hunter): Permanent Predator Vision (Night Eye fallback without the mod).")
    P.append("2. Runic Ward Totem (Levels 1-5)\n\nA carved runic stone ward crafted at the workbench (replacing the old Alchemy totem). Starts the quest Runes of the Ward and owns both alchemy and ward unlocks:\nLevel 1 (Awakened Stone): Build the Runic Ward Totem -> Camp Alchemy Lab, Ward Anchor, and Brew Mastery I (+200g potion value & bonus XP).\nLevel 2 (Herbalist's Circle): Brew 3 camp potions or harvest 3 camp plants -> Garden Planters (Small & Large) & Brew Mastery II (+300g).\nLevel 3 (Arcane Conduit): Reach 6 camp brews/enchants -> Arcane & Staff Enchanters and the Camp Ward Bubble (colors under Ward Colors: " + ', '.join(ctx['ward_colours']) + ").\nLevel 4 (Sanctum of Sigils): Reach 10 camp brews/enchants -> Lair Hearts & Brew Mastery III (+400g).\nLevel 5 (Archmage's Wardstone): Reach 15 camp brews/enchants -> Full Ward Mastery (+500g twin brew bonus & ward aura).")
    P.append("3. Wayfarer Totem (Levels 1-5)\n\nA carved Nordic lantern waystone crafted at the workbench. Starts the quest Road of the Wayfarer, advancing by crafting camp pieces, supplies, or gear:\nLevel 1 (Milestone Lit): Build the Wayfarer Totem -> Hitching Post (supports vanilla & tamed A Horse's Life horses) & Wayfarer Storage.\nLevel 2 (Tinker's Bench): Craft 4 items -> Camp Smithing & Tanning Stations (Anvil, Grindstone, Workbench, Smelter, Tanning Rack) & Route Planning Table.\nLevel 3 (Bounty & Road): Craft 9 items -> Camp Missives Board (soft support for Missives) & Camp Shrines/Lanterns (any Wintersun deity you actively follow also unlocks its camp shrine automatically, and pressing E on your Prayer mat kneels to pray).\nLevel 4 (Waystone Network): Craft 15 items -> Camp Wayshrine & Expanded Camp Halls/Walls.\nLevel 5 (Master Wayfarer): Craft 22 items -> Wayfarer's Stride (travel & camp utility capstone).")
    byk = {}
    for lab, k in ctx['gate_of'].items():
        byk.setdefault(k, []).append(lab)
    u = ["Unlockables\n\nSome camp recipes also unlock from Skyrim's world quests:"]
    for k, (pl, q, st, ed, did) in ctx['gates'].items():
        u.append(f"After you {did}: " + ', '.join(byk.get(k, [])) + ".")
    P.append('\n'.join(u))
    P.append("Camp well, Route table and Camp rank\n\nCamp well (Structures): refills waterskins and bottles with Tears of Kyne, draws a Jug of Water with CACO, or lets you drink.\n\nRoute planning table: with your horse nearby and 1 Horsefeed (cooked at any cooking pot), open the world map to fast travel even in Survival Mode.\n\nCamp rank rises as you earn points (I at 5, II at 15, III at 30, IV at 50, V at 80) from building new piece kinds (2 each), sleeping 6+ hours at camp (1/day), and finishing unlock quests (5 each).")
    out = []
    for p in P:
        assert len(p) <= PAGE_LIMIT + 420, (len(p), p[:40])
        out.append(p)
    return out


def book_text(ctx):
    return '\n[pagebreak]\n'.join(pages(ctx))
