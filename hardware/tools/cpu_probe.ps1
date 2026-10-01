$procs = Get-CimInstance Win32_Process -Filter "Name='python.exe'" |
    Where-Object { $_.CommandLine -like '*route_board*' }
foreach ($p in $procs) {
    $proc = Get-Process -Id $p.ProcessId -ErrorAction SilentlyContinue
    if ($proc) { "{0} cpu={1:N1}" -f $p.ProcessId, $proc.CPU } else { "gone $($p.ProcessId)" }
}
if (-not $procs) { "none" }
