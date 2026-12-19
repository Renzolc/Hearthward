#!/usr/bin/env python3
"""Hearthward - Quests.esp (0.52.0 / 0.53.15): Elsa Wolfsong, the Hunter's Apprentice, as an ESL-flagged light plugin (master Skyrim.esm only).

  0x800 NPC_ HW_ElsaWolfsong       0x801 VTYP HW_ElsaVoice        0x802 OTFT HW_ElsaOutfit      0x803 QUST HW_ElsaDialogue (start game enabled)
  0x804 GLOB HW_ElsaLine           0x805 DIAL HW_ElsaLesson (CUST; lines 1-4 picked by HW_ElsaLine, the DLL has her Say it)
  0x806 DIAL HW_ElsaHello (HELO)   0x807 DIAL HW_ElsaIdle (IDLE)  0x808 DIAL HW_ElsaAttack (ATCK) 0x809 DIAL HW_ElsaHit (HIT_)
  0x810..0x837  INFOs cloned from the vanilla follower and marriage topics for Elsa.
  0x840..0x855  Elsa's original own INFOs (Hello, Idle, Attack, Hit, Lesson).
  0x860..0x86B  0.53.15 Elsa's own follower/talk/goodbye branches & topics (bypasses DialogueFavorGeneric's VoicesFollowerAll quest filter):
                0x860 DLBR / 0x861 DIAL HW_ElsaRecruit ("Follow me. I need your help."; DLL calls DialogueFollowerScript.SetFollower)
                0x862 DLBR / 0x863 DIAL HW_ElsaCampTrade ("Let's check your gear. I have some things to trade."; DLL opens inventory)
                0x864 DLBR / 0x865 DIAL HW_ElsaTalk ("Let's talk for a moment.") -> TCLT to 0x866..0x86A (Past, Camp, Wolf, Wilds, Mood)
                0x86B DIAL HW_ElsaGoodbye (GBYE)
  0x890..0x8C1  0.53.15 Elsa's expanded INFOs (50 new voiced lines).

Follower and marriage use the vanilla framework. For each vanilla topic (esp/quests_vanilla.json) this plugin overrides the DIAL (same
FormID, same data) and adds one INFO child: a clone of the vanilla neutral-voice INFO (same conditions, same fragment-script VMAD, same
links) whose voice-type condition is replaced by "the speaker is Elsa Wolfsong" and whose response is her own written line
(esp/elsa_data.py). Because DialogueFavorGeneric (0x05A6DC) has a quest-level GetIsVoiceType(VoicesFollowerAll) filter that excludes
HW_ElsaVoice, Elsa's recruit topic (HW_ElsaRecruit) sits under HW_ElsaDialogue and the DLL calls DialogueFollowerScript.SetFollower so
all vanilla DialogueFollower topics (Dismiss, Trade, Wait, Follow, Favor) and marriage work cleanly.

0.53.12 / 0.53.15 the camp wolf as a real follower (once Orphans of the Pack is done):
  0x900 RACE HW_CampWolfRace      a copy of vanilla WolfRace with Allow PC Dialogue on and Can't Open Doors off (vanilla DogCompanionRace
                                  is the same kind of copy of DogRace); the DLL adds it to every wolf armor addon at load, so it
                                  looks as your wolf meshes do
  0x901 NPC_ HW_CampWolfCompanion the grown camp wolf once it is your companion (HW_CampWolf, Hearthward.esp 0xC4F, with this race:
                                  essential, unaggressive, never flees); the pup stays HW_CampWolf (not talkable, fed by activating it)
  0x902 QUST HW_CampWolfDialogue (start game enabled)   0x903 DLBR HW_CampWolfNameBranch (top level)
  0x904 DIAL HW_CampWolfName      "I'm going to give you a name." (gated on HW_CampWolfNamed == 0; DLL opens the naming window)
  0x905 DIAL HW_CampWolfHello (HELO)   0x906 GLOB HW_CampWolfNamed (0 unnamed, 1 named; synced by the DLL)
  0x910...  the wolf's INFOs.

Voice files: Sound/Voice/Hearthward - Quests.esp/HW_ElsaVoice/<stem>_<FormID>_1.fuz (tools/elsa_voice_jobs.py lists every line).
SEQ file: SEQ/Hearthward - Quests.seq (both Start Game Enabled quests: HW_ElsaDialogue and HW_CampWolfDialogue).
usage: build_quests_esp.py out.esp [--jobs jobs.json] [--seq out.seq]"""
import json, struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_esp as B
from build_esp import sub, z, record, grup, OWN
import elsa_data as D

