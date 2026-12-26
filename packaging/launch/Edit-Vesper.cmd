@echo off
cd /d "%~dp0"
GazeStudio.exe --map assets/Vesper.glb --project studio/projects/Vesper.gaze
if errorlevel 1 pause
