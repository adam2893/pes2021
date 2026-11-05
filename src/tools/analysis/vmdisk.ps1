# Disk layout and a few file sizes on the VM (read-only).
Get-ChildItem C:\pes\*.tgz,C:\pes\windbg.bin | ForEach-Object { '{0,6} MB  {1}' -f [int]($_.Length/1MB),$_.Name }
Get-Disk | ForEach-Object { 'disk {0}  {1:N1} GB  {2}' -f $_.Number,($_.Size/1GB),$_.PartitionStyle }
Get-Partition | ForEach-Object { 'disk {0} part {1}  {2}  {3}  {4:N1} GB' -f $_.DiskNumber,$_.PartitionNumber,$_.DriveLetter,$_.Type,($_.Size/1GB) }
