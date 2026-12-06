# Live occlusion test and benchmark on the real desktop. Stops the running Motiva,
# runs each build in each audio mode, and Restore-Motiva.ps1 (separate process) puts
# settings, libraries and the running app back. It takes over the screen: do not use
# the PC meanwhile. Start it hidden so a caller's timeout cannot kill it:
#   Start-Process pwsh -WindowStyle Hidden -ArgumentList '-File',<this>,'-Video',<mp4>,'-Builds','name=path\Motiva.exe'
param(
    [Parameter(Mandatory)][string]$Video,
    [Parameter(Mandatory)][string[]]$Builds,     # name=exe[;ENV=1]
    [string]$OutDir = (Join-Path $PSScriptRoot "..\..\..\out\livetest-runs\$(Get-Date -Format yyyyMMdd-HHmmss)")
)
$ErrorActionPreference = 'Stop'
$null = New-Item -ItemType Directory -Force $OutDir
$OutDir = (Resolve-Path $OutDir).Path
$bk = Join-Path $OutDir 'backup'
$null = New-Item -ItemType Directory -Force $bk
$out = Join-Path $OutDir 'result.txt'
$log = "$env:TEMP\Motiva.log"
function Say($m) { "$(Get-Date -Format HH:mm:ss.fff) $m" | Add-Content $out }

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Native {
    [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    public static void WinChord(byte key, bool shift) {
        if (shift) keybd_event(0x10, 0, 0, UIntPtr.Zero);
        keybd_event(0x5B, 0, 0, UIntPtr.Zero); keybd_event(key, 0, 0, UIntPtr.Zero);
        keybd_event(key, 0, 2, UIntPtr.Zero); keybd_event(0x5B, 0, 2, UIntPtr.Zero);
        if (shift) keybd_event(0x10, 0, 2, UIntPtr.Zero);
    }
}
'@
[void][Native]::SetProcessDpiAwarenessContext([IntPtr](-4))
$full = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$ScrW = $full.Width; $ScrH = $full.Height

function Pump($ms) { $w = [Diagnostics.Stopwatch]::StartNew(); while ($w.ElapsedMilliseconds -lt $ms) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 10 } }
$script:forms = @()
function Cover($x, $y, $cw, $ch) {
    $f = New-Object System.Windows.Forms.Form
    $f.StartPosition = 'Manual'; $f.BackColor = 'White'; $f.Text = 'motiva livetest'
    $f.Bounds = New-Object System.Drawing.Rectangle ([int]$x), ([int]$y), ([int]$cw), ([int]$ch)
    $f.TopMost = $true; $f.Show(); $f.Activate(); Pump 100; $f.TopMost = $false
    $script:forms += $f; $f
}
function CloseAll { foreach ($f in $script:forms) { if (-not $f.IsDisposed) { $f.Close() } }; $script:forms = @() }

# Five patches of the composed screen, away from the icon column.
$points = @(@(0.35, 0.3), @(0.65, 0.3), @(0.5, 0.5), @(0.35, 0.7), @(0.65, 0.7))
function Sample {
    $kinds = ''; $sig = ''
    foreach ($p in $points) {
        $b = New-Object System.Drawing.Bitmap 4, 4; $g = [System.Drawing.Graphics]::FromImage($b)
        $g.CopyFromScreen([int]($ScrW * $p[0]), [int]($ScrH * $p[1]), 0, 0, $b.Size)
        $c = $b.GetPixel(1, 1); $g.Dispose(); $b.Dispose()
        $kinds += if ($c.R -lt 8 -and $c.G -lt 8 -and $c.B -lt 8) { 'K' } elseif ($c.R -gt 250 -and $c.G -gt 250 -and $c.B -gt 250) { 'W' } else { 'v' }
        $sig += '{0:x2}{1:x2}{2:x2}' -f $c.R, $c.G, $c.B
    }
    [pscustomobject]@{ kinds = $kinds; sig = $sig }
}
# firstPictureMs: no test window left on the patches. firstChangeMs: the picture then moved
# (an upper bound on how long a held frame stayed up; the sampling period limits precision).
function Watch($name, $ms) {
    $others = Foreign
    $w = [Diagnostics.Stopwatch]::StartNew(); $n = 0; $black = 0; $changes = 0; $last = $null; $first = -1; $moved = -1
    while ($w.ElapsedMilliseconds -lt $ms) {
        [System.Windows.Forms.Application]::DoEvents()
        $t = $w.ElapsedMilliseconds; $s = Sample; $n++
        if ($s.kinds.Contains('K')) { $black++ }
        if ($s.kinds -notmatch '[WK]') {
            if ($first -lt 0) { $first = $t } elseif ($s.sig -ne $last) { $changes++; if ($moved -lt 0) { $moved = $t } }
            $last = $s.sig
        }
    }
    Say "watch[$name] samples=$n periodMs=$([int]($ms / [Math]::Max(1, $n))) anyBlackPatch=$black firstPictureMs=$first firstChangeMs=$moved changes=$changes foreignWindows=$others"
}

