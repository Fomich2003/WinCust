# Saves the values WinCust can change, so they can be compared or returned by hand. Changes nothing.
#   backup-settings.ps1            writes out\backup\settings-<time>.txt
#   backup-settings.ps1 -Compare   compares the newest backup with the current values
param([switch]$Compare)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$dir = Join-Path $root 'out\backup'
$cv = 'HKCU:\Software\Microsoft\Windows\CurrentVersion'
$names = @(
    @("$cv\Themes\Personalize", 'AppsUseLightTheme'), @("$cv\Themes\Personalize", 'SystemUsesLightTheme'),
    @("$cv\Themes\Personalize", 'EnableTransparency'), @("$cv\Themes\Personalize", 'ColorPrevalence'),
    @("$cv\Explorer\Advanced", 'TaskbarAl'), @("$cv\Explorer\Advanced", 'ShowSecondsInSystemClock'),
    @("$cv\Explorer\Advanced", 'ShowTaskViewButton'), @("$cv\Search", 'SearchboxTaskbarMode'),
    @("$cv\Run", 'WinCust')
)
$now = foreach ($n in $names) {
    $item = Get-ItemProperty -Path $n[0] -Name $n[1] -ErrorAction SilentlyContinue
    if ($null -eq $item) { "$($n[0])\$($n[1]) = absent" } else { "$($n[0])\$($n[1]) = $($item.($n[1]))" }
}
if ($Compare) {
    $last = Get-ChildItem $dir -Filter 'settings-*.txt' -ErrorAction SilentlyContinue | Sort-Object Name | Select-Object -Last 1
    if (-not $last) { Write-Error 'No backup yet.'; exit 1 }
    $before = Get-Content $last.FullName
    $different = @(Compare-Object $before $now)
    if ($different.Count -eq 0) { "Same as $($last.Name)" } else { "Different from $($last.Name):"; $different | Format-Table -AutoSize }
    exit 0
}
New-Item -ItemType Directory -Force $dir | Out-Null
$file = Join-Path $dir "settings-$(Get-Date -Format 'yyyyMMdd-HHmmss').txt"
Set-Content -Path $file -Value $now -Encoding UTF8
"Saved: $file"
