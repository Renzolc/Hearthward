#!/usr/bin/env python3
"""Every co-save record id (the 4-letter tag passed to OpenRecord) must belong to exactly one record.
0.37.3 shipped two collisions found by reading logs (storage vs blessings 'HWB1', Cat's Eye vs lairs' persist 'HWP1'): a load handed one
feature's bytes to the other. This fails the build tests if a tag is declared (constexpr k*Record* = 'XXXX') or opened literally twice."""
import re, sys, pathlib
src = pathlib.Path(__file__).resolve().parent.parent / "src"
decl = re.compile(r"constexpr\s+(?:std::)?uint32_t\s+k\w*Record\w*\s*=\s*'(\w{4})'")
lit = re.compile(r"OpenRecord\(\s*'(\w{4})'")
seen = {}
for p in sorted(src.rglob("*")):
    if p.suffix not in (".cpp", ".h", ".inl") or "skybuild" in p.parts:
        continue
    for n, line in enumerate(p.read_text(errors="ignore").splitlines(), 1):
        code = line.split("//")[0]
        for rx in (decl, lit):
            for m in rx.finditer(code):
                seen.setdefault(m.group(1), []).append(f"{p.name}:{n}")
bad = {k: v for k, v in seen.items() if len(v) > 1}
for k, v in sorted(bad.items()):
    print(f"record id '{k}' used by more than one record: {', '.join(v)}")
print(f"check_records: {len(seen)} record ids, {'OK' if not bad else 'DUPLICATES'}")
sys.exit(1 if bad else 0)
