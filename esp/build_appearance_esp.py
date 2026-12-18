#!/usr/bin/env python3
"""Retired. Up to 0.53.14 this built Renzo-Elsa Wolfsong Appearance.esp, a private optional patch that gave Elsa Wolfsong
(Hearthward - Quests.esp 0x800) a look from other mods (High Poly Head, SG Eyebrows, KS Hairdo's). Since 0.53.15 Elsa's look is part of
Hearthward itself: she is a Breton with the Chae-Eun High Poly Female Preset face, built by esp/build_quests_esp.py with her own head
parts (0x8D0-0x8D8) and her baked FaceGen, and Hearthward - Quests.esp still has Skyrim.esm as its only master. A separate appearance
patch must not be loaded any more: it would override her NPC record and bring back the old look.
usage: build_appearance_esp.py out.esp"""
import sys

if __name__ == '__main__':
    sys.exit("build_appearance_esp.py is retired: Elsa's look is built into Hearthward - Quests.esp (esp/build_quests_esp.py).")
