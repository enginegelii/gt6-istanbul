# ARCHITECTURE

- Engine: UE 5.8.4, single runtime module `IstanbulLivingCity` (`Source/IstanbulLivingCity`).
- Folder layout inside the module follows CLAUDE.md §21 (Core/, Player/, Camera/, Interaction/, Vehicles/, Marine/, AI/, Traffic/, Crowd/, Environment/, Weather/, Time/, Navigation/, Economy/, Missions/, SaveSystem/, UI/). Present: Core/, Player/, Camera/, Interaction/, Vehicles/, Marine/, UI/, Tests/.
- Log category: `LogIstanbul` (`IstanbulLivingCity.h`).
- Default game mode: `AIstanbulGameMode` (`Core/IstanbulGameMode.h`), set in `Config/DefaultEngine.ini`.
- Rendering defaults: DX12 / SM6, Lumen GI + reflections, Virtual Shadow Maps, Nanite, TSR.
- Conventions: world-scale 1 uu = 1 cm; systems as components/world subsystems; avoid Tick where possible; content created only via editor/commandlet automation (`Tools/UnrealPython`), never hand-written .uasset/.umap.

## Gameplay classes (Phase 1)
- `AIstanbulCharacter` (Player/): owns SpringArm + two cameras, `UCameraModeComponent`, `UInteractionComponent`. Input assets and body mesh are soft references, loaded at runtime, so missing optional content degrades gracefully.
- Input: each possessed pawn type adds its own mapping context (on foot: `IMC_OnFoot`); controller stays thin. Legacy input scales disabled; scaling via modifiers.
- Interaction: actors implement `IIstanbulInteractable` (prompt / can-interact / interact). `UInteractionComponent` runs a 0.1 s timer sphere overlap (no tick, no actor iteration) and scores candidates by facing and distance.
- HUD: canvas placeholder until the UMG/CommonUI phase. UI text is Turkish via LOCTEXT.
- Content generation: `Tools/UnrealPython/*.py` (assets via AssetTools/factories; maps via full editor + `-ExecutePythonScript`).
- Tests: `Source/IstanbulLivingCity/Tests/` (WITH_DEV_AUTOMATION_TESTS), run in `-game -nullrhi`.

## Water and boats (Phase 1, step 3)
- `AIstanbulWaterVolume` (Marine/): physics volume with `bWaterVolume`; a box root with overlap events (needed for physics volume detection). Registers with `UIstanbulWaterSubsystem`, which answers surface-height queries for buoyancy and swimming.
- `UIstanbulCharacterMovementComponent`: immersion depth from the real surface height; switches falling to swimming inside water; swimming braking 0 (avoids CMC's low-speed velocity snap).
- The Water plugin `WaterBodyCustom` is used for visuals only; gameplay water is our own volume, so gameplay does not depend on plugin internals.
- `AIstanbulBoat` (Marine/): physics-simulated box hull + `UBuoyancyPhysicsComponent` (PrePhysics tick, per-point lift + damping, local drag). Thrust applied at the propeller only when submerged.
- Vehicles share `IIstanbulVehicle` (Vehicles/; C++ only): `RequestExit(bDockOnly)`, `HasDriver()`. Boarding goes through `IIstanbulInteractable`; F on foot calls `UInteractionComponent::TryInteractWith(UIstanbulVehicle)`.
- Each pawn adds its own mapping context (`IMC_OnFoot`, `IMC_Boat`) on possession and removes it from the previous controller.
