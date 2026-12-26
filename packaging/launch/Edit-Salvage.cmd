@echo off
cd /d "%~dp0"
GazeStudio.exe --map assets/Salvage.glb --project studio/projects/Salvage.gaze
if errorlevel 1 pause
