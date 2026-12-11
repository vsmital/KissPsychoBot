# Builds kpcbot and zips the release into out\release\kpcbot-<version>.zip (version default: the date).
#   powershell -File tools\package.ps1 [-Version v1.0.0]
param([string]$Version = (Get-Date -Format 'yyyyMMdd'))
$root = Split-Path -Parent $PSScriptRoot
& cmd /c (Join-Path $root 'tools\build.cmd')
if ($LASTEXITCODE) { throw 'build failed' }
$stage = Join-Path $root 'out\release\kpcbot'
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null
foreach ($f in 'build\kpcbot-launch.exe', 'build\kpcbot.dll', 'README.md', 'LICENSE', 'NOTICE.md', 'kpcbot.ini.example') {
    Copy-Item (Join-Path $root $f) $stage
}
$zip = Join-Path $root ("out\release\kpcbot-{0}.zip" -f $Version)
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Get-ChildItem $stage | Select-Object Name, Length | Format-Table -AutoSize | Out-String | Write-Output
Write-Output "release: $zip"
