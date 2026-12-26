@echo off
cd /d "%~dp0"
GazeStudio.exe --map assets/Lab.glb --project studio/projects/Lab.gaze
if errorlevel 1 pause
