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
    @("$cv\Explorer\Advanced", 'TaskbarGlomLevel'), @("$cv\Explorer\Advanced", 'TaskbarBadges'),
    @("$cv\Explorer\Advanced", 'TaskbarFlashing'), @("$cv\Explorer\Advanced", 'TaskbarSd'),
    @("$cv\Explorer\Advanced", 'Start_Layout'), @("$cv\Explorer\Advanced", 'Start_IrisRecommendations'),
    @("$cv\Explorer\Advanced", 'Start_TrackDocs'), @("$cv\Start", 'ShowRecentList'), @("$cv\Start", 'ShowAllPinsList'),
    @("$cv\Explorer\Advanced", 'HideFileExt'), @("$cv\Explorer\Advanced", 'Hidden'),
    @("$cv\Explorer\Advanced", 'LaunchTo'), @("$cv\Explorer\Advanced", 'UseCompactMode'),
    @("$cv\Explorer\Advanced", 'AutoCheckSelect'), @('HKCU:\Software\Microsoft\Windows\DWM', 'ColorPrevalence'),
    @('HKCU:\Software\Microsoft\GameBar', 'AutoGameModeEnabled'),
    @('HKCU:\Control Panel\Desktop\WindowMetrics', 'MinAnimate'), @('HKCU:\Control Panel\Desktop', 'DragFullWindows'),
    @('HKCU:\Control Panel\Desktop', 'UserPreferencesMask'),
    @("$cv\Run", 'WinCust')
)
$now = foreach ($n in $names) {
    $item = Get-ItemProperty -Path $n[0] -Name $n[1] -ErrorAction SilentlyContinue
    if ($null -eq $item) { "$($n[0])\$($n[1]) = absent" } else { "$($n[0])\$($n[1]) = $(@($item.($n[1])) -join ' ')" }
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
