# Runs inside Windows Sandbox only. Applies every setting with the real engine, rolls back, and compares
# the registry before and after. Results go to the mapped results folder.
$ErrorActionPreference = 'Stop'
if ($env:USERNAME -ne 'WDAGUtilityAccount') {
    Write-Error 'This check changes settings and runs only inside Windows Sandbox.'
    exit 2
}

$app = 'C:\WinCust'
$results = 'C:\Results'
$log = Join-Path $results 'check.txt'
Set-Content -Path $log -Value "WinCust check $(Get-Date -Format s)" -Encoding UTF8
function Write-Log([string]$text) { Add-Content -Path $log -Value $text -Encoding UTF8; Write-Host $text }
$script:failed = 0
function Assert-That([bool]$condition, [string]$name) {
    if ($condition) { Write-Log "PASS  $name" } else { $script:failed++; Write-Log "FAIL  $name" }
}

$cv = 'HKCU:\Software\Microsoft\Windows\CurrentVersion'
$keys = @(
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
    @('HKCU:\Control Panel\Desktop', 'UserPreferencesMask')
)
function Get-Values {
    ($keys | ForEach-Object {
        $item = Get-ItemProperty -Path $_[0] -Name $_[1] -ErrorAction SilentlyContinue
        if ($null -eq $item) { "$($_[1])=absent" } else { "$($_[1])=$(@($item.($_[1])) -join ' ')" }
    }) -join '; '
}

function Start-Engine {
    $p = Start-Process "$app\WinCustEngine.exe" -PassThru
    Start-Sleep -Seconds 2
    return $p
}
function Connect-Engine {
    $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
    $session = (Get-Process -Id $PID).SessionId
    $pipe = New-Object IO.Pipes.NamedPipeClientStream('.', "WinCust-$session-$sid", [IO.Pipes.PipeDirection]::InOut)
    $pipe.Connect(5000)
    return $pipe
}
$script:id = 0
function Send-Command($pipe, [string]$cmd, [hashtable]$payload = @{}) {
    $script:id++
    $message = $payload.Clone(); $message.id = $script:id; $message.cmd = $cmd
    $bytes = [Text.Encoding]::UTF8.GetBytes((ConvertTo-Json $message -Compress -Depth 6) + "`n")
    $pipe.Write($bytes, 0, $bytes.Length)
    $buffer = New-Object byte[] 1
    $line = New-Object Collections.Generic.List[byte]
    while ($pipe.Read($buffer, 0, 1) -eq 1 -and $buffer[0] -ne 10) { $line.Add($buffer[0]) }
    return [Text.Encoding]::UTF8.GetString($line.ToArray()) | ConvertFrom-Json
}

# Widgets become visible only after they were drawn once.
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class WidgetWindows {
    delegate bool Each(IntPtr window, IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(Each each, IntPtr data);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr window, StringBuilder name, int max);
    public static int Visible(int pid) {
        int count = 0;
        EnumWindows((window, data) => {
            uint owner; GetWindowThreadProcessId(window, out owner);
            var name = new StringBuilder(64); GetClassName(window, name, 64);
            if (owner == pid && name.ToString() == "WinCustWidget" && IsWindowVisible(window)) count++;
            return true;
        }, IntPtr.Zero);
        return count;
    }
}
'@

$all = @{
    'theme.apps' = 0; 'theme.system' = 0; 'theme.transparency' = 0; 'theme.accentOnTaskbar' = 1
    'taskbar.alignment' = 0; 'taskbar.seconds' = 1; 'taskbar.taskView' = 0; 'taskbar.search' = 1
    'taskbar.combine' = 2; 'taskbar.badges' = 0; 'taskbar.flashing' = 0; 'taskbar.desktopCorner' = 0
    'start.layout' = 1; 'start.recommendations' = 0; 'start.recentItems' = 0; 'start.recentApps' = 0; 'start.allPins' = 1
    'explorer.hideExtensions' = 0; 'explorer.hidden' = 1; 'explorer.openTo' = 1; 'explorer.compact' = 1
    'explorer.checkBoxes' = 1; 'theme.accentOnTitles' = 1; 'game.mode' = 0; 'power.acMode' = 1
    'anim.client' = 0; 'anim.minimize' = 0; 'anim.menu' = 0; 'visual.shadow' = 0; 'visual.dragFull' = 0
}

