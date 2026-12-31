$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
cmake --preset windows
if ($LASTEXITCODE) { throw 'Configure failed' }
cmake --build --preset windows --parallel 4
if ($LASTEXITCODE) { throw 'Build failed' }
ctest --preset windows --no-tests=error
if ($LASTEXITCODE) { throw 'Tests failed' }
