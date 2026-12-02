#!/usr/bin/env python3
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
"""Write docs/plans/sites/<Site>.md from esp/sites_data.py (one design doc per site)."""
import json, os, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'esp'))
import sites_data as SD

IDS = json.load(open(R / 'esp' / 'sites_ids.json'))
PLACED = json.load(open(R / 'esp' / 'sites_placed.json'))
ROMAN = ['0', 'I', 'II', 'III', 'IV', 'V']
VERSION = {'Restoration': '0.10.0', 'Alteration': '0.11.0', 'Conjuration': '0.12.0', 'Dwemer': '0.13.0',
           'War': '0.14.0', 'Roost': '0.15.0', 'Caravan': '0.16.0'}
HOST = {'lair': 'lair (Lair.cpp; lesser power)', 'camp': 'camp bundle (Bundles.cpp; dropped kit)'}


def ref(ed):
    e = IDS.get(ed)
    if not e:
        return f'`{ed}`'
    return f"`{ed}` ({e['p'].replace('.esm', '').replace('.esp', '')} {e['id']:06X})"


def items(lst, gold=0):
    parts = [f"{n}x {ref(ed)}" for ed, n in lst]
    if gold:
        parts.append(f'{gold} gold')
    return ', '.join(parts) if parts else '-'


def fx(lst):
    return ', '.join(f"{l} ({a} {'+' if m >= 0 else ''}{m})" for l, a, m in lst)


def effect(u):
    e = u['effect']
    if not e:
        return 'decor'
    t = e[0]
    if t == 'prov':
        return f"provisions every {e[2]} day(s): {items(e[1])}"
    if t == 'upbuff':
        return f"rested effect slot {e[1]}: {fx(e[2])}"
    if t == 'station':
        arg = {v: k for k, v in SD.SKILL.items()}.get(e[2], e[2]) if e[1] == 'study' else e[2]
        return f"station `{e[1]}` ({arg})"
    return {'chest': 'site chest (packs up with the kit)', 'heal_followers': 'followers healed and cured on waking',
            'lover': "Lover's Comfort when your spouse is near"}[t]


def step(st):
    t = st[0]
    if t == 'offer':
        what = items(st[1], st[2])
    elif t == 'kill':
        what = f"kill {st[3]} ({st[1]} {ref(st[2])})"
    elif t == 'unique':
        what = f"unique foe `{st[1]}` at the end of a 3-marker trail"
    elif t == 'visit':
        what = f"enter {st[2]} of " + ', '.join(ref(x) for x in st[1])
    elif t == 'visitkw':
        what = f"enter {st[2]} distinct locations with {ref(st[1])}"
    elif t == 'activate':
        what = f"activate {st[2]} of " + ', '.join(f'`{x}`' for x in st[1])
    elif t in ('sleep', 'hits', 'trips', 'wait'):
        what = f"{t} x{st[1]}"
    elif t == 'build':
        what = f"build upgrade bit {st[1]}"
    elif t == 'cast':
        what = f"cast {st[2]} {st[1]} spells"
    return t, what, st[-2], st[-1]


def reward(r):
    t = r[0]
    if t == 'buff':
        return f"rested effect {r[3]} ({r[1]} +{r[2]})"
    if t == 'prov':
        return f"provisions every {r[2]} day(s): {items(r[1])}"
    if t == 'companion':
        return f"companion `{r[1]}`"
    if t == 'item':
        return f"{r[2]}x {ref(r[1])} once"
    if t == 'points':
        return f"+{r[1]} {''}points"


