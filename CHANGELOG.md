# CHANGELOG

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
