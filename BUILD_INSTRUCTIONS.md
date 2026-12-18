# BUILD INSTRUCTIONS

Requirements: Unreal Engine 5.8 (Epic Games Launcher), Visual Studio 2022 17.8+ or 2026 with the
"Game development with C++" workload, Windows SDK 10.0.19041+, Git LFS.

## Build from command line
```
Tools\Build\BuildEditor.bat
```
(equivalent to `Engine\Build\BatchFiles\Build.bat IstanbulLivingCityEditor Win64 Development -Project=<path>\IstanbulLivingCity.uproject`)

## Open in editor
Double-click `IstanbulLivingCity.uproject`. If asked to rebuild modules, click **Yes**.

## Headless verification
```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" IstanbulLivingCity.uproject -run=pythonscript -script=<abs path>\Tools\UnrealPython\verify_project.py -nullrhi -unattended -stdout
```
Look for `ILC_VERIFY gamemode_class=IstanbulGameMode` and `Success - 0 error(s)`.

## Generate Visual Studio solution
Right-click `IstanbulLivingCity.uproject` → *Generate Visual Studio project files*.
