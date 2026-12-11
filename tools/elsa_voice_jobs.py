#!/usr/bin/env python3
"""Lists every voiced line of Hearthward - Quests.esp as voice jobs (plugin, voice type, file stem, FormID, text, emotion), the file names
the game looks up under Sound/Voice/Hearthward - Quests.esp/HW_ElsaVoice/. The audio itself was generated with ElevenLabs (voice "Malin",
eleven_multilingual_v2, stability 0.4, style 0.35), converted to xWMA, given lip sync and packed as .fuz; this script holds no key.
usage: tools/elsa_voice_jobs.py [jobs.json]"""
import json, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'esp'))
import build_quests_esp as Q

data, jobs = Q.build()
out = sys.argv[1] if len(sys.argv) > 1 else '-'
text = json.dumps(jobs, indent=1)
if out == '-':
    print(text)
else:
    Path(out).write_text(text); print(f'{len(jobs)} lines -> {out}')
