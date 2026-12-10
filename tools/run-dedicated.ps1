# Run Dedicated.exe with kpcbot for a fixed time in its own console, close it by pid, keep the logs.
#   powershell -File tools\run-dedicated.ps1 -Name smoke -Seconds 30 [-GameArgs '-exec D:\KissPsychoBot\out\cfg\start-pm01.cfg']
# Dedicated.exe takes only -exec, +gamespy_port and +variables on its command line; functions such as start go in the config.
param(
    [string]$Name = 'dedicated',
    [int]$Seconds = 30,
    [string]$GameArgs = '-exec ' + (Join-Path (Split-Path -Parent $PSScriptRoot) 'out\cfg\start-pm01.cfg')
)
$root = Split-Path -Parent $PSScriptRoot
$log = Join-Path $env:LOCALAPPDATA 'kpcbot\kpcbot.log'
if (Test-Path $log) { Remove-Item $log }
$launcher = Join-Path $root 'build\kpcbot-launch.exe'
$args = @('--dedicated', '-nogamespy') + ($GameArgs -split ' ')
$l = Start-Process -FilePath $launcher -ArgumentList $args -PassThru
Start-Sleep -Seconds $Seconds
$kids = @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($l.Id)")
foreach ($k in $kids) { Stop-Process -Id $k.ProcessId -Force -ErrorAction SilentlyContinue }
Start-Sleep -Milliseconds 500
if (-not $l.HasExited) { Stop-Process -Id $l.Id -Force -ErrorAction SilentlyContinue }
$dir = Join-Path $root ("out\runs\{0}-{1}" -f (Get-Date -Format 'yyyyMMdd-HHmmss'), $Name)
New-Item -ItemType Directory -Force $dir | Out-Null
if (Test-Path $log) { Copy-Item $log $dir }
Write-Output "run dir: $dir"

