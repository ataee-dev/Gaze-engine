$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$dest = Join-Path $env:TEMP "Gaze-$([guid]::NewGuid())"
New-Item $dest -ItemType Directory | Out-Null
foreach ($app in 'Solis','Vesper','GazeEngine','GazeStudio','PhysicsDemo') {
    $file = "$dest/$app.png"
    if ($app -eq 'GazeStudio') { & "./$app.exe" --plugin plugins/halation.dll --ui-shot $file }
    else { & "./$app.exe" --capture $file }
    if ($LASTEXITCODE -or (Get-Item $file).Length -lt 10000) { throw "$app capture failed" }
}
Write-Output "Review all captures at $dest"
