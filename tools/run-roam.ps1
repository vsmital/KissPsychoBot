# M3 roaming check: 4 bots per deathmatch map on the dedicated server, then a summary per map.
#   powershell -File tools\run-roam.ps1 -Seconds 300 [-Maps 01,02]
param([int]$Seconds = 300, [string[]]$Maps = @('01','02','03','04','05','06','07','08','09','10'))
$root = Split-Path -Parent $PSScriptRoot
$Maps = $Maps -split ',' | ForEach-Object { '{0:D2}' -f [int]$_ }   # -Maps 01,02 may arrive as one string or as numbers
$env:KPCBOT_NOFIGHT = '1'
foreach ($m in $Maps) {
    $env:KPCBOT_EXEC = "start worlds/deathmatch/PM$m;wait 3000;bot add Gene;bot add Paul;bot add Ace;bot add Peter"
    $out = powershell -NoProfile -File (Join-Path $root 'tools\run-dedicated.ps1') -Name "roam-PM$m" -Seconds $Seconds
    Remove-Item Env:KPCBOT_EXEC
    Start-Sleep -Seconds 3   # let the server release its port before the next map
    $dir = ($out | Select-String 'run dir: (.*)').Matches[0].Groups[1].Value
    $log = Get-Content (Join-Path $dir 'kpcbot.log')
    $nav = ($log | Select-String 'nav: .*nodes' | Select-Object -Last 1).Line -replace '^.*nav: \S+ from \S+ ', ''
    $stuck = @($log | Select-String -CaseSensitive 'STUCK').Count
    $last = @{}
    foreach ($l in ($log | Select-String "bots: '(\w+)' pos .*goals (\d+), replans (\d+), stuck (\d+)")) {
        $g = $l.Matches[0].Groups; $last[$g[1].Value] = "$($g[1].Value) goals $($g[2].Value) replans $($g[3].Value)"
    }
    $deaths = @($log | Select-String "player state \d -> 2").Count
    Write-Output ("PM{0}: {1} | stuck reports {2}, deaths {3} | {4}" -f $m, $nav, $stuck, $deaths, (($last.Values | Sort-Object) -join '; '))
}
Remove-Item Env:KPCBOT_NOFIGHT
