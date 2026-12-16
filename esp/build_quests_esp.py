#!/usr/bin/env python3
"""Hearthward - Quests.esp (0.52.0): Elsa Wolfsong, the Hunter's Apprentice, as an ESL-flagged light plugin (master Skyrim.esm only).

  0x800 NPC_ HW_ElsaWolfsong       0x801 VTYP HW_ElsaVoice        0x802 OTFT HW_ElsaOutfit      0x803 QUST HW_ElsaDialogue (start game enabled)
  0x804 GLOB HW_ElsaLine           0x805 DIAL HW_ElsaLesson (CUST; lines 1-4 picked by HW_ElsaLine, the DLL has her Say it)
  0x806 DIAL HW_ElsaHello (HELO)   0x807 DIAL HW_ElsaIdle (IDLE)  0x808 DIAL HW_ElsaAttack (ATCK) 0x809 DIAL HW_ElsaHit (HIT_)
  0x810...  INFOs cloned from the vanilla follower and marriage topics for Elsa; then her own INFOs (0x860...).

Follower and marriage use the vanilla framework. For each vanilla topic (esp/quests_vanilla.json) this plugin overrides the DIAL (same
FormID, same data) and adds one INFO child: a clone of the vanilla neutral-voice INFO (same conditions, same fragment-script VMAD, same
links) whose voice-type condition is replaced by "the speaker is Elsa Wolfsong" and whose response is her own written line
(esp/elsa_data.py). Because the vanilla fragments run, DialogueFollower, the Amulet of Mara reaction, courting, the Temple of Mara
wedding, spouse store income, cooking and moving house all work as they do for any vanilla spouse. No vanilla record is changed, and
other mods' INFOs under the same topics still merge (INFOs are children of the DIAL). Her own voice type (HW_ElsaVoice) is in no vanilla
voice list, so the vanilla INFOs never answer for her. Her access to the follower and marriage topics is only by faction: the DLL adds
her to PotentialFollowerFaction and PotentialMarriageFaction (rank Ally) once The Hunter's Apprentice is complete; the vanilla INFOs
require the Amulet of Mara worn for the courting reaction, exactly as vanilla.

0.53.12 the camp wolf as a real follower (once Orphans of the Pack is done):
  0x900 RACE HW_CampWolfRace      a copy of vanilla WolfRace with Allow PC Dialogue on and Can't Open Doors off (vanilla DogCompanionRace
                                  is the same kind of talkable copy of DogRace); the DLL adds it to every wolf armor addon at load, so it
                                  looks as your wolf meshes do
  0x901 NPC_ HW_CampWolfCompanion the grown camp wolf once it is your companion (HW_CampWolf, Hearthward.esp 0xC4F, with this race:
                                  essential, unaggressive, never flees); the pup stays HW_CampWolf (not talkable, fed by activating it)
  0x902 QUST HW_CampWolfDialogue (start game enabled)   0x903 DLBR HW_CampWolfNameBranch (top level)
  0x904 DIAL HW_CampWolfName      "I'm going to give you a name." (the DLL opens the naming window)   0x905 DIAL HW_CampWolfHello (HELO)
  0x910...  the wolf's INFOs: recruit / refused (DialogueFavorGenericFollowBranchTopic; no fragment: the DLL calls
            DialogueFollowerScript.SetAnimal), then clones of the vanilla DogCompanionRace INFOs (dismiss, trade, follow, wait, favor; same
            fragments, so DismissAnimal and the rest run as for a vanilla dog) whose race condition becomes "the speaker is
            HW_CampWolfCompanion", then naming and the hellos. A wolf has no voice: each line plays a vanilla wolf sound (TRDT sound).

Voice files: Sound/Voice/Hearthward - Quests.esp/HW_ElsaVoice/<stem>_<FormID>_1.fuz (tools/elsa_voice_jobs.py lists every line).
usage: build_quests_esp.py out.esp [--jobs jobs.json]"""
import json, struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_esp as B
from build_esp import sub, z, record, grup, OWN
import elsa_data as D

