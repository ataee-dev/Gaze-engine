Gaze Engine | x64 preview
Extract the whole directory. Windows 10/11 with an OpenGL 4.5 driver is required.
Validation on native Windows hardware is pending. Run config/validate.ps1 in PowerShell to check captures.
Solis.exe opens the lake. Vesper.exe starts the driving game (WASD, H for help).
GazeStudio.exe edits the scene. GazeEngine.exe plays a timeline with Lua.
Example: GazeEngine.exe --map assets/Vesper.glb --project studio/projects/Vesper.gaze
All programs accept --quality low, medium, high, ultra or cinematic.
Only load trusted scripts and DLLs. FFmpeg is optional for encoding exported frames.

Open Edit-Atelier.cmd, Edit-Salvage.cmd or Edit-Vesper.cmd for the example projects.
In Studio select a shot, open the camera inspector and expand Graphics.
Use config/encode.ps1 -Frames PATH -Output movie.mp4 with FFmpeg on PATH.
Crash diagnostics for unhandled Windows exceptions go to %TEMP%/Gaze-crash.log.
This preview is unsigned. Use a current graphics driver. Start with --quality high.

0.4 preview
PhysicsDemo.exe opens the breakable crate stack. Play-Salvage.cmd opens the yard.
Use WASD and mouse, E/Q to move up/down. Left click fires, right drag grabs.
C/F adjusts reach. Space pauses. N steps. R resets. Escape exits.
Edit-Lab.cmd opens the Lua rigid-body project in Studio.
Vesper.exe --weather rain --traffic adds four non-colliding pace cars.
See Preview04.md for limitations. Jolt is included under the MIT license in licenses/Jolt.txt.
