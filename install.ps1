# Installs (or removes) larp-presence into the larp / CNF Larp mods folder.
#   install.cmd                      installs
#   install.cmd -Uninstall           removes
#   install.cmd -Target <mods dir>   installs somewhere specific
param(
    [switch]$Uninstall,
    [switch]$Force,
    [string]$Target
)
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $PSCommandPath
$dll = Join-Path $here "larp-presence.dll"
$ini = Join-Path $here "larp-presence.ini"
$assets = Join-Path $here "assets"

function Find-ModsFolders {
    $found = New-Object System.Collections.Generic.List[string]
    $cnf = Join-Path $env:LOCALAPPDATA "CNF-Larp-Community"
    if (Test-Path (Join-Path $cnf "bin\larp.exe")) { $found.Add((Join-Path $cnf "mods")) }
    $larp = Join-Path $env:LOCALAPPDATA "larp"
    if (Test-Path (Join-Path $larp "bin\larp.exe")) { $found.Add((Join-Path $larp "mods")) }
    if ($found.Count -eq 0) {
        foreach ($guess in @(
            (Join-Path $env:LOCALAPPDATA "CNF-Larp-Community\mods"),
            (Join-Path $env:LOCALAPPDATA "larp\mods")
        )) {
            $root = Split-Path -Parent $guess
            if (Test-Path $root) { $found.Add($guess) }
        }
    }
    return $found
}

if (-not $Target) {
    $candidates = Find-ModsFolders
    if ($candidates.Count -eq 0) {
        Write-Host "No larp / CNF Larp folder found." -ForegroundColor Yellow
        Write-Host "Copy larp-presence.dll and larp-presence.ini into your launcher's mods folder by hand,"
        Write-Host "or run:  install.cmd -Target `"C:\path\to\mods`""
        exit 1
    }
    $Target = $candidates[0]
}

# Files of the project's first name, removed so two copies of the mod never load.
$oldNames = @("vi-presence.dll", "vi-presence.log")

if ($Uninstall) {
    if (-not (Test-Path $Target)) { Write-Host "Nothing at $Target"; exit 0 }
    foreach ($name in @("larp-presence.dll", "larp-presence.log") + $oldNames) {
        $path = Join-Path $Target $name
        if (Test-Path $path) { Remove-Item -LiteralPath $path -Force; Write-Host "removed $path" }
    }
    foreach ($dir in @("larp-presence-assets", "vi-presence-assets")) {
        $assetDir = Join-Path $Target $dir
        if (Test-Path $assetDir) { Remove-Item -LiteralPath $assetDir -Recurse -Force; Write-Host "removed $assetDir" }
    }
    if (Test-Path (Join-Path $Target "larp-presence.ini")) {
        Write-Host "kept larp-presence.ini (delete it too for a clean removal)"
    }
    exit 0
}

if (-not (Test-Path $dll)) {
    Write-Host "larp-presence.dll is not next to this script. Extract the whole zip first." -ForegroundColor Red
    exit 1
}
New-Item -ItemType Directory -Force $Target | Out-Null
Copy-Item -LiteralPath $dll -Destination (Join-Path $Target "larp-presence.dll") -Force

$targetIni = Join-Path $Target "larp-presence.ini"
if ($Force -or -not (Test-Path $targetIni)) {
    $oldIni = Join-Path $Target "presence.ini"
    if (-not $Force -and (Test-Path $oldIni)) {
        Copy-Item -LiteralPath $oldIni -Destination $targetIni -Force
        Write-Host "kept your settings: presence.ini -> larp-presence.ini"
    } elseif (Test-Path $ini) {
        Copy-Item -LiteralPath $ini -Destination $targetIni -Force
    }
}
if (Test-Path $assets) {
    $assetDir = Join-Path $Target "larp-presence-assets"
    New-Item -ItemType Directory -Force $assetDir | Out-Null
    Copy-Item -Path (Join-Path $assets "*.png") -Destination $assetDir -Force
}

foreach ($name in $oldNames) {
    $path = Join-Path $Target $name
    if (Test-Path $path) {
        try { Remove-Item -LiteralPath $path -Force -ErrorAction Stop; Write-Host "removed the old $name" }
        catch { Write-Host "could not remove the old $name (close the game, then delete it)" -ForegroundColor Yellow }
    }
}
$oldAssets = Join-Path $Target "vi-presence-assets"
if (Test-Path $oldAssets) {
    try { Remove-Item -LiteralPath $oldAssets -Recurse -Force -ErrorAction Stop; Write-Host "removed the old vi-presence-assets" }
    catch { Write-Host "could not remove the old vi-presence-assets (close the game first)" -ForegroundColor Yellow }
}

Write-Host ""
Write-Host "Installed larp-presence into:" -ForegroundColor Green
Write-Host "  $Target"
Write-Host ""
Write-Host "It works as installed. Everything that happens is in larp-presence.log."
Write-Host "Optional: put your own Discord application id in larp-presence.ini (app_id), and"
Write-Host "upload the PNGs from larp-presence-assets as Rich Presence Art Assets."
