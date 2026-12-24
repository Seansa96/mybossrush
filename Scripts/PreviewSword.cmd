@echo off
setlocal
pushd "%~dp0..\Saved\FreePresentationVerification" || exit /b 1
echo Choose auto-attack speed: 1 normal, 2 double, 3 triple, 4 quadruple
choice /c 1234 /n
set "speed=%errorlevel%"
start "Sword preview" "C:\Program Files\Epic Games\UE_5.2\Engine\Binaries\Win64\UnrealEditor.exe" "%CD%\MyBossRush.uproject" "/Game/Testing/Encounter?game=/Game/Blueprints/Encounter/BP_EncounterGameMode.BP_EncounterGameMode_C" -game -windowed -ResX=1280 -ResY=720 -PreviewAutoSpeed=%speed%
popd
