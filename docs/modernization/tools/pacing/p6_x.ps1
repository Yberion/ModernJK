# The temporary what-if measure of the wait's rules in a game: the build's dedicated server (two bots on mp/ffa3) and
# a client in a window at each frame rate, each session for a span; the measure's last block of each client, then of
# the server. usage: p6_x.ps1 -Seconds 75
param([int]$Seconds = 75, [string]$Tag = "p6x")
$S = Split-Path -Parent $MyInvocation.MyCommand.Path
$game = "E:/Jeux/Jedi Academy default - ModernJK"
$bin = "E:/Git/jka/ModernJK/build/windows-clang-release/bin"
$env:PATH = "C:\Logiciels\llvm-mingw-20261104-ucrt-x86_64\bin;" + $env:PATH

$sh = Join-Path $S "home-$Tag-server"
Remove-Item -Recurse -Force $sh -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path (Join-Path $sh "base") | Out-Null
Copy-Item (Join-Path $bin "jampgamex86_64.dll") (Join-Path $sh "base")
Set-Content -Path (Join-Path $sh "base\server.cfg") -Value @("set sv_pure 0", "set g_gametype 0", "set fraglimit 0", "set timelimit 0",
    "set bot_minplayers 0", "map mp/ffa3", "wait 300", "addbot Jedi 4", "addbot Reborn 4")
$env:TMPWHATIF = Join-Path $sh "whatif.txt"
$server = Start-Process -FilePath (Join-Path $bin "modernjkded.x86_64.exe") -WorkingDirectory $bin -PassThru -WindowStyle Minimized `
    -ArgumentList "+set fs_basepath `"$game`" +set fs_homepath `"$sh`" +set logfile 2 +set net_port 29070 +exec server.cfg"
Start-Sleep -Seconds 12

foreach ($fps in @(100, 125, 144, 333)) {
    $hp = Join-Path $S "home-$Tag-$fps"
    Remove-Item -Recurse -Force $hp -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path (Join-Path $hp "base") | Out-Null
    Copy-Item (Join-Path $bin "cgamex86_64.dll"), (Join-Path $bin "uix86_64.dll") (Join-Path $hp "base")
    Set-Content -Path (Join-Path $hp "base\modernjk.cfg") -Value ""
    $env:TMPWHATIF = Join-Path $hp "whatif.txt"
    $client = Start-Process -FilePath (Join-Path $bin "modernjk.x86_64.exe") -WorkingDirectory $bin -PassThru `
        -ArgumentList ("+set fs_basepath `"$game`" +set fs_homepath `"$hp`" +set s_initsound 0 +set logfile 2 +set com_maxfps $fps +set name Bench " +
            "+set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set r_swapInterval 0 +connect 127.0.0.1:29070")
    Start-Sleep -Seconds $Seconds
    Stop-Process -Id $client.Id -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
    Write-Output "== client at $fps"
    Get-Content $env:TMPWHATIF -Tail 9
}
Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
Write-Output "== server"
Get-Content (Join-Path $sh "whatif.txt") -Tail 9
