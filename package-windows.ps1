$ErrorActionPreference = 'Stop'
& "$PSScriptRoot/build-windows.ps1"
$stage = Join-Path $PSScriptRoot "out/$([guid]::NewGuid())/Gaze-Windows-x64"
cmake --install out/windows --config Release --prefix "$stage"
if ($LASTEXITCODE) { throw 'Install failed' }
foreach ($file in 'GazeStudio.exe','GazeEngine.exe','Solis.exe','Vesper.exe','PhysicsDemo.exe','assets/Lab.glb','plugins/halation.dll','assets/Solis.glb','assets/Vesper.glb') {
    if (!(Test-Path "$stage/$file")) { throw "Missing $file" }
}
Copy-Item docs/Preview04.md,docs/Upgrade.md -Destination $stage
Compress-Archive -Path $stage -DestinationPath out/Gaze-Windows-x64.zip -Force
cmake "-DSTAGE=$stage" "-DOUTPUT=$PSScriptRoot/out/Gaze-Setup-x64.exe" -P packaging/windows/Setup.cmake
if ($LASTEXITCODE) { throw 'Installer build failed (NSIS 3.11+ required)' }
