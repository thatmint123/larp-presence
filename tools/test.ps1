# Builds and runs every check that does not need the game to be played.
#   .\tools\test.ps1 [-GameExe <path>]
param(
    [string]$Gxx = "",
    [string]$GameExe = ""
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $Gxx) {
    $onPath = Get-Command g++ -ErrorAction SilentlyContinue
    if ($onPath) { $Gxx = $onPath.Source }
}
if (-not $Gxx) {
    foreach ($candidate in @(
        (Join-Path $PSScriptRoot "..\..\tools\mingw\mingw64\bin\g++.exe"),
        (Join-Path $PSScriptRoot "..\tools\mingw\mingw64\bin\g++.exe")
    )) {
        if (Test-Path $candidate) { $Gxx = $candidate; break }
    }
}
if (-not $Gxx) { throw "no g++ found: install MinGW-w64 and put it on PATH, or pass -Gxx" }
$Gxx = (Resolve-Path $Gxx).Path
$build = Join-Path $root "build"
New-Item -ItemType Directory -Force $build | Out-Null
$common = @("-O2", "-std=c++20", "-D_WIN32_WINNT=0x0A00", "-DWIN32_LEAN_AND_MEAN",
            "-static", "-static-libgcc", "-static-libstdc++")
$core = @("game.cpp", "log.cpp", "mem.cpp", "state.cpp", "area.cpp", "area_data.cpp") |
        ForEach-Object { Join-Path $root "src\$_" }
$failed = 0

function Build([string]$out, [string[]]$sources, [string[]]$libs = @()) {
    & $Gxx @common -o (Join-Path $build $out) @sources @libs
    if ($LASTEXITCODE -ne 0) { throw "build of $out failed" }
}

function Run([string]$exe, [string[]]$arguments = @()) {
    Write-Host "`n== $exe ==" -ForegroundColor Cyan
    & (Join-Path $build $exe) @arguments
    if ($LASTEXITCODE -ne 0) { Write-Host "FAILED: $exe ($LASTEXITCODE)" -ForegroundColor Red; $script:failed++ }
}

if (-not $GameExe) {
    $dirFile = Join-Path $env:LOCALAPPDATA "CNF-Larp-Community\game-dir.txt"
    if (Test-Path $dirFile) {
        $GameExe = Join-Path ((Get-Content $dirFile -TotalCount 1).Trim()) "game_scarlett_master.exe"
    }
}

Build "scan_test.exe" (@((Join-Path $root "tests\scan_test.cpp")) + $core) @("-lpsapi", "-luser32", "-lkernel32")
Build "hook_test.exe" (@((Join-Path $root "tests\hook_test.cpp")) + $core) @("-lpsapi", "-luser32", "-lkernel32")
Build "area_test.exe" @((Join-Path $root "tests\area_test.cpp"), (Join-Path $root "src\area.cpp"), (Join-Path $root "src\area_data.cpp"))
Build "presence_test.exe" @((Join-Path $root "tests\presence_test.cpp"), (Join-Path $root "src\presence.cpp"))
Build "discord_test.exe" @((Join-Path $root "tests\discord_test.cpp"), (Join-Path $root "src\discord.cpp"), (Join-Path $root "src\log.cpp"))
Build "mock_discord.exe" @((Join-Path $root "tests\mock_discord.cpp"))
Build "load_test.exe" @((Join-Path $root "tests\load_test.cpp"))

Run "area_test.exe"
Run "presence_test.exe"
Run "hook_test.exe"

Write-Host "`n== discord_test.exe (mock client) ==" -ForegroundColor Cyan
$env:PRESENCE_PIPE = "larp-presence-test"
$mock = Start-Process -FilePath (Join-Path $build "mock_discord.exe") `
    -ArgumentList (Join-Path $build "mock_out.txt"), "4", "larp-presence-test" -PassThru -NoNewWindow
Start-Sleep -Milliseconds 400
& (Join-Path $build "discord_test.exe")
if ($LASTEXITCODE -ne 0) { Write-Host "FAILED: discord_test.exe" -ForegroundColor Red; $script:failed++ }
$mock.WaitForExit(8000) | Out-Null
Remove-Item Env:\PRESENCE_PIPE
$mockLog = Get-Content (Join-Path $build "mock_out.txt") -Raw
if ($mockLog -notmatch "frames=4") { Write-Host "FAILED: the mock client did not see 4 frames" -ForegroundColor Red; $script:failed++ }

if ($GameExe -and (Test-Path $GameExe)) {
    Run "scan_test.exe" @($GameExe)
} else {
    Write-Host "`nscan_test skipped: no game exe (pass -GameExe)" -ForegroundColor Yellow
}

& (Join-Path $root "tools\build.ps1") -Gxx $Gxx | Out-Null
Run "load_test.exe" @((Join-Path $root "dist\larp-presence.dll"))

Write-Host ""
if ($failed -eq 0) { Write-Host "all checks passed" -ForegroundColor Green; exit 0 }
Write-Host "$failed check(s) failed" -ForegroundColor Red
exit 1
