@echo off
cd /d "%~dp0"
PhysicsDemo.exe --salvage
if errorlevel 1 pause