function GpuSample($procIds) {
    $r = @{ g3d = 0.0; dec = 0.0; dwm = 0.0 }
    $samples = (Get-Counter '\GPU Engine(*)\Utilization Percentage' -ErrorAction SilentlyContinue).CounterSamples
    foreach ($s in $samples) {
        if ($s.InstanceName -notmatch '^pid_(\d+)_.*engtype_(.+)$') { continue }
        $id = [int]$Matches[1]; $eng = $Matches[2]
        if ($id -eq $procIds.app -and $eng -eq '3d') { $r.g3d += $s.CookedValue }
        elseif ($id -eq $procIds.app -and $eng -like 'videodecode*') { $r.dec += $s.CookedValue }
        elseif ($id -eq $procIds.dwm -and $eng -eq '3d') { $r.dwm += $s.CookedValue }
    }
    $r
}
# Windows that are not this test's own: any of them on screen makes a measurement suspect.
function Foreign {
    (Get-Process | Where-Object { $_.Id -ne $PID -and $_.MainWindowHandle -ne 0 -and $_.ProcessName -ne 'Motiva' -and
            [Native]::IsWindowVisible($_.MainWindowHandle) -and -not [Native]::IsIconic($_.MainWindowHandle) }).ProcessName -join ','
}
function Measure-Load($name, $seconds) {
    Say "foreignWindows[$name]=$(Foreign)"
    $ids = @{ app = $script:app; dwm = (Get-Process dwm | Select-Object -First 1).Id }
    $p = Get-Process -Id $ids.app; $cpu = $p.TotalProcessorTime.TotalSeconds; $w = [Diagnostics.Stopwatch]::StartNew()
    $g = @(); while ($w.Elapsed.TotalSeconds -lt $seconds) { $g += , (GpuSample $ids); Pump 200 }
    $p.Refresh()
    $avg = { param($k) ($g | ForEach-Object { $_[$k] } | Measure-Object -Average).Average }
    Say ('load[{0}] cpuOfOneCore={1:N1}% gpu3d={2:N1}% gpuDecode={3:N1}% dwm3d={4:N1}% workingSetMB={5} gpuSamples={6}' -f $name,
        (100 * ($p.TotalProcessorTime.TotalSeconds - $cpu) / $w.Elapsed.TotalSeconds), (& $avg g3d), (& $avg dec), (& $avg dwm),
        [int]($p.WorkingSet64 / 1MB), $g.Count)
}
function LogSince { $l = Get-Content $log; if ($l.Count -gt $script:since) { $l[$script:since..($l.Count - 1)] }; $script:since = $l.Count }
function Mark($name) {
    Say "--- $name"
    LogSince | Where-Object { $_ -match '\[Occlusion\]|\[Verify\]|Wallpaper recovery|\[ERROR\]|Present failed|\[WARN\].*D3D' } |
        ForEach-Object { Say "  log: $($_.Substring(11))" }
}