HERE = Path(__file__).resolve().parent
PLUGIN = 'Hearthward - Quests.esp'
NPC, VTYP_, OTFT_, QUST_, GLOB_, LESSON, HELLO, IDLE, ATTACK, HIT = 0x800, 0x801, 0x802, 0x803, 0x804, 0x805, 0x806, 0x807, 0x808, 0x809
# 0.53.15 Elsa's own follower, camp trade, talk/lore and goodbye topics
E_BR_RECRUIT, E_RECRUIT = 0x860, 0x861
E_BR_TRADE, E_TRADE = 0x862, 0x863
E_BR_TALK, E_TALK = 0x864, 0x865
E_TALK_PAST, E_TALK_CAMP, E_TALK_WOLF, E_TALK_WILDS, E_TALK_MOOD = 0x866, 0x867, 0x868, 0x869, 0x86A
E_GOODBYE = 0x86B
ELSA = OWN | NPC
FLST_VOICE = (0x0CCD78, 0x0D23AC)  # VoicesMarriageNeutral, VoicesFollowerNeutral
F_CURRENT_FOLLOWER, F_POTENTIAL_FOLLOWER = 0x05C84E, 0x05C84D
F_PLAYER_FOLLOWER_COUNT = 0x0BCC98  # GLOB PlayerFollowerCount
AV_WAITING = 95
# 0.53.12 / 0.53.15 the camp wolf companion
W_RACE, W_NPC, W_QUST, W_BRANCH, W_NAME, W_HELLO, W_NAMED_GLOB = 0x900, 0x901, 0x902, 0x903, 0x904, 0x905, 0x906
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

def info(fid, text, emo, val, conds, flags=0, tclt=()):
    subs = [sub('ENAM', struct.pack('<HH', flags, 0)), sub('CNAM', b'\0')]
    for t in tclt:
        subs.append(sub('TCLT', struct.pack('<I', OWN | t)))
    subs += [trdt(emo, val), sub('NAM1', z(text)), sub('NAM2', b'\0'), sub('NAM3', b'\0')] + conds
    return record('INFO', OWN | fid, subs)

def dial(fid, edid, subtype, data, n_info, full=None, branch=None):
    s = [sub('EDID', z(edid))] + ([sub('FULL', z(full))] if full else []) + [sub('PNAM', struct.pack('<f', 100.0))]
    if branch is not None:
        s.append(sub('BNAM', struct.pack('<I', OWN | branch)))
    s += [sub('QNAM', struct.pack('<I', OWN | QUST_)), sub('DATA', data), sub('SNAM', subtype.encode()), sub('TIFC', struct.pack('<I', n_info))]
    return record('DIAL', OWN | fid, s)

def dlbr(fid, edid, qfid, start_dial, top_level=True):
    return record('DLBR', OWN | fid, [sub('EDID', z(edid)), sub('QNAM', struct.pack('<I', OWN | qfid)),
                                      sub('TNAM', struct.pack('<I', 0)), sub('DNAM', struct.pack('<I', 1 if top_level else 0)),
                                      sub('SNAM', struct.pack('<I', OWN | start_dial))])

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

# 0.53.15 Elsa is a Breton with the Chae-Eun High Poly Female Preset look, built into Hearthward itself (no patch, no other master).
# Her head parts are Hearthward's own records (EDIDs = the shape names in her baked FaceGen), so the face matches in any load order,
# and SMP Hair Auto never adds collider parts to them. Her hair, eye and brow textures are bundled under textures/Renzo/Hearthward/Elsa;
# her head skin keeps the standard female head textures, so she follows whatever skin mod is installed.
ELSA_HAIRCOL, ELSA_BROW_TXST, ELSA_EYE_TXST = 0x8D0, 0x8D1, 0x8D2
ELSA_HEAD, ELSA_BROWS, ELSA_EYES, ELSA_HAIR_HL1, ELSA_HAIR_HL2, ELSA_HAIR = 0x8D3, 0x8D4, 0x8D5, 0x8D6, 0x8D7, 0x8D8
ELSA_TEX = 'Renzo\\Hearthward\\Elsa\\'
BRETON_RACE = 0x013741
HEADPARTS_ALL_RACES = 0x0A803F

