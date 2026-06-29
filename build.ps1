# Guc Izleyici - Windows build script (PowerShell)
# Kullanim:  .\build.ps1        -> derler
#            .\build.ps1 -Run   -> derler ve calistirir
param([switch]$Run)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$build = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $build | Out-Null

$src = Join-Path $root "src\guc_izleyici.c"
$rc  = Join-Path $root "src\guc_izleyici.rc"
$res = Join-Path $build "res.o"
$out = Join-Path $build "GucIzleyici.exe"

Write-Host "[1/2] Kaynak derleniyor (windres)..." -ForegroundColor Cyan
windres $rc -o $res

Write-Host "[2/2] Baglaniyor (gcc)..." -ForegroundColor Cyan
gcc $src $res -o $out -O2 -Wall -mwindows -lgdi32 -lsetupapi -liphlpapi

Write-Host "Tamamlandi: $out" -ForegroundColor Green

if ($Run) { Start-Process $out }
