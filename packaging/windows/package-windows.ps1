# Stage the Windows download zip from built DLLs (PowerShell).
# Run by .github/workflows/release.yml (and usable locally):
#   pwsh -File packaging/package-windows.ps1 -Version v0.4.0
# Expects build-win/Release/okhor-tip.dll and
# bridge/okhor-bridge.dll and build-win/Release/okhor-tray.exe in the repo root; writes
# dist/okhor-windows-x86_64-<Version>.zip containing both
# DLLs, register/unregister scripts and README.txt.
param(
    [string]$Version = "v0.4.0",
    [string]$OutDir = "dist"
)
$ErrorActionPreference = "Stop"

$tip = "build-win/Release/okhor-tip.dll"
$bridge = "bridge/okhor-bridge.dll"
$tray = "build-win/Release/okhor-tray.exe"
foreach ($f in @($tip, $bridge)) {
    if (-not (Test-Path $f)) { throw "missing $f — build it first" }
}
if (-not (Test-Path $tray)) { throw "missing $tray — build the tray app first (windows/CMakeLists.txt builds okhor-tray)" }

$name = "okhor-windows-x86_64-$Version"
$stage = Join-Path $OutDir $name
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force -Path $stage | Out-Null
Copy-Item $tip $stage
Copy-Item $bridge $stage
Copy-Item $tray $stage
Copy-Item "windows/register-okhor.cmd" $stage
Copy-Item "windows/unregister-okhor.cmd" $stage
Copy-Item "packaging/windows/README.txt" $stage

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$zip = Join-Path $OutDir "$name.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $stage -DestinationPath $zip
Write-Host "wrote $zip"
Get-ChildItem $stage | ForEach-Object { Write-Host "  $($_.Name)" }
