# Dedicated server plus one client.exe joining it on loopback, both with kpcbot; close both by pid, keep the log.
#   powershell -File tools\run-pair.ps1 -Name join -Seconds 40 [-World worlds/deathmatch/PM01] [-Setup 'startultimate 1'] [-Exec 'bot status']
# -Setup lines run on the server console before `start` (game variables are read when a world starts), -Exec lines after
# it (KPCBOT_EXEC). The game rewrites autoexec.cfg on
# exit: it is backed up to out\backup first and restored after.
param(
    [string]$Name = 'pair',
    [int]$Seconds = 40,
    [string]$World = 'worlds/deathmatch/PM01',
    [string]$Setup = '',
    [string]$Exec = ''
)
$root = Split-Path -Parent $PSScriptRoot
$game = 'D:\games\Kiss - Psycho Circus'
$log = Join-Path $env:LOCALAPPDATA 'kpcbot\kpcbot.log'
$launch = Join-Path $root 'build\kpcbot-launch.exe'
New-Item -ItemType Directory -Force (Join-Path $root 'out\backup') | Out-Null
$backup = Join-Path $root 'out\backup\autoexec.cfg'
Copy-Item (Join-Path $game 'autoexec.cfg') $backup -Force
if (Test-Path $log) { Remove-Item $log }
$env:KPCBOT_EXEC = $(if ($Setup) { "$Setup;" } else { '' }) + "start $World" + $(if ($Exec) { ";$Exec" } else { '' })
$server = Start-Process -FilePath $launch -ArgumentList @('--dedicated', '-nogamespy') -PassThru -WindowStyle Minimized
Remove-Item Env:KPCBOT_EXEC
Start-Sleep -Seconds 10
$cargs = @('--client', '-windowtitle', '"The Nightmare Child"', '-exedir', '"."', '-rez', '".\psycho.rez"', '-rez', '"."',
           '-rez', '".\KPCPatch.rez"', '+windowed', '1', '+connect', '127.0.0.1:42972')
$client = Start-Process -FilePath $launch -ArgumentList $cargs -PassThru -NoNewWindow `
    -RedirectStandardOutput (Join-Path $root 'out\launch-out.txt')
Start-Sleep -Seconds $Seconds
foreach ($p in @($client, $server)) {
    foreach ($k in @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)")) {
        Stop-Process -Id $k.ProcessId -Force -ErrorAction SilentlyContinue
    }
    Start-Sleep -Milliseconds 500
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue }
}
Start-Sleep -Milliseconds 800
Copy-Item $backup (Join-Path $game 'autoexec.cfg') -Force
$dir = Join-Path $root ("out\runs\{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss'), $Name)
New-Item -ItemType Directory -Force $dir | Out-Null
if (Test-Path $log) { Copy-Item $log $dir }
Write-Output "run dir: $dir"
