# Copies Epic's free template mannequin (Manny/Quinn, Unarmed animations, ABP_Unarmed)
# from the local UE 5.8 installation into Content/Characters/Mannequins.
# This content is Epic Games template content: usable in Unreal Engine projects under the
# Unreal Engine EULA, but it is excluded from the public Git repository (see .gitignore).
param([string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.8")
$src = Join-Path $EngineRoot "Templates\TemplateResources\High\Characters\Content\Mannequins"
$dst = Join-Path $PSScriptRoot "..\..\Content\Characters\Mannequins"
if (-not (Test-Path $src)) { Write-Error "Template content not found: $src"; exit 1 }
New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
Copy-Item -Recurse -Force $src (Split-Path $dst)
Write-Host "Mannequin content copied to $dst"
