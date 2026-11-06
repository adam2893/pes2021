# Probe progress on the VM: powershell -File vm_probe_status.ps1 <log path>
# Prints log growth and game CPU time over 10 s, the last log lines and the count of "G " lines.
param([string]$log)
$a = (Get-Item $log).Length; $p = (Get-Process PES2021 -ErrorAction SilentlyContinue).CPU
Start-Sleep 10
$b = (Get-Item $log).Length; $q = (Get-Process PES2021 -ErrorAction SilentlyContinue).CPU
"log $a -> $b bytes, game cpu $p -> $q s"
Get-Content $log -Tail 4
"G lines: " + (Select-String -Path $log -Pattern '^G ').Count
