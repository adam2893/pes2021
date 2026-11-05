# Extend C: into all unallocated space after a vdisk grow.
Update-HostStorageCache
$max=(Get-PartitionSupportedSize -DriveLetter C).SizeMax
Resize-Partition -DriveLetter C -Size $max
'C: {0:N1} GB, free {1:N1} GB' -f ((Get-Partition -DriveLetter C).Size/1GB),((Get-PSDrive C).Free/1GB)
