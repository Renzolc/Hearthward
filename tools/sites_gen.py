# Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
# Copyright (C) 2026 Renzo
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
#
# SPDX-License-Identifier: GPL-3.0-or-later
"""Write src/SiteDefs.inl (C++ tables of the Site Ledgers) from esp/sites_data.py, esp/sites_ids.json and
esp/sites_placed.json. Only the sites in sites_data.ENABLED are emitted. Run: python3 tools/sites_gen.py"""
import json
import math
import sys
from pathlib import Path

R = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(R / 'esp'))
import sites_data as SD  # noqa: E402
import sites_records as SR  # noqa: E402

IDS = json.loads((R / 'esp' / 'sites_ids.json').read_text())
PLACED = json.loads((R / 'esp' / 'sites_placed.json').read_text())
HOSTS = {'War': 1, 'Roost': 2, 'Caravan': 3, 'Arcane': 5}  # Bundles kinds (5: the 0.20.0 Arcane Camp)
STORAGE = {'lair': 0, 'chest': 1, 'trunk': 2}


def floor_z(key, x, y):
    if key != 'Restoration':
        return 0.0
    r = math.hypot(x, y)
    return 18.0 if r < 150 else 0.0 if r < 385 else -32.0 if r < 440 else -64.0


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


BOARDS = {SD.site(k)['board']['edid']: SD.BLOCK[k] + SD.OFF['board'] for k in SD.BLOCK}


def form(ed):
    if ed is None:
        return '{}'
    if ed in BOARDS:
        return f'{{ "Renzo-Hearthward.esp", 0x{BOARDS[ed]:03X} }}'
    d = IDS[ed]
    return f'{{ {cstr(d["p"])}, 0x{d["id"]:06X} }}'


def fl(v):
    return f'{float(v):.2f}f'


class W:
    def __init__(self):
        self.lines = []
        self.n = 0

    def arr(self, typ, items):
        if not items:
            return '{}'
        self.n += 1
        name = f'k{typ}{self.n}'
        self.lines.append(f'inline constexpr {typ} {name}[] = {{\n' + ',\n'.join('    ' + i for i in items) + '\n};')
        return f'std::span<const {typ}>{{ {name} }}'


def piece(s, p, key):
    x, y = PLACED.get(key, (p['x'], p['y']))
    z = p['z'] if p['z'] is not None else (0.0 if p['yard'] else floor_z(s['key'], x, y))
    return f'{{ {form(p["ed"])}, {fl(x)}, {fl(y)}, {fl(z)}, {fl(p["yaw"])}, {fl(p["s"])}, {"true" if p["yard"] else "false"} }}'


def counts(w, lst):
    return w.arr('Count', [f'{{ {form(e)}, {n} }}' for e, n in lst])


