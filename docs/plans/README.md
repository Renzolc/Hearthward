# Hunter's Camp compact layout (0.8.0)

`camp_layout.json` is the coordinate source of truth for the compact Hunter's Camp (units: 70 = 1 m; +Y back, +X caster's right). `src/BundleLayouts.h` `kHunter[]` must stay in step with it.

Occupied footprint is about 7.21×7.43 m at tiers 0–2 and about 7.67×7.64 m at tiers 4–5 (under the 10×9 m cap). Growth is mostly upward and against the back/right backdrop rather than spreading the claimed pad.

Top-down plans and the two compact concept renders live with the design work under `hearthward-design/layout/` (not shipped in this repo):

- `tier-0-plan.png` … `tier-5-plan.png`, `tiers-0-5-sheet.png`
- `compact-midtier-render.jpg`, `compact-upgraded-render.jpg`

Regenerate the plans with `python3 camp_layout.py` in that folder (matplotlib).
