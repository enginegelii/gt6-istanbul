@echo off
rem Builds the IstanbulLivingCity editor target (Development, Win64).
set UE=C:\Program Files\Epic Games\UE_5.8
call "%UE%\Engine\Build\BatchFiles\Build.bat" IstanbulLivingCityEditor Win64 Development "-Project=%~dp0..\..\IstanbulLivingCity.uproject" -WaitMutex
