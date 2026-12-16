# Builds and runs the M06-T03 scale benchmark. Touches only the build folder and %TEMP%.
#   pwsh scripts/tests/scale-bench/run.ps1                       # everything, 500 and 5000
#   pwsh scripts/tests/scale-bench/run.ps1 --sizes 500 --no-shell
[CmdletBinding(PositionalBinding = $false)]
param(
    [string]$QtKit = 'C:\Qt\6.12.1\mingw_64',
    [string]$MinGW = 'C:\Qt\Tools\mingw1510_64',
    [string]$BuildDir = (Join-Path $env:TEMP 'motiva-scale-bench-build'),
    [Parameter(ValueFromRemainingArguments)][string[]]$BenchArgs
)
$ErrorActionPreference = 'Stop'
$env:PATH = "$MinGW\bin;$QtKit\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;$env:PATH"
cmake -S $PSScriptRoot -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$QtKit"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build $BuildDir
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& "$BuildDir\WorkspaceScaleBench.exe" @BenchArgs
exit $LASTEXITCODE
