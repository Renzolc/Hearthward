# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Hunter's Totem HD: atlas layouts and shared dimensions (game units; front is -y, z = 0 the ground)."""
import math
R = 20.0
FOOT_R, FOOT_H = 32.0, 8.0
STUMP_TOP = 70.0
TIER_H = 52.0
COLLAR_H, COLLAR_W = 9.0, 2.5
CAP_H, CAP_W = 4.0, 4.0
QUESTS = ['Orphans', 'Beast', 'WhiteStag', 'SabreCat', 'Apprentice']
TOTEMS = ['Flame', 'Shield', 'Flask', 'Anvil', 'Cairn', 'Raven']
STONE_RX, STONE_RY = 64.0, 38.0
STONE_ANG = [66.0, 108.0, 146.0, 214.0, 252.0, 294.0]
STONE_H = [50.0, 42.0, 56.0, 48.0, 40.0, 52.0]
POLE_COL_TOP = 104.0

T = 'textures\\Renzo\\Hearthward\\Totem\\'
TEX_POLE = (T + 'TotemPole.dds', T + 'TotemPole_n.dds')
TEX_TROPHY = (T + 'TotemTrophies.dds', T + 'TotemTrophies_n.dds')
TEX_STONE = (T + 'TotemStone.dds', T + 'TotemStone_n.dds')

def top_of(k):
    return STUMP_TOP + TIER_H * k

# ---- pole atlas, 4096 x 4096: six sections, two per row, each 2032 wide plus 8 texels of wrapped padding each side ----
POLE_S = 4096
SEC_W = 2032
PX = SEC_W / (2 * math.pi * R)
def _h(hu): return int(round(hu * PX))
SECTIONS = ['Stump'] + QUESTS
SEC_HU = {'Stump': STUMP_TOP - FOOT_H, **{q: TIER_H for q in QUESTS}}
_r0 = 8; _r1 = _r0 + _h(SEC_HU['Stump']) + 16; _r2 = _r1 + _h(TIER_H) + 16
SEC_ORIGIN = {'Stump': (0, _r0), 'Orphans': (2048, _r0), 'Beast': (0, _r1), 'WhiteStag': (2048, _r1), 'SabreCat': (0, _r2), 'Apprentice': (2048, _r2)}
_r3 = _r2 + _h(TIER_H) + 24
POLE_REG = {'ENDGRAIN': (0, _r3, 1344, _r3 + 1344), 'CAPSIDE': (1360, _r3, 4088, _r3 + 160), 'DRAGON': (1360, _r3 + 176, 4088, 4088)}

# ---- trophy atlas, 4096 x 4096 (pixel rects x0, y0, x1, y1) ----
TROPHY_S = 4096
TROPHY_REG = {
    'PELT': (0, 0, 1536, 2048), 'FURTILE': (1536, 0, 2560, 1024), 'SMOOTH': (1536, 1024, 2048, 1536), 'LEATHER': (2048, 1024, 2560, 1536),
    'IRON': (1536, 1536, 2560, 2048), 'BONE': (2560, 0, 4096, 1536), 'ANTLER': (2560, 1536, 4096, 2048),
    'ROUNDSHIELD': (0, 2048, 1536, 3584), 'HEATER': (1536, 2048, 2816, 3584), 'WOODTILE': (2816, 2048, 4096, 3072),
}
for _i in range(6):
    TROPHY_REG['TABLET%d' % _i] = (2816 + (_i % 3) * 426, 3072 + (_i // 3) * 512, 2816 + (_i % 3) * 426 + 426, 3072 + (_i // 3) * 512 + 512)

# ---- stone atlas, 2048 x 2048 ----
STONE_S = 2048
STONE_REG = {**{'FACE%d' % i: (i * 340, 0, i * 340 + 340, 1100) for i in range(6)},
             'SIDE': (0, 1110, 256, 2040), 'TOP': (256, 1110, 768, 1366), 'FOOT': (768, 1110, 2048, 1366), 'FOOTTOP': (768, 1376, 1300, 1908)}

def uvrect(reg, S):
    x0, y0, x1, y1 = reg
    return (x0 / S, y0 / S, x1 / S, y1 / S)

# pelt: the hide's size in units (mapped onto PELT)
PELT_W, PELT_H = 25.0, 34.0
HEATER_W, HEATER_H = 30.0, 36.0
SHIELD_R = 14.5
