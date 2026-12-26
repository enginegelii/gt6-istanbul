# BUILD INSTRUCTIONS

Requirements: Unreal Engine 5.8 (Epic Games Launcher), Visual Studio 2022 17.8+ or 2026 with the
"Game development with C++" workload, Windows SDK 10.0.19041+, Git LFS.

## Build from command line
```
Tools\Build\BuildEditor.bat
```
(equivalent to `Engine\Build\BatchFiles\Build.bat IstanbulLivingCityEditor Win64 Development -Project=<path>\IstanbulLivingCity.uproject`)

## First-time content setup (local only)
```
powershell -ExecutionPolicy Bypass -File Tools\AssetPipeline\import_epic_mannequin.ps1
```
Regenerate project-owned assets (optional, already committed):
```
UnrealEditor-Cmd.exe IstanbulLivingCity.uproject -run=pythonscript -script=<abs>\Tools\UnrealPython\create_input_assets.py -nullrhi -unattended
UnrealEditor-Cmd.exe IstanbulLivingCity.uproject -ExecutePythonScript="<abs>\Tools\UnrealPython\create_test_map.py" -nullrhi -unattended
UnrealEditor-Cmd.exe IstanbulLivingCity.uproject -ExecutePythonScript="<abs>\Tools\UnrealPython\create_water_map.py" -nullrhi -unattended
```

## Open in editor
Double-click `IstanbulLivingCity.uproject`. If asked to rebuild modules, click **Yes**.

## Headless verification
```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" IstanbulLivingCity.uproject -run=pythonscript -script=<abs path>\Tools\UnrealPython\verify_project.py -nullrhi -unattended -stdout
```
Look for `ILC_VERIFY gamemode_class=IstanbulGameMode` and `Success - 0 error(s)`.

## Generate Visual Studio solution
Right-click `IstanbulLivingCity.uproject` → *Generate Visual Studio project files*.

## Automated gameplay test
```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" IstanbulLivingCity.uproject /Game/Maps/Dev/L_CharacterTest -game -nullrhi -unattended -nosound -ExecCmds="Automation RunTests Istanbul.Character" -TestExit="Automation Test Queue Empty" -log
```
Look for `Test Completed. Result={Success} ... Istanbul.Character.Gameplay`.

Water and boat test (map `/Game/Maps/Dev/L_WaterTest`):
```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" IstanbulLivingCity.uproject /Game/Maps/Dev/L_WaterTest -game -nullrhi -unattended -nosound -ExecCmds="Automation RunTests Istanbul.Water" -TestExit="Automation Test Queue Empty" -log
```
Look for `Test Completed. Result={Success} ... Istanbul.Water.SwimAndBoat`.

To play the water map: open the project, Content Browser -> Content/Maps/Dev/L_WaterTest, then Play.

## Galata map (geodata pipeline)
Requires internet access the first time (OpenStreetMap + Copernicus DEM; ~20 MB). Python 3 with numpy, scipy and requests.
```
cd Tools\GIS
python fetch_osm.py
python fetch_dem.py
python build_galata_dataset.py
cd ..\..
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" IstanbulLivingCity.uproject -ExecutePythonScript="<abs>\Tools\UnrealPython\create_galata_map.py" -nullrhi -unattended
```
The game and editor now start on `/Game/Maps/L_Galata`.

Galata test (about 3 minutes, the character really walks 600 m):
```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" IstanbulLivingCity.uproject /Game/Maps/L_Galata -game -nullrhi -unattended -nosound -ExecCmds="Automation RunTests Istanbul.Galata" -TestExit="Automation Test Queue Empty" -log
```

Rendered screenshots (real GPU rendering, off-screen window; output in `Documentation/Screenshots`):
```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" IstanbulLivingCity.uproject /Game/Maps/L_Galata -game -RenderOffscreen -ResX=1600 -ResY=900 -windowed -unattended -nosound -ExecCmds="Automation RunTests Istanbul.Visual" -TestExit="Automation Test Queue Empty"
```

## Istanbul city map (default map since 2026-12-26)
One-time setup (internet needed; about 500 MB of local data, 330 MB of imported assets):
```
python -m venv Tools\.venv
Tools\.venv\Scripts\pip install numpy scipy shapely mapbox-earcut pillow requests
Tools\.venv\Scripts\python Tools\GIS\fetch_osm_region.py        (OpenStreetMap, region in Tools\GIS\bogaz_config.json)
Tools\.venv\Scripts\python Tools\GIS\fetch_dem.py               (Copernicus GLO-30)
Tools\.venv\Scripts\python Tools\AssetPipeline\fetch_textures.py (27 CC0 texture sets from Poly Haven)
```
Sehri yeniden uretme / regenerate the city (about 2 minutes) and build the Unreal map (about 6 minutes the first time):
```
cd Tools\City
..\.venv\Scripts\python geodata.py
..\.venv\Scripts\python textures.py
..\.venv\Scripts\python city.py
..\.venv\Scripts\python vehicles.py
cd ..\..
set ILC_STAGE=textures,materials,meshes,map
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" <abs>\IstanbulLivingCity.uproject -ExecutePythonScript="<abs>\Tools\UnrealPython\create_city_map.py" -nullrhi -unattended
```
`ILC_STAGE=map` rebuilds only the level; `ILC_MESH_FILTER=Kit_CAR,Kit_BOAT` limits the mesh stage to names with these prefixes.

City test (drive, traffic, people; about 45 s) and screenshots (`-IstShots=Player,Street` limits the views):
```
UnrealEditor-Cmd.exe IstanbulLivingCity.uproject /Game/Maps/L_Istanbul -game -nullrhi -unattended -nosound -ExecCmds="Automation RunTests Istanbul.City" -TestExit="Automation Test Queue Empty" -log
UnrealEditor-Cmd.exe IstanbulLivingCity.uproject /Game/Maps/L_Istanbul -game -RenderOffscreen -ResX=1600 -ResY=900 -windowed -unattended -nosound -ExecCmds="Automation RunTests Istanbul.Visual" -TestExit="Automation Test Queue Empty"
```
Building while a game or editor window of this project is open fails (the DLL is locked, Live Coding blocks UBT). Close it first.

## Audio, motorcycle and realistic people (local content, 2026-12-26)
Generated or third-party content is not in the repository. To recreate it on a fresh checkout:
1. Sounds: `Tools\.venv\Scripts\python.exe Tools\Audio\make_audio.py` (writes WAV files to Tools/Audio/out), then `UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript=Tools/UnrealPython/import_audio.py -nullrhi -unattended` (creates /Game/Audio/Generated).
2. Motorcycle meshes: `python Tools/City/vehicles.py`, then create_city_map.py with `ILC_STAGE=meshes` and `ILC_MESH_FILTER=Kit_MOTO`.
3. Clothing material: create_city_map.py with `ILC_STAGE=cloth` (creates /Game/City/Materials/M_ClothTint; also part of the materials stage).
4. Realistic people (optional): copy a MetaHuman into Content/MetaHumans so that /Game/MetaHumans/Kellan/BP_Kellan exists (Epic's Game Animation Sample contains it). The HairStrands, RigLogic, LiveLink and LiveLinkControlRig plugins are enabled for it. Without this folder the game uses the mannequin.
Tests: `-ExecCmds="Automation RunTests Istanbul.City"` on /Game/Maps/L_Istanbul; staged close-ups: `Automation RunTests Istanbul.Visual -IstShots=Sc_Moto,Sc_MotoRide,Sc_Sit,Sc_Knock,Sc_PlayerFace,Sc_People`.
