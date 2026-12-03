# Linear progression (0.24.0)

The road: `esp/base_data.py` CHAIN (texts), `src/Chain.inl` (logic). Step k is derived from state, never stored:
camp owned; style bits Hunter(0), War(1), Caravan(3), Night Roost(2), Arcane(4); any attunement; any lair; any base; base stage Hall/Wings/Walls/Keep; any site rank V; any staff hired. "Done" is implied by any later step.

## Deviations from the brief (recorded)
- The neutral camp has no ledger or ranks, so "upgrade the neutral camp at the workbench" is folded into the style steps (dedicating at its workbench is how every style starts).
- "First Ward" is the Arcane Camp's unlock quest, so it is the step before the Arcane Camp, not after it.
- Staff come after "The Factor" (already a quest stage; hiring still needs rank III), as the brief allowed; the road's last step is the first hire.
- Slots: the chain opens slots in addition to Renown (max of the two), so existing saves never lose a slot.
- Camps without a ledger (neutral camp, Hunter's Camp) have no Customize menu; their banner/rug live in their own boards as before.
- Base stage Renown requirements are waived in linear mode (rank still needed).
- Light/container variants swap the base form and rescale to a similar footprint; they are not covered by `sites_layout.py`, so check overlaps in game.
