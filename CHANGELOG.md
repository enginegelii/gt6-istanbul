# CHANGELOG

## 0.4.0 — 2026-12-26 — Music, motorcycle, realistic people, physical street objects
- Original soundtrack "Boğaz Neon" (2 min 28 s, 104 BPM, D Hicaz, synthwave with darbuka) and all sound effects synthesised by Tools/Audio/make_audio.py; imported by Tools/UnrealPython/import_audio.py. UIstanbulAudioSubsystem plays the music (N toggles) and cross-fades sea and city ambience.
- Motorcycle: generated model (Tools/City/vehicles.py moto), EIstanbulCarType::Motorcycle on the existing wheel physics with roll balance, visual lean into corners, raked steering fork, speed-limited steering, side stand lean, engine and horn sounds. Placed next to the player start at run time on a spot with a clear run-up.
- UIstanbulBodyComponent: MetaHuman body (Epic sample content, local only) follows the animated mannequin skeleton for the player and all pedestrians; clothing and hair colour variation; procedural seated pose (two-bone IK) for riding and for benches.
- UStreetPropSubsystem: bins, containers, cafe tables, parasols and simit carts turn into rigid bodies when a vehicle or a running player reaches them; benches can be sat on (E); tree trunks are solid near the player.
- Engine sound on every car, horn, impact sounds. HUD: now-playing line, motorcycle hints, speed unit km/sa.
- Tests: Istanbul.City.MotorcyclePropsPeopleAudio; staged close-up screenshots (Sc_* views) with frame-time log lines.
## 0.3.0 — 2026-12-26 — Real Istanbul map, traffic, people, cars
- New offline city generator (Tools/City) and Unreal importer; generated map L_Istanbul is the default map, start on the Karakoy waterfront.
- Landmark approximations: Galata Tower, Galata Bridge, 12 mosques, Hagia Sophia, Maiden's Tower, clock tower, Bosphorus Bridge backdrop.
- AIstanbulCar (6 types, raycast-wheel physics), UTrafficWorldSubsystem, UPedestrianWorldSubsystem, AIstanbulPedestrian, simit vendors, UEconomySubsystem.
- HUD: car instruments, wallet, subtitles; attribution also on L_Istanbul. Boat: climb out onto any walkable quay when no dock actor is near.
- Tests: Istanbul.City.DriveTrafficPeople; screenshot test waits for shaders and accepts -IstShots=.

## 0.0.4 — 2026-12-18 — Step 4: first version of Galata
- Tools/GIS geodata pipeline: fetch_osm.py (Overpass + OSM API fallback), fetch_dem.py (Copernicus GLO-30), geotiff_reader.py, geo.py (UTM 35N / engine coordinates), build_galata_dataset.py; DATA_LICENSES.md.
- UIstanbulGeoEditorLibrary::CreateLandscapeFromR16 (editor-only Landscape import); GeoReferencing + Landscape module dependencies.
- create_galata_map.py generates /Game/Maps/L_Galata (terrain, roads, buildings, quay, water, tower placeholder, spawn, boat, route markers, shot cameras). L_Galata is now the default map.
- Tests: Istanbul.Galata.Slice, Istanbul.Visual.Screenshots (rendered screenshots into Documentation/Screenshots).
- Fixes: double-encoded Turkish HUD text, turquoise water (new MI_Water_Bosphorus), dev-map camera inside a block.
- HUD map data attribution on L_Galata.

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