HERE = Path(__file__).resolve().parent
PLUGIN = 'Hearthward - Quests.esp'
NPC, VTYP_, OTFT_, QUST_, GLOB_, LESSON, HELLO, IDLE, ATTACK, HIT = 0x800, 0x801, 0x802, 0x803, 0x804, 0x805, 0x806, 0x807, 0x808, 0x809
ELSA = OWN | NPC
FLST_VOICE = (0x0CCD78, 0x0D23AC)  # VoicesMarriageNeutral, VoicesFollowerNeutral
F_CURRENT_FOLLOWER, F_POTENTIAL_FOLLOWER = 0x05C84E, 0x05C84D
AV_WAITING = 95
# 0.53.12 the camp wolf companion
W_RACE, W_NPC, W_QUST, W_BRANCH, W_NAME, W_HELLO = 0x900, 0x901, 0x902, 0x903, 0x904, 0x905
W_INFO_RECRUIT, W_INFO_REFUSE, W_INFO_CLONE, W_INFO_NAME, W_INFO_HELLO = 0x910, 0x911, 0x912, 0x917, 0x918
WOLF = OWN | W_NPC
WOLF_RACE_VANILLA, DOG_COMPANION_RACE, CR_DOG_VOICE = 0x01320A, 0x0F1AC4, 0x01F180
F_PLAYER_ANIMAL_COUNT = 0x05C84A  # GLOB PlayerAnimalCount
SND_BARK, SND_BREATHE = 0x10F685, 0x0E6532  # NPCWolfBark, NPCWolfBreathe (vanilla SNDR)
# vanilla DogCompanionRace INFO -> the wolf's line (emotion, value, sound); FormIDs 0x912.. in this order
WOLF_CLONES = [
    ('05C827', "(The wolf whines softly, then lopes off toward camp.)", 4, 25, SND_BREATHE),          # dismiss
    ('02CCC5', "(The wolf sits still while you look through what it carries.)", 0, 50, SND_BREATHE),  # trade
    ('02CD25', "(The wolf's ears prick up and it bounds after you.)", 5, 50, SND_BARK),               # follow (after waiting)
    ('05C83C', "(The wolf sits down and watches you, waiting.)", 0, 50, SND_BREATHE),                 # wait here
    ('02708F', "(The wolf watches you closely, waiting for your command.)", 0, 50, SND_BREATHE),      # I need you to do something
]
WOLF_RECRUIT = ("(The wolf springs up and pads to your side, tail high.)", 5, 60, SND_BARK)
WOLF_REFUSE = ("(The wolf looks at your other animal companion and settles back down.)", 0, 40, SND_BREATHE)
WOLF_NAME = ("(The wolf tilts its head, listening.)", 0, 50, SND_BREATHE)
WOLF_HELLO = [  # following and waiting / following / not following
    ("(The wolf stays where you left it, ears up.)", 0, 50, SND_BREATHE),
    ("(The wolf nudges your hand, ready to go.)", 5, 50, SND_BREATHE),
    ("(The wolf lifts its head, and its tail thumps the ground.)", 5, 50, SND_BREATHE),
]

def stem(q, t):  # the voice file stem rule (validated on every vanilla voice file)
    if len(q) + len(t) > 25:
        q = q[:10]; t = t[:25 - len(q)]
    return f'{q}_{t}'

def cond(fn, p1, op, val, or_next=False):
    return sub('CTDA', struct.pack('<B3sfHHIIIIi', (op << 5) | (1 if or_next else 0), b'\0\0\0', float(val), fn, 0, p1, 0, 0, 0, -1))

def is_elsa():
    return cond(72, ELSA, 0, 1)  # GetIsID

def trdt(emo, val, resp=1):
    return sub('TRDT', struct.pack('<IIIB3sIB3s', emo, val, 0, resp, b'\0\0\0', 0, 1, b'\0\0\0'))

def info(fid, text, emo, val, conds, flags=0):
    return record('INFO', OWN | fid, [sub('ENAM', struct.pack('<HH', flags, 0)), sub('CNAM', b'\0'), trdt(emo, val), sub('NAM1', z(text)),
                                       sub('NAM2', b'\0'), sub('NAM3', b'\0')] + conds)

def dial(fid, edid, subtype, data, n_info, full=None):
    s = [sub('EDID', z(edid))] + ([sub('FULL', z(full))] if full else []) + [sub('PNAM', struct.pack('<f', 100.0)), sub('QNAM', struct.pack('<I', OWN | QUST_)),
         sub('DATA', data), sub('SNAM', subtype.encode()), sub('TIFC', struct.pack('<I', n_info))]
    return record('DIAL', OWN | fid, s)

