# Bundle all core firmware source files into a single markdown file for GLM-3.5-Flash audit
$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$firmwareDir = Join-Path $repoRoot "firmware"
$outputFile = Join-Path $firmwareDir "firmware_audit_bundle.md"

Write-Host "Bundling firmware files for LLM audit..." -ForegroundColor Cyan

$directories = @("bsp", "drivers", "control", "navigation", "app")
$files = Get-ChildItem -Path $firmwareDir -Include *.c, *.h -Recurse | Where-Object {
    $_.FullName -notmatch "vendor|build|\.git|bench"
} | Sort-Object FullName

$sb = [System.Text.StringBuilder]::new()
[void]$sb.AppendLine("# MICROMOUSE STM32F411 FIRMWARE FULL REPO DUMP")
[void]$sb.AppendLine("Target MCU: STM32F411CEU6 (Cortex-M4F @ 100MHz, 512KB Flash, 128KB SRAM)")
[void]$sb.AppendLine("Total Files: $($files.Count)")
[void]$sb.AppendLine("Generated on: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')")
[void]$sb.AppendLine("")

foreach ($file in $files) {
    $relPath = $file.FullName.Replace($firmwareDir + "\", "")
    [void]$sb.AppendLine("## FILE: firmware/$relPath")
    [void]$sb.AppendLine("````c")
    $content = [System.IO.File]::ReadAllText($file.FullName)
    [void]$sb.AppendLine($content)
    [void]$sb.AppendLine("````")
    [void]$sb.AppendLine("")
}

[System.IO.File]::WriteAllText($outputFile, $sb.ToString(), [System.Text.Encoding]::UTF8)

$sizeKb = [math]::Round((Get-Item $outputFile).Length / 1KB, 2)
Write-Host "[SUCCESS] Generated $outputFile ($sizeKb KB, $($files.Count) files)" -ForegroundColor Green
