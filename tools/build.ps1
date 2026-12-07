# Builds larp-presence.dll with MinGW-w64 (any g++ on PATH, or pass -Gxx).
#   .\tools\build.ps1 [-Gxx <path to g++.exe>] [-Out <folder>]
param(
    [string]$Gxx = "",
    [string]$Out = (Join-Path $PSScriptRoot "..\dist")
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
if (-not $Gxx) { throw "no g++ found: install MinGW-w64 (winlibs is fine) and put it on PATH, or pass -Gxx" }
$Gxx = (Resolve-Path $Gxx).Path
New-Item -ItemType Directory -Force $Out | Out-Null

$src = Get-ChildItem (Join-Path $root "src") -Filter *.cpp | ForEach-Object { $_.FullName }
$out = Join-Path $Out "larp-presence.dll"
$args = @(
    "-shared", "-O2", "-std=c++20", "-Wall", "-Wextra", "-Wno-unused-parameter",
    "-D_WIN32_WINNT=0x0A00", "-DWIN32_LEAN_AND_MEAN",
    "-static", "-static-libgcc", "-static-libstdc++",
    "-o", $out
) + $src + @("-lpsapi", "-luser32", "-lkernel32", "-Wl,--no-insert-timestamp")
Write-Host "g++: $Gxx"
Write-Host "out: $out"
& $Gxx @args
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
$item = Get-Item $out
Write-Host ("built {0} ({1:N0} bytes)" -f $item.FullName, $item.Length)
