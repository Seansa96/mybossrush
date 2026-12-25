@echo off
setlocal
set "PREVIEW=%~dp0..\Saved\FreePresentationVerification\MyBossRush.uproject"
if not exist "%PREVIEW%" (
  echo Courtyard preview is not installed. See Docs/Courtyard.md.
  pause
  exit /b 1
)
start "Codex Courtyard" "C:\Program Files\Epic Games\UE_5.2\Engine\Binaries\Win64\UnrealEditor.exe" "%PREVIEW%" "/Game/Testing/Encounter?game=/Game/Blueprints/Encounter/BP_EncounterGameMode.BP_EncounterGameMode_C" -game -windowed -ResX=1600 -ResY=900 -log