def elsa_look_records():
    """CLFM, TXST and HDPT records for Elsa's look. Head part models point at vanilla meshes (only the Creation Kit uses them;
    the game draws her baked FaceGen), so nothing outside Skyrim.esm is needed."""
    recs = {'CLFM': [record('CLFM', OWN | ELSA_HAIRCOL, [
                sub('EDID', z('HW_ElsaHairColor')), sub('FULL', z('Elsa Hair Color')),
                sub('CNAM', bytes([0x1C, 0x1F, 0x22, 0])), sub('FNAM', struct.pack('<I', 0))])],
            'TXST': [record('TXST', OWN | ELSA_BROW_TXST, [
                sub('EDID', z('HW_ElsaBrowTexture')), sub('OBND', b'\0' * 12),
                sub('TX00', z(ELSA_TEX + 'ElsaBrows.dds')), sub('TX01', z(ELSA_TEX + 'ElsaBrows_n.dds')), sub('DNAM', struct.pack('<H', 0))]),
                     record('TXST', OWN | ELSA_EYE_TXST, [
                sub('EDID', z('HW_ElsaEyeTexture')), sub('OBND', b'\0' * 12),
                sub('TX00', z(ELSA_TEX + 'ElsaEyes.dds')), sub('TX01', z(r'Actors\Character\Eyes\EyeBrown_n.dds')), sub('DNAM', struct.pack('<H', 0))])]}
    def hdpt(fid, edid, full, modl, flags, pnam, extra=()):
        return record('HDPT', OWN | fid, [sub('EDID', z(edid)), sub('FULL', z(full))] + ([sub('MODL', z(modl))] if modl else []) +
                      [sub('DATA', bytes([flags])), sub('PNAM', struct.pack('<I', pnam))] + list(extra) +
                      [sub('RNAM', struct.pack('<I', HEADPARTS_ALL_RACES))])
    vanilla_brows_tri = [sub('NAM0', struct.pack('<I', 0)), sub('NAM1', z(r'Actors\Character\Character Assets\FaceParts\FemaleHeadBrowsRace.tri')),
                         sub('NAM0', struct.pack('<I', 1)), sub('NAM1', z(r'Actors\Character\Character Assets\FaceParts\FemaleHeadBrows.tri')),
                         sub('NAM0', struct.pack('<I', 2)), sub('NAM1', z(r'Actors\Character\Character Assets\FaceParts\FemaleHeadBrowsCharGen.tri'))]
    # Hair/hairline HDPTs intentionally omit MODL: vanilla Hair*.nif meshes are replaced with HDT-SMP physics meshes by
    # mods like Vanilla Hair Remake SMP, which explodes stretched hair bands across the screen if Skyrim/FSMP loads them.
    # All custom Elsa HDPTs also leave Playable (0x01) off (0x04 Female / 0x0C Female|IsExtraPart) so they stay NPC-only.
    recs['HDPT'] = [
        hdpt(ELSA_HEAD, '00KLH_FemaleHeadBreton', 'Elsa Head', r'Actors\Character\Character Assets\FemaleHead.nif', 0x04, 1),
        hdpt(ELSA_BROWS, 'ALT1_HP_FemaleBrowsHuman03', 'Elsa Brows', r'Actors\Character\Character Assets\FaceParts\FemaleBrows.nif', 0x04, 6,
             vanilla_brows_tri + [sub('TNAM', struct.pack('<I', OWN | ELSA_BROW_TXST))]),
        hdpt(ELSA_EYES, 'FemaleEyesHumanBlueStar', 'Elsa Eyes', r'Actors\Character\Character Assets\EyesFemale.nif', 0x04, 2,
             [sub('NAM0', struct.pack('<I', 1)), sub('NAM1', z(r'Actors\Character\Character Assets\EyesFemale.tri')),
              sub('NAM0', struct.pack('<I', 2)), sub('NAM1', z(r'Actors\Character\Character Assets\EyesFemaleChargen.tri')),
              sub('TNAM', struct.pack('<I', OWN | ELSA_EYE_TXST))]),
        hdpt(ELSA_HAIR_HL1, '00HairLineFemaleSGaura', 'Elsa Hairline', None, 0x0C, 0),
        hdpt(ELSA_HAIR_HL2, '00HairlineFemaleSG', 'Elsa Hairline 2', None, 0x0C, 0),
        hdpt(ELSA_HAIR, '00HairFemaleSGaura', 'Elsa Hair', None, 0x04, 3,
             [sub('HNAM', struct.pack('<I', OWN | ELSA_HAIR_HL1)), sub('HNAM', struct.pack('<I', OWN | ELSA_HAIR_HL2))]),
    ]
    return recs