function Run-Scenarios($label, $exe, $muted, $volume) {
    Say "===== $label ====="
    Set-ItemProperty 'HKCU:\Software\Motiva\Motiva\video' -Name muted -Value $muted
    Set-ItemProperty 'HKCU:\Software\Motiva\Motiva\video' -Name volume -Value $volume -Type DWord
    Set-ItemProperty 'HKCU:\Software\Motiva\Motiva\video' -Name loop -Value 'true'
    $script:since = (Get-Content $log).Count
    $script:app = (Start-Process $exe -ArgumentList '--autostart', '--set-background', "`"$Video`"" -PassThru).Id
    [Native]::WinChord(0x4D, $false) # Win+M
    Pump 9000; Mark 'started'
    Watch 'desktop visible' 2000; Measure-Load '1 fully visible' 10; Mark '1'

    $null = Cover ($ScrW * 0.1) ($ScrH * 0.1) ($ScrW * 0.2) ($ScrH * 0.2); Pump 3000; Measure-Load '2 small window' 8; Mark '2'; CloseAll; Pump 1000
    $null = Cover 0 0 ($ScrW / 2) $ScrH; Pump 3000; Measure-Load '3 half covered' 8; Mark '3'; CloseAll; Pump 1000

    $null = Cover 0 0 ($ScrW * 0.6) ($ScrH * 0.7); $null = Cover ($ScrW * 0.4) ($ScrH * 0.2) ($ScrW * 0.6) ($ScrH * 0.8); $null = Cover 0 ($ScrH * 0.6) ($ScrW * 0.5) ($ScrH * 0.4)
    Pump 3000; Measure-Load '4 overlapping windows' 8; Mark '4'; CloseAll; Pump 1000

    $f = Cover 0 0 $ScrW $ScrH; $f.WindowState = 'Maximized'; Pump 5000; Measure-Load '5 fully covered' 10; Mark '5'
    CloseAll; Watch 'cover closed' 1500; Mark '5 closed'

    $f = Cover 0 0 $ScrW $ScrH; Pump 3000
    for ($i = 0; $i -lt 15; $i++) { $f.Left = 0; Pump 120; $f.Left = [int]($ScrW / 2); Pump 120; $f.Left = $ScrW; Pump 120 }
    Watch '6 after rapid moves' 1000; Mark '6'; CloseAll

    $f = Cover 0 0 $ScrW $ScrH; $f.WindowState = 'Maximized'; Pump 4000
    $f.WindowState = 'Minimized'; Watch '7 minimized' 1500
    $f.WindowState = 'Maximized'; $f.Activate(); Pump 4000; Mark '7'

    [Native]::WinChord(0x44, $false); Watch '8 Win+D show' 2000; Measure-Load '8 after Win+D' 5; Mark '8 Win+D'
    [Native]::WinChord(0x44, $false); Pump 4000; Say "  after second Win+D window state=$($f.WindowState)"; Mark '8 Win+D again'
    $f.WindowState = 'Maximized'; $f.Activate(); Pump 4000
    [Native]::WinChord(0x4D, $false); Watch '8 Win+M' 2000; Mark '8 Win+M'
    [Native]::WinChord(0x4D, $true); Pump 1500
    CloseAll
    Get-Process -Id $script:app -ErrorAction SilentlyContinue | Stop-Process -Force
    Pump 2000
}

$running = Get-Process Motiva -ErrorAction SilentlyContinue | Select-Object -First 1
# A deployed copy runs from resources\bin and only starts through the launcher two levels up.
$relaunch = $running.Path
if ($relaunch -and $relaunch.EndsWith('\resources\bin\Motiva.exe')) {
    $launcher = $relaunch.Replace('\resources\bin\Motiva.exe', '\Motiva.exe')
    if (Test-Path $launcher) { $relaunch = $launcher }
}
$info = @{
    exe       = $relaunch
    libraries = "$env:LOCALAPPDATA\Motiva\Motiva\libraries"
    recovery  = "$env:APPDATA\Motiva\Motiva\recovery-state.json"
}
Say "screen=$full monitors=$([System.Windows.Forms.Screen]::AllScreens.Count) backup=$bk"
if ($running) { Stop-Process -Id $running.Id -Force; Pump 2000 }
$info | ConvertTo-Json | Set-Content "$bk\info.json"
reg export 'HKCU\Software\Motiva' "$bk\motiva.reg" /y | Out-Null
Copy-Item $info.libraries "$bk\libraries" -Recurse -Force
Copy-Item $info.recovery "$bk\recovery-state.json" -Force
foreach ($need in 'info.json', 'motiva.reg', 'libraries', 'recovery-state.json') {
    if (-not (Test-Path "$bk\$need")) {
        if ($running) { Start-Process $info.exe -ArgumentList '--autostart' }
        throw "backup incomplete ($need) - nothing was changed"
    }
}
# From here on anything may fail: the watchdog restores when this process ends.
$null = Start-Process pwsh -WindowStyle Hidden -PassThru -ArgumentList '-NoProfile', '-File',
    "`"$PSScriptRoot\Restore-Motiva.ps1`"", '-Backup', "`"$bk`"", '-WaitPid', $PID
Say 'backup done, restore watchdog started'

try {
    foreach ($b in $Builds) {
        $name, $rest = $b -split '=', 2
        $parts = $rest -split ';'
        $set = @($parts | Select-Object -Skip 1)
        foreach ($e in $set) { $k, $v = $e -split '=', 2; Set-Item "env:$k" $v }
        Run-Scenarios "$name / silent" $parts[0] 'true' 0
        Run-Scenarios "$name / audible" $parts[0] 'false' 1
        foreach ($e in $set) { Remove-Item "env:$(($e -split '=')[0])" }
    }
    Say 'TEST DONE'
}
catch { Say "FAILED: $_ at line $($_.InvocationInfo.ScriptLineNumber)"; throw }
finally { CloseAll }
