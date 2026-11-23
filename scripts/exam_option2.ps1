<#
.SYNOPSIS
    Exam-day 5-minute Option 2 pipeline: sync check -> golden path + 4 bypasses -> sim gate -> ARM build/flash.

.PARAMETER Layout
    Path to arena layout JSON (relative to repo root or absolute). Default: sim/layouts/official_2026-10-12.json.

.PARAMETER BuildOnly
    Run all checks, regenerate golden_path_data.c, verify simulation, and build ARM ELF without flashing.

.PARAMETER Flash
    After passing all gates and building, flash the firmware to STM32 via ST-Link (scripts/flash.ps1).

.PARAMETER Erase
    Pass -Erase to flash.ps1 when -Flash is also specified (clears Flash Sectors 6 & 7).

.EXAMPLE
    .\scripts\exam_option2.ps1 -BuildOnly
    .\scripts\exam_option2.ps1 -Flash
#>

[CmdletBinding()]
param(
    [string]$Layout = "sim/layouts/official_2026-10-12.json",
    [switch]$BuildOnly,
    [switch]$Flash,
    [switch]$Erase
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path "$PSScriptRoot\..").Path

Push-Location $RepoRoot
try {
    Write-Host "`n[1/4] Checking firmware <-> simulator parameter sync..." -ForegroundColor Cyan
    python firmware/tools/check_firmware.py
    if ($LASTEXITCODE -ne 0) {
        throw "check_firmware.py failed with exit code $LASTEXITCODE"
    }

    Write-Host "`n[2/4] Generating golden path & 4 O4/O5 bypasses from $Layout..." -ForegroundColor Cyan
    python firmware/tools/gen_golden_path.py --layout $Layout
    if ($LASTEXITCODE -ne 0) {
        throw "gen_golden_path.py failed with exit code $LASTEXITCODE"
    }

    Write-Host "`n[3/4] Running full arena simulation gate (sim.main --quick)..." -ForegroundColor Cyan
    python -m sim.main --quick
    if ($LASTEXITCODE -ne 0) {
        throw "Simulation gate failed with exit code $LASTEXITCODE (aborted before build/flash)"
    }

    $flashParams = @{}
    if ($Flash -and -not $BuildOnly) {
        Write-Host "`n[4/4] Building and flashing firmware via ST-Link..." -ForegroundColor Cyan
        if ($Erase) {
            $flashParams["Erase"] = $true
        }
    } else {
        Write-Host "`n[4/4] Building ARM Cortex-M4F firmware (-BuildOnly)..." -ForegroundColor Cyan
        $flashParams["BuildOnly"] = $true
    }

    & "$RepoRoot\firmware\tools\flash.ps1" @flashParams
    if ($LASTEXITCODE -ne 0) {
        throw "flash.ps1 failed with exit code $LASTEXITCODE"
    }

    Write-Host "`n[OK] Option 2 pipeline completed cleanly." -ForegroundColor Green
} finally {
    Pop-Location
}
