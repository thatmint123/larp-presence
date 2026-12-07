# Assembles the release folder and zip from a built DLL.
#   .\tools\package.ps1 [-Version 0.1.0]
param([string]$Version = "0.2.0")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dll = Join-Path $root "dist\larp-presence.dll"
if (-not (Test-Path $dll)) { throw "build the DLL first (tools\build.ps1)" }
$name = "larp-presence-$Version"
$out = Join-Path $root "dist\$name"
if (Test-Path $out) { Remove-Item -LiteralPath $out -Recurse -Force }
New-Item -ItemType Directory -Force $out | Out-Null

Copy-Item $dll $out
Copy-Item (Join-Path $root "larp-presence.ini") $out
Copy-Item (Join-Path $root "README.md") $out
Copy-Item (Join-Path $root "NOTICE.md") $out
Copy-Item (Join-Path $root "LICENSE") $out
Copy-Item (Join-Path $root "install.cmd") $out
Copy-Item (Join-Path $root "install.ps1") $out
Copy-Item (Join-Path $root "uninstall.cmd") $out
Copy-Item (Join-Path $root "assets") (Join-Path $out "assets") -Recurse
New-Item -ItemType Directory -Force (Join-Path $out "docs") | Out-Null
Copy-Item (Join-Path $root "docs\VERIFICATION.md") (Join-Path $out "docs")

$zip = Join-Path $root "dist\$name.zip"
if (Test-Path $zip) { Remove-Item -LiteralPath $zip -Force }
Compress-Archive -Path (Join-Path $out "*") -DestinationPath $zip
Write-Host "release: $out"
Write-Host "zip:     $zip ($((Get-Item $zip).Length) bytes)"
