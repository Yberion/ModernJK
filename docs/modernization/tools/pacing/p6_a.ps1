# Step 15 part 6, measure A: the 30 s demo played in real time by the new build and by the reference (the commit
# before, ModernJK_p6ref), borderless fullscreen on the primary screen at 100, 125, 144 and 333 frames per second, and
# with the vertical sync in exclusive fullscreen at 144 Hz on the second screen (the primary has no 144 Hz mode); each
# session settled 6 s then measured 20 s (run.ps1: the process's CPU); the builds alternated, the series twice.
# PresentMon, started elevated once for the whole series, records every present (one UAC prompt). The wake's
# lateness comes from the TMPDBG lines of each session's log.
param([string]$Tag = "p6a")
$S = Split-Path -Parent $MyInvocation.MyCommand.Path
$game = "E:/Jeux/Jedi Academy default - ModernJK"
$demo = Join-Path $S "check.dm_26"
$bins = @{ new = "E:/Git/jka/ModernJK/build/windows-clang-release/bin"; ref = "E:/Git/jka/ModernJK_p6ref/build/windows-clang-release/bin" }
$video = @{
    borderless = "+set r_displayState 1 +set r_screen 0 +set r_swapInterval 0"
    vsync      = "+set r_displayState 2 +set r_screen 1 +set r_exclusiveMode 1920x1080@144.23 +set r_swapInterval 1"
}
$cases = @(@("borderless", 100), @("borderless", 125), @("borderless", 144), @("borderless", 333), @("borderless", 0), @("vsync", 0))
$out = Join-Path $S "$Tag.csv"
$pm = Join-Path $S "$Tag-presentmon.csv"
Remove-Item $out, $pm -ErrorAction SilentlyContinue
Add-Content -Path $out -Value "label,pid,cpu,workingset,private,span"

# through cmd, whose redirection keeps PresentMon's messages; started directly it stopped without a word
$pmExe = "C:\Users\Yberion\AppData\Local\Temp\handoff-modernjk-step15-part5\tools\presentmon\PresentMon-2.6.0-x64.exe"
$pmLog = Join-Path $S "$Tag-presentmon.log"
$pmLine = "/c `"`"$pmExe`" --process_name modernjk.x86_64.exe --output_file `"$pm`" --v1_metrics --no_console_stats --timed 1200 --terminate_after_timed --stop_existing_session > `"$pmLog`" 2>&1`""
$monitor = Start-Process -FilePath cmd.exe -ArgumentList $pmLine -Verb RunAs -WindowStyle Hidden -PassThru
Start-Sleep -Seconds 4

foreach ($round in 1, 2) {
    foreach ($case in $cases) {
        foreach ($build in @("new", "ref")) {
            $label = "$build-$($case[0])-$($case[1])-$round"
            $hp = Join-Path $S "home-$Tag-$label"
            Remove-Item -Recurse -Force $hp -ErrorAction SilentlyContinue
            New-Item -ItemType Directory -Force -Path (Join-Path $hp "base\demos") | Out-Null
            Copy-Item (Join-Path $bins[$build] "cgamex86_64.dll"), (Join-Path $bins[$build] "uix86_64.dll") (Join-Path $hp "base")
            Copy-Item $demo (Join-Path $hp "base\demos\check.dm_26")
            Set-Content -Path (Join-Path $hp "base\modernjk.cfg") -Value ""
            $argLine = "+set fs_basepath `"$game`" +set fs_homepath `"$hp`" +set s_initsound 0 +set logfile 2 +set timedemo 0 +set com_maxfps $($case[1]) " +
                $video[$case[0]] + " +demo check"
            & (Join-Path $S "run.ps1") -Bin $bins[$build] -Exe "modernjk.x86_64.exe" -ArgLine $argLine -Settle 6 -Measure 20 -Label $label -Out $out
            Start-Sleep -Seconds 2
        }
    }
}
Write-Output "presentmon still running: $(-not $monitor.HasExited)"