def wolf_trdt(emo, val, snd):  # no voice file: a vanilla wolf sound plays for the line; no emotion animation (a creature)
    return sub('TRDT', struct.pack('<IIIB3sIB3s', emo, val, 0, 1, b'\0\0\0', snd, 0, b'\0\0\0'))

def wolf_info(fid, line, conds, flags=0):
    text, emo, val, snd = line
    return record('INFO', OWN | fid, [sub('ENAM', struct.pack('<HH', flags, 0)), sub('CNAM', b'\0'), wolf_trdt(emo, val, snd), sub('NAM1', z(text)),
                                       sub('NAM2', b'\0'), sub('NAM3', b'\0')] + conds)

def wolf_race():
    """HW_CampWolfRace: vanilla WolfRace (esp/wolfrace_vanilla.json, Skyrim.esm as shipped) with our EDID/FULL, no DESC text, Allow PC
    Dialogue (0x200000) on and Can't Open Doors (0x100000) off, exactly the two flags that tell DogCompanionRace from DogRace."""
    src = json.loads((HERE / 'wolfrace_vanilla.json').read_text())['subs']
    out = []
    for t, h in src:
        d = bytes.fromhex(h)
        if t == 'EDID': d = z('HW_CampWolfRace')
        elif t == 'FULL': d = z('Wolf')
        elif t == 'DESC': d = b'\0'
        elif t == 'DATA':
            b = bytearray(d); fl = struct.unpack_from('<I', b, 32)[0]
            struct.pack_into('<I', b, 32, (fl | 0x200000) & ~0x100000); d = bytes(b)
        out.append(sub(t, d))
    return record('RACE', OWN | W_RACE, out)

def wolf_npc():
    """HW_CampWolfCompanion: Hearthward.esp's HW_CampWolf (esp/build_esp.py camp_wolf_subs) on HW_CampWolfRace, plus CurrentFollowerFaction
    (rank -1, as vanilla followers) and PotentialFollowerFaction."""
    out, last_snam = [], -1
    for t, h in B.camp_wolf_subs():
        if t == 'RNAM': h = struct.pack('<I', OWN | W_RACE).hex()
        out.append((t, h))
        if t == 'SNAM': last_snam = len(out)
    out[last_snam:last_snam] = [('SNAM', struct.pack('<IB3x', F_CURRENT_FOLLOWER, 0xFF).hex()), ('SNAM', struct.pack('<IB3x', F_POTENTIAL_FOLLOWER, 0).hex())]
    rec = B.npc_copy(W_NPC, 'HW_CampWolfCompanion', 'Camp Wolf', out, 1.0, 0x02 | 0x10 | 0x20, 2, 0)
    return rec

