@echo off
call "C:\Program Files\Epic Games\UE_5.2\Engine\Build\BatchFiles\Build.bat" MyBossRushEditor Win64 Development "-Project=%~dp0..\MyBossRush.uproject" -WaitMutex -NoLiveCoding -NoHotReloadFromIDE -NoDebugInfo
exit /b %errorlevel%
