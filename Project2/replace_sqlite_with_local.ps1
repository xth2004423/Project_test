<#
PowerShell helper to replace the placeholder sqlite3.c/.h in this project with
real SQLite amalgamation files you have downloaded locally.

Usage examples:
  # interactive: will ask paths
  .\replace_sqlite_with_local.ps1

  # specify files:
  .\replace_sqlite_with_local.ps1 -CPath "C:\Downloads\sqlite3.c" -HPath "C:\Downloads\sqlite3.h"

After copying, rebuild the Visual Studio project.
#>
param(
	[string]$CPath,
	[string]$HPath
)

function Ask-FilePath([string]$prompt) {
	Write-Host $prompt -ForegroundColor Cyan
	$p = Read-Host
	return $p
}

if (-not $CPath) {
	$CPath = Ask-FilePath "Enter full path to sqlite3.c (or press Enter to cancel):"
}
if (-not $CPath -or $CPath -eq "") { Write-Host "Cancelled."; exit 1 }
if (-not (Test-Path $CPath)) { Write-Host "File not found: $CPath" -ForegroundColor Red; exit 2 }

if (-not $HPath) {
	$HPath = Ask-FilePath "Enter full path to sqlite3.h (or press Enter to skip if not available):"
}

$projDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
$destC = Join-Path $projDir "sqlite3.c"
$destH = Join-Path $projDir "sqlite3.h"

# backup existing
$ts = Get-Date -Format "yyyyMMdd_HHmmss"
if (Test-Path $destC) { Copy-Item $destC "$destC.bak.$ts" -Force }
if (Test-Path $destH) { Copy-Item $destH "$destH.bak.$ts" -Force }

Copy-Item $CPath $destC -Force
Write-Host "Copied sqlite3.c -> $destC"
if ($HPath -and $HPath -ne "") {
	if (-not (Test-Path $HPath)) { Write-Host "Header file not found: $HPath" -ForegroundColor Yellow }
	else { Copy-Item $HPath $destH -Force; Write-Host "Copied sqlite3.h -> $destH" }
} else {
	Write-Host "No header path provided; keep existing sqlite3.h if present." -ForegroundColor Yellow
}

Write-Host "Replacement complete. Please rebuild the Visual Studio project." -ForegroundColor Green
Write-Host "Note: project currently includes sqlite3.c via main.cpp include. If you prefer compiling sqlite3.c as a separate C file in the project, add sqlite3.c to the Project in Visual Studio." -ForegroundColor Cyan
exit 0
