# The memory peaks of the game's processes over a session (plan step 38, part 0): every 500 ms, the private memory
# (PrivateMemorySize64, the bytes the process alone holds) of each process named, started from the bin folder given,
# kept at its highest; the working set's peak as Windows counts it (PeakWorkingSet64). Runs until no such process is
# left, then writes one line per process to the output file:
#   <name> <process id> peak_private=<bytes> peak_working_set=<bytes>
# usage: powershell -NoProfile -File peak_memory.ps1 -Bin <bin folder> -Names modernjk.x86_64,modernjkded.x86_64 -Out <file>
# The caller starts it before the game and waits for it after: it waits up to 30 s for a first process to appear.
param(
    [Parameter(Mandatory)] [string] $Bin,
    [Parameter(Mandatory)] [string] $Names,
    [Parameter(Mandatory)] [string] $Out
)
$nameList = $Names -split ','
$bin = (Resolve-Path $Bin).Path.TrimEnd('\')
$peaks = @{}
$seen = $false
$start = Get-Date
while ($true) {
    $procs = Get-Process -Name $nameList -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -and (Split-Path $_.Path -Parent) -eq $bin }
    if ($procs) {
        $seen = $true
        foreach ($p in $procs) {
            $key = "$($p.ProcessName) $($p.Id)"
            if (-not $peaks.ContainsKey($key)) { $peaks[$key] = @{ Private = 0; WorkingSet = 0 } }
            if ($p.PrivateMemorySize64 -gt $peaks[$key].Private) { $peaks[$key].Private = $p.PrivateMemorySize64 }
            if ($p.PeakWorkingSet64 -gt $peaks[$key].WorkingSet) { $peaks[$key].WorkingSet = $p.PeakWorkingSet64 }
        }
    }
    elseif ($seen -or ((Get-Date) - $start).TotalSeconds -gt 30) {
        break
    }
    Start-Sleep -Milliseconds 500
}
$lines = foreach ($key in $peaks.Keys | Sort-Object) {
    "$key peak_private=$($peaks[$key].Private) peak_working_set=$($peaks[$key].WorkingSet)"
}
Set-Content -Path $Out -Value $lines
