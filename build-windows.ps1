$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
cmake --preset windows
if ($LASTEXITCODE) { throw 'Configure failed' }
cmake --build --preset windows --parallel 4
if ($LASTEXITCODE) { throw 'Build failed' }
# Windows hosted runners have no hardware OpenGL ICD. Supply Mesa beside
# the *test executables only*. cmake --install never stages these DLLs.
if ($env:GITHUB_ACTIONS -eq 'true') {
    $mesa = Join-Path $env:RUNNER_TEMP 'gaze-mesa'
    $archive = "$mesa.7z"
    Invoke-WebRequest 'https://github.com/pal1000/mesa-dist-win/releases/download/26.3.3/mesa3d-26.3.3-release-msvc.7z' -OutFile $archive
    if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne '13e1eac06eae95235d9fc539479e76249aae620073db2a9f3724c25a4d92f48c') {
        throw 'Mesa archive checksum mismatch'
    }
    & 7z x $archive "-o$mesa" -y | Out-Null
    if ($LASTEXITCODE) { throw 'Mesa extraction failed' }
    $driver = Get-ChildItem $mesa -Recurse -Filter opengl32.dll |
        Where-Object { $_.Directory.Name -eq 'x64' } | Select-Object -First 1
    if (!$driver) { throw 'Missing x64 OpenGL runtime' }
    $env:GALLIUM_DRIVER = 'llvmpipe'
    $env:PATH = "$($driver.DirectoryName);$env:PATH"
    Get-ChildItem out/windows -Recurse -Filter '*.exe' |
        Where-Object { $_.Directory.Name -eq 'Release' } |
        Select-Object -ExpandProperty DirectoryName -Unique |
        ForEach-Object { Copy-Item $driver.FullName -Destination $_ -Force }
    Write-Host 'CTest using Mesa llvmpipe (software renderer)'
}
ctest --preset windows --no-tests=error
if ($LASTEXITCODE) { throw 'Tests failed' }
