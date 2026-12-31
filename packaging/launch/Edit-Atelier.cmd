@echo off
cd /d "%~dp0"
GazeStudio.exe --map assets/Atelier.glb --project studio/projects/Atelier.gaze
if errorlevel 1 pause
