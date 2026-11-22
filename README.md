# Renzo-Hearthward

Summoned shelters and camps for Skyrim SE/AE (1.7.104, Address Library). Inspired by Tentapalooza.

**Status: M0 prototype.** One test power raises an 18 m test lair that proves the three risky systems before any content is built:

| Prototype | What it does in M0 |
|---|---|
| (a) Barrier + Sanctuary Pact | Hostiles are held 3 m outside the footprint every frame; hostile projectiles die at the dome; your (and followers'/summons') outgoing hostile projectiles fizzle at the edge; any hit that still lands on a hostile from inside breaks the ward ("Hearth Broken") for 3 real minutes. |
| (b) Ground clearing | Trees and plants (TREE/FLOR refs) inside the footprint are disabled and restored on dismiss. Grass instances inside the footprint are sunk 30000 units in the loaded grass buffers (CPU copy + D3D11 upload) and restored on dismiss; the log reports whether this is feasible on the running setup. |
| (c) Kindled Haven warmth | Entering the footprint calls `SurvivalModeImprovedApi.RestoreColdLevel` (fully warm) and tops it up every 5 s while inside. Falls back to the vanilla `Survival_ColdNeedValue` global if SMI is absent. |

No Papyrus scripts, no MCM, no new hotkeys. Settings: `SKSE/Plugins/Renzo-Hearthward.ini`. Log: `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log`.

## Requirements
SKSE 2.2+, Address Library for SKSE Plugins. Optional: Survival Mode Improved (warmth), Tentapalooza (the M0 dome visual; without it the dome is invisible but everything else works).

## Build
`./build.sh` (Linux: clang-cl + lld-link + xwin sysroot + prebuilt vcpkg deps), then
`python3 tools/iddb_check.py build/Renzo-Hearthward.dll <versionlib-1-7-104-0.bin> <CommonLibSSE-NG>` (strict 1.7.104 Address Library check)
and `python3 esp/build_esp.py esp/Renzo-Hearthward.esp`. `tools/package.sh` makes the Vortex archive in `dist/`.

See `docs/M0-test-plan.md` for the in-game test checklist.
