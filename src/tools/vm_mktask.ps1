# Copy a VM probe scheduled task to a new probe number: powershell -File vm_mktask.ps1 pesprobe29 pesprobe30
# (run on the VM from C:\games\PES2021\probe6; the copy runs runN.cmd as the interactive user).
param([string]$from, [string]$to)
$x = schtasks /query /tn $from /xml | Out-String
$x = $x -replace "run\w+\.cmd", "run$($to -replace 'pesprobe','').cmd"
$p = "C:\games\PES2021\probe6\$to.xml"
[IO.File]::WriteAllText($p, $x, [Text.Encoding]::Unicode)
schtasks /create /tn $to /xml $p /f
