# Step 15 part 6, decision 8 measured: the new build only, with the wait that keeps the system's lateness. The demo
# borderless at 100, 125, 144 and 333 frames per second (CPU, the wake's lateness from TMPDBG), then its own dedicated
# server with two bots and a client in a window at 125 and 333 (netstats' input margin, the CPUs, the lateness), as
# p6_a.ps1 and p6_b.ps1 did.
param([string]$Tag = "p6c")
$S = Split-Path -Parent $MyInvocation.MyCommand.Path
$game = "E:/Jeux/Jedi Academy default - ModernJK"
$demo = Join-Path $S "check.dm_26"
$bin = "E:/Git/jka/ModernJK/build/windows-clang-release/bin"
$out = Join-Path $S "$Tag.csv"
Remove-Item $out -ErrorAction SilentlyContinue
Add-Content -Path $out -Value "label,pid,cpu,workingset,private,span"
$env:PATH = "C:\Logiciels\llvm-mingw-20261104-ucrt-x86_64\bin;" + $env:PATH

foreach ($fps in @(100, 125, 144, 333)) {
    $label = "new-borderless-$fps"
    $hp = Join-Path $S "home-$Tag-$label"
    Remove-Item -Recurse -Force $hp -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path (Join-Path $hp "base\demos") | Out-Null
    Copy-Item (Join-Path $bin "cgamex86_64.dll"), (Join-Path $bin "uix86_64.dll") (Join-Path $hp "base")
    Copy-Item $demo (Join-Path $hp "base\demos\check.dm_26")
    Set-Content -Path (Join-Path $hp "base\modernjk.cfg") -Value ""
    $argLine = "+set fs_basepath `"$game`" +set fs_homepath `"$hp`" +set s_initsound 0 +set logfile 2 +set timedemo 0 +set com_maxfps $fps " +
        "+set r_displayState 1 +set r_screen 0 +set r_swapInterval 0 +demo check"
    & (Join-Path $S "run.ps1") -Bin $bin -Exe "modernjk.x86_64.exe" -ArgLine $argLine -Settle 6 -Measure 20 -Label $label -Out $out
    Start-Sleep -Seconds 2
}

$sh = Join-Path $S "home-$Tag-server"
Remove-Item -Recurse -Force $sh -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path (Join-Path $sh "base") | Out-Null
Copy-Item (Join-Path $bin "jampgamex86_64.dll") (Join-Path $sh "base")
Set-Content -Path (Join-Path $sh "base\server.cfg") -Value @("set sv_pure 0", "set g_gametype 0", "set fraglimit 0", "set timelimit 0",
    "set bot_minplayers 0", "map mp/ffa3", "wait 300", "addbot Jedi 4", "addbot Reborn 4")
$server = Start-Process -FilePath (Join-Path $bin "modernjkded.x86_64.exe") -WorkingDirectory $bin -PassThru -WindowStyle Minimized `
    -ArgumentList "+set fs_basepath `"$game`" +set fs_homepath `"$sh`" +set logfile 2 +set net_port 29070 +exec server.cfg"
Start-Sleep -Seconds 12
$c0 = $server.TotalProcessorTime
$w = [System.Diagnostics.Stopwatch]::StartNew()
Start-Sleep -Seconds 30
$server.Refresh()
Add-Content -Path $out -Value ([string]::Format([System.Globalization.CultureInfo]::InvariantCulture, "server-alone,{0},{1:F2},,,{2:F3}", $server.Id,
        100.0 * ($server.TotalProcessorTime - $c0).TotalSeconds / $w.Elapsed.TotalSeconds, $w.Elapsed.TotalSeconds))
foreach ($fps in @(125, 333)) {
    $label = "new-$fps"
    $hp = Join-Path $S "home-$Tag-$label"
    Remove-Item -Recurse -Force $hp -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path (Join-Path $hp "base") | Out-Null
    Copy-Item (Join-Path $bin "cgamex86_64.dll"), (Join-Path $bin "uix86_64.dll") (Join-Path $hp "base")
    Set-Content -Path (Join-Path $hp "base\modernjk.cfg") -Value ""
    Set-Content -Path (Join-Path $hp "base\session.cfg") -Value @("wait $(15 * $fps)", "netstats", "wait $(30 * $fps)", "netstats")
    $argLine = "+set fs_basepath `"$game`" +set fs_homepath `"$hp`" +set s_initsound 0 +set logfile 2 +set com_maxfps $fps +set name Bench " +
        "+set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set r_swapInterval 0 +connect 127.0.0.1:29070 +exec session.cfg"
    & (Join-Path $S "run.ps1") -Bin $bin -Exe "modernjk.x86_64.exe" -ArgLine $argLine -Settle 10 -Measure 45 -Label $label -Out $out
    Start-Sleep -Seconds 2
}
Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