def npc(head_parts=(0x040228, 0x0E4DA1, 0x0EAA75, 0x0EC1B2)):
    """head_parts: eyes, brows, hair, marks; FormIDs as numbered in the plugin that holds the record."""
    skin = (0.80, 0.76, 0.70); lips = (0.82, 0.52, 0.50); cheeks = (0.88, 0.64, 0.56)
    col = lambda c: bytes(int(round(x * 255)) for x in c) + b'\0'
    nam9 = [-0.25, 0.15, 0.3, -0.6, -0.2, 0.3, 0.45, 0.1, 0.0, 0.05, 0.0, -0.1, 0.0, 0.25, -0.35, -0.35, 0.0, 0.1, 0.0]
    s = [sub('EDID', z('HW_ElsaWolfsong')), sub('OBND', struct.pack('<6h', -22, -14, 0, 22, 14, 128)),
         sub('ACBS', struct.pack('<IhhHHHHhHhH', 0x8B1, 0, 0, 1000, 6, 30, 100, 40, 0, 0, 0)),  # female, auto-calc, unique, level mult, protected
         sub('SNAM', struct.pack('<IBBBB', F_CURRENT_FOLLOWER, 0xFF, 0, 0, 0)),
         sub('VTCK', struct.pack('<I', OWN | VTYP_)), sub('RNAM', struct.pack('<I', 0x013746)),
         sub('COCT', struct.pack('<I', 3)), sub('CNTO', struct.pack('<II', 0x013985, 1)), sub('CNTO', struct.pack('<II', 0x01397D, 50)),
         sub('CNTO', struct.pack('<II', 0x01397E, 1)),
         sub('AIDT', bytes.fromhex('0103320303010000000000000000000000000000')), sub('PKID', struct.pack('<I', 0x0956B8)),
         sub('CNAM', struct.pack('<I', 0x013181)), sub('FULL', z('Elsa Wolfsong')), sub('DATA', b''),
         sub('DNAM', bytes.fromhex('1b19321b140f1f0f0f230f140f0f0f0f0f0f000000000000000000000000000000000000640032004b0000000000000001000100')),
         ] + [sub('PNAM', struct.pack('<I', h)) for h in head_parts] + [sub('HCLF', struct.pack('<I', 0x0A042E)), sub('ZNAM', struct.pack('<I', 0x03BE1D)),
         sub('NAM5', b'\xff\x00'), sub('NAM6', struct.pack('<f', 1.0)), sub('NAM7', struct.pack('<f', 20.0)), sub('NAM8', struct.pack('<I', 1)),
         sub('DOFT', struct.pack('<I', OWN | OTFT_)), sub('QNAM', struct.pack('<fff', *skin)),
         sub('NAM9', struct.pack('<19f', *nam9)), sub('NAMA', struct.pack('<IIII', 2, 0xFFFFFFFF, 4, 9))]
    for idx, c, pct in ((0x18, skin, 100), (0x1F, lips, 40), (0x1C, cheeks, 28)):
        s += [sub('TINI', struct.pack('<H', idx)), sub('TINC', col(c)), sub('TINV', struct.pack('<I', pct)), sub('TIAS', struct.pack('<H', 0))]
    return record('NPC_', ELSA, s)

