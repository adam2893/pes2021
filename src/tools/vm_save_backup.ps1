# Copy the PES 2021 save folder to a new dated backup folder (never overwrites): powershell -File vm_save_backup.ps1 <dest>
param([string]$dest)
$s = Get-ChildItem -Path "$env:USERPROFILE\Documents" -Recurse -Directory -Filter save -ErrorAction SilentlyContinue |
     Where-Object { $_.FullName -match 'PES 2021' } | Select-Object -First 1
if (-not $s) { "no save folder found"; exit 1 }
"save folder: " + $s.FullName
if (Test-Path $dest) { "backup exists, not overwritten: $dest"; exit 0 }
Copy-Item $s.FullName $dest -Recurse
"copied to $dest"
Get-ChildItem $dest -Recurse | Measure-Object -Property Length -Sum | ForEach-Object { "files " + $_.Count + ", bytes " + $_.Sum }
