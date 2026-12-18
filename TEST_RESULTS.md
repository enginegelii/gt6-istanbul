# TEST RESULTS

| Date | Test | Result | Evidence |
|---|---|---|---|
| 2026-12-18 | Project compilation (Editor, Development, Win64) | PASSED | UBT "Result: Succeeded", 9 actions |
| 2026-12-18 | Headless editor load + module class load | PASSED | `ILC_VERIFY gamemode_class=IstanbulGameMode`, "Success - 0 error(s), 0 warning(s)" |
| 2026-12-18 | Enabled plugins mount | PASSED | 22/22 "Mounting Engine plugin" lines |

| 2026-12-18 | Input asset generation (8 actions, 19 mappings) | PASSED | `ILC_INPUT actions=8 mappings=19 expected=19` |
| 2026-12-18 | Test map generation (editor, -nullrhi) | PASSED | `ILC_MAP DONE`, map saved |
| 2026-12-18 | Istanbul.Character.Gameplay (-game -nullrhi) | PASSED | Result={Success}; details below |
| 2026-12-18 | Input asset generation (17 actions; IMC_OnFoot 21, IMC_Boat 25 mappings) | PASSED | `mappings=21 expected=21`, `mappings=25 expected=25` |
| 2026-12-18 | Water map generation (editor, -nullrhi) | PASSED | "water surface mode: water_plugin", map saved |
| 2026-12-18 | Istanbul.Water.SwimAndBoat (-game -nullrhi) | PASSED | Result={Success}; details below |
| 2026-12-18 | Istanbul.Character.Gameplay re-run after step 3 | PASSED | Result={Success}, moved 571 cm, same slope/stair results |

### Istanbul.Character.Gameplay (2026-12-18, headless -game -nullrhi)
Checks: game mode, pawn class, mesh present, IMC active, key bindings (W, A, Shift, Space, Ctrl, E, V, C, Mouse2D),
movement driven by injected `IA_Move` (Enhanced Input -> binding -> character), sprint, jump, camera toggle,
lamp interaction, slope/stair traversal.

| Measurement | Value |
|---|---|
| Forward run 1.5 s | 533 cm, 380 cm/s |
| Sprint speed | 620 cm/s |
| Jump apex | 66.1 cm |
| Ramp 20 deg | climbed 334 cm |
| Ramp 40 deg | climbed 635 cm |
| Stairs 17x29 cm | climbed 264 cm |
| Stairs 19x26 cm | climbed 372 cm |
| Slope 55 deg | 0 cm (correctly unwalkable) |

NOT TESTED: real keyboard/mouse/gamepad feel, camera collision, look-behind, crouch, HUD rendering, animation quality,
anything visual (no GPU rendering was used).

### Istanbul.Water.SwimAndBoat (2026-12-18, headless -game -nullrhi, L_WaterTest)
| Check | Measured |
|---|---|
| Boat at rest | Z -40.7 (surface -60), pitch 0.0, roll 0.0, 52 % submerged |
| Swimmer in deep water | swimming, centre Z -100 (surface -60) |
| Swim to beach and walk out | 9.2 s, out at X 665 |
| Swim to pier steps and walk up | 3.4 s, on deck |
| Climb out at quay edge (Space) | Z 92, walking |
| Board boat with F | possessed, driver attached |
| Engine (R) + full throttle 5 s | 1686 cm forward, 15.4 kn, pitch 0.3 |
| Steer right 3 s | 107 deg yaw, roll 0.2 |
| Dock exit refused in open water; F exit -> swimming; re-board | passed |
| E dock exit next to pier | on deck (700, 1590, 92), walking |

NOT TESTED: reverse, neutral, boat cameras, nav lights, horn, diving depth, waves (water is flat in physics), anything visual.

First playable acceptance test (steps 1–25): NOT IMPLEMENTED (step 1–3 partially available on the test map, not on Galata).

