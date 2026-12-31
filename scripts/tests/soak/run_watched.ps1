# One live soak stage (M06-T01) with the independent watcher beside it. It kills explorer.exe:
# run only with the user's approval for this run (D-018).
param(
    [Parameter(Mandatory)][int]$Restarts,
    [Parameter(Mandatory)][int]$Items,
    [Parameter(Mandatory)][string]$RunDir,
    [Parameter(Mandatory)][string]$Baseline,
    [Parameter(Mandatory)][string]$Approval,
    [string]$Tool = "out\regression-20261231\tests\WorkspaceSoakTool.exe",
    [string]$QtBin = "E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64\bin"
)
$ErrorActionPreference = 'Stop'
if (Test-Path $RunDir) { throw "run dir already exists (it holds a backup): $RunDir" }
New-Item -ItemType Directory $RunDir | Out-Null
$watcher = Join-Path $PSScriptRoot 'desktop_watcher.py'

& python $watcher diff $Baseline
if ($LASTEXITCODE -ne 0) { throw "icons already differ from the baseline; not starting" }

$env:PATH = "$QtBin;$env:PATH"
$env:MOTIVA_SOAK_LIVE = 'I_HAVE_APPROVAL'
$watch = Start-Process python -PassThru -WindowStyle Hidden -ArgumentList @(
    "`"$watcher`"", 'watch', "`"$Baseline`"", '--run-dir', "`"$RunDir`"")
try {
    & $Tool --live --run-dir $RunDir --approval $Approval --restarts $Restarts --items $Items |
        Set-Content (Join-Path $RunDir 'tool-output.json')
    $toolExit = $LASTEXITCODE
} finally {
    New-Item -ItemType File (Join-Path $RunDir 'WATCH-END') | Out-Null
    $watch | Wait-Process -Timeout 30
    $env:MOTIVA_SOAK_LIVE = $null
}
Start-Sleep -Seconds 10
& python $watcher diff $Baseline
$diffExit = $LASTEXITCODE
"STAGE DONE restarts=$Restarts items=$Items toolExit=$toolExit diffExit=$diffExit" |
    Tee-Object (Join-Path $RunDir 'result.txt')