def site(w, s):
    key = s['key']
    b = SD.BLOCK[key]
    o = SD.OFF
    slots = SR.slot_entries(s)
    upgrades = []
    for u in s['upgrades']:
        e = u['effect'] or ('none',)
        eff, slot, mags, prov, days, station, arg, sidx = 'kNone', -1, '{}', '{}', 0, 'kNone', 0, -1
        if e[0] == 'prov':
            eff, prov, days = 'kProv', counts(w, e[1]), e[2]
        elif e[0] == 'upbuff':
            eff, slot = 'kUpbuff', e[1]
            m = {(l, a): v for l, a, v in e[2]}
            mags = w.arr('float', [fl(m.get(k, 0)) for k in slots[slot]])
        elif e[0] == 'station':
            eff, station, arg = 'kStation', 'k' + e[1].capitalize(), e[2]
            eds = [p['ed'] for p in u['pieces']]
            sidx = next(i for i, st in enumerate(s['stations']) if st['edid'] in eds)
        elif e[0] == 'chest':
            eff = 'kChest'
        elif e[0] == 'heal_followers':
            eff = 'kHealFollowers'
        elif e[0] == 'lover':
            eff = 'kLover'
        pieces = w.arr('Piece', [piece(s, p, f"{key}/{u['name']}/{i}") for i, p in enumerate(u['pieces'])])
        upgrades.append(f'{{ {cstr(u["name"])}, {cstr(u["desc"])}, {u["rank"]}, {u["gold"]}, {counts(w, u["cost"])}, Eff::{eff}, {slot}, {mags}, '
                        f'{prov}, {days}, StationT::{station}, {arg}, {sidx}, {pieces} }}')
    quests = []
    ukeys = list(s['uniques'])
    for qi, q in enumerate(s['quests'] + [SD.FOLLOWUP[key]]):  # 0.18.0: the follow-up entry is the sixth
        steps = []
        for st in q['steps']:
            t = st[0]
            n, gold, items, forms, f1, fac, arg = 0, 0, '{}', '{}', '{}', 'false', 0
            if t == 'offer':
                items, gold = counts(w, st[1]), st[2]
            elif t == 'kill':
                fac, f1, n = ('true' if st[1] == 'fac' else 'false'), form(st[2]), st[3]
            elif t == 'unique':
                arg = ukeys.index(st[1])
            elif t in ('visit', 'activate'):
                forms, n = w.arr('Form', [form(e) for e in st[1]]), st[2]
            elif t == 'visitkw':
                f1, n = form(st[1]), st[2]
            elif t in ('sleep', 'hits', 'trips', 'wait'):
                n = st[1]
            elif t == 'build':
                arg = st[1]
            elif t == 'cast':
                arg, n = SD.SKILL[st[1]], st[2]
            tn = {'visitkw': 'VisitKw'}.get(t, t.capitalize())
            steps.append(f'{{ StepT::k{tn}, {n}, {gold}, {items}, {forms}, {f1}, {fac}, {arg}, {cstr(st[-1])} }}')
        rewards = []
        for r in q['reward']:
            if r[0] == 'buff':
                rewards.append(f'{{ RewT::kBuff, {{}}, {r[2]}, {{}}, 0, {cstr(r[3])} }}')
            elif r[0] == 'prov':
                rewards.append(f'{{ RewT::kProv, {{}}, 0, {counts(w, r[1])}, {r[2]}, "" }}')
            elif r[0] == 'companion':
                rewards.append('{ RewT::kCompanion, {}, 0, {}, 0, "" }')
            elif r[0] == 'item':
                rewards.append(f'{{ RewT::kItem, {form(r[1])}, {r[2]}, {{}}, 0, "" }}')
            elif r[0] == 'points':
                rewards.append(f'{{ RewT::kPoints, {{}}, {r[1]}, {{}}, 0, "" }}')
        has_buff = qi < 5 and any(r[0] == 'buff' for r in q['reward'])
        npc = q.get('npc')
        quests.append(f'{{ {cstr(q["name"])}, {q["start"]}, {form(npc[0]) if npc else "{}"}, {cstr(npc[1]) if npc else "nullptr"}, '
                      f'{w.arr("Step", steps)}, {cstr(q["done"])}, {w.arr("Reward", rewards)}, 0x{(b + o["reward"] + qi) if has_buff else 0:03X} }}')
    uniques = [f'{{ {form(u["base"])}, {cstr(u["name"])}, {fl(u["scale"])}, {fl(u["hp"])}, {{ "Renzo-Hearthward.esp", 0x{b + o["misc"] + u["trophy"]:03X} }} }}'
               for u in s['uniques'].values()]
    offers = [f'{{ {form(e)}, {n}, {p} }}' for e, n, p in s['offer']]
    kills = [f'{{ {form(e)}, {"true" if t == "fac" else "false"}, {p} }}' for t, e, p in s['kill_points']]
    c = s['companion']
    bd = s['board']
    board_piece = piece(s, bd['at'], f'{key}/board/0')
    host = 0 if s['host'] == 'lair' else HOSTS[key]
    upspell = ', '.join(f'0x{b + o["upbuff"] + i:03X}' if i in slots else '0' for i in range(3))
    tiers = ', '.join(cstr(t) for t in s['tiers'])
    ranks = ', '.join(cstr(t) for t in s['ranks'])
    stations = ', '.join(cstr(st['name']) for st in s['stations'])
    return (f'    {{ {cstr(key)}, {cstr(s["title"])}, {cstr(s["short"])}, {cstr(s["points"])}, {host}, 0x{s["base_buff"]:03X}, {STORAGE[s["storage"]]},\n'
            f'      0x{b:03X}, {board_piece}, {{ {tiers} }}, {{ {ranks} }},\n'
            f'      {w.arr("Offer", offers)}, {w.arr("KillPts", kills)}, {{ {upspell} }},\n'
            f'      {w.arr("Upgrade", upgrades)},\n      {w.arr("QuestDef", quests)},\n      {w.arr("Unique", uniques)},\n'
            f'      {{ {form(c["base"])}, {cstr(c["name"])}, {fl(c["home"][0])}, {fl(c["home"][1])}, {fl(floor_z(key, *c["home"]))}, {"true" if c.get("heals") else "false"} }},\n'
            f'      {{ {stations} }}, {len(s["stations"])},\n'
            f'      {"true" if key in SD.BOUNTY_SITES else "false"}, {fl(SD.NIGHT_BOOST.get(key, 1.0))}, {cosmetic(s, "banner")}, {cosmetic(s, "rug")},\n'
            f'      {batch2(w, s)},\n'
            f'      {bench(s)} }}')


