@echo off
set "PROJECT=%~dp0..\MyBossRush.uproject"
set "EDITOR=C:\Program Files\Epic Games\UE_5.2\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
  echo Unreal Engine 5.2 was not found at the expected location.
  exit /b 1
)
start "MyBossRush encounter" "%EDITOR%" "%PROJECT%" "/Game/Testing/Encounter?game=/Game/Blueprints/Encounter/BP_EncounterGameMode.BP_EncounterGameMode_C" -game -windowed -ResX=1280 -ResY=720 -log
