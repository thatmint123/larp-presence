# Installs (or removes) vi-presence into the larp / CNF Larp mods folder.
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
$dll = Join-Path $here "vi-presence.dll"
$ini = Join-Path $here "presence.ini"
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
        Write-Host "Copy vi-presence.dll and presence.ini into your launcher's mods folder by hand,"
        Write-Host "or run:  install.cmd -Target `"C:\path\to\mods`""
        exit 1
    }
    $Target = $candidates[0]
}

if ($Uninstall) {
    if (-not (Test-Path $Target)) { Write-Host "Nothing at $Target"; exit 0 }
    foreach ($name in @("vi-presence.dll", "vi-presence.log", "vi-presence-notice.txt")) {
        $path = Join-Path $Target $name
        if (Test-Path $path) { Remove-Item -LiteralPath $path -Force; Write-Host "removed $path" }
    }
    $assetDir = Join-Path $Target "vi-presence-assets"
    if (Test-Path $assetDir) { Remove-Item -LiteralPath $assetDir -Recurse -Force; Write-Host "removed $assetDir" }
    $kept = Join-Path $Target "presence.ini"
    if (Test-Path $kept) { Write-Host "kept $kept (delete it too for a clean removal)" }
    exit 0
}

if (-not (Test-Path $dll)) {
    Write-Host "vi-presence.dll is not next to this script. Extract the whole zip first." -ForegroundColor Red
    exit 1
}
New-Item -ItemType Directory -Force $Target | Out-Null
Copy-Item -LiteralPath $dll -Destination (Join-Path $Target "vi-presence.dll") -Force
if ((Test-Path $ini) -and ($Force -or -not (Test-Path (Join-Path $Target "presence.ini")))) {
    Copy-Item -LiteralPath $ini -Destination (Join-Path $Target "presence.ini") -Force
}
if (Test-Path $assets) {
    $assetDir = Join-Path $Target "vi-presence-assets"
    New-Item -ItemType Directory -Force $assetDir | Out-Null
    Copy-Item -Path (Join-Path $assets "*.png") -Destination $assetDir -Force
}

Write-Host ""
Write-Host "Installed vi-presence into:" -ForegroundColor Green
Write-Host "  $Target"
Write-Host ""
Write-Host "Next:"
Write-Host "  1. Create a Discord application (discord.com/developers/applications), copy its"
Write-Host "     Application ID into presence.ini (app_id = ...)."
Write-Host "  2. Upload the PNGs from vi-presence-assets as Rich Presence Art Assets."
Write-Host "  3. Start the game as usual. Everything that happens is in vi-presence.log."