def bench(s):
    """0.19.0: the camp builder workbench slot (tools/cosmetic_place.py key <Site>/bench/0); lairs: none (own builder)."""
    key = s['key']
    if key not in SD.BENCH_AT:
        return '{ {}, 0.0f, 0.0f, 0.0f, 0.0f, 1.00f, false }, false'
    x, y, mul = PLACED[f'{key}/bench/0']
    return f'{{ {{ "Renzo-Hearthward.esp", 0x{SD.INST_BLOCK["bench_furn"]:03X} }}, {fl(x)}, {fl(y)}, 0.0f, {fl(SD.BENCH_AT[key]["yaw"])}, {fl(mul)}, false }}, true'


def cosmetic(s, slot):
    """0.17.0: a cosmetic slot (piece without a base) and its scale multiplier, from tools/cosmetic_place.py."""
    key = s['key']
    p = SD.COSMETIC[key][slot]
    x, y, mul = PLACED[f'{key}/cosmetic-{slot}/0']
    z = p['z'] if p['z'] is not None else (0.0 if p['yard'] else floor_z(key, x, y))
    return f'{{ {{}}, {fl(x)}, {fl(y)}, {fl(z)}, {fl(p["yaw"])}, 1.00f, {"true" if p["yard"] else "false"} }}, {fl(mul)}'


def batch2(w, s):
    """0.18.0: raids, companion lines, the follow-up QUST id, trophy slots, dreams."""
    key = s['key']
    label, raiders, line = SD.RAIDS[key]
    lines = SD.COMPANION_LINES[key]
    spans = []
    for k in ('day', 'night', 'low', 'raid', 'high'):
        w.n += 1
        name = f'kLine{w.n}'
        w.lines.append(f'inline constexpr const char* const {name}[] = {{ ' + ', '.join(cstr(t) for t in lines[k]) + ' };')
        spans.append(f'std::span<const char* const>{{ {name} }}')
    spans = ', '.join(spans)
    fq = SD.PF_BLOCK['followup_quest'] + SD.ENABLED.index(key)
    slots, muls = [], []
    tx, ty, tyaw = SD.TROPHY_AT[key]
    for n in range(SD.TROPHY_SLOTS):
        x, y, mul = PLACED[f'{key}/trophy/{n}']
        z = 0.0 if s['host'] != 'lair' else floor_z(key, x, y)
        slots.append(f'{{ {{}}, {fl(x)}, {fl(y)}, {fl(z)}, {fl(tyaw)}, 1.00f, false }}')
        muls.append(fl(mul))
    dreams = w.arr('Dream', [f'{{ {cstr(t)}, {dict([(None, 0), ("cache", 1), ("herbs", 2)])[k]} }}' for t, k in SD.DREAMS[key]])
    return (f'{cstr(label)}, {w.arr("Form", [form(e) for e in raiders])}, {cstr(line)},\n'
            f'      {{ {spans} }}, 0x{fq:03X},\n'
            f'      {{ {", ".join(slots)} }}, {{ {", ".join(muls)} }},\n'
            f'      {dreams}, {form(SD.DREAM_CACHE[key])}')


