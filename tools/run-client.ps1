# Run client.exe (built-in server) with kpcbot in a window for a fixed time, close it by pid, keep the logs.
#   powershell -File tools\run-client.ps1 -Name runworld -Seconds 45 [-World worlds/deathmatch/PM01 | -Menu] [-Extra '+var value ...']
# The game rewrites autoexec.cfg and the profile in its folder on exit: they are backed up to out\backup first and
# restored after; the files the game wrote are kept in the run directory (game-*.cfg).
param(
    [string]$Name = 'client',
    [int]$Seconds = 45,
    [string]$World = 'worlds/deathmatch/PM01',
    [string]$Extra = '',
    [switch]$Menu # open the menu instead of +runworld (e.g. to host from it)
)
$root = Split-Path -Parent $PSScriptRoot
$game = 'D:\games\Kiss - Psycho Circus'
$log = Join-Path $env:LOCALAPPDATA 'kpcbot\kpcbot.log'
New-Item -ItemType Directory -Force (Join-Path $root 'out\backup') | Out-Null
$backup = Join-Path $root 'out\backup\autoexec.cfg'
Copy-Item (Join-Path $game 'autoexec.cfg') $backup -Force
$profiles = Join-Path $root 'out\backup\profiles'
if (Test-Path $profiles) { Remove-Item -Recurse -Force $profiles }
Copy-Item (Join-Path $game 'profiles') $profiles -Recurse -Force
if (Test-Path $log) { Remove-Item $log }
# psycho.exe's own command line (recorded 2026-12-10), plus a window and the world.
$args = @('--client', '-windowtitle', '"The Nightmare Child"', '-exedir', '"."', '-rez', '".\psycho.rez"', '-rez', '"."',
          '-rez', '".\KPCPatch.rez"', '+windowed', '1')
if (-not $Menu) { $args += @('+runworld', $World) }
if ($Extra) { $args += ($Extra -split ' ') }
$l = Start-Process -FilePath (Join-Path $root 'build\kpcbot-launch.exe') -ArgumentList $args -PassThru -NoNewWindow `
    -RedirectStandardOutput (Join-Path $root 'out\launch-out.txt')
Start-Sleep -Seconds $Seconds
$kids = @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($l.Id)")
foreach ($k in $kids) { Stop-Process -Id $k.ProcessId -Force -ErrorAction SilentlyContinue }
Start-Sleep -Milliseconds 800
if (-not $l.HasExited) { Stop-Process -Id $l.Id -Force -ErrorAction SilentlyContinue }
$dir = Join-Path $root ("out\runs\{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss'), $Name)
New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item (Join-Path $game 'autoexec.cfg') (Join-Path $dir 'game-autoexec.cfg') -Force
Get-ChildItem (Join-Path $game 'profiles') -Filter *.cfg | ForEach-Object { Copy-Item $_.FullName (Join-Path $dir "game-profile-$($_.Name)") -Force }
Copy-Item $backup (Join-Path $game 'autoexec.cfg') -Force
Get-ChildItem $profiles -Filter *.cfg | ForEach-Object { Copy-Item $_.FullName (Join-Path $game "profiles\$($_.Name)") -Force }
if (Test-Path $log) { Copy-Item $log $dir }
Write-Output "run dir: $dir"