def npc():
    """HW_ElsaWolfsong: Breton, weight 50, the Chae-Eun preset head parts (mouth, head, marks, hair, eyes, brows)."""
    skin = (217 / 255, 217 / 255, 219 / 255)  # the preset face tint's skin tone (no neck seam)
    lips = (79 / 255, 25 / 255, 19 / 255); cheeks = (169 / 255, 105 / 255, 82 / 255)
    col = lambda c: bytes(int(round(x * 255)) for x in c) + b'\0'
    nam9 = [-0.2, 0.3, 0.0, 0.0, 0.0, 0.0, -0.8, -0.8, -0.3, -1.0, 0.0, 0.0, -0.1, -1.0, -1.0, -0.1, 0.0, 0.0, 0.0]
    head_parts = (0x05150F, OWN | ELSA_HEAD, 0x0EC1B2, OWN | ELSA_HAIR, OWN | ELSA_EYES, OWN | ELSA_BROWS)
    s = [sub('EDID', z('HW_ElsaWolfsong')), sub('OBND', struct.pack('<6h', -22, -14, 0, 22, 14, 128)),
         sub('ACBS', struct.pack('<IhhHHHHhHhH', 0x8B1, 0, 0, 1000, 6, 30, 100, 40, 0, 0, 0)),  # female, auto-calc, unique, level mult, protected
         sub('SNAM', struct.pack('<IBBBB', F_CURRENT_FOLLOWER, 0xFF, 0, 0, 0)),
         sub('VTCK', struct.pack('<I', OWN | VTYP_)), sub('RNAM', struct.pack('<I', BRETON_RACE)),
         sub('COCT', struct.pack('<I', 3)), sub('CNTO', struct.pack('<II', 0x013985, 1)), sub('CNTO', struct.pack('<II', 0x01397D, 50)),
         sub('CNTO', struct.pack('<II', 0x01397E, 1)),
         sub('AIDT', bytes.fromhex('0103320303010000000000000000000000000000')), sub('PKID', struct.pack('<I', 0x0956B8)),
         sub('CNAM', struct.pack('<I', 0x013181)), sub('FULL', z('Elsa Wolfsong')), sub('DATA', b''),
         sub('DNAM', bytes.fromhex('1b19321b140f1f0f0f230f140f0f0f0f0f0f000000000000000000000000000000000000640032004b0000000000000001000100')),
         ] + [sub('PNAM', struct.pack('<I', h)) for h in head_parts] + [sub('HCLF', struct.pack('<I', OWN | ELSA_HAIRCOL)), sub('ZNAM', struct.pack('<I', 0x03BE1D)),
         sub('NAM5', b'\xff\x00'), sub('NAM6', struct.pack('<f', 1.0)), sub('NAM7', struct.pack('<f', 50.0)), sub('NAM8', struct.pack('<I', 1)),
         sub('DOFT', struct.pack('<I', OWN | OTFT_)), sub('QNAM', struct.pack('<fff', *skin)),
         sub('NAM9', struct.pack('<19f', *nam9)), sub('NAMA', struct.pack('<IIII', 2, 0xFFFFFFFF, 15, 13))]
    for idx, c, pct in ((0x18, skin, 100), (0x1F, lips, 46), (0x1C, cheeks, 45)):
        s += [sub('TINI', struct.pack('<H', idx)), sub('TINC', col(c)), sub('TINV', struct.pack('<I', pct)), sub('TIAS', struct.pack('<H', 0))]
    return record('NPC_', ELSA, s)

