"""0.53.17: the completed Hunter's Totem (the Hunter's Path) grants Predator Vision / night sight; the Cat's Eye totem is retired
(no recipe, no free twin; its MISC/COBJ ids stay allocated so saved catalog indices and other FormIDs do not move)."""
import json, os, re, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
src = lambda p: open(os.path.join(ROOT, p), encoding='utf-8').read()

# ids stay allocated (save compatibility)
ids = json.load(open(os.path.join(ROOT, 'esp', 'build_ids.json')))
assert ids['MISC:FalmerTotem01'] == 3062 and ids['COBJ:FalmerTotem01'] == 3063 and ids['COBJ:free:FalmerTotem01'] == 3064

# no Cat's Eye recipe (material or free twin) in the built plugin
esp = open(os.path.join(ROOT, 'esp', 'Hearthward.esp'), 'rb').read()
def records(buf, want):
    out, i = [], 0
    while i + 24 <= len(buf):
        t, size, flags, fid = buf[i:i+4], *struct.unpack_from('<III', buf, i + 4)
        if t == b'GRUP':
            out += records(buf[i+24:i+size], want); i += size; continue
        if t == want:
            out.append((fid, buf[i+24:i+24+size], flags))
        i += 24 + size
    return out
import zlib
cobj_fids = set()
for fid, data, flags in records(esp[struct.unpack_from('<I', esp, 4)[0] + 24:], b'COBJ'):
    if flags & 0x40000:
        data = zlib.decompress(data[4:])
    cobj_fids.add(fid & 0xFFF)
assert 3063 not in cobj_fids and 3064 not in cobj_fids, "the Cat's Eye totem must have no recipe"
assert "'FalmerTotem01'" in src('esp/build_menu_records.py')

# the DLL: grant on totem completion, kept on load, retired piece swept, take-down no longer withdraws
hl = src('src/HunterLedger.inl')
assert 'bool         HuntersTotemComplete() { return TotemUnlocked() && TotemLevel() >= kSlotQuestCount; }' in hl
body = hl[hl.index('bool CatsEyeOn()'):hl.index('void SyncCatsEyePower')]
assert body.index('if (HuntersTotemComplete())') < body.index('if (g_catsEye.built)')  # completion first, legacy build kept
assert 'SyncCatsEyePower(a_player);' in hl  # every upkeep tick (and so on load)
mount = hl[hl.index('void Mount(std::uint8_t a_slot)'):]
mount = mount[:mount.index('RackSync();')]
assert 'HuntersTotemComplete()' in mount and 'ApplyRewards' in mount
sl = src('src/Slots.inl')
assert '"Cat\'s Eye totem"' in sl and '"Alchemy totem"' in sl  # IsRetiredPiece
assert 'Bundles::CatsEyeTotemTakenDown();' not in sl

# guide text
gd = src('esp/guide_data.py')
assert 'Build it from Quest Items' not in gd and "Predator Vision" in gd

# truth table of the grant (mirrors CatsEyeOn)
def on(unlocked, level, built, un=False):
    return (not un) and ((unlocked and level >= 5) or built)
assert not on(False, 0, False) and not on(True, 4, False) and on(True, 5, False) and on(False, 0, True) and not on(True, 5, True, un=True)
print('test_esp_05317: OK')
