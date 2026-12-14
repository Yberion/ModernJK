# Plan step 25, part 0: today's renderers measured in the three games, the reference of the comparison with the new
# renderer. Run elevated (PresentMon's trace and nvidia-smi's clock lock need it): one UAC prompt for the whole series.
#
# Every run draws the same frames whatever the frame rate: the multiplayer's demos played with a fixed frame time of
# 8 ms, the single player's sessions with 10 ms (sp_sessions.sh's), a set count of frames each; the menu in real time.
# The modes: "max", no cap, borderless fullscreen on the main screen (the frame rate without a cap and each frame's
# cost); 100, 125 and 333, capped, the same; 144, the vertical sync in exclusive fullscreen on the second screen at
# 144.23 Hz (step 15's case). The feature sets: "default", the game's defaults; "max", MSAA 8x, the dynamic glow and
# trilinear filtering. The rounds outermost, so that a drift of the machine shows across them: -Runs rounds of the
# mode without a cap, the first -CappedRuns of them with the capped modes too, at most -CappedFrames frames a demo
# there (their frames come at the cap's pace: 2,000 frames are 20 s at 100 frames a second); -Unlocked, one more round
# of every mode with the graphics clock not locked (the player's view). -Vram: the graphics card's memory read in the
# unlocked round, or in the first round when there is none (a read every second, which the frames may feel).
# The build measured: MSVC's Release (-Bin), the Windows virtual machine's windows-msvc-release preset.
#
# Recorded in <Out>: runs.csv (one line a run: its process, its clock times, its processor time, its peak memory, the
# graphics card's dedicated memory at its peak with -Vram, the clock locked or not), cpu-<label>.csv (the process's processor time each
# second, and whether the game's window was in front), presentmon.csv (every present, PresentMon's 2.x metrics), gpu.csv (the graphics card's clocks, power,
# temperature and limits every 250 ms), each run's home folder with its qconsole.log. report.py reads them.
#
# usage, from an elevated PowerShell (or through Start-Process -Verb RunAs):
#   renderbench.ps1 -Out <folder> [-Bin <bin folder>] [-Runs 9] [-CappedRuns 3] [-CappedFrames 2000] [-Unlocked]
#                   [-Vram] [-Scenes a,b] [-Sets default,max] [-Modes max,100,125,144,333] [-Lock 2300] [-Scale 1.0]
# -Lock: the graphics clock locked in MHz (2300, the RTX 5070 Ti's base clock), 0 for none. -Scale: the frames of
# every scene multiplied (a short trial).
param(
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Bin = "E:/Git/jka/ModernJK/build/windows-msvc-release/bin",
    [int]$Runs = 9,
    [int]$CappedRuns = 3,
    [int]$CappedFrames = 2000,
    [string[]]$Scenes = @("mp_ffa3", "mp_ctf2", "mp_digest", "ja_t2_rancor", "ja_kor1", "ja_ragdoll", "jo_artus_detention", "jo_yavin_swamp", "menu"),
    [string[]]$Sets = @("default", "max"),
    [string[]]$Modes = @("max", "100", "125", "144", "333"),
    [int]$Lock = 2300,
    [double]$Scale = 1.0,
    [switch]$Vram,
    [switch]$Unlocked
)
$ErrorActionPreference = "Stop"
# the lists given as one comma-separated word too (powershell -File passes "a,b" as one string)
$Scenes = $Scenes -split ","
$Sets = $Sets -split ","
$Modes = $Modes -split ","
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$repo = (Resolve-Path (Join-Path $here "../../../..")).Path
$ja = "E:/Jeux/Jedi Academy default - ModernJK"
$jo = "E:/Jeux/Star Wars Jedi Knight II - Jedi Outcast"
$demos = Join-Path $repo "build/renderbench/demos"
$presentMon = "C:\Logiciels\PresentMon\PresentMon-2.6.1-x64.exe"
# a clang build (-Bin) loads llvm-mingw's libc++ and libunwind from the PATH
$env:PATH = "C:\Logiciels\llvm-mingw-20261104-ucrt-x86_64\bin;" + $env:PATH

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw "run elevated: PresentMon and nvidia-smi -lgc need it"
}
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$inv = [System.Globalization.CultureInfo]::InvariantCulture
Add-Type -Namespace Bench -Name Win -MemberDefinition @'
[DllImport("user32.dll")] public static extern System.IntPtr GetForegroundWindow();
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(System.IntPtr w, out uint pid);
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(System.IntPtr w, System.IntPtr pid);
[DllImport("user32.dll")] public static extern bool AttachThreadInput(uint from, uint to, bool attach);
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(System.IntPtr w);
[DllImport("user32.dll")] public static extern bool BringWindowToTop(System.IntPtr w);
[DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
'@
# the game's window put in front: Windows presents a window directly to the screen only while it is in front, and lets a
# program started in the background take the front only through the input of the window in front (its thread attached)
function Front([System.Diagnostics.Process]$p) {
    $fpid = [uint32]0
    [void][Bench.Win]::GetWindowThreadProcessId([Bench.Win]::GetForegroundWindow(), [ref]$fpid)
    if ($fpid -eq $p.Id) { return $true }
    $p.Refresh()
    $h = $p.MainWindowHandle
    if ($h -eq [System.IntPtr]::Zero) { return $false }
    $front = [Bench.Win]::GetWindowThreadProcessId([Bench.Win]::GetForegroundWindow(), [System.IntPtr]::Zero)
    $me = [Bench.Win]::GetCurrentThreadId()
    [void][Bench.Win]::AttachThreadInput($me, $front, $true)
    [void][Bench.Win]::BringWindowToTop($h)
    [void][Bench.Win]::SetForegroundWindow($h)
    [void][Bench.Win]::AttachThreadInput($me, $front, $false)
    return $false
}

# the player's moves of sp_sessions.sh, its NPCs and its ragdoll's kills
$spMoves = 'weapon 1\nwait 20\n+attack\nwait 60\n-attack\n+forward\nwait 150\n+left\nwait 40\n-left\n+attack\nwait 200\n-attack\n-forward\n+back\nwait 80\n-back\n+right\nwait 60\n-right\nweapon 3\n+attack\nwait 150\n-attack\n+moveleft\nwait 100\n-moveleft\n+forward\n+moveup\nwait 30\n-moveup\nwait 120\n-forward\nweapon 1\n+attack\n+left\nwait 300\n-left\n-attack\nwait 300\n'
$spRagdoll = 'broadsword 2\nnpc spawn stormtrooper\nwait 50\nnpc spawn stormtrooper\nwait 50\nnpc kill all\nwait 600\n'
function SpSession([string]$map, [string]$ally, [string]$moves) {
    return "wait 50\ndevmap $map\nwait 200\ngod\ngive all\nnpc spawn reborn\nwait 50\nnpc spawn stormtrooper\nwait 50\nnpc spawn $ally\nwait 50\n${moves}quit\n"
}
# a demo played for a count of frames (a wait counts half frames in the multiplayer: the command buffer runs twice a
# frame), then the client quits before the demo's end
function MpDemo([string]$name, [int]$frames) {
    return "set com_debugSeed 7\ndemo $name\nwait $([int](2 * $frames * $Scale))\nquit\n"
}
$scene = @{
    mp_ffa3            = @{ exe = "modernjk.x86_64.exe"; game = $ja; modules = @("cgamex86_64.dll", "jampgamex86_64.dll", "uix86_64.dll"); demo = "bench_ffa3"; time = 8; frames = 7000 }
    mp_ctf2            = @{ exe = "modernjk.x86_64.exe"; game = $ja; modules = @("cgamex86_64.dll", "jampgamex86_64.dll", "uix86_64.dll"); demo = "bench_ctf2"; time = 8; frames = 7000 }
    mp_digest          = @{ exe = "modernjk.x86_64.exe"; game = $ja; modules = @("cgamex86_64.dll", "jampgamex86_64.dll", "uix86_64.dll"); demo = "mp"; time = 8; frames = 3000 }
    ja_t2_rancor       = @{ exe = "modernjk_sp.x86_64.exe"; game = $ja; modules = @("jagamex86_64.dll"); time = 10; cfg = (SpSession "t2_rancor" "kyle" $spMoves) }
    ja_kor1            = @{ exe = "modernjk_sp.x86_64.exe"; game = $ja; modules = @("jagamex86_64.dll"); time = 10; cfg = (SpSession "kor1" "kyle" $spMoves) }
    ja_ragdoll         = @{ exe = "modernjk_sp.x86_64.exe"; game = $ja; modules = @("jagamex86_64.dll"); time = 10; cfg = (SpSession "t2_rancor" "kyle" $spRagdoll) }
    jo_artus_detention = @{ exe = "openjo_sp.x86_64.exe"; game = $jo; modules = @("jospgamex86_64.dll"); time = 10; cfg = (SpSession "artus_detention" "jan" $spMoves) }
    jo_yavin_swamp     = @{ exe = "openjo_sp.x86_64.exe"; game = $jo; modules = @("jospgamex86_64.dll"); time = 10; cfg = (SpSession "yavin_swamp" "jan" $spMoves) }
    menu               = @{ exe = "modernjk.x86_64.exe"; game = $ja; modules = @("cgamex86_64.dll", "uix86_64.dll"); time = 0; cfg = "wait $([int](4000 * $Scale))\nquit\n" }
}
$featureSet = @{
    default = ""
    max     = "+set r_ext_multisample 8 +set r_DynamicGlow 1 +set r_textureMode GL_LINEAR_MIPMAP_LINEAR"
}
function Video([string]$mode) {
    if ($mode -eq "144") { return "+set r_displayState 2 +set r_screen 1 +set r_exclusiveMode 1920x1080@144.23 +set r_swapInterval 1 +set com_maxfps 0" }
    # no cap: com_maxfps 0 keeps a frame of 1 ms at least; the multiplayer's timedemo runs the frames back to back
    if ($mode -eq "max") { return "+set r_displayState 1 +set r_screen 0 +set r_swapInterval 0 +set com_maxfps 0 +set timedemo 1" }
    return "+set r_displayState 1 +set r_screen 0 +set r_swapInterval 0 +set com_maxfps $([int]$mode)"
}

function Run([string]$name, [string]$set, [string]$mode, [int]$round, [string]$clock) {
    $s = $scene[$name]
    $label = "$name-$set-$mode-$round"
    $hp = Join-Path $Out "home-$label"
    Remove-Item -Recurse -Force $hp -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path (Join-Path $hp "base\demos") | Out-Null
    foreach ($m in $s.modules) { Copy-Item (Join-Path $Bin $m) (Join-Path $hp "base") }
    if ($s.demo) { Copy-Item (Join-Path $demos "$($s.demo).dm_26") (Join-Path $hp "base\demos") }
    # the game's defaults, not the machine's settings (the game folders' own configurations come after the home's)
    foreach ($c in @("modernjk.cfg", "modernjk_sp.cfg", "openjo_sp.cfg")) { Set-Content -Path (Join-Path $hp "base\$c") -Value "" }
    $cfg = $s.cfg
    if ($s.demo) { $cfg = MpDemo $s.demo $(if ($mode -eq "max") { $s.frames } else { [Math]::Min($s.frames, $CappedFrames) }) }
    # the menu without a cap draws thousands of frames a second: ten times its frames, a few seconds
    if ($name -eq "menu" -and $mode -eq "max") { $cfg = "wait $([int](40000 * $Scale))\nquit\n" }
    [System.IO.File]::WriteAllText((Join-Path $hp "base\bench.cfg"), ($cfg -replace '\\n', "`n"))
    $time = if ($s.time -gt 0) { "+set fixedtime $($s.time) " } else { "" }
    $argLine = "+set fs_basepath `"$($s.game)`" +set fs_homepath `"$hp`" +set s_initsound 0 +set logfile 2 +set sensitivity 0 " +
        "+set com_maxfpsUnfocused 0 +set in_gamepadRumble 0 +set com_debugSeed 7 $time$(Video $mode) $($featureSet[$set]) +exec bench.cfg"
    $start = [DateTime]::Now
    $p = Start-Process -FilePath (Join-Path $Bin $s.exe) -WorkingDirectory $Bin -ArgumentList $argLine -PassThru
    $cpuLog = New-Object System.Text.StringBuilder
    $vram = 0
    $peakWorkingSet = 0
    $peakPrivate = 0
    # the window put in front as soon as it exists, then checked every second (1: it was in front, 0: put back)
    for ($i = 0; $i -lt 50 -and -not $p.HasExited -and -not (Front $p); $i++) { Start-Sleep -Milliseconds 100 }
    while (-not $p.WaitForExit(1000)) {
        $p.Refresh()
        $front = [int](Front $p)
        [void]$cpuLog.AppendLine([string]::Format($inv, "{0:o},{1:F4},{2}", [DateTime]::Now, $p.TotalProcessorTime.TotalSeconds, $front))
        # the peaks read while the process runs: an exited process gives none
        $peakWorkingSet = [Math]::Max($peakWorkingSet, $p.PeakWorkingSet64)
        $peakPrivate = [Math]::Max($peakPrivate, $p.PrivateMemorySize64)
        if ($Vram -and ($clock -eq "unlocked" -or (-not $Unlocked -and $round -eq 1))) {
            $c = Get-Counter "\GPU Process Memory(pid_$($p.Id)*)\Dedicated Usage" -ErrorAction SilentlyContinue
            if ($c) { $vram = [Math]::Max($vram, ($c.CounterSamples | Measure-Object -Property CookedValue -Sum).Sum) }
        }
        if (([DateTime]::Now - $start).TotalSeconds -gt 300) { Stop-Process -Id $p.Id -Force; break }
    }
    $end = [DateTime]::Now
    [System.IO.File]::WriteAllText((Join-Path $Out "cpu-$label.csv"), $cpuLog.ToString())
    $line = [string]::Format($inv, "{0},{1},{2},{3},{4},{5},{6:o},{7:o},{8:F3},{9},{10},{11},{12}", $label, $name, $set, $mode, $round, $p.Id,
        $start, $end, $p.TotalProcessorTime.TotalSeconds, $peakWorkingSet, $peakPrivate, [int64]$vram, $clock)
    Add-Content -Path (Join-Path $Out "runs.csv") -Value $line
    Write-Output "$label $([int]($end - $start).TotalSeconds) s"
    Start-Sleep -Seconds 2
}

Set-Content -Path (Join-Path $Out "runs.csv") -Value "label,scene,set,mode,round,pid,start,end,cpu_s,peak_working_set,peak_private,vram_peak,clock"
$smiLog = Start-Process -FilePath "nvidia-smi" -ArgumentList "--query-gpu=timestamp,clocks.gr,clocks.mem,power.draw,temperature.gpu,clocks_event_reasons.active,utilization.gpu --format=csv -lms 250 -f `"$(Join-Path $Out 'gpu.csv')`"" -WindowStyle Hidden -PassThru
$pmCsv = Join-Path $Out "presentmon.csv"
$pmLog = Join-Path $Out "presentmon.log"
# through cmd, whose redirection keeps PresentMon's messages (step 15's harness: started directly it stopped silently)
$pmLine = "/c `"`"$presentMon`" --process_name modernjk.x86_64.exe --process_name modernjk_sp.x86_64.exe --process_name openjo_sp.x86_64.exe " +
    "--output_file `"$pmCsv`" --v2_metrics --date_time --no_console_stats --session_name renderbench --stop_existing_session > `"$pmLog`" 2>&1`""
$pm = Start-Process -FilePath cmd.exe -ArgumentList $pmLine -WindowStyle Hidden -PassThru
try {
    if ($Lock -gt 0) { & nvidia-smi -lgc "$Lock,$Lock" | Out-File -Append (Join-Path $Out "lock.log") }
    Start-Sleep -Seconds 4
    $clock = if ($Lock -gt 0) { "locked" } else { "unlocked" }
    for ($round = 1; $round -le $Runs; $round++) {
        foreach ($set in $Sets) {
            foreach ($mode in $Modes) {
                if ($mode -ne "max" -and $round -gt $CappedRuns) { continue }
                foreach ($name in $Scenes) { Run $name $set $mode $round $clock }
            }
        }
    }
    if ($Unlocked) {
        if ($Lock -gt 0) { & nvidia-smi -rgc | Out-File -Append (Join-Path $Out "lock.log") }
        foreach ($set in $Sets) {
            foreach ($mode in $Modes) {
                foreach ($name in $Scenes) { Run $name $set $mode ($Runs + 1) "unlocked" }
            }
        }
    }
}
finally {
    if ($Lock -gt 0) { & nvidia-smi -rgc | Out-File -Append (Join-Path $Out "lock.log") }
    & $presentMon --session_name renderbench --terminate_existing_session | Out-Null
    Start-Sleep -Seconds 2
    Stop-Process -Id $smiLog.Id -Force -ErrorAction SilentlyContinue
    Set-Content -Path (Join-Path $Out "done.txt") -Value ([DateTime]::Now.ToString("o"))
}
