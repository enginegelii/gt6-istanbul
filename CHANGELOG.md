# CHANGELOG

## 0.0.3 — 2026-12-18 — Phase 1, step 3: water, swimming, motorboat
- AIstanbulWaterVolume + UIstanbulWaterSubsystem; UIstanbulCharacterMovementComponent (swimming buoyancy, falling->swimming).
- Character: swim up / dive / fast swim, climb out of water, vehicle seat attach/detach, F = enter vehicle.
- AIstanbulBoat with UBuoyancyPhysicsComponent (multi-point buoyancy, water drag), throttle/reverse/rudder, engine, nav lights, cameras.
- IIstanbulVehicle interface; UInteractionComponent::TryInteractWith.
- create_water_map.py (L_WaterTest) + ilc_level_utils.py; boat input actions and IMC_Boat.
- Automation test Istanbul.Water.SwimAndBoat.

## 0.0.2 — 2026-12-18 — Phase 1, step 2: walking character
- AIstanbulCharacter (third/first-person cameras, run/sprint/jump/crouch, look-behind), AIstanbulPlayerController, AIstanbulHUD.
- UCameraModeComponent; interaction foundation (IIstanbulInteractable, UInteractionComponent, AIstanbulTestLamp).
- UIstanbulInputSetupLibrary + create_input_assets.py (Enhanced Input assets, CLAUDE.md on-foot keys + gamepad).
- create_test_map.py: L_CharacterTest (ramps, stairs, sloped street, sky lighting) as default map.
- Automation test Istanbul.Character.Gameplay.
- Epic mannequin used locally and excluded from git; import script added.

## 0.0.1 — 2026-12-18 — Phase 0
- Created UE 5.8 C++ project IstanbulLivingCity with Game/Editor targets and Config.
- Enabled verified engine plugins (Chaos Vehicles, Water, PCG, Mass, StateTree, Smart Objects, Pose Search, Motion Warping, Control Rig, MetaSounds, Niagara, GeoReferencing, Python, etc.).
- Added stub AIstanbulGameMode.
- Added .gitignore, Git LFS .gitattributes, build and verification scripts.
