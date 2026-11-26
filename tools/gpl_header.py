#!/usr/bin/env python3
"""Adds the GPL-3.0 notice to the top of every own and SkyBuild-derived .cpp/.h/.hpp file (idempotent).
third_party/ keeps its upstream headers (MinHook: BSD-2-Clause, MC33: MIT) - their copyright isn't Renzo's."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GPL = """//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
"""
OWN = ("// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)\n"
       "// Copyright (C) 2026 Renzo\n" + GPL +
       "// Hearthward's own files are also available under the MIT license (LICENSE-MIT).\n")
SKYBUILD = ("// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)\n"
            "// Copyright (C) 2026 Renzo (port and modifications)\n"
            "// Based on SkyBuild by Sokco, https://github.com/Sokco/SkyBuild - Copyright (C) 2026 sokco816\n" + GPL)
MARK = "// SPDX-License-Identifier: GPL-3.0-or-later"


def header_for(rel: str) -> str:
    return SKYBUILD if rel.startswith("src/skybuild/") else OWN


def main():
    files = sorted(p for d in ("src", "tests") for p in (ROOT / d).rglob("*") if p.suffix in (".cpp", ".h", ".hpp"))
    changed = 0
    for p in files:
        s = p.read_text(encoding="utf-8")
        if MARK in s.split("\n#", 1)[0][:3000]:
            continue
        p.write_text(header_for(str(p.relative_to(ROOT))) + "\n" + s, encoding="utf-8")
        changed += 1
    print(f"GPL header: {changed} file(s) updated, {len(files)} checked")


if __name__ == "__main__":
    main()
