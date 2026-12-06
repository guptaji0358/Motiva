# The ONLY restore path of the live test. Runs as a separate hidden process, so it still
# runs when the test script throws, is killed or hangs. Exit state is written to restore.txt.
param([Parameter(Mandatory)][string]$Backup, [int]$WaitPid = 0, [int]$TimeoutSec = 1200)
$ErrorActionPreference = 'Continue'
$out = Join-Path $Backup 'restore.txt'
function Say($m) { "$(Get-Date -Format HH:mm:ss.fff) $m" | Add-Content $out }
$info = Get-Content (Join-Path $Backup 'info.json') -Raw | ConvertFrom-Json

if ($WaitPid) {
    $p = Get-Process -Id $WaitPid -ErrorAction SilentlyContinue
    if ($p -and -not $p.WaitForExit($TimeoutSec * 1000)) { Say 'test timed out - stopping it'; Stop-Process -Id $WaitPid -Force }
}
Get-Process Motiva -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2

reg delete 'HKCU\Software\Motiva' /f 2>&1 | Out-Null
reg import "$Backup\motiva.reg" 2>&1 | Out-Null
$regOk = $LASTEXITCODE -eq 0
Copy-Item "$Backup\libraries\*" $info.libraries -Recurse -Force
Copy-Item "$Backup\recovery-state.json" $info.recovery -Force

# Verify before Motiva starts again and rewrites its own files.
reg export 'HKCU\Software\Motiva' "$Backup\after.reg" /y | Out-Null
$regSame = (Get-FileHash "$Backup\after.reg").Hash -eq (Get-FileHash "$Backup\motiva.reg").Hash
$libBad = @(Get-ChildItem "$Backup\libraries" -Recurse -File | Where-Object {
        $live = Join-Path $info.libraries $_.FullName.Substring("$Backup\libraries".Length + 1)
        -not (Test-Path $live) -or (Get-FileHash $live).Hash -ne (Get-FileHash $_.FullName).Hash })
$recSame = (Get-FileHash $info.recovery).Hash -eq (Get-FileHash "$Backup\recovery-state.json").Hash
Say "verify: regImport=$regOk registryIdentical=$regSame librariesDiffering=$($libBad.Count) recoveryIdentical=$recSame"

if ($info.exe) {
    Start-Process $info.exe -ArgumentList '--autostart'
    Start-Sleep -Seconds 12
    Start-Process $info.exe   # second launch = recover/attach the wallpaper
    Start-Sleep -Seconds 10
}
$again = @(Get-Process Motiva -ErrorAction SilentlyContinue).Path
Say "running again: $($again -join ';')"
if ($info.exe -and -not $again) { Say "WARNING: Motiva did not restart - start $($info.exe) yourself" }
Say 'RESTORE FINISHED'
