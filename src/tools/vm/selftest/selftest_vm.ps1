# VM self-test of the input replayer: R2 (typing into Notepad), R5 (focus guard), R6 (expect timeout, abort_on).
# Run in the interactive session (scheduled task); writes <dir>\out_<tag>\ and <dir>\selftest_<tag>.json. Touches no game files.
param([Parameter(Mandatory = $true)][string]$Tag)
$ErrorActionPreference = 'Stop'
$d = Split-Path -Parent $MyInvocation.MyCommand.Path
$tool = Join-Path (Split-Path -Parent $d) 'replay_input.ps1'
$out = Join-Path $d "out_$Tag"
if (Test-Path $out) { "exists: $out"; exit 1 }
[void](New-Item -ItemType Directory $out)
function Replay($name, $watch) {
  $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $tool, '-Script', (Join-Path $d "$name.txt"), '-OutDir', $out, '-Tag', $name)
  if ($watch) { $a += @('-Watch', $watch) }
  & powershell.exe @a | Out-Null
  return $LASTEXITCODE
}
function Notepad($file) {
  Get-Process notepad -EA SilentlyContinue | Stop-Process -Force
  Start-Sleep -Milliseconds 500
  $p = Start-Process notepad.exe -ArgumentList "`"$file`"" -PassThru
  Start-Sleep -Seconds 2
  return $p
}
$res = [ordered]@{}
# R2
$f = Join-Path $out 'r2.txt'; Set-Content $f '' -NoNewline
$p = Notepad $f
$res.r2_exit = Replay 'r2_type' $null
Start-Sleep -Seconds 2
$res.r2_file = [IO.File]::ReadAllText($f)
Stop-Process -Id $p.Id -Force -EA SilentlyContinue
# R5: no Notepad at all
Get-Process notepad -EA SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500
$res.r5_exit = Replay 'r5_focus' $null
# R6a: Notepad focused, a marker that never comes
$w = Join-Path $out 'r6a_watch.log'; Set-Content $w '' -NoNewline
$f = Join-Path $out 'r6.txt'; Set-Content $f '' -NoNewline
$p = Notepad $f
$res.r6a_exit = Replay 'r6_timeout' $w
# R6b: the abort marker is written 3 s after the start
$w = Join-Path $out 'r6b_watch.log'; Set-Content $w '' -NoNewline
$j = Start-Job -ArgumentList $w { param($w) Start-Sleep -Seconds 3; Add-Content $w "noise line"; Add-Content $w "B139 DIALOG poster=1" }
$res.r6b_exit = Replay 'r6_abort' $w
Wait-Job $j | Out-Null; Remove-Job $j
Start-Sleep -Seconds 1
$res.r6_file = [IO.File]::ReadAllText($f)
Stop-Process -Id $p.Id -Force -EA SilentlyContinue
$res | ConvertTo-Json | Set-Content (Join-Path $d "selftest_$Tag.json")