def doc(s):
    b = SD.BLOCK[s['key']]
    o = SD.OFF
    L = [f"# {s['title']}: Site Ledger design ({VERSION[s['key']]})", '',
         f"Host: {HOST[s['host']]}. Points: **{s['points']}**. Base sleep buff (rank 0): SPEL 0x{s['base_buff']:03X}"
         + (' (new: Wayfarer\'s Rest, the caravan had no sleep buff)' if s['key'] == 'Caravan' else '') + '.',
         f"Own FormIDs 0x{b:03X}-0x{b + 0x2F:03X} (ESL range, no compaction). Generated from `esp/sites_data.py`; do not edit by hand.", '',
         'Same model as the Hunter\'s Camp (0.8.0-0.9.x): a board that takes offerings and opens the ledger, ranks 0-V at '
         '10/35/80/150/260 points, upgrades paid with materials + gold at the needed rank, five journal quests with real stages, '
         'and 24-hour rested buffs that only apply while the base sleep buff from this site is active.', '',
         '## Tiers', '', '| Tier | Name | Rank title | Rank points |', '|---|---|---|---|']
    for i in range(6):
        L.append(f"| {ROMAN[i]} | {s['tiers'][i]} | {s['ranks'][i]} | {0 if i == 0 else SD.RANK_POINTS[i - 1]} |")
    L += ['', f"Tier plan images: `/workspace/hearthward-design/sites/{s['key']}/tier-0-plan.png` ... `tier-5-plan.png` and `tiers-sheet.png` "
          '(rendered by `tools/sites_layout.py`; grey = existing pieces, colour = rank needed). Positions are solved by '
          '`tools/sites_layout.py --solve` into `esp/sites_placed.json` (no overlap with existing pieces or each other; lair pieces '
          'stay on the floor or in the cleared yard ring, camp pieces inside the levelled disk).', '',
          '## Board', '',
          f"**{s['board']['name']}** (ACTI 0x{b + o['board']:03X}, model of {ref(s['board']['model_of']) if chr(92) not in s['board']['model_of'] else '`' + s['board']['model_of'] + '`'}, "
          f"verb \"{s['board']['verb']}\") at {tuple(PLACED[s['key'] + '/board/0'])}, always placed with the site. Menu (MessageBoxMenu, 5 buttons per page + More): "
          f"Offer / Ledger (quest status and hand-ins) / Build an upgrade / companion actions / Close.", '',
          '### Offerings', '', '| Item | Per | Points |', '|---|---|---|']
    for ed, per, pts in s['offer']:
        L.append(f"| {ref(ed)} | {per} | {pts} |")
    extra = []
    for k, ed, pts in s['kill_points']:
        extra.append(f"+{pts} per kill of an actor with {k} {ref(ed)}")
    if s.get('trip_points'):
        extra.append(f"+{s['trip_points']} per caravan trip")
    if extra:
        L += ['', 'Also: ' + '; '.join(extra) + '.']
    L += ['', 'Leftovers below a "per" count stay in your inventory. Quest trophies are worth +25.', '',
          '## Rank buffs (rested only, cumulative values)', '', '| Rank | SPEL | Effects |', '|---|---|---|']
    for i, rb in enumerate(s['rank_buffs']):
        L.append(f"| {ROMAN[i + 1]} | 0x{b + o['rank'] + i:03X} | {fx(rb)} |")
    L += ['', 'Hunter\'s Camp rank V for comparison: bows +20% damage, +20% draw, +40% sneak bow, Stamina regen +20%, Detect Animals 60 m.', '',
          '## Upgrades', '', '| Bit | Rank | Name | Cost | Effect | Pieces |', '|---|---|---|---|---|---|']
    for u in s['upgrades']:
        pcs = ', '.join(f"`{p['ed']}` @ {tuple(PLACED[s['key'] + '/' + u['name'] + '/' + str(i)])}" for i, p in enumerate(u['pieces'])) or '-'
        L.append(f"| {u['bit']} | {ROMAN[u['rank']]} | **{u['name']}**: {u['desc']} | {items(u['cost'], u['gold'])} | {effect(u)} | {pcs} |")
    L += ['', '## Quests', '']
    for qi, q in enumerate(s['quests']):
        L += [f"### Q{qi + 1}. {q['name']} (QUST 0x{b + o['quest'] + qi:03X}; unlocks at rank {ROMAN[q['start']]})", '',
              '| Stage | Step | Journal | Objective |', '|---|---|---|---|']
        for si, st in enumerate(q['steps']):
            t, what, log, obj = step(st)
            L.append(f"| {10 * (si + 1)} | {what} | {log} | {obj} |")
        L.append(f"| 100 | done | {q['done']} | - |")
        L += ['', 'Reward (SPEL 0x%03X while rested): ' % (b + o['reward'] + qi) + '; '.join(reward(r) for r in q['reward']) + '.', '']
    if s['uniques']:
        L += ['## Unique foes', '']
        for k, u in s['uniques'].items():
            t = s['trophies'][u['trophy']]
            L.append(f"- `{k}`: **{u['name']}**, base {ref(u['base'])} (levelled), scale {u['scale']}, Health x{u['hp']}. "
                     f"Trail: 3 markers (ACTI 0x{b + o['marker']:03X}) 150/50/50 m from the site, the foe 40 m past the last. "
                     f"Drops **{t['name']}** (MISC 0x{b + o['misc'] + u['trophy']:03X}, value {t['value']}).")
        L.append('')
    c = s['companion']
    L += ['## Companion', '',
          f"**{c['name']}** (base {ref(c['base'])}, renamed, levelled to you): appears after Q5 at {c.get('home')} in the site frame, "
          'calmed (player faction, aggression 0), stays at the site while it stands and is removed with it. Follow toggle from the board '
          'menu only with `bSiteCompanionsFollow=1` (default 0, like `bWolfFollow`).' + (' Heals you once per day when you sleep at the site.' if c.get('heals') else ''), '',
          '## Stations', '']
    for i, st in enumerate(s['stations']):
        L.append(f"- **{st['name']}** (ACTI 0x{b + o['station'] + i:03X}, model of {ref(st['model_of'])}, verb \"{st['verb']}\").")
    L += ['', '## Notes', '',
          '- Vanilla assets only; no new masters (Skyrim.esm). Dawnguard/HearthFires/Dragonborn forms are looked up at runtime by plugin + local ID.',
          '- No hotkeys, no player dialogue, no scripts: activators + message boxes + event sinks, journal mirrored on scriptless QUST records.',
          f"- Co-save: record `HWS1` (all sites), site index {[x['key'] for x in SD.SITES].index(s['key'])}.", '']
    return '\n'.join(L)


if __name__ == '__main__':
    out = R / 'docs' / 'plans' / 'sites'
    out.mkdir(parents=True, exist_ok=True)
    for s in SD.SITES:
        (out / f"{s['key']}.md").write_text(doc(s))
        print('wrote', out / f"{s['key']}.md")
