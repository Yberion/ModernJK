# Step 15 part 6, measure B: the input margin netstats reports, and the dedicated server's CPU. For each build (the
# new one, the reference: the commit before), its own dedicated server on this machine (two bots on mp/ffa3), first
# alone for 30 s (its CPU), then a client of the same build in a window at 100, 125, 144 and 333 frames per second:
# netstats 15 s after the start (which resets it), again 30 s later; the server's CPU over each client's session; the
# builds alternated, the series twice.
param([string]$Tag = "p6b")
$S = Split-Path -Parent $MyInvocation.MyCommand.Path
$game = "E:/Jeux/Jedi Academy default - ModernJK"
$bins = @{ new = "E:/Git/jka/ModernJK/build/windows-clang-release/bin"; ref = "E:/Git/jka/ModernJK_p6ref/build/windows-clang-release/bin" }
$windowed = "+set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set r_swapInterval 0"
$out = Join-Path $S "$Tag.csv"
Remove-Item $out -ErrorAction SilentlyContinue
Add-Content -Path $out -Value "label,pid,cpu,workingset,private,span"
$env:PATH = "C:\Logiciels\llvm-mingw-20261104-ucrt-x86_64\bin;" + $env:PATH

function Write-ServerCpu([System.Diagnostics.Process]$p, [TimeSpan]$c0, [System.Diagnostics.Stopwatch]$w, [string]$label) {
    $p.Refresh()
    $cpu = 100.0 * ($p.TotalProcessorTime - $c0).TotalSeconds / $w.Elapsed.TotalSeconds
    $line = [string]::Format([System.Globalization.CultureInfo]::InvariantCulture, "{0},{1},{2:F2},{3},{4},{5:F3}", $label, $p.Id, $cpu, $p.WorkingSet64,
        $p.PrivateMemorySize64, $w.Elapsed.TotalSeconds)
    Add-Content -Path $out -Value $line
    Write-Output $line
}

foreach ($round in 1, 2) {
    foreach ($build in @("new", "ref")) {
        $sh = Join-Path $S "home-$Tag-$build-$round-server"
        Remove-Item -Recurse -Force $sh -ErrorAction SilentlyContinue
        New-Item -ItemType Directory -Force -Path (Join-Path $sh "base") | Out-Null
        Copy-Item (Join-Path $bins[$build] "jampgamex86_64.dll") (Join-Path $sh "base")
        Set-Content -Path (Join-Path $sh "base\server.cfg") -Value @("set sv_pure 0", "set g_gametype 0", "set fraglimit 0", "set timelimit 0",
            "set bot_minplayers 0", "map mp/ffa3", "wait 300", "addbot Jedi 4", "addbot Reborn 4")
        # a console of its own: the llvm-mingw dedicated server stops at its start without one (plan step 31)
        $server = Start-Process -FilePath (Join-Path $bins[$build] "modernjkded.x86_64.exe") -WorkingDirectory $bins[$build] -PassThru -WindowStyle Minimized `
            -ArgumentList "+set fs_basepath `"$game`" +set fs_homepath `"$sh`" +set logfile 2 +set net_port 29070 +exec server.cfg"
        Start-Sleep -Seconds 12
        $c0 = $server.TotalProcessorTime
        $w = [System.Diagnostics.Stopwatch]::StartNew()
        Start-Sleep -Seconds 30
        Write-ServerCpu $server $c0 $w "server-$build-alone-$round"

        foreach ($fps in @(100, 125, 144, 333)) {
            $label = "$build-$fps-$round"
            $hp = Join-Path $S "home-$Tag-$label"
            Remove-Item -Recurse -Force $hp -ErrorAction SilentlyContinue
            New-Item -ItemType Directory -Force -Path (Join-Path $hp "base") | Out-Null
            Copy-Item (Join-Path $bins[$build] "cgamex86_64.dll"), (Join-Path $bins[$build] "uix86_64.dll") (Join-Path $hp "base")
            Set-Content -Path (Join-Path $hp "base\modernjk.cfg") -Value ""
            Set-Content -Path (Join-Path $hp "base\session.cfg") -Value @("wait $(15 * $fps)", "netstats", "wait $(30 * $fps)", "netstats")
            $argLine = "+set fs_basepath `"$game`" +set fs_homepath `"$hp`" +set s_initsound 0 +set logfile 2 +set com_maxfps $fps +set name Bench " +
                $windowed + " +connect 127.0.0.1:29070 +exec session.cfg"
            $server.Refresh()
            $c0 = $server.TotalProcessorTime
            $w = [System.Diagnostics.Stopwatch]::StartNew()
            & (Join-Path $S "run.ps1") -Bin $bins[$build] -Exe "modernjk.x86_64.exe" -ArgLine $argLine -Settle 10 -Measure 45 -Label $label -Out $out
            Write-ServerCpu $server $c0 $w "server-$label"
            Start-Sleep -Seconds 2
        }
        Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 2
    }
}
