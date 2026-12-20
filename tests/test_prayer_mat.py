# 0.55.4: the Prayer mat places as the Rug12 rug (host only).
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
R = Path(__file__).resolve().parent.parent
a = (R / 'src' / 'Arrange.cpp').read_text()
cat = (R / 'src' / 'CatalogDefs.inl').read_text()
assert 'Piece{ 0x000BF9D1, "Prayer mat"' in cat, 'Prayer mat is Rug12 (Skyrim.esm 0x0BF9D1)'
cf = a[a.index('RE::TESBoundObject* CatalogForm(std::uint32_t a_id)'):]
cf = cf[:cf.index('std::vector<RE::TESObjectREFR*> BuiltRefs')]
assert '0x00F943' not in cf and 'Wintersun - Faiths of Skyrim.esp' not in cf, 'no Wintersun Cancel Meditation marker as the mat'
assert '0x0009D51C' not in cf, 'no furniture stand-in either'
assert 'void SwapInvisiblePrayerMats()' in a and 'SwapInvisiblePrayerMats();  // 0.55.4' in a, 'old invisible mats are swapped'
sw = a[a.index('void SwapInvisiblePrayerMats()'):a.index('void Scan()')]
assert 'Spawn(f.piece, f.form, pos, yaw)' in sw and 'nf.spot = f.spot' in sw and 'SetDelete(true)' in sw
print('prayer mat checks passed')
