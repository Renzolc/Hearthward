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
# Also Common tier: Round table. Not tiered: Jarl's chair, Long hall table, Chest of drawers, Crate.
EXTRA_COMMON = ['Round table']
# tier -> (vanilla ability the bed gives (editor ID, Skyrim.esm id), game hours, extra); None: nothing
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
    P.append("Hearthward: A Camper's Guide\n\nEverything your camp can do, in a few pages.\n\nThe first Camp Kit in your pack teaches the lesser power Set up Camp (Magic menu, Powers); a Camp Kit is crafted at any tanning rack. Cast it outdoors, or in a cave, mine, ruin or fort (never in a town, inn or home), to pitch a camp: a campfire, a builder workbench and a dirt pad under both. Only a fight, or an enemy close by that knows you are there, stops you. Cast it at your camp again and it asks whether to break camp.\n\nWith Campfire installed, the campfire is laid cold: use it to light it with Campfire's own fire lighting (your tinder and fuel). Without Campfire it is laid cold too: cast Set up Camp at the camp, or use a Supplies Chest, to light it for 1 Firewood (from camp storage first, then your pack).")
    P.append("The Builder Workbench\n\nWalk up to the workbench and use it. Its crafting list is your camp: every piece is a recipe. A piece you craft goes into your hands; set it down where you like, or press / and it stands at its own spot.\n\nTake down entries in the same list give the materials back. 'Take down: (everything)' clears every piece you built; the fire, bench and foundation stay.")
    names = [n for _, n in ctx['folder_names'] if n not in ("Take down",)]
    P.append("Bench categories\n\n" + ', '.join(names) + ".\n\nThe Guide category holds this book, free, if you ever lose it. Ward Colors changes the color of your ward bubble, free, once one stands. Take down lists one entry per spot group.")
    c = "Placing and moving pieces\n\n" + '\n'.join(f"{k}: {v}." for k, v in CONTROLS) + "\n\nThe keys listed here are the defaults. Rebind any of them in the Hearthward menu (SKSE Menu Framework): Camp and Building, Hotkeys. Click a key, press the new one; it works at once."
    P.append(c)
    sz = ctx['found_sizes']
    P.append("Foundations\n\nEvery camp stands on a round foundation. It starts on a small dirt pad, free. Under Foundations you can lay another, one at a time: dirt, wood plank, flagstone, dressed stone or Nordic carved stone, each small (" + f"{sz[0]} m), medium ({sz[1]} m) or large ({sz[2]} m) across. Better materials and bigger sizes need a higher camp rank and cost more.\n\nA foundation is fixed and cannot be moved. Swapping it gives the old one's materials back; your pieces stay standing on it. Its floor is your material, with steps up at the front.\n\nPlants, rocks and clutter never stop a camp: they are hidden until you pack up. Buildings, doors, big boulders, cliffs and people do; then it tries a spot nearby, or names what is in the way.\n\nMove the campfire like any piece: pick it up with the move key and set it down. The cooking spit and fire pit follow it, and it stays there through pack-up.")
    ward = "Ward and colors\n\nA ward bubble holds hostiles at the edge of your camp. It has no sizes: it always covers your foundation, and grows or shrinks when you swap the foundation. Its color is chosen under Ward Colors at the bench: " + ', '.join(ctx['ward_colours']) + "."
    P.append(ward)
    P.append("Storage and crafting\n\nA storage chest at your camp or lair keeps its things when you pack up, take the chest down or summon again: they wait for the next chest you build there. Crafting at your camp or lair (forge, tanning rack, cooking, the Builder Workbench) uses the materials in its storage as if they were in your pack.\n\nThe Supplies Chest (Camp basics) asks before it opens: Store all supplies puts every crafting material, ingredient and food you carry into it, and your favorites stay with you. The Ward bubble and the Ward totem are always listed at the bench; while your camp rank is too low they say which rank they need, and crafting one gives the materials back.\n\nThe wood chopping block sends what you chop to storage. The stone fire pit (camp rank I) rings your campfire with stone.")
    t = ["Furniture tiers\n\nBeds, chairs, benches, tables and shelves come in four tiers, listed under Furniture: Rough, Common, Fine and Noble. Higher tiers cost more."]
    for fam, labs in TIERS.items():
        t.append(f"{fam.capitalize()}: " + ', '.join(labs) + ".")
    t.append("Round table is Common. The Noble tier is made only after you " + ctx['noble_did'] + ".")
    P.append('\n'.join(t))
    P.append("Sleeping\n\nSleep in any Hearthward bed and wake rested. The bed's tier decides:\nRough (Bedroll): no bonus.\nCommon (Bed): Rested, 8 hours.\nFine bed: Well Rested, 8 hours.\nNoble bed: Well Rested for 12 hours, and you wake with health, magicka and stamina full.\n\nSleeping again at camp refreshes the timer. Only Hearthward beds at your camp or base give these.")
    P.append("Take down and layouts\n\nWhere you set a piece down is remembered for your camp. Crafting that piece again puts it back there, and so does pitching camp somewhere new. 'Reset camp layout' (Hearthward menu, Camp and Building) forgets every saved place. Taking pieces down keeps your layout.")
    # unlockables: what a recipe waits for
    byk = {}
    for lab, k in ctx['gate_of'].items():
        byk.setdefault(k, []).append(lab)
    u = ["Unlockables\n\nSome pieces stay hidden at the workbench until you have done something. A message tells you when one opens."]
    for k, (pl, q, st, ed, did) in ctx['gates'].items():
        u.append(f"After you {did}: " + ', '.join(byk.get(k, [])) + ".")
    P.append('\n'.join(u))
    P.append("Predator Vision (night sight)\n\nPredator Vision is the final reward of the Hunter's Path: mount every tier's trophy on the Hunter's Totem. The moment the totem stands complete you have it for good; nothing needs to be crafted or placed, and packing up your camp never takes it back. (The old Cat's Eye totem is no longer crafted: one built in an older save is taken down with its materials refunded, and you keep its power.)\n\nWith the Predator Vision mod it grants exactly what the mod's own cheats give, Night Vision and Predator Vision, and you use the mod's own keys and settings. Without the mod you get plain night vision only: the Night Eye power in your Powers menu. A cheat you ticked yourself in the mod's menu is never touched.\n\nWith Predator Vision - Sense Dead too, resting at a Hunter's Camp with the Stag's Blessing gives Predator Vision, and with it Sense Dead, while the rest lasts.")
    # 0.38.0 the Alchemy totem and the garden planters (src/Garden.inl, same numbers as the INI defaults)
    P.append("Alchemy totem and planters\n\nAlchemy totem (Crafting Stations, camp rank II): while it stands, each potion and poison you brew at this camp's alchemy lab gains 200-500 gold in value, and you earn as much more Alchemy experience. It boosts 5 brews, then rests for 30 minutes of real time (the time left shows when you brew); brews while it rests are ordinary. Brews from anywhere else, and those you already carry, stay as they were. Packing up keeps it; taking it down withdraws it.\n\nGarden planter (rank I, one plot) and Large garden planter (rank II, three plots), also under Crafting Stations: activate one to plant a crop or ingredient from your pack. 12 in-game hours later a plot is ready; activate the planter to harvest 3, and it grows again. The clock runs even while the camp is packed up, and what is planted stays in its spot. Empty the planter, or take it down, for what you planted back.")
    P.append("Route planning table\n\nRoute planning table (Crafting Stations, camp rank II: 6 firewood, 2 leather strips, 1 iron ingot). With your own horse nearby (about 100 m), activate the table to plan a route: the world map opens and you can fast travel from it, even in Survival Mode. Your horse travels with you and the hours on the road pass as usual.\n\nA trip costs one Horsefeed, however far you ride. Cook Horsefeed at any cooking pot: 3 carrots, 2 apples, 2 green apples, 2 cabbages, 3 potatoes, 3 leeks, 2 gourds or 3 tomatoes make one; 2 wheat, a carrot and an apple make two. With no Horsefeed the table will not plan a trip. As you ride out you break camp: the bundle is back in your pack and the ground is as you found it. Your horse then rests 24 game hours before the next trip. In Survival Mode the road tires you; without it you are Road-Weary for a few hours. Close the map without travelling and nothing is spent.")
    # 0.41.0 the camp well (src/CampWell.cpp)
    P.append("Camp well\n\nCamp well (Structures, no rank needed: 6 firewood, 2 iron ingots, 1 bucket). It stands out on the left of the camp, packs up with it and comes back when you pitch.\n\nWith Tears of Kyne, activate it to draw water: it is one of that mod's wells, so it refills a waterskin, fills your empty bottles and lets you drink your fill, exactly as the mod's own well buckets do (Tears of Kyne needs its water need on, as in Survival Mode). Use it again for the next waterskin.\n\nWithout Tears of Kyne you draw a Jug of Water if CACO is installed; with neither mod you only drink.")
    P.append("Camp rank and points\n\nYour camp ranks up as it earns points: rank I at 5, II at 15, III at 30, IV at 50, V at 80. A higher rank opens more at the Builder Workbench. Rank is never lost.\n\nPoints come from:\nBuilding a kind of piece for the first time: 2 each.\nSleeping at camp 6 hours or more: 1 a day.\nFinishing a quest that opens a piece: 5.\n\nThe basics cost almost nothing and need no rank: bedroll, lean-to, chest, hitching post, cooking pot and tanning rack.\n\nThe hitching post hitches your horse: activate it and your last-ridden horse waits there until you mount it.\n\nThe Hunter's Totem stands by every camp, outside the foundation like the hitching post and the well. Use it to take on the Hunter's Ledger quests one at a time, in order; each finished quest mounts its trophy as a new tier and raises your Hunter rank.")
    out = []
    for p in P:
        assert len(p) <= PAGE_LIMIT + 380, (len(p), p[:40])
        out.append(p)
    return out


def book_text(ctx):
    return '\n[pagebreak]\n'.join(pages(ctx))
