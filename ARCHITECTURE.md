# ARCHITECTURE

- Engine: UE 5.8.4, single runtime module `IstanbulLivingCity` (`Source/IstanbulLivingCity`).
- Folder layout inside the module follows CLAUDE.md §21 (Core/, Player/, Camera/, Interaction/, Vehicles/, Marine/, AI/, Traffic/, Crowd/, Environment/, Weather/, Time/, Navigation/, Economy/, Missions/, SaveSystem/, UI/). Present: Core/, Player/, Camera/, Interaction/, Vehicles/, Marine/, Environment/, UI/, Tests/.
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

## Geodata pipeline and georeferencing (Phase 2, first pass)
- `Tools/GIS/` (plain Python + numpy/scipy, no GIS libraries needed):
  - `galata_config.json` sets the region bbox, origin, CRS, grid spacing, DEM filtering, sea/quay/seabed levels, seed and tower reference values.
  - `fetch_osm.py` uses the Overpass API, with a fallback to the OSM API `/map` in tiles. `fetch_dem.py` downloads the Copernicus GLO-30 COG tile. Raw files go to `Tools/GIS/data/raw` (git-ignored).
  - `geotiff_reader.py` is a minimal tiled-DEFLATE float32 GeoTIFF reader (zlib + numpy).
  - `geo.py` does WGS84 <-> UTM (Krueger series) <-> engine coordinates.
  - `build_galata_dataset.py` builds the terrain grid, water mask, filtered DSM->DTM, roads, buildings, walking route (Dijkstra on the OSM path graph), spawn, boat, quay walls, sun and camera views. It writes `Tools/GIS/data/processed/galata_heightmap.r16` and `galata_level.json`. Output is deterministic (fixed seed).
- **Georeferencing:** the `AGeoReferencingSystem` actor in `L_Galata` uses FlatPlanet, ProjectedCRS EPSG:32635 (UTM 35N) and an origin at the Galata Tower footprint centroid with altitude 0.
  - Engine X = east, Y = south (left-handed), Z = metres above sea level × 100. **Z 0 is sea level.**
  - `geo.py` reproduces the plugin's mapping. The test checks the two agree to under 1 cm.
- `Tools/UnrealPython/create_galata_map.py` builds `/Game/Maps/L_Galata` from the processed data:
  - Landscape through `UIstanbulGeoEditorLibrary::CreateLandscapeFromR16` (C++, editor only, `ALandscape::Import`).
  - Roads and buildings merged into generated static meshes (GeometryScript) under `/Game/Districts/Galata/Generated`. Buildings are tiled at 150 m with complex-as-simple collision; roads have no collision, so walking happens on the landscape.
  - Quay walls tagged `Dock`, water volume + Water plugin surface at Z 0, tower placeholder, PlayerStart, boat, route TargetPoints (`GalataRoute`) and screenshot cameras (`IstanbulShot`).
- `Istanbul.Visual.Screenshots` renders each map from its tagged cameras, or built-in views for the dev maps, into `Documentation/Screenshots`. Run it with `-RenderOffscreen` so it doesn't take over the desktop.

## City pipeline and living-city systems (2026-12-26)
- `Tools/City` builds the city offline from OSM + DEM into simple binary meshes (`.ilcm`), per-tile instance tables and JSON (`city.json`, `network.json`);
  `create_city_map.py` imports them through `UIstanbulGeoEditorLibrary` and builds `/Game/Maps/L_Istanbul`. Runtime reads `Content/City/Data/network.json`.
- Vehicles: `AIstanbulCar` is a pawn with its own raycast-wheel model on one Chaos rigid body. Chaos Vehicles needs skeletal vehicle meshes, which the project
  cannot author yet (no Blender, no assets); revisit when real car assets exist. Traffic cars are the same class in kinematic mode (`SetAIControlled`).
- `UTrafficWorldSubsystem` and `UPedestrianWorldSubsystem` are tickable world subsystems: one tick each, no per-actor ticks, no actor searches per frame.
  Mass Entity / StateTree / Smart Objects are the planned replacement once agent counts must grow beyond a few dozen.
- `UEconomySubsystem` is a game-instance subsystem (wallet).

## Audio, bodies, motorcycle, street props (2026-12-26, second pass)
- UIstanbulAudioSubsystem (world subsystem): 2D music and ambience components, static helpers LoadSound / PlayAt for one-shots with a shared street attenuation. Sounds are plain SoundWaves generated offline; MetaSounds are not used yet.
- UIstanbulBodyComponent (on AIstanbulCharacter and AIstanbulPedestrian): spawns the MetaHuman actor, attaches it to the animated mannequin mesh and makes every skinned part follow that mesh as leader pose. The mannequin is hidden and stays the animation source, so locomotion code and animation blueprints are unchanged. For sitting and riding the parts follow a hidden UPoseableMeshComponent instead, posed each frame from FIstanbulSeatedPose (pelvis frame, hand and foot targets, lean, head look).
- Motorcycle = AIstanbulCar with FIstanbulCarSpec::bTwoWheeler: the same four wheel probes (pairs 18 cm apart) on a narrow box body, a roll-only balance torque, visuals (lean, fork, wheels, rider pose) computed in UpdateTwoWheelerVisuals. AIstanbulGameMode::FindMotorcycleSpot picks the spawn spot with box sweeps.
- UStreetPropSubsystem: reads the generated instanced meshes at BeginPlay (no per-frame actor searches), keeps 15 m grids of props, benches and trees, swaps an instance for an AIstanbulStreetProp rigid body on contact, moves one AIstanbulSeatSpot to the nearest bench and a pool of 24 capsules to the nearest tree trunks.