try {
    $before = Get-Values
    Write-Log "before: $before"

    $engine = Start-Engine
    Assert-That (-not $engine.HasExited) 'engine starts'
    Assert-That ((Get-Values) -eq $before) 'starting the engine changes nothing'
    Assert-That (-not (Test-Path "$env:LOCALAPPDATA\WinCust\original.json")) 'starting the engine saves nothing'

    $pipe = Connect-Engine
    $state = Send-Command $pipe 'getState'
    Assert-That $state.ok 'engine answers'
    $missing = @($state.settings.PSObject.Properties | Where-Object { -not $_.Value.available } | ForEach-Object { $_.Name })
    Write-Log "not available here: $($missing -join ', ')"
    foreach ($id in $missing) { $all.Remove($id) }
    Assert-That ($all.Count + $missing.Count -eq @($state.settings.PSObject.Properties).Count) 'the check covers every setting'
    $apply = Send-Command $pipe 'apply' @{ values = $all }
    Assert-That $apply.ok "apply all settings $($apply.error) $($apply.failedId)"
    Write-Log "applied: $(Get-Values)"
    Start-Sleep -Seconds 18
    Assert-That ((Get-Values) -eq $before) 'countdown without Keep rolls everything back'

    Assert-That (Send-Command $pipe 'apply' @{ values = $all }).ok 'apply again'
    Assert-That (Send-Command $pipe 'keep').ok 'keep'
    $kept = Get-Values
    Start-Sleep -Seconds 18
    Assert-That ((Get-Values) -eq $kept) 'kept settings stay'
    Assert-That (Send-Command $pipe 'restoreAll').ok 'return everything'
    Assert-That ((Get-Values) -eq $before) 'all values are as before'

    Assert-That (Send-Command $pipe 'apply' @{ values = $all }).ok 'apply before the crash'
    $pipe.Dispose()
    Stop-Process -Id $engine.Id -Force
    Start-Sleep -Seconds 1
    Assert-That ((Get-Values) -ne $before) 'killed engine leaves changed settings'
    $engine = Start-Engine
    Assert-That ((Get-Values) -eq $before) 'restarted engine rolls back after the crash'

    $pipe = Connect-Engine
    Assert-That (Send-Command $pipe 'apply' @{ values = $all }).ok 'apply before --restore'
    Assert-That (Send-Command $pipe 'keep').ok 'keep before --restore'
    $restore = Start-Process "$app\WinCustEngine.exe" -ArgumentList '--restore' -Wait -PassThru
    Assert-That ($restore.ExitCode -eq 0) '--restore succeeds'
    Assert-That ((Get-Values) -eq $before) '--restore returns everything'

    Assert-That (Send-Command $pipe 'applyProfile' @{ profile = 'games' }).ok 'games profile'
    Assert-That (Send-Command $pipe 'keep').ok 'keep the games profile'
    Write-Log "games: $(Get-Values)"
    $standard = Send-Command $pipe 'applyProfile' @{ profile = 'standard' }
    Assert-That $standard.ok 'standard profile'
    Assert-That (Send-Command $pipe 'keep').ok 'keep the standard profile'
    Assert-That ((Get-Values) -eq $before) 'standard returns what games changed'

    $config = @{
        clock = @{ enabled = $true; x = 600; y = 60 }; system = @{ enabled = $true; x = 600; y = 220 }
        network = @{ enabled = $true; x = 600; y = 300 }; disk = @{ enabled = $true; x = 600; y = 380 }
        battery = @{ enabled = $true; x = 600; y = 440 }; music = @{ enabled = $true; x = 600; y = 500 }
    }
    Assert-That (Send-Command $pipe 'setConfig' @{ config = $config }).ok 'widgets on'
    Start-Sleep -Seconds 10
    $visible = [WidgetWindows]::Visible($engine.Id)
    Assert-That ($visible -eq 6) "all 6 widgets are drawn on the desktop ($visible)"
    $engine.Refresh()
    $cpuStart = $engine.TotalProcessorTime.TotalSeconds
    Start-Sleep -Seconds 60
    $engine.Refresh()
    $cpu = ($engine.TotalProcessorTime.TotalSeconds - $cpuStart) / 60 / [Environment]::ProcessorCount * 100
    $mb = $engine.PrivateMemorySize64 / 1MB
    Write-Log ('engine with all widgets: {0:N1} MB private, {1:N3}% CPU over 60 s' -f $mb, $cpu)
    Assert-That ($mb -le 20) 'memory within 20 MB'
    Assert-That ($cpu -le 0.2) 'CPU within 0.2%'
    $pipe.Dispose()
} catch {
    $script:failed++
    Write-Log "ERROR $($_.Exception.Message)"
}
Write-Log "finished, failures: $script:failed"
Start-Process "$app\WinCust.exe"
