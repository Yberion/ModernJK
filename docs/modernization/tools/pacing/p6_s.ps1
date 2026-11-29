# The dedicated server alone (two bots on mp/ffa3, 100 Hz), started several times: its CPU over 20 s after 12 s, to
# see how much it moves from one start to the next. usage: p6_s.ps1 -Build new|ref -Starts 5
param([string]$Build = "new", [int]$Starts = 5, [string]$Tag = "p6s")
$S = Split-Path -Parent $MyInvocation.MyCommand.Path
$game = "E:/Jeux/Jedi Academy default - ModernJK"
$bins = @{ new = "E:/Git/jka/ModernJK/build/windows-clang-release/bin"; ref = "E:/Git/jka/ModernJK_p6ref/build/windows-clang-release/bin" }
$env:PATH = "C:\Logiciels\llvm-mingw-20261104-ucrt-x86_64\bin;" + $env:PATH
foreach ($start in 1..$Starts) {
    $sh = Join-Path $S "home-$Tag-$Build-$start"
    Remove-Item -Recurse -Force $sh -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path (Join-Path $sh "base") | Out-Null
    Copy-Item (Join-Path $bins[$Build] "jampgamex86_64.dll") (Join-Path $sh "base")
    Set-Content -Path (Join-Path $sh "base\server.cfg") -Value @("set sv_pure 0", "set g_gametype 0", "set fraglimit 0", "set timelimit 0",
        "set bot_minplayers 0", "map mp/ffa3", "wait 300", "addbot Jedi 4", "addbot Reborn 4")
    $server = Start-Process -FilePath (Join-Path $bins[$Build] "modernjkded.x86_64.exe") -WorkingDirectory $bins[$Build] -PassThru -WindowStyle Minimized `
        -ArgumentList "+set fs_basepath `"$game`" +set fs_homepath `"$sh`" +set logfile 2 +set net_port 29070 +exec server.cfg"
    Start-Sleep -Seconds 12
    $c0 = $server.TotalProcessorTime
    $w = [System.Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds 20
    $server.Refresh()
    Write-Output ([string]::Format([System.Globalization.CultureInfo]::InvariantCulture, "{0} start {1}: {2:F2} % of a core", $Build, $start,
            100.0 * ($server.TotalProcessorTime - $c0).TotalSeconds / $w.Elapsed.TotalSeconds))
    Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2
}
