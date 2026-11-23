# Lair power unlocks: plan for approval (target 0.4.0)

Status: **approved and implemented in 0.4.0**. The four unlocks were chosen by the author. This file covers how each one is detected or granted, plus gating, old saves, masters and build effort.
Facts were checked against the live load order on 2026-11-23: 2,157 active plugins, every override of the quests below, and the vanilla Papyrus fragments.

## Summary

| Lair (power) | Unlock | How detected / granted | Completion check |
|---|---|---|---|
| Dwemer Field Station | *Lost to the Ages* (Aetherial Crown, Dawnguard) | DLL, quest check at run time | `Dawnguard.esm` 0x005817 `DLC1LD`: completed, or stage **255** done |
| Sanctuary of Mara's Mercy (Restoration) | *The Book of Love* (Temple of Mara) | DLL, quest check at run time | `Skyrim.esm` 0x0211D5 `T02`: completed, or stage **200** done |
| Bastion of Stone (Alteration) | Tolfdir's *Alteration Ritual Spell* | DLL, quest check at run time | `Skyrim.esm` 0x0D0755 `MGRitual05`: completed, or stage **200** done |
| Daedric Pocket Lair (Conjuration) | New spell tome: a rare drop from necromancers, and sold by court wizards and Phinis Gestor at Conjuration 50+ | Reading the tome teaches the power (vanilla BOOK "teaches spell") | n/a |

## Quest facts (verified)

- **Lost to the Ages, `DLC1LD`** (Dawnguard.esm 0x005817; FormID 0x02005817 with vanilla load order).
  - Stage **255** (Fragment_120) is the shutdown. It completes all objectives and calls `CompleteQuest()` plus achievement 54, but only if stage 100, 110 or 130 is done. Otherwise (Katria path skipped) it only calls `Stop()`.
  - Stage 225 is crafting at the Aetherium Forge. Crafting the **crown** starts `DLC1LD_Postquest` (0x00CFFD), stage 0.
  - Rule: **unlock when `IsCompleted()` or stage 255 is done.**
  - Optional stricter rule (crown only): `DLC1LD_Postquest` has run.
  - Overrides: USSEP only. It keeps stage 255 and the fragments, and only adds flags. Nothing else on the load order touches it.
- **The Book of Love, `T02`** (Skyrim.esm 0x0211D5).
  - Stage **200** (Fragment_27) is the end: side-quest achievement count, Dinya favour, the Mara perk (the *Agent of Mara*-style reward) and its message, then `Stop()`.
  - Rule: **unlock when `IsCompleted()` or stage 200 is done.**
  - Overrides: USSEP and the Unofficial Skyrim Modders Patch (the winner). Both keep the stage list unchanged (10–100, 200) and the same fragments.
  - Mods that move things but don't change the quest: JK's Temple of Mara (the cell), man_maraStatue, Lux Mara Valentine patch, Alternate Start Reborn Statue of Mara patch.
- **Alteration Ritual Spell, `MGRitual05`** (Skyrim.esm 0x0D0755; Tolfdir, recover the dagger from a radiant dungeon).
  - Stage **200** (Fragment_16) is the end. It puts the ritual reward tome into the Alteration vendor chest, then calls `Stop()`.
  - Correction: in the vanilla script that reward is **Mass Paralysis** (`SpellTomeMassParalysis`), not Dragonhide. Dragonhide is a regular Master tome.
  - Rule: **unlock when `IsCompleted()` or stage 200 is done.**
  - Overrides: USSEP, then radiantBlocker.esp (the winner). radiantBlocker keeps all stages (10–40, 200) and the fragments. It only clears the quest-type field (journal category). Harmless for the check.
- Not affected: `Renzo-Powers Cleanup.esp` (IMM_PowersCleanupQuest) strips Andromeda and Immersive Armors powers only. It doesn't touch Hearthward.

## How each unlock works

**Quest unlocks (Dwemer, Restoration, Alteration): DLL only, no new quest records, no masters.**
- At game load (OnGameReady), resolve the quest at run time:
  - `LookupForm(0x005817, "Dawnguard.esm")`;
  - `LookupForm(0x0211D5, "Skyrim.esm")`;
  - `LookupForm(0x0D0755, "Skyrim.esm")`.
- Register a `TESQuestStageEvent` sink. When one of these quests reaches its completion stage, or `IsCompleted()` is set, call `AddSpell(power)` and show a short silent notification, for example "The Dwemer Field Station's plans are yours. (Lesser power learned)".
- Also run the same check on every load. Quests finished before the update, or finished while the sink missed it, unlock the next time a save is loaded.
- Stage done is read from the quest's executed-stage list, or through the VM's `Quest.IsStageDone`. `IsCompleted()` alone isn't enough, because `MGRitual05` and `T02` end with `Stop()`.
- If Dawnguard is missing or the lookup fails, the Dwemer power stays locked and the log says why. An INI fallback is offered (see below).

**Conjuration tome: new esp records, still Skyrim.esm only.**
- New esp records:
  - `BOOK HW_SpellTomeDaedricPocketLair`: "Spell Tome: Daedric Pocket Lair", vanilla Conjuration tome model, teaches-spell flag pointing at the existing power `HW_SummonConjuration` (0x822). Value ~900 (Adept-tier tome).
  - `LVLI HW_LItemTomePocketLair`: one entry for the tome.
  - `GLOB HW_TomePocketLairChanceNone`: the list's chance-none global.
