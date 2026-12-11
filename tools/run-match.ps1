# M4/M5 match check: N bots on one map for a fixed time on the dedicated server, then a summary.
#   powershell -File tools\run-match.ps1 -Map 01 -Seconds 300 [-Bots 4] [-Settings 'gametype 1;teamplay 1']
param([string]$Map = '01', [int]$Seconds = 300, [int]$Bots = 4, [string]$Settings = '', [string]$Name = 'match', [string[]]$Spec = @())  # -Spec 'Gene 5','Paul 1': bots with skills
$root = Split-Path -Parent $PSScriptRoot
$cfg = Join-Path $root "out\cfg\$Name.cfg"
New-Item -ItemType Directory -Force (Split-Path $cfg) | Out-Null
$lines = @($Settings -split ';' | Where-Object { $_.Trim() } | ForEach-Object { $k, $v = $_.Trim() -split ' ', 2; '"{0}" "{1}"' -f $k, $v })
(@('"hostname" "kpcbot test"', '"maxclients" "16"') + $lines) | Set-Content -Encoding ascii $cfg
$Map = '{0:D2}' -f [int]$Map
if ($Spec.Count -eq 1) { $Spec = $Spec[0] -split ',' }
if ($Spec.Count -eq 0) { $Spec = @('Gene','Paul','Ace','Peter','Tommy','Eric','Vinnie','Bruce')[0..($Bots - 1)] }
$names = $Spec | ForEach-Object { ($_.Trim() -split ' ')[0] }
$env:KPCBOT_EXEC = "start worlds/deathmatch/PM$Map;wait 3000;" + (($Spec | ForEach-Object { "bot add $($_.Trim())" }) -join ';')
$out = powershell -NoProfile -File (Join-Path $root 'tools\run-dedicated.ps1') -Name "$Name-PM$Map" -Seconds $Seconds -GameArgs "-exec $cfg"
Remove-Item Env:KPCBOT_EXEC
$dir = ($out | Select-String 'run dir: (.*)').Matches[0].Groups[1].Value
$log = Get-Content (Join-Path $dir 'kpcbot.log')
Write-Output "run: $dir"
foreach ($n in $names) {
    $frags = ($log | Select-String "'$n' frags -?\d+ -> (-?\d+)" | Select-Object -Last 1)
    $f = if ($frags) { $frags.Matches[0].Groups[1].Value } else { '0' }
    $deaths = @($log | Select-String "'$n' player state \d -> 2").Count
    $shots = ($log | Select-String "'$n' fires .*\((\d+) shots\)" | Select-Object -Last 1)
    $s = if ($shots) { $shots.Matches[0].Groups[1].Value } else { '0' }
    $sw = @($log | Select-String "'$n' switches weapon").Count
    $it = @($log | Select-String "'$n' at item").Count
    $st = @($log | Select-String -CaseSensitive "'$n' STUCK").Count
    $join = ($log | Select-String "'$n' joins (.*)" | Select-Object -Last 1)
    $j = if ($join) { $join.Matches[0].Groups[1].Value } else { '' }
    Write-Output ("{0}: frags {1}, deaths {2}, shots >= {3}, switches {4}, items {5}, stuck {6} | {7}" -f $n, $f, $deaths, $s, $sw, $it, $st, $j)
}
