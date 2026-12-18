# ARCHITECTURE

- Engine: UE 5.8.4, single runtime module `IstanbulLivingCity` (`Source/IstanbulLivingCity`).
- Folder layout inside the module follows CLAUDE.md §21 (Core/, Player/, Camera/, Interaction/, Vehicles/, Marine/, AI/, Traffic/, Crowd/, Environment/, Weather/, Time/, Navigation/, Economy/, Missions/, SaveSystem/, UI/). Only `Core/` exists so far.
- Log category: `LogIstanbul` (`IstanbulLivingCity.h`).
- Default game mode: `AIstanbulGameMode` (`Core/IstanbulGameMode.h`), set in `Config/DefaultEngine.ini`.
- Rendering defaults: DX12 / SM6, Lumen GI + reflections, Virtual Shadow Maps, Nanite, TSR.
- Conventions: world-scale 1 uu = 1 cm; systems as components/world subsystems; avoid Tick where possible; content created only via editor/commandlet automation (`Tools/UnrealPython`), never hand-written .uasset/.umap.
