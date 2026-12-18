# TEST RESULTS

| Date | Test | Result | Evidence |
|---|---|---|---|
| 2026-12-18 | Project compilation (Editor, Development, Win64) | PASSED | UBT "Result: Succeeded", 9 actions |
| 2026-12-18 | Headless editor load + module class load | PASSED | `ILC_VERIFY gamemode_class=IstanbulGameMode`, "Success - 0 error(s), 0 warning(s)" |
| 2026-12-18 | Enabled plugins mount | PASSED | 22/22 "Mounting Engine plugin" lines |

| 2026-12-18 | Input asset generation (8 actions, 19 mappings) | PASSED | `ILC_INPUT actions=8 mappings=19 expected=19` |
| 2026-12-18 | Test map generation (editor, -nullrhi) | PASSED | `ILC_MAP DONE`, map saved |
| 2026-12-18 | Istanbul.Character.Gameplay (-game -nullrhi) | PASSED | Result={Success}; details below |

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

First playable acceptance test (steps 1–25): NOT IMPLEMENTED (step 1–3 partially available on the test map, not on Galata).

