# Lab copy only: gives the running training or match the controller records of one file (rs_main.txt, docs/me/vm-lab.md). The debugger lets go by itself after the last one.
param([Parameter(Mandatory = $true)][string]$Pads, [Parameter(Mandatory = $true)][string]$Out)
$d = 'C:\games\me_lab'
[IO.File]::WriteAllBytes("$d\pads.bin", [Convert]::FromBase64String([IO.File]::ReadAllText("$d\$Pads.txt")))
$n = (Get-Item "$d\pads.bin").Length / 20
$c = Get-CimInstance Win32_Process -Filter "Name='PES2021.exe'" | Where-Object ExecutablePath -eq 'C:\games\PES2021_lab\PES2021.exe'
if (-not $c) { Set-Content "$Out\$Pads.log" 'the lab game is not running'; exit 1 }
Start-Process 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe' -WindowStyle Hidden -Wait -ArgumentList '-pd', '-G', '-p', $c.ProcessId, '-c', ('"r $t2 = 0n{0}; $$>< C:/games/me_lab/rs_main.txt"' -f $n), '-logo', "$Out\$Pads.log"
