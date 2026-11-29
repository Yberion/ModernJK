# The dedicated server alone (two bots on mp/ffa3) with the temporary what-if measure of the wait's rules, started
# several times, each for a span; the measure's last block of each start. usage: p6_w.ps1 -Starts 3 -Seconds 60
param([int]$Starts = 3, [int]$Seconds = 60, [string]$Tag = "p6w")
$S = Split-Path -Parent $MyInvocation.MyCommand.Path
$game = "E:/Jeux/Jedi Academy default - ModernJK"
$bin = "E:/Git/jka/ModernJK/build/windows-clang-release/bin"
$env:PATH = "C:\Logiciels\llvm-mingw-20261104-ucrt-x86_64\bin;" + $env:PATH
foreach ($start in 1..$Starts) {
    $sh = Join-Path $S "home-$Tag-$start"
    Remove-Item -Recurse -Force $sh -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path (Join-Path $sh "base") | Out-Null
    Copy-Item (Join-Path $bin "jampgamex86_64.dll") (Join-Path $sh "base")
    Set-Content -Path (Join-Path $sh "base\server.cfg") -Value @("set sv_pure 0", "set g_gametype 0", "set fraglimit 0", "set timelimit 0",
        "set bot_minplayers 0", "map mp/ffa3", "wait 300", "addbot Jedi 4", "addbot Reborn 4")
    $env:TMPWHATIF = Join-Path $sh "whatif.txt"
    $server = Start-Process -FilePath (Join-Path $bin "modernjkded.x86_64.exe") -WorkingDirectory $bin -PassThru -WindowStyle Minimized `
        -ArgumentList "+set fs_basepath `"$game`" +set fs_homepath `"$sh`" +set logfile 2 +set net_port 29070 +exec server.cfg"
    Start-Sleep -Seconds $Seconds
    Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
    Write-Output "== start $start"
    Get-Content $env:TMPWHATIF -Tail 9
}
