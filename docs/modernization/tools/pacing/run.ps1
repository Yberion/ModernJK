# One measured session of a client: started with its arguments, left to settle, then its CPU time and memory read
# over a span of the real clock; one CSV line appended (label, pid, CPU in % of one core, working set, private bytes,
# span in s). The process is stopped at the end.
param(
    [string]$Bin, [string]$Exe, [string]$ArgLine, [double]$Settle, [double]$Measure, [string]$Label, [string]$Out
)
# the clang builds load llvm-mingw's libc++ and libunwind from the PATH
$env:PATH = "C:\Logiciels\llvm-mingw-20261104-ucrt-x86_64\bin;" + $env:PATH
$p = Start-Process -FilePath (Join-Path $Bin $Exe) -WorkingDirectory $Bin -ArgumentList $ArgLine -PassThru
Start-Sleep -Milliseconds ([int]($Settle * 1000))
$p.Refresh()
if ($p.HasExited) {
    Add-Content -Path $Out -Value "$Label,$($p.Id),exited,,,"
    Write-Output "$Label exited before the measure"
    exit 1
}
# whether the client's window is the one in front, as Windows tells (the focus)
Add-Type -Namespace Bench -Name Win -MemberDefinition '[DllImport("user32.dll")] public static extern System.IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(System.IntPtr w, out uint pid);' -ErrorAction SilentlyContinue
function Test-Front([int]$id) { $fpid = [uint32]0; [void][Bench.Win]::GetWindowThreadProcessId([Bench.Win]::GetForegroundWindow(), [ref]$fpid); return $fpid -eq $id }
$front0 = Test-Front $p.Id
$c0 = $p.TotalProcessorTime
$w = [System.Diagnostics.Stopwatch]::StartNew()
Start-Sleep -Milliseconds ([int]($Measure * 1000))
$p.Refresh()
$c1 = $p.TotalProcessorTime
$front1 = Test-Front $p.Id
Write-Output "$Label in front at the measure's start: $front0, at its end: $front1"
$span = $w.Elapsed.TotalSeconds
$cpu = 100.0 * ($c1 - $c0).TotalSeconds / $span
# the invariant culture: a decimal point, not the system's comma, which would split the CSV's fields
$line = [string]::Format([System.Globalization.CultureInfo]::InvariantCulture, "{0},{1},{2:F2},{3},{4},{5:F3}", $Label, $p.Id, $cpu, $p.WorkingSet64, $p.PrivateMemorySize64, $span)
Add-Content -Path $Out -Value $line
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
$p.WaitForExit(10000) | Out-Null
Write-Output $line
