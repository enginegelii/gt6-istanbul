# CURRENT TASK
The game now runs on the generated city map `/Game/Maps/L_Istanbul` (Karakoy/Galataport waterfront start, Galata, Galata Bridge, Eminonu,
Sultanahmet, Maiden's Tower, Uskudar shore) with drivable cars, lane traffic, pedestrians and simit vendors (2026-12-26).

Relevant files: `Tools/City/*` (offline generator), `Tools/UnrealPython/create_city_map.py` (import + map build),
`Source/IstanbulLivingCity/Vehicles/IstanbulCar.*`, `Traffic/TrafficWorldSubsystem.*`, `Crowd/*`, `Economy/EconomySubsystem.h`,
`Tests/IstanbulCityTests.cpp`, `Tests/IstanbulScreenshotTests.cpp`.

State of the real project binaries: the new C++ was compiled and tested in a scratch copy of the project (junctions to Source/Config/Content/Tools)
because the owner's game window was open and locked the DLL. `Oyunu_Baslat.bat` now builds before it starts the game.

Next actionable steps:
1. Owner plays the map; collect feedback (driving feel, traffic density, look of people and cars).
2. Characters: replace the mannequins (pedestrians and player) with real people; add vault/mantle, getting hit, sitting, phone.
3. Day/night and weather system driving `MPC_City` (Night, Wet), street lights, window lights.
4. Wire the generated motorboat hull into `AIstanbulBoat`; ferries; docking points on the new map (`city.json` `landing`).
5. World Partition / streaming, HLODs, performance profiling (nothing has been profiled yet).
6. Fix list in KNOWN_ISSUES.md (ground height at Galata, view "GalataStreet" camera inside a building, dark shadow sides).

## 2026-12-26 (second pass): music, motorcycle, realistic people and objects — delivered
Files: Source/IstanbulLivingCity/{Audio,Characters}/, Environment/StreetPropSubsystem.*, Vehicles/IstanbulCar.*, Core/IstanbulGameMode.*, Tests/IstanbulCityTests.cpp, Tests/IstanbulScreenshotTests.cpp, Tools/Audio/make_audio.py, Tools/UnrealPython/import_audio.py, Tools/City/vehicles.py.
Next actionable steps:
1. Have the music listened to and adjust the mix or the arrangement from feedback (Tools/Audio/make_audio.py is deterministic, seed 1453).
2. More faces: MetaHumans from the owner's Epic account into Content/MetaHumans, then pick a class per pedestrian in UIstanbulBodyComponent::Setup.
3. Mount and dismount animation for the motorcycle, crash handling, helmet.
4. Profile on an idle GPU (see PERFORMANCE_REPORT.md) and decide the pedestrian LOD budget.