def decor_tables():
    """0.26.0 the building bench: three decor pieces per site and the cross-path elements and slots (ENABLED order)."""
    db = SD.DECOR_BLOCK

    def slot_z(key, p, x, y):
        return p['z'] if p['z'] is not None else (0.0 if p['yard'] else floor_z(key, x, y))
    rows, slots = [], []
    for key in SD.ENABLED:
        cells = []
        for n, (ed, label, sc, p, cost) in enumerate(SD.DECOR[key]):
            x, y, mul = PLACED[f'{key}/decor/{n}']
            cells.append(f'{{ {form(ed)}, {cstr(label)}, {{ {form(ed)}, {fl(x)}, {fl(y)}, {fl(slot_z(key, p, x, y))}, {fl(p["yaw"])}, {fl(sc * mul)}, {"true" if p["yard"] else "false"} }}, {SD.DECOR_RANKS[n]} }}')
        rows.append('{ ' + ', '.join(cells) + ' }')
        cs = []
        for n, p in enumerate(SD.CROSS_AT[key][:SD.CROSS_SLOTS]):
            x, y, mul = PLACED[f'{key}/cross/{n}']
            cs.append(f'{{ {{}}, {fl(x)}, {fl(y)}, {fl(slot_z(key, p, x, y))}, {fl(p["yaw"])}, {fl(mul)}, {"true" if p["yard"] else "false"} }}')
        slots.append('{ ' + ', '.join(cs) + ' }')
    cross = [f'{{ {form(ed)}, {cstr(label)}, {fl(sc)} }}' for ed, label, sc in (SD.CROSS[k] for k in SD.ENABLED)]
    return ('\n// 0.26.0 the building bench (tools/cosmetic_place.py keys <Site>/decor/<n>, <Site>/cross/<n>; slot scale = the multiplier)\n'
            f'inline constexpr std::int32_t kDecorN = 3, kCrossSlots = {SD.CROSS_SLOTS}, kCrossRank = {SD.CROSS_RANK};\n'
            f'inline constexpr std::uint32_t kDecorToken = 0x{db["token"]:03X}, kCrossToken = 0x{db["cross_token"]:03X}, kGlobCrossOk = 0x{db["cross_ok"]:03X}, '
            f'kGlobDecorBuilt = 0x{db["decor_built"]:03X}, kGlobCrossFree = 0x{db["cross_free"]:03X};\n'
            'inline constexpr DecorDef kDecor[][3] = {\n    ' + ',\n    '.join(rows) + '\n};\n'
            'inline constexpr CrossDef kCross[] = {\n    ' + ',\n    '.join(cross) + '\n};\n'
            f'inline constexpr Piece kCrossSlot[][{SD.CROSS_SLOTS}] = {{\n    ' + ',\n    '.join(slots) + '\n};\n')


