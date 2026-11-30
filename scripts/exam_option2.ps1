<#
.SYNOPSIS
    Exam-day 5-minute Option 2 pipeline: layout check -> sync check -> golden path + 4 bypasses -> sim gate -> ARM build/flash.

.PARAMETER Layout
    Path to arena layout JSON (relative to repo root or absolute). Default: sim/layouts/official_2026-10-12.json.

.PARAMETER BuildOnly
    Run all checks, regenerate golden_path_data.c, verify simulation, and build ARM ELF without flashing.

.PARAMETER Flash
    After passing all gates and building, flash the firmware to STM32 via ST-Link (firmware/tools/flash.ps1).

.PARAMETER Erase
    Pass -Erase to flash.ps1 when -Flash is also specified (clears Flash Sectors 6 & 7).

.EXAMPLE
    .\scripts\exam_option2.ps1 -BuildOnly
    .\scripts\exam_option2.ps1 -Layout sim/layouts/exam_day.json -BuildOnly
    .\scripts\exam_option2.ps1 -Layout sim/layouts/exam_day.json -Flash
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
    Write-Host "`n[1/5] Validating arena layout JSON ($Layout)..." -ForegroundColor Cyan
    python scripts/photo_to_layout.py check --layout $Layout
    if ($LASTEXITCODE -ne 0) {
        throw "Layout validation failed with exit code $LASTEXITCODE"
    }

    Write-Host "`n[2/5] Checking firmware <-> simulator parameter sync..." -ForegroundColor Cyan
    python firmware/tools/check_firmware.py
    if ($LASTEXITCODE -ne 0) {
        throw "check_firmware.py failed with exit code $LASTEXITCODE"
    }

    Write-Host "`n[3/5] Generating golden path & 4 O4/O5 bypasses from $Layout..." -ForegroundColor Cyan
    python firmware/tools/gen_golden_path.py --layout $Layout
    if ($LASTEXITCODE -ne 0) {
        throw "gen_golden_path.py failed with exit code $LASTEXITCODE"
    }

    Write-Host "`n[4/5] Running full arena simulation gate (sim.main --quick --layout $Layout)..." -ForegroundColor Cyan
    python -m sim.main --quick --layout $Layout
    if ($LASTEXITCODE -ne 0) {
        throw "Simulation gate failed with exit code $LASTEXITCODE (aborted before build/flash)"
    }

    # Ensure CMake Release directory is configured before flash.ps1 invokes Ninja
    $BuildNinja = Join-Path $RepoRoot "firmware\build\Release\build.ninja"
    if (-not (Test-Path $BuildNinja)) {
        Write-Host "`n[4b] Configuring CMake Release build directory..." -ForegroundColor Cyan
        $GccFound = Get-ChildItem -Path "C:\ST" -Recurse -Filter "arm-none-eabi-gcc.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
        $CmakeExe = (Get-Command cmake -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source)
        if (-not $CmakeExe) {
            $CmakeFound = Get-ChildItem -Path "C:\ST","C:\Program Files\CMake" -Recurse -Filter "cmake.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($CmakeFound) { $CmakeExe = $CmakeFound.FullName }
        }
        $NinjaExe = @(
            "C:\Users\Admin\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.MCF.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin\ninja.exe",
            (Get-Command ninja -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source)
        ) | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
        if ($GccFound) { $env:PATH = "$($GccFound.DirectoryName);$env:PATH" }
        if ($NinjaExe) { $env:PATH = "$(Split-Path $NinjaExe);$env:PATH" }
        & $CmakeExe -S firmware -B firmware/build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release
        if ($LASTEXITCODE -ne 0) {
            throw "CMake Release configure failed with exit code $LASTEXITCODE"
        }
    }

    $flashParams = @{}
    if ($Flash -and -not $BuildOnly) {
        Write-Host "`n[5/5] Building and flashing firmware via ST-Link..." -ForegroundColor Cyan
        if ($Erase) {
            $flashParams["Erase"] = $true
        }
    } else {
        Write-Host "`n[5/5] Building ARM Cortex-M4F firmware (-BuildOnly)..." -ForegroundColor Cyan
        $flashParams["BuildOnly"] = $true
    }

    & "$RepoRoot\firmware\tools\flash.ps1" @flashParams
    if ($LASTEXITCODE -ne 0) {
        throw "flash.ps1 failed with exit code $LASTEXITCODE"
    }

    # Print critical exam-day start placement & Sector 7 checklist from generated golden_path_data.c
    $gpFile = Join-Path $RepoRoot "firmware\navigation\golden_path_data.c"
    $gpText = Get-Content $gpFile -Raw
    $originMatch = [regex]::Match($gpText, 'g_path_origin_arena\s*=\s*\{\s*(-?\d+)\s*,\s*(-?\d+)\s*\}')
    $xStart = if ($originMatch.Success) { [math]::Round([int]$originMatch.Groups[1].Value / 10.0, 1) } else { "?" }
    $yStart = if ($originMatch.Success) { [math]::Round([int]$originMatch.Groups[2].Value / 10.0, 1) } else { "?" }

    Write-Host "`n====================================================================" -ForegroundColor Green
    Write-Host "  [OK] OPTION 2 PIPELINE COMPLETED CLEANLY" -ForegroundColor Green
    Write-Host "  1. Dat truc banh sau tai: x = $xStart cm, y = $yStart cm (thang huong +Y)" -ForegroundColor Yellow
    if (-not $Erase) {
        Write-Host "  2. CANH BAO SECTOR 7: Gui `$REC,CLEAR tren Hub de xoa duong day cu!" -ForegroundColor Yellow
        Write-Host "     Kiem tra log phai bao: '# path: golden' (KHONG phai 'TAUGHT')." -ForegroundColor Yellow
    } else {
        Write-Host "  2. Da -Erase Sector 6 & 7: nho chay `$CAL,GYRO / `$CAL,LINE & chon preset!" -ForegroundColor Yellow
    }
    Write-Host "  3. Xem hinh duong chay kiem chung tai: sim\out\" -ForegroundColor Cyan
    Write-Host "====================================================================" -ForegroundColor Green
} finally {
    Pop-Location
}
