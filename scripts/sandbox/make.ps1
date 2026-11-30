# Writes out\WinCust.wsb: a disposable Windows without network that runs check.ps1 and then opens WinCust.
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not (Test-Path "$root\out\WinCust\WinCust.exe")) { Write-Error 'Run scripts\package.cmd first.'; exit 1 }
New-Item -ItemType Directory -Force "$root\out\sandbox-results" | Out-Null
function Get-Escaped([string]$text) { [Security.SecurityElement]::Escape($text) }
$xml = @"
<Configuration>
  <Networking>Disable</Networking>
  <vGPU>Disable</vGPU>
  <ClipboardRedirection>Disable</ClipboardRedirection>
  <MappedFolders>
    <MappedFolder>
      <HostFolder>$(Get-Escaped "$root\out\WinCust")</HostFolder>
      <SandboxFolder>C:\Source</SandboxFolder>
      <ReadOnly>true</ReadOnly>
    </MappedFolder>
    <MappedFolder>
      <HostFolder>$(Get-Escaped "$root\scripts\sandbox")</HostFolder>
      <SandboxFolder>C:\Check</SandboxFolder>
      <ReadOnly>true</ReadOnly>
    </MappedFolder>
    <MappedFolder>
      <HostFolder>$(Get-Escaped "$root\out\sandbox-results")</HostFolder>
      <SandboxFolder>C:\Results</SandboxFolder>
      <ReadOnly>false</ReadOnly>
    </MappedFolder>
  </MappedFolders>
  <LogonCommand>
    <Command>powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "Copy-Item C:\Source C:\WinCust -Recurse; Start-Process powershell.exe -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File','C:\Check\check.ps1'"</Command>
  </LogonCommand>
</Configuration>
"@
[IO.File]::WriteAllText("$root\out\WinCust.wsb", $xml)
"Written: $root\out\WinCust.wsb"
