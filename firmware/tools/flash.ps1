<#
.SYNOPSIS
    Automated Flash & Run Script for Micromouse (STM32 via ST-Link).

.DESCRIPTION
    Builds the latest firmware using Ninja and flashes it directly to the STM32
    microcontroller using STM32CubeProgrammer CLI, then verifies and resets to run.

.PARAMETER BuildOnly
    Only build the firmware without flashing.

.PARAMETER Erase
    Perform full chip erase before flashing.

.EXAMPLE
    .\firmware\tools\flash.ps1
    .\firmware\tools\flash.ps1 -Erase
#>

[CmdletBinding()]
param(
    [switch]$BuildOnly,
    [switch]$Erase
)

$ErrorActionPreference = "Stop"

$RepoRoot = (Resolve-Path "$PSScriptRoot\..\..").Path
$FirmwareDir = "$RepoRoot\firmware"
$BuildDir = "$FirmwareDir\build\Release"
$ElfFile = "$BuildDir\mircomouse.elf"
$BinFile = "$BuildDir\mircomouse.bin"

# 0. Ensure ARM GCC toolchain is on PATH for ninja post-build tools (objcopy, size, nm)
$GccFound = Get-ChildItem -Path "C:\ST" -Recurse -Filter "arm-none-eabi-objcopy.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($GccFound) {
    $env:PATH = "$($GccFound.DirectoryName);$env:PATH"
}

# 1. Locate Ninja
$NinjaPaths = @(
    "C:\Users\Admin\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.MCF.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin\ninja.exe",
    (Get-Command ninja -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source)
)
$NinjaExe = $NinjaPaths | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1

if (-not $NinjaExe) {
    Write-Host "[ERROR] ninja.exe not found! Ensure toolchain is installed." -ForegroundColor Red
    exit 1
}

# 2. Locate STM32_Programmer_CLI.exe
$ProgrammerPaths = @(
    "C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.202603051304\tools\bin\STM32_Programmer_CLI.exe",
    "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe"
)
$ProgrammerExe = $ProgrammerPaths | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1

if (-not $ProgrammerExe) {
    # Search dynamically in C:\ST if not in default paths
    $Found = Get-ChildItem -Path "C:\ST" -Recurse -Filter "STM32_Programmer_CLI.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($Found) {
        $ProgrammerExe = $Found.FullName
    }
}

if (-not $ProgrammerExe -and -not $BuildOnly) {
    Write-Host "[ERROR] STM32_Programmer_CLI.exe not found in C:\ST\." -ForegroundColor Red
    Write-Host "Please check your STM32CubeIDE / STM32CubeProgrammer installation." -ForegroundColor Yellow
    exit 1
}

# 3. Build firmware
Write-Host "`n[1/3] Building Mircomouse firmware (Release)..." -ForegroundColor Cyan
& $NinjaExe -C $BuildDir
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] Firmware build failed!" -ForegroundColor Red
    exit $LASTEXITCODE
}
Write-Host "  -> Firmware binary ready: $ElfFile" -ForegroundColor Green

if ($BuildOnly) {
    Write-Host "[DONE] Build finished successfully." -ForegroundColor Green
    exit 0
}

# 4. Flash to STM32 via ST-Link
Write-Host "`n[2/3] Connecting to STM32 via ST-Link (SWD)..." -ForegroundColor Cyan
$CmdArgs = @("-c", "port=SWD", "freq=4000", "mode=UR")

if ($Erase) {
    Write-Host "  -> Performing full chip erase..." -ForegroundColor Yellow
    $CmdArgs += @("-e", "all")
}

$CmdArgs += @("-w", $ElfFile, "-v", "-rst")

Write-Host "`n[3/3] Flashing and running target..." -ForegroundColor Cyan
& $ProgrammerExe @CmdArgs

if ($LASTEXITCODE -eq 0) {
    Write-Host "`n========================================================" -ForegroundColor Green
    Write-Host "  SUCCESS! Firmware flashed and Micromouse is running!  " -ForegroundColor Green
    Write-Host "========================================================`n" -ForegroundColor Green
} else {
    Write-Host "`n[ERROR] Flashing failed with exit code $LASTEXITCODE." -ForegroundColor Red
    Write-Host "Troubleshooting:" -ForegroundColor Yellow
    Write-Host "  1. Is ST-Link connected via USB?" -ForegroundColor Yellow
    Write-Host "  2. Are SWDIO, SWCLK, GND, 3.3V firmly wired?" -ForegroundColor Yellow
    Write-Host "  3. Is the board powered on (Battery or ST-Link 3.3V)?" -ForegroundColor Yellow
    Write-Host "  4. Check if NRST pin needs to be connected for Under-Reset mode." -ForegroundColor Yellow
    exit $LASTEXITCODE
}
