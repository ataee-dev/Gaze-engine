$ErrorActionPreference = 'Stop'
& "$PSScriptRoot/build-windows.ps1"
$stage = Join-Path $PSScriptRoot "out/$([guid]::NewGuid())/Gaze-Windows-x64"
cmake --install out/windows --config Release --prefix "$stage"
if ($LASTEXITCODE) { throw 'Install failed' }
foreach ($file in 'GazeStudio.exe','GazeEngine.exe','Solis.exe','Vesper.exe','plugins/halation.dll','assets/Solis.glb','assets/Vesper.glb') {
    if (!(Test-Path "$stage/$file")) { throw "Missing $file" }
}
Compress-Archive -Path $stage -DestinationPath out/Gaze-Windows-x64.zip -Force
