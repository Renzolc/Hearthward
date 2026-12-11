#!/usr/bin/env python3
"""Renzo-Elsa Wolfsong Appearance.esp: a private, optional ESL-flagged patch that gives Elsa Wolfsong (Hearthward - Quests.esp 0x800) the look
Renzo chose from his own installed mods. It holds ONE record, an override of her NPC_ that points at head parts from other mods and
defines nothing new, so it ships no assets and no one else's data. Its baked FaceGen (made for Renzo's load order) is kept with the
private mod folder, not with Hearthward. Masters, in this order (the FormIDs below depend on it):
  00 Skyrim.esm   01 Hearthward - Quests.esp   02 High Poly Head.esm   03 SGEyebrows.esp   04 KS Hairdo's.esp
Head parts: High Poly Head "FemaleHeadNord" 0x000A06, vanilla ice-blue eyes, SG Eyebrows "00SGFemaleBrows10" 0x000814, vanilla marks,
KS Hairdo's "Siren Forest" 0x01F3FF (its hairline comes with it; SMP Hair Auto's collider variant of the same part is picked up by the
load order). Load it after Hearthward - Quests.esp and before Renzo-Patch.esp.
usage: build_appearance_esp.py out.esp"""
import struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_quests_esp as Q
from build_esp import sub, z, record

MASTERS = ['Skyrim.esm', 'Hearthward - Quests.esp', 'High Poly Head.esm', 'SGEyebrows.esp', "KS Hairdo's.esp"]
PARTS = (0x02000A06, 0x00040228, 0x03000814, 0x000EC1B2, 0x0401F3FF)  # head, eyes, brows, marks, hair

def build():
    npc = Q.npc(head_parts=PARTS)  # the same record as in Hearthward - Quests.esp, head parts swapped
    hdr = record('TES4', 0, [sub('HEDR', struct.pack('<fiI', 1.70, 1, 0x900)), sub('CNAM', z('Renzo')),
                             sub('SNAM', z("Elsa Wolfsong's look (High Poly Head, SG Eyebrows, KS Hairdo's Siren Forest). Private.")) ] +
                 [sub('MAST', z(m)) + sub('DATA', b'\0' * 8) for m in MASTERS], flags=0x200)
    data = hdr + b'GRUP' + struct.pack('<I4siIHH', 24 + len(npc), b'NPC_', 0, 0, 0, 0) + npc
    return data

if __name__ == '__main__':
    Path(sys.argv[1]).write_bytes(build()); print('wrote', sys.argv[1])