- **Vendor stock (Conjuration 50+):**
  - The DLL adds `HW_LItemTomePocketLair` at run time to these merchant chest bases:
    - MerchantWCollegePhinisChest 0x098BA2;
    - MerchantWhiterunFarengarsChest 0x0A298A;
    - MerchantSolitudeSybilleStentorChest 0x0A2989;
    - MerchantRiftenWylandriahsChest 0x0A2988;
    - MerchantDawnstarMadenasChest 0x0A2987;
    - MerchantWindhelmWuunferthsChest 0x0A3F1B;
    - MerchantMarkarthWizardsChest 0x09438A (Calcelmo).
  - It uses `TESContainer::AddObjectToContainer`, so there are no CONT overrides that could clash with CACO, Lux, JK's and similar mods.
  - The DLL keeps the global at 100 (never stocks) until the player's Conjuration is 50 or more, then sets it to 0.
  - Stock appears at the merchant's next restock (vanilla 48 h), so Conjuration 50 is a real gate. Old stock never contains it early.
  - Once the power is learned, the global goes back to 100. Nobody sells a second copy.
- **Necromancer drop:**
  - The DLL listens for `TESDeathEvent`. If the victim is in `NecromancerFaction` (0x034B74), or has class `CombatMageNecro` (0x0C969F), it rolls a chance and adds the tome to the corpse.
  - Proposed chance: **3%** (INI `fTomeDropChance`).
  - Excluded: the player, followers, and anyone killed by a non-player when an INI option says so.
  - Stops once the player knows the power or carries a tome.
  - No dependency. The alternative is a SPID 7.3.3 `DeathItem` line (SPID is on the load order), but the DLL route gives exact once-only control and no extra file. Recommended: DLL.
- No quest markers anywhere for the tome.

## Gating (powers removed from the start)

- `Renzo-Hearthward.ini`: `bGiveTestPowers` defaults to **0**. It is still available for testing.
- New: `bRelockUnearnedPowers=1` and `bUnlockDwemerWithoutDawnguard=0`.
- A new game starts with no lair powers. Each power is added only by its unlock.
- Cooldown, upkeep and the sleep buffs are unchanged.

## Existing saves (saves from test builds hold all four powers)

- Migration runs once per save on the first load with 0.4.0. A flag is stored in the co-save.
- **Default: relock.** Remove each lair power whose unlock isn't met.
  - A power for a lair that is **standing** right now is not removed until that lair is packed up, so storage, the bed and the hearth are never stranded.
  - The Lair Storage chest and its contents are never touched.
  - Quests already finished in that save unlock again at once, because the load-time check sees them as done.
  - The Conjuration power is relocked unless the player has read the tome.
  - Each removal is logged as "Unlocks: relocked <power> (needs <quest>)" and a single notification lists what was relocked.
- **Option: keep.** `bRelockUnearnedPowers=0` keeps everything already learned (grandfathered). New saves still use the quests.

## Masters

**Skyrim.esm only.** No change to the esp masters.
- Dawnguard is read at run time (`LookupForm` / GetFormFromFile-style).
- New esp records (BOOK, LVLI, GLOB) only reference Skyrim.esm and Hearthward's own forms.
- ESL flag kept. New IDs fit in the existing 0xC00 block.

## Dialogue, DBVO and SkyrimNet

- No new dialogue, no voiced lines, no player dialogue topics. **Nothing for DBVO to voice**, and no DBVO fix plugin is needed.
- Feedback is silent text: corner notifications, plus one optional message box on unlock.
- SkyrimNet (installed): optional, later. It could be told about the lair lore so NPCs mention it. It isn't needed for any unlock, and no unlock depends on AI dialogue.

## Risks

- **Quest-marker conflicts:** none added. All three quests are vanilla, with their own markers. CompassNavigationOverhaul, ActiveQuestTrail and JiubQuestMarkers behave as vanilla.
- **`DLC1LD` without Katria:** the quest stops without "completed". The stage 255 check covers that.
- **Radiant `MGRitual05`:** radiantBlocker makes the dungeon fixed, which is fine. If the quest is never offered (Tolfdir's College prerequisites), Alteration stays locked. Mitigation: a console-friendly INI override `bForceUnlock<Lair>`.
- **Vendor restock timing:** the tome shows up at the next restock after Conjuration 50, not instantly.
- **Necromancer coverage:** mods that add necromancers without `NecromancerFaction` or the necro class won't drop it. The vendors are the fallback.
- **Book teaches a lesser power:** fine in vanilla. Test that SkyUI and the "already known" logic behave.

## Build effort (rough)

- DLL: unlock module (quest-stage sink, load-time check, migration, notifications, death-event drop, vendor-list injection, skill-gated global): ~1–1.5 days including logs.
- esp: BOOK + LVLI + GLOB in `esp/build_esp.py`, verify_ids entries for the quest and chest IDs above: ~0.5 day.
- INI, README, test plan (new game, old save relock, each quest completion via `setstage`, vendor restock at Conjuration 49 vs 50, drop-rate check): ~0.5 day.
- **Total: about 2–3 days of work, shipped as 0.4.0** (after 0.3.3 is deployed). Then the usual IDDB check, verify_ids, scripted deploy, and push as Renzolc.

## Decisions (approved: relock by default, Dwemer on any ending of Lost to the Ages, 3% drop, ~900 gold)

1. Existing saves: **relock** (default) or keep?
2. Dwemer: any *Lost to the Ages* ending, or only after crafting the **Aetherial Crown**?
3. Tome drop chance (3%?) and price (~900)?
4. Alteration: OK that the quest's own reward is Mass Paralysis (Dragonhide isn't involved)?
