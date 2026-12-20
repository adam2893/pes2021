# Creates (or replaces) the interactive scheduled task pesreplay_<name> that runs <cmd> <args> (template: probe6\pesprobe68.xml).
param([Parameter(Mandatory = $true)][string]$Name, [Parameter(Mandatory = $true)][string]$Cmd, [string]$Arguments = '', [switch]$Run)
$ErrorActionPreference = 'Stop'
$p = 'C:\games\PES2021\probe6'
$x = (Get-Content "$p\pesprobe68.xml" -Raw).Replace('<Command>C:\games\PES2021\probe6\run68.cmd</Command>',
  "<Command>$Cmd</Command><Arguments>$Arguments</Arguments>")
if ($x -notmatch [regex]::Escape($Cmd)) { 'template not matched'; exit 1 }
$xml = "$p\vm\pesreplay_$Name.xml"
Set-Content $xml $x -Encoding Unicode
schtasks /create /tn "pesreplay_$Name" /xml $xml /f
if ($Run) { schtasks /run /tn "pesreplay_$Name" }
