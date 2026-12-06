# RUN FROM AN ELEVATED POWERShell ("Run as administrator"). UNTESTED here: this session is not elevated (see etw/availability_check.txt).
# Records DxgKrnl (flip/present/VSync), DWM-Core (compose), DXGI (Present) and Win32k with QPC timestamps (-ct perf) while the
# existing t1 harness walks visible -> covered -> uncovering. Then converts to CSV for correlation with t1_restore.csv (QPC ns).
param([string]$OutDir = "$PSScriptRoot\..\..\..\..\out\bench-runs\20261206-final-validation\etw")
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force $OutDir | Out-Null
$etl = Join-Path $OutDir "motiva_presentation.etl"
logman create trace motiva_present -o $etl -ct perf -bs 1024 -nb 64 128 -ets `
  -p "Microsoft-Windows-DxgKrnl" 0xFFFFFFFFFFFFFFFF 5 | Out-Null
logman update trace motiva_present -p "Microsoft-Windows-Dwm-Core" 0xFFFFFFFFFFFFFFFF 5 -ets | Out-Null
logman update trace motiva_present -p "Microsoft-Windows-DXGI" 0xFFFFFFFFFFFFFFFF 5 -ets | Out-Null
logman update trace motiva_present -p "Microsoft-Windows-Win32k" 0xFFFFFFFFFFFFFFFF 4 -ets | Out-Null
try {
  $env:MOTIVA_FINAL_DIR = (Resolve-Path $OutDir).Path
  $env:PYTHONPATH = ""
  $v = (Resolve-Path "$PSScriptRoot\..\..\..\..\out\bench-runs\20261206-145145-validation\media\h264_1080p30.mp4").Path
  python "$PSScriptRoot\run_safe.py" -- "$PSScriptRoot\..\t1_display.py" --video $v --trials 10 --seconds 10
} finally {
  logman stop motiva_present -ets | Out-Null
  tracerpt $etl -o "$OutDir\motiva_presentation.csv" -of CSV -y | Out-Null
  Write-Host "ETL: $etl"
}