def main():
    errs = SD.check()
    assert not errs, errs
    w = W()
    sites = [site(w, SD.site(k)) for k in SD.ENABLED]
    hdr = (R / 'esp' / 'sites_data.py').read_text().split('"""')[0].replace('# ', '// ').replace('#\n', '//\n')
    out = hdr + '// Generated by tools/sites_gen.py from esp/sites_data.py. Do not edit.\n#pragma once\n\nnamespace HW::Sites::Data\n{\n'
    rows = [f'{{ {a}, {form(f)}, {nf}, {form(t)}, {nt}, {SD.TRANSMUTE_CAP[a]} }}' for a, lst in sorted(SD.TRANSMUTE.items()) for f, nf, t, nt in lst]
    out += '\n'.join(w.lines) + '\n\ninline constexpr TransmuteRow kTransmute[] = {\n    ' + ',\n    '.join(rows) + '\n};\n'
    out += '\ninline constexpr BountyKw kBountyKw[] = {\n    ' + ',\n    '.join(f'{{ {form(e)}, {cstr(l)}, {"true" if f else "false"} }}' for e, l, f in SD.BOUNTY_KW) + '\n};\n'
    out += '\ninline constexpr Style kBanners[] = {\n    ' + ',\n    '.join(f'{{ {form(e)}, {cstr(l)}, {fl(sc)} }}' for e, l, sc in SD.BANNERS) + '\n};\n'
    out += '\ninline constexpr Style kRugs[] = {\n    ' + ',\n    '.join(f'{{ {form(e)}, {cstr(l)}, {fl(sc)} }}' for e, l, sc in SD.RUGS) + '\n};\n'
    out += '\ninline constexpr DomeColour kDomeColours[] = {\n    ' + ',\n    '.join(f'{{ {cstr(l)}, {fl(r)}, {fl(g)}, {fl(b)} }}' for l, r, g, b in SD.DOME_COLOURS) + '\n};\n'
    out += f'\ninline constexpr Form kFirewood{{ {form(SD.UPKEEP_FIREWOOD[0])[2:-2]} }};\ninline constexpr std::int32_t kFirewoodN = {SD.UPKEEP_FIREWOOD[1]};\n'
    kinds = [f'{{ {cstr(k)}, {form(e) if e else "{}"}, {form(st)}, {fl(sc)}, {cstr(lbl)} }}' for k, m, e, st, sc, lbl in SD.TROPHY_KINDS]
    out += '\ninline constexpr TrophyKind kTrophyKinds[] = {\n    ' + ',\n    '.join(kinds) + '\n};\n'
    out += '\ninline constexpr Form kDreamHerbs[] = {\n    ' + ',\n    '.join(form(e) for e in SD.DREAM_HERBS) + '\n};\n'
    out += (f'\ninline constexpr std::uint32_t kTrophySpell = 0x{SD.PF_BLOCK["trophy_spell"]:03X};\ninline constexpr std::int32_t kTrophySlots = {SD.TROPHY_SLOTS};\n'
            f'inline constexpr float kTrophyPer = {fl(SD.TROPHY_BONUS[1])};\ninline constexpr std::int32_t kRaidCooldown = {SD.RAID_COOLDOWN};\n'
            f'inline constexpr std::int32_t kRaidPts = {SD.RAID_REWARD[0]}, kRaidPtsRank = {SD.RAID_REWARD[1]};\n'
            f'inline constexpr float kDreamChance = {fl(SD.DREAM_CHANCE)};\ninline constexpr std::int32_t kDreamDays = {SD.DREAM_DAYS};\n')
    sb = SD.SEASON_BLOCK  # 0.18.1 #5 seasons, #11 site recipes
    out += (f'\ninline constexpr std::uint32_t kSeasonSpell = 0x{sb["spell"]:03X};  // + season - 1 (1 winter .. 4 autumn)\n'
            f'inline constexpr const char* const kSeasonNames[] = {{ "None", ' + ', '.join(cstr(n) for n, l, e, x in SD.SEASONS) + ' };\n'
            f'inline constexpr std::int32_t kSeasonMonths[] = {{ ' + ', '.join(str(m) for m in SD.SEASON_MONTHS) + ' };\n'
            f'inline constexpr float kSeasonWarmthMul = {fl(SD.SEASON_WARMTH_MUL)};\ninline constexpr std::int32_t kSeasonSummerYield = {SD.SEASON_SUMMER_YIELD};\n'
            f'inline constexpr std::uint32_t kSiteHereGlob = 0x{sb["site_here"]:03X};\ninline constexpr std::int32_t kRecipeHunter = {SD.RECIPE_HUNTER}, kRecipeRank = {SD.RECIPE_RANK};\n'
            f'inline constexpr const char* const kRecipeNames[] = {{ ' + ', '.join(cstr(r[2]) for r in SD.RECIPES) + ' };\n'
            f'inline constexpr const char* const kRecipeSites[] = {{ ' + ', '.join(cstr(r[0]) for r in SD.RECIPES) + ' };\n')
    ib = SD.INST_BLOCK  # 0.19.0 lair specialization core
    out += (f'\ninline constexpr std::uint32_t kGlobBenchSite = 0x{ib["bench_site"]:03X}, kGlobBenchRank = 0x{ib["bench_rank"]:03X}, kGlobBenchBuilt = 0x{ib["bench_built"]:03X};\n'
            f'inline constexpr std::uint32_t kGlobFreeSlots = 0x{ib["free_slots"]:03X}, kGlobHasNeutral = 0x{ib["has_neutral"]:03X};\n'
            f'inline constexpr std::int32_t kStyles = {len(SD.CAMP_TYPES)};  // camp styles (0 Hunter .. 3 Caravan, 4 Arcane)\n'
            f'inline constexpr std::uint32_t kGlobUnlocked[] = {{ ' + ', '.join(f'0x{SD.unlocked_id(n):03X}' for n in range(len(SD.CAMP_TYPES))) + ' };\n'
            f'inline constexpr std::uint32_t kGlobOwns[] = {{ ' + ', '.join(f'0x{SD.owns_id(n):03X}' for n in range(len(SD.CAMP_TYPES))) + ' };\n'
            f'inline constexpr std::uint32_t kUnlockQuest[] = {{ ' + ', '.join(f'0x{SD.unlock_quest_id(n):03X}' for n in range(len(SD.CAMP_TYPES))) + ' };\n'
            f'inline constexpr std::uint32_t kUpToken = 0x{ib["up_token"]:03X}, kDedToken = 0x{ib["ded_token"]:03X};\n'
            f'inline constexpr std::uint32_t kGlobAttuned = 0x{ib["attuned"]:03X}, kAttuneQuest = 0x{ib["attune_quest"]:03X}, kGlobFreeLairs = 0x{ib["free_lairs"]:03X}, kGlobBenchLair = 0x{ib["bench_lair"]:03X};\n'
            f'inline constexpr std::uint32_t kHeartToken = 0x{ib["heart_token"]:03X};\n'
            f'inline constexpr std::int32_t kHeartRank = {SD.HEART_RANK}, kFirstWardCasts = {SD.FIRST_WARD_CASTS};\n'
            f'inline constexpr const char* const kAttuneLairs[] = {{ ' + ', '.join(cstr(a[0]) for a in SD.ATTUNE) + ' };\n'
            f'inline constexpr const char* const kAttuneNames[] = {{ ' + ', '.join(cstr(a[2]) for a in SD.ATTUNE) + ' };\n'
            f'inline constexpr const char* const kHeartNames[] = {{ ' + ', '.join(cstr(h[1]) for h in SD.HEARTS) + ' };\n'
            f'inline constexpr std::int32_t kBenchNeutral = {SD.BENCH_NEUTRAL};\n'
            f'inline constexpr const char* const kUnlockNames[] = {{ ' + ', '.join(cstr(q[2]) for q in SD.UNLOCK_QUESTS) + ' };\n'
            f'inline constexpr std::int32_t kSlotRenown[] = {{ ' + ', '.join(str(r) for r, a, l in SD.SLOTS) + ' };\n'
            f'inline constexpr std::int32_t kSlotSites[] = {{ ' + ', '.join(str(a) for r, a, l in SD.SLOTS) + ' };\n'
            f'inline constexpr std::int32_t kSlotLairs[] = {{ ' + ', '.join(str(l) for r, a, l in SD.SLOTS) + ' };\n')
    out += '\ninline constexpr SiteDef kSites[] = {\n' + ',\n'.join(sites) + '\n};\n'
    out += decor_tables() + '}\n'
    (R / 'src' / 'SiteDefs.inl').write_text(out)
    print(f'wrote src/SiteDefs.inl ({len(sites)} sites, {w.n} tables)')


if __name__ == '__main__':
    main()