def build_seq():
    """SEQ/Hearthward - Quests.seq: both Start Game Enabled quests (HW_ElsaDialogue, HW_CampWolfDialogue)."""
    return struct.pack('<2I', OWN | QUST_, OWN | W_QUST)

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

    # --- her original own topics (keep exact FormIDs 0x840..0x855 so all 50 existing .fuz files stay valid!)
    nxt[0] = 0x840
    own_recs = {}  # topic_fid -> (edid, subtype, data, full, branch, [INFO recs])
    cf = lambda v: cond(71, F_CURRENT_FOLLOWER, 0, v)  # GetInFaction CurrentFollowerFaction == v
    pf = lambda v: cond(71, F_POTENTIAL_FOLLOWER, 0, v)  # GetInFaction PotentialFollowerFaction == v
    wt = lambda v: cond(14, AV_WAITING, 0, v)  # GetActorValue WaitingForPlayer == v

    def add_orig(topic_fid, edid, subtype, data, rows, conds_fn, flags_val=None):
        recs = []
        for k, (text, emo, val) in enumerate(rows):
            fid = nxt[0]; nxt[0] += 1
            fl = flags_val if flags_val is not None else (2 if subtype in ('IDLE', 'ATCK', 'HIT_') else 0)
            recs.append(info(fid, text, emo, val, [is_elsa()] + conds_fn(k), flags=fl))
            voice('HW_ElsaDialogue', edid, fid, text, emo, val)
        own_recs[topic_fid] = (edid, subtype, data, None, None, recs)

    add_orig(HELLO, 'HW_ElsaHello', 'HELO', bytes.fromhex('00074900'), D.HELLO,
             lambda k: [[wt(1), cf(1)], [wt(0), cf(1)], [cf(0)]][k], flags_val=2)
    add_orig(IDLE, 'HW_ElsaIdle', 'IDLE', bytes.fromhex('00075800'), D.IDLE, lambda k: [cf(1)])
    add_orig(ATTACK, 'HW_ElsaAttack', 'ATCK', bytes.fromhex('00031400'), D.ATTACK, lambda k: [])
    add_orig(HIT, 'HW_ElsaHit', 'HIT_', bytes.fromhex('00031700'), D.HIT, lambda k: [])
    add_orig(LESSON, 'HW_ElsaLesson', 'CUST', bytes.fromhex('00000000'), [D.LESSON[i] for i in (1, 2, 3, 4)],
             lambda k: [cond(74, OWN | GLOB_, 0, k + 1)])
    assert nxt[0] == 0x856, hex(nxt[0])

    # --- 0.53.15 Elsa's expanded follower, camp trade, talk/lore, goodbye & random lines (FormIDs 0x890..0x8C1)
    nxt[0] = 0x890
    def add_new_topic(topic_fid, edid, subtype, data, full, branch, rows, conds_fn, flags_fn=lambda k: 0, tclt_fn=lambda k: ()):
        recs = []
        for k, (text, emo, val) in enumerate(rows):
            fid = nxt[0]; nxt[0] += 1
            recs.append(info(fid, text, emo, val, [is_elsa()] + conds_fn(k), flags=flags_fn(k), tclt=tclt_fn(k)))
            voice('HW_ElsaDialogue', edid, fid, text, emo, val)
        own_recs[topic_fid] = (edid, subtype, data, full, branch, recs)

    def append_topic(topic_fid, rows, conds_fn, flags_val=2):
        edid, subtype, data, full, branch, recs = own_recs[topic_fid]
        for k, (text, emo, val) in enumerate(rows):
            fid = nxt[0]; nxt[0] += 1
            recs.append(info(fid, text, emo, val, [is_elsa()] + conds_fn(k), flags=flags_val))
            voice('HW_ElsaDialogue', edid, fid, text, emo, val)

    # 0x890 (recruit), 0x891 (refuse) under HW_ElsaRecruit (bypasses DialogueFavorGeneric's VoicesFollowerAll quest filter)
    add_new_topic(E_RECRUIT, 'HW_ElsaRecruit', 'CUST', b'\0\0\0\0', "Follow me. I need your help.", E_BR_RECRUIT, D.RECRUIT_OWN,
                  lambda k: [cf(0), pf(1), cond(74, F_PLAYER_FOLLOWER_COUNT, 0 if k == 0 else 3, 0 if k == 0 else 1)])
    # 0x892 camp trade (when not currently following, so Alex can gear her up at camp without overlapping vanilla DialogueFollower trade)
    add_new_topic(E_TRADE, 'HW_ElsaCampTrade', 'CUST', b'\0\0\0\0', "Let's check your gear. I have some things to trade.", E_BR_TRADE,
                  D.CAMP_TRADE, lambda k: [cf(0), pf(1)], flags_fn=lambda k: 1)  # goodbye: dialogue closes, DLL opens inventory
    # 0x893 "Let's talk for a moment." -> TCLT to 5 conversation sub-topics
    talk_kids = (E_TALK_PAST, E_TALK_CAMP, E_TALK_WOLF, E_TALK_WILDS, E_TALK_MOOD)
    add_new_topic(E_TALK, 'HW_ElsaTalk', 'CUST', b'\0\0\0\0', "Let's talk for a moment.", E_BR_TALK, D.TALK_INTRO,
                  lambda k: [], tclt_fn=lambda k: talk_kids)
    add_new_topic(E_TALK_PAST, 'HW_ElsaTalkPast', 'CUST', b'\0\0\0\0', "Tell me about yourself. Where are you from?", E_BR_TALK,
                  D.TALK_PAST, lambda k: [], flags_fn=lambda k: 2)
    add_new_topic(E_TALK_CAMP, 'HW_ElsaTalkCamp', 'CUST', b'\0\0\0\0', "How do you like the camp?", E_BR_TALK,
                  D.TALK_CAMP, lambda k: [], flags_fn=lambda k: 2)
    add_new_topic(E_TALK_WOLF, 'HW_ElsaTalkWolf', 'CUST', b'\0\0\0\0', "What do you think of our camp wolf?", E_BR_TALK,
                  D.TALK_WOLF, lambda k: [], flags_fn=lambda k: 2)
    add_new_topic(E_TALK_WILDS, 'HW_ElsaTalkWilds', 'CUST', b'\0\0\0\0', "Any advice for hunting out here?", E_BR_TALK,
                  D.TALK_WILDS, lambda k: [], flags_fn=lambda k: 2)
    add_new_topic(E_TALK_MOOD, 'HW_ElsaTalkMood', 'CUST', b'\0\0\0\0', "How are you holding up?", E_BR_TALK,
                  D.TALK_MOOD_FOLLOW + D.TALK_MOOD_CAMP,
                  lambda k: [cf(1)] if k < len(D.TALK_MOOD_FOLLOW) else [cf(0)], flags_fn=lambda k: 2)
    # 0x8A1..0x8A6 Goodbyes (3 following + 3 camp)
    add_new_topic(E_GOODBYE, 'HW_ElsaGoodbye', 'GBYE', bytes.fromhex('00074a00'), None, None,
                  D.GOODBYE_FOLLOW + D.GOODBYE_CAMP,
                  lambda k: [cf(1)] if k < len(D.GOODBYE_FOLLOW) else [cf(0)], flags_fn=lambda k: 2)
    # 0x8A7..0x8AF Extra random greetings (+3 waiting, +3 following, +3 camp)
    append_topic(HELLO, D.HELLO_EXTRA_WAIT, lambda k: [wt(1), cf(1)])
    append_topic(HELLO, D.HELLO_EXTRA_FOLLOW, lambda k: [wt(0), cf(1)])
    append_topic(HELLO, D.HELLO_EXTRA_CAMP, lambda k: [cf(0)])
    # 0x8B0..0x8BA Extra random idles (+6 following, +5 camp)
    append_topic(IDLE, D.IDLE_EXTRA_FOLLOW, lambda k: [cf(1)])
    append_topic(IDLE, D.IDLE_EXTRA_CAMP, lambda k: [cf(0)])
    # 0x8BB..0x8C1 Extra combat lines (+4 attack, +3 hit)
    append_topic(ATTACK, D.ATTACK_EXTRA, lambda k: [])
    append_topic(HIT, D.HIT_EXTRA, lambda k: [])

    own = []
    for topic_fid, (edid, subtype, data, full, branch, recs) in own_recs.items():
        own.append((OWN | topic_fid, dial(topic_fid, edid, subtype, data, len(recs), full=full, branch=branch), recs))

    # --- 0.53.12 / 0.53.15 the wolf's own topics (quest HW_CampWolfDialogue)
    wq = OWN | W_QUST
    name_dial = record('DIAL', OWN | W_NAME, [sub('EDID', z('HW_CampWolfName')), sub('FULL', z("I'm going to give you a name.")), sub('PNAM', struct.pack('<f', 100.0)),
                       sub('BNAM', struct.pack('<I', OWN | W_BRANCH)), sub('QNAM', struct.pack('<I', wq)), sub('DATA', b'\0\0\0\0'), sub('SNAM', b'CUST'),
                       sub('TIFC', struct.pack('<I', 1))])
    # 0.53.15: hide "I'm going to give you a name." once HW_CampWolfNamed == 1 (synced by the DLL)
    name_info = wolf_info(W_INFO_NAME, WOLF_NAME, [cond(72, WOLF, 0, 1), cond(74, OWN | W_NAMED_GLOB, 0, 0)], flags=0x0001)
    hello_dial = record('DIAL', OWN | W_HELLO, [sub('EDID', z('HW_CampWolfHello')), sub('PNAM', struct.pack('<f', 100.0)), sub('QNAM', struct.pack('<I', wq)),
                        sub('DATA', bytes.fromhex('00074900')), sub('SNAM', b'HELO'), sub('TIFC', struct.pack('<I', len(WOLF_HELLO)))])
    hconds = [[wt(1), cf(1)], [cf(1)], [cf(0)]]
    hello_infos = [wolf_info(W_INFO_HELLO + k, line, [cond(72, WOLF, 0, 1)] + hconds[k]) for k, line in enumerate(WOLF_HELLO)]
    own.append((OWN | W_NAME, name_dial, [name_info]))
    own.append((OWN | W_HELLO, hello_dial, hello_infos))

    branches = [
        dlbr(E_BR_RECRUIT, 'HW_ElsaRecruitBranch', QUST_, E_RECRUIT),
        dlbr(E_BR_TRADE, 'HW_ElsaCampTradeBranch', QUST_, E_TRADE),
        dlbr(E_BR_TALK, 'HW_ElsaTalkBranch', QUST_, E_TALK),
        dlbr(W_BRANCH, 'HW_CampWolfNameBranch', W_QUST, W_NAME),
    ]
    wquest = record('QUST', wq, [sub('EDID', z('HW_CampWolfDialogue')), sub('DNAM', struct.pack('<HBBII', 0x0011, 100, 0xFF, 0, 0)), sub('NEXT', b''),
                                 sub('ANAM', struct.pack('<I', 0))])
    # --- non-dialogue records
    vtyp = record('VTYP', OWN | VTYP_, [sub('EDID', z('HW_ElsaVoice')), sub('DNAM', b'\x02')])  # female, no default dialogue
    otft = record('OTFT', OWN | OTFT_, [sub('EDID', z('HW_ElsaOutfit')), sub('INAM', b''.join(struct.pack('<I', f) for f in (0x10594B, 0x013910, 0x013912)))])
    qst = record('QUST', OWN | QUST_, [sub('EDID', z('HW_ElsaDialogue')), sub('DNAM', struct.pack('<HBBII', 0x0011, 100, 0xFF, 0, 0)), sub('NEXT', b''),
                                       sub('ANAM', struct.pack('<I', 0))])
    globs = [B.glob(GLOB_, 'HW_ElsaLine'), B.glob(W_NAMED_GLOB, 'HW_CampWolfNamed')]
    # DIAL top group: each DIAL followed by its INFO group (type 7, label = the DIAL's FormID)
    dgroup = []
    for fid, drec, irecs in sorted(dials + own, key=lambda x: (x[0] >> 24, x[0] & 0xFFFFFF)):
        dgroup += [drec, grup(fid, irecs, 7)]
    n_rec = len(globs) + 1 + 2 + 1 + 1 + 2 + len(branches) + sum(1 + len(i) for _, _, i in dials + own)
    look = elsa_look_records()
    n_rec += sum(len(v) for v in look.values())
    groups = [grup('GLOB', globs), grup('RACE', [wolf_race()]), grup('NPC_', [npc(), wolf_npc()]), grup('VTYP', [vtyp]), grup('OTFT', [otft]),
              grup('QUST', [qst, wquest]), grup('DLBR', branches), grup('DIAL', dgroup),
              grup('CLFM', look['CLFM']), grup('TXST', look['TXST']), grup('HDPT', look['HDPT'])]
    hdr = record('TES4', 0, [sub('HEDR', struct.pack('<fiI', 1.70, n_rec, 0xA00)), sub('CNAM', z('Renzo')),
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
    if '--seq' in sys.argv:
        sp = Path(sys.argv[sys.argv.index('--seq') + 1])
        sp.parent.mkdir(parents=True, exist_ok=True)
        sp.write_bytes(build_seq())
    print(f'wrote {out} ({len(data)} bytes, {len(jobs)} voiced lines)')
