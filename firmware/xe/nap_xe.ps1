<#
.SYNOPSIS
    Build bản tiếng Việt (firmware/xe) rồi nạp lên xe qua ST-Link.

.DESCRIPTION
    Tự tìm cmake, ninja, trình biên dịch arm-none-eabi và STM32_Programmer_CLI
    (trong PATH hoặc trong C:\ST\STM32CubeIDE_*), tự cấu hình CMake lần đầu,
    build, nạp, kiểm tra lại và khởi động xe. Không đụng tới code chính của Thế.

.PARAMETER ChiBuild
    Chỉ build, không nạp.

.PARAMETER Thi
    Build bản thi: CHE_DO_BAN_THU = 0 (khoá $SET, $SAVE, $CAL, $RUN dạng chữ).
    Bản thi nằm ở thư mục build riêng (build\Thi), không lẫn với bản thường.

.PARAMETER Xoa
    Xoá toàn bộ flash trước khi nạp. LƯU Ý: mất luôn đường lái mẫu và tham số đã $SAVE.

.EXAMPLE
    .\firmware\xe\nap_xe.ps1
    .\firmware\xe\nap_xe.ps1 -ChiBuild
    .\firmware\xe\nap_xe.ps1 -Thi
#>
[CmdletBinding()]
param(
    [switch]$ChiBuild,
    [switch]$Thi,
    [switch]$Xoa
)

$ErrorActionPreference = "Stop"
$XeDir = $PSScriptRoot
$BuildDir = if ($Thi) { "$XeDir\build\Thi" } else { "$XeDir\build\Release" }
$ElfFile = "$BuildDir\xe_micromouse.elf"

function Tim-Cong-Cu([string]$Ten) {
    $c = Get-Command $Ten -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($c) { return $c.Source }
    if (Test-Path "C:\ST") {
        $f = Get-ChildItem -Path "C:\ST" -Recurse -Filter $Ten -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($f) { return $f.FullName }
    }
    return $null
}

$Gcc = Tim-Cong-Cu "arm-none-eabi-gcc.exe"
$CMake = Tim-Cong-Cu "cmake.exe"
$Ninja = Tim-Cong-Cu "ninja.exe"
foreach ($p in @(@("arm-none-eabi-gcc", $Gcc), @("cmake", $CMake), @("ninja", $Ninja))) {
    if (-not $p[1]) {
        Write-Host "[LỖI] Không tìm thấy $($p[0]). Cài STM32CubeIDE vào C:\ST hoặc thêm vào PATH." -ForegroundColor Red
        exit 1
    }
}
$GccBin = Split-Path $Gcc
$env:PATH = "$GccBin;$(Split-Path $Ninja);$env:PATH"

# 1. Cấu hình CMake lần đầu (hoặc khi thư mục build bị xoá)
if (-not (Test-Path "$BuildDir\build.ninja")) {
    Write-Host "`n[0/3] Cấu hình CMake vào $BuildDir ..." -ForegroundColor Cyan
    if ($Thi) {
        $env:CFLAGS = "-DCHE_DO_BAN_THU=0"
        $env:CXXFLAGS = "-DCHE_DO_BAN_THU=0"
    }
    & $CMake -S $XeDir -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release `
        "-DCMAKE_MAKE_PROGRAM=$Ninja" "-DARM_TOOLCHAIN_BIN=$GccBin"
    Remove-Item Env:\CFLAGS, Env:\CXXFLAGS -ErrorAction SilentlyContinue
    if ($LASTEXITCODE -ne 0) { Write-Host "[LỖI] Cấu hình CMake thất bại." -ForegroundColor Red; exit 1 }
}

# 2. Build
Write-Host "`n[1/3] Build firmware/xe ($(if ($Thi) { 'BẢN THI' } else { 'bản thường' }))..." -ForegroundColor Cyan
& $Ninja -C $BuildDir
if ($LASTEXITCODE -ne 0) { Write-Host "[LỖI] Build thất bại." -ForegroundColor Red; exit $LASTEXITCODE }
Write-Host "  -> Xong: $ElfFile" -ForegroundColor Green
if ($ChiBuild) { exit 0 }

# 3. Nạp qua ST-Link
$Prog = Tim-Cong-Cu "STM32_Programmer_CLI.exe"
if (-not $Prog -and (Test-Path "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe")) {
    $Prog = "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe"
}
if (-not $Prog) { Write-Host "[LỖI] Không tìm thấy STM32_Programmer_CLI.exe." -ForegroundColor Red; exit 1 }

Write-Host "`n[2/3] Kết nối ST-Link (SWD)..." -ForegroundColor Cyan
$ThamSo = @("-c", "port=SWD", "freq=4000", "mode=UR")
if ($Xoa) {
    Write-Host "  -> Xoá toàn bộ flash (mất đường lái mẫu và tham số đã lưu)..." -ForegroundColor Yellow
    $ThamSo += @("-e", "all")
}
$ThamSo += @("-w", $ElfFile, "-v", "-rst")

Write-Host "`n[3/3] Nạp, kiểm tra và chạy..." -ForegroundColor Cyan
& $Prog @ThamSo
if ($LASTEXITCODE -eq 0) {
    Write-Host "`n  XONG! Firmware firmware/xe đã nạp và xe đang chạy.`n" -ForegroundColor Green
} else {
    Write-Host "`n[LỖI] Nạp thất bại (mã $LASTEXITCODE). Kiểm tra: ST-Link cắm USB, dây SWDIO/SWCLK/GND/3V3, xe có điện." -ForegroundColor Red
    exit $LASTEXITCODE
}