def build(jobs_out=None):
    jobs, nxt = [], [0x810]
    def voice(q, t, fid, text, emo, val, n=1):
        jobs.append(dict(voice='elsa', mod='Hearthward - Quests', plugin=PLUGIN, vt='HW_ElsaVoice', stem=stem(q, t), fid='%08x' % fid, n=n, text=text,
                         emo=emo, emov=val, why='Elsa Wolfsong'))
    # --- vanilla topics: overridden DIAL + Elsa's INFO clone
    van = json.loads((HERE / 'quests_vanilla.json').read_text())
    lines = dict(D.FOLLOW); lines.update(D.MARRIAGE)
    used = set()
    dials = []
    wolf_tmpl = {did: {i['fid']: i for i in e['infos']} for did, e in json.loads((HERE / 'quests_vanilla_wolf.json').read_text()).items()}
    wolf_used = set()
    for did, e in sorted(van.items(), key=lambda kv: int(kv[0], 16)):
        recs = []
        for fid_hex, tmpl in ((i['fid'], i) for i in e['infos']):
            if tmpl['has_resp'] and fid_hex not in lines:
                raise SystemExit(f'no Elsa line for vanilla INFO {fid_hex}')
            used.add(fid_hex)
            fid = nxt[0]; nxt[0] += 1
            subs = []
            ci = -1
            for t, h in tmpl['subs']:
                d = bytes.fromhex(h)
                if t == 'CTDA':
                    ci += 1
                    if ci == tmpl['voice_idx']:  # the vanilla voice-type condition becomes "the speaker is Elsa" (same AND/OR flag byte)
                        d = struct.pack('<B3sfHHIIIIi', d[0], b'\0\0\0', 1.0, 72, 0, ELSA, 0, 0, 0, -1)
                elif t == 'TRDT':  # her emotion, no pre-set sound file
                    d = struct.pack('<II', lines[fid_hex][1], lines[fid_hex][2]) + d[8:16] + b'\0\0\0\0' + d[20:]
                subs.append(sub(t, d))
                if t == 'TRDT':
                    subs.append(sub('NAM1', z(lines[fid_hex][0])))
            recs.append(record('INFO', OWN | fid, subs))
            if tmpl['has_resp']:
                voice(e['quest'], e['edid'], fid, lines[fid_hex][0], lines[fid_hex][1], lines[fid_hex][2])
        # 0.53.12 the camp wolf's INFOs under the same vanilla topic
        if did == '0B0EE6':  # "Follow me. I need your help.": recruit (the DLL calls SetAnimal), or refused while another animal follows
            base = [cond(72, WOLF, 0, 1), cond(71, F_CURRENT_FOLLOWER, 0, 0)]
            recs.append(wolf_info(W_INFO_RECRUIT, WOLF_RECRUIT, base + [cond(74, F_PLAYER_ANIMAL_COUNT, 0, 0)]))
            recs.append(wolf_info(W_INFO_REFUSE, WOLF_REFUSE, base + [cond(74, F_PLAYER_ANIMAL_COUNT, 1, 0)]))
        for k, (vfid, text, emo, val, snd) in enumerate(WOLF_CLONES):
            if vfid not in wolf_tmpl.get(did, {}):
                continue
            tmpl = wolf_tmpl[did][vfid]
            subs, ci = [], -1
            for t, h in tmpl['subs']:
                d = bytes.fromhex(h)
                if t == 'CTDA':
                    ci += 1
                    if ci == tmpl['voice_idx']:  # GetIsRace DogCompanionRace / GetIsVoiceType CrDogVoice -> the speaker is the camp wolf
                        d = struct.pack('<B3sfHHIIIIi', d[0], b'\0\0\0', 1.0, 72, 0, WOLF, 0, 0, 0, -1)
                elif t == 'TRDT':
                    subs.append(wolf_trdt(emo, val, snd)); subs.append(sub('NAM1', z(text)))
                    continue
                subs.append(sub(t, d))
            recs.append(record('INFO', OWN | (W_INFO_CLONE + k), subs))
            wolf_used.add(vfid)
        dials.append((int(did, 16), record('DIAL', int(did, 16), [sub(t, bytes.fromhex(h)) for t, h in e['dial']]), recs))
    unused = set(lines) - used
    assert not unused, f'Elsa lines for INFOs that are not cloned: {sorted(unused)}'
    assert wolf_used == {c[0] for c in WOLF_CLONES}, f'wolf clones missing: {sorted({c[0] for c in WOLF_CLONES} - wolf_used)}'
    # --- her own topics
    nxt[0] = 0x840
    own = []
    cf = lambda v: cond(71, F_CURRENT_FOLLOWER, 0, v)  # GetInFaction CurrentFollowerFaction == v
    def add(topic_fid, qstem, edid, subtype, data, rows, conds_fn):
        recs = []
        for k, (text, emo, val) in enumerate(rows):
            fid = nxt[0]; nxt[0] += 1
            recs.append(info(fid, text, emo, val, [is_elsa()] + conds_fn(k), flags=2 if subtype in ('IDLE', 'ATCK', 'HIT_') else 0))
            voice('HW_ElsaDialogue', edid, fid, text, emo, val)
        own.append((OWN | topic_fid, dial(topic_fid, edid, subtype, data, len(recs)), recs))
    add(HELLO, 'HW_ElsaDialogue', 'HW_ElsaHello', 'HELO', bytes.fromhex('00074900'), D.HELLO,
        lambda k: [[cond(14, AV_WAITING, 0, 1), cf(1)], [cf(1)], [cf(0)]][k])
    add(IDLE, 'HW_ElsaDialogue', 'HW_ElsaIdle', 'IDLE', bytes.fromhex('00075800'), D.IDLE, lambda k: [cf(1)])
    add(ATTACK, 'HW_ElsaDialogue', 'HW_ElsaAttack', 'ATCK', bytes.fromhex('00031400'), D.ATTACK, lambda k: [])
    add(HIT, 'HW_ElsaDialogue', 'HW_ElsaHit', 'HIT_', bytes.fromhex('00031700'), D.HIT, lambda k: [])
    add(LESSON, 'HW_ElsaDialogue', 'HW_ElsaLesson', 'CUST', bytes.fromhex('00000000'), [D.LESSON[i] for i in (1, 2, 3, 4)],
        lambda k: [cond(74, OWN | GLOB_, 0, k + 1)])
    # --- 0.53.12 the wolf's own topics (quest HW_CampWolfDialogue)
    wq = OWN | W_QUST
    name_dial = record('DIAL', OWN | W_NAME, [sub('EDID', z('HW_CampWolfName')), sub('FULL', z("I'm going to give you a name.")), sub('PNAM', struct.pack('<f', 100.0)),
                       sub('BNAM', struct.pack('<I', OWN | W_BRANCH)), sub('QNAM', struct.pack('<I', wq)), sub('DATA', b'\0\0\0\0'), sub('SNAM', b'CUST'),
                       sub('TIFC', struct.pack('<I', 1))])
    name_info = wolf_info(W_INFO_NAME, WOLF_NAME, [cond(72, WOLF, 0, 1)], flags=0x0001)  # goodbye: the dialogue closes, the naming window opens
    hello_dial = record('DIAL', OWN | W_HELLO, [sub('EDID', z('HW_CampWolfHello')), sub('PNAM', struct.pack('<f', 100.0)), sub('QNAM', struct.pack('<I', wq)),
                        sub('DATA', bytes.fromhex('00074900')), sub('SNAM', b'HELO'), sub('TIFC', struct.pack('<I', len(WOLF_HELLO)))])
    hconds = [[cond(14, AV_WAITING, 0, 1), cf(1)], [cf(1)], [cf(0)]]
    hello_infos = [wolf_info(W_INFO_HELLO + k, line, [cond(72, WOLF, 0, 1)] + hconds[k]) for k, line in enumerate(WOLF_HELLO)]
    own.append((OWN | W_NAME, name_dial, [name_info]))
    own.append((OWN | W_HELLO, hello_dial, hello_infos))
    branch = record('DLBR', OWN | W_BRANCH, [sub('EDID', z('HW_CampWolfNameBranch')), sub('QNAM', struct.pack('<I', wq)), sub('TNAM', struct.pack('<I', 0)),
                    sub('DNAM', struct.pack('<I', 1)), sub('SNAM', struct.pack('<I', OWN | W_NAME))])
    wquest = record('QUST', wq, [sub('EDID', z('HW_CampWolfDialogue')), sub('DNAM', struct.pack('<HBBII', 0x0011, 100, 0xFF, 0, 0)), sub('NEXT', b''),
                                 sub('ANAM', struct.pack('<I', 0))])
    # --- non-dialogue records
    vtyp = record('VTYP', OWN | VTYP_, [sub('EDID', z('HW_ElsaVoice')), sub('DNAM', b'\x02')])  # female, no default dialogue
    otft = record('OTFT', OWN | OTFT_, [sub('EDID', z('HW_ElsaOutfit')), sub('INAM', b''.join(struct.pack('<I', f) for f in (0x10594B, 0x013910, 0x013912)))])
    qst = record('QUST', OWN | QUST_, [sub('EDID', z('HW_ElsaDialogue')), sub('DNAM', struct.pack('<HBBII', 0x0011, 100, 0xFF, 0, 0)), sub('NEXT', b''),
                                       sub('ANAM', struct.pack('<I', 0))])
    glob = B.glob(GLOB_, 'HW_ElsaLine')
    # DIAL top group: each DIAL followed by its INFO group (type 7, label = the DIAL's FormID)
    dgroup = []
    for fid, drec, irecs in sorted(dials + own, key=lambda x: (x[0] >> 24, x[0] & 0xFFFFFF)):
        dgroup += [drec, grup(fid, irecs, 7)]
    n_rec = 1 + 1 + 1 + 1 + 1 + sum(1 + len(i) for _, _, i in dials + own) + 4  # + RACE, wolf NPC_, wolf QUST, DLBR
    groups = [grup('GLOB', [glob]), grup('RACE', [wolf_race()]), grup('NPC_', [npc(), wolf_npc()]), grup('VTYP', [vtyp]), grup('OTFT', [otft]),
              grup('QUST', [qst, wquest]), grup('DLBR', [branch]), grup('DIAL', dgroup)]
    hdr = record('TES4', 0, [sub('HEDR', struct.pack('<fiI', 1.70, n_rec, 0x900)), sub('CNAM', z('Renzo')),
                             sub('SNAM', z("Hearthward: Elsa Wolfsong, the Hunter's Apprentice (follower and wife), and the camp wolf as a follower you can name.")), sub('MAST', z('Skyrim.esm')),
                             sub('DATA', b'\0' * 8)], flags=0x200)
    data = hdr + b''.join(groups)
    B.esl_range_check(data)
    return data, jobs

if __name__ == '__main__':
    out = sys.argv[1]
    data, jobs = build()
    Path(out).write_bytes(data)
    if '--jobs' in sys.argv:
        Path(sys.argv[sys.argv.index('--jobs') + 1]).write_text(json.dumps(jobs, indent=1))
    print(f'wrote {out} ({len(data)} bytes, {len(jobs)} voiced lines)')
