param([string]$Docx, [string]$Pdf, [int]$UpdateToc = 1)
# Mở docx bằng Word, cập nhật mục lục / mọi trường, lưu lại docx (nếu UpdateToc) và xuất PDF.
$w = New-Object -ComObject Word.Application
$w.Visible = $false
$w.DisplayAlerts = 0
try {
    $d = $w.Documents.Open($Docx, $false, $false)
    if ($UpdateToc -eq 1) {
        foreach ($t in $d.TablesOfContents) { $t.Update() }
        $d.Fields.Update() | Out-Null
        foreach ($t in $d.TablesOfContents) { $t.Update() }
        $d.Save()
    }
    $d.ExportAsFixedFormat($Pdf, 17)
    "pages: " + $d.ComputeStatistics(2)
    $d.Close($false)
} finally {
    $w.Quit()
}
