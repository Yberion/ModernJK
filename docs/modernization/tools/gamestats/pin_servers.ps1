# Pins every dedicated server to logical core 20 as soon as it appears (lldb starts its process with every core),
# until the file given as -Stop exists; tick_windows.sh starts it and creates that file at its end.
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File pin_servers.ps1 -Stop <file>
param([Parameter(Mandatory)][string]$Stop)
Remove-Item $Stop -ErrorAction SilentlyContinue
while (-not (Test-Path $Stop)) {
    Get-Process modernjkded* -ErrorAction SilentlyContinue | Where-Object { [int64]$_.ProcessorAffinity -ne 0x100000 } | ForEach-Object {
        try { $_.ProcessorAffinity = [IntPtr]0x100000 } catch {}
    }
    Start-Sleep -Milliseconds 100
}
