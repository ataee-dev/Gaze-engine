param([Parameter(Mandatory)][string]$Frames, [Parameter(Mandatory)][string]$Output)
$ErrorActionPreference = 'Stop'
$fps = [int](Get-Content -LiteralPath (Join-Path $Frames 'fps.txt') -Raw)
if ($fps -lt 1 -or $fps -gt 240) { throw 'Invalid frame rate' }
$encoder = (Get-Command ffmpeg.exe -CommandType Application).Source
& $encoder -nostdin -n -framerate $fps -i (Join-Path $Frames 'frame-%06d.png') -c:v libx264 -pix_fmt yuv420p -crf 17 $Output
if ($LASTEXITCODE) { throw 'Video export failed' }
