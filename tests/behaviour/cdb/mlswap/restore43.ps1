# Back up the live save folder to save-backup-pre-probe43 (never overwrites), then restore ML slot ML00000001 from
# save-backup-s2-preseason.
$s = (Get-ChildItem -Path "$env:USERPROFILE\Documents" -Recurse -Directory -Filter save -ErrorAction SilentlyContinue | Where-Object { $_.FullName -match 'PES 2021' } | Select-Object -First 1).FullName
$bk = 'C:\games\PES2021\probe6\save-backup-pre-probe43'
if (-not (Test-Path $bk)) { Copy-Item $s $bk -Recurse; "backed up live save to $bk" } else { "backup exists: $bk" }
$live = Join-Path $s 'ML00000001'
$src = 'C:\games\PES2021\probe6\save-backup-s2-preseason\ML00000001'
if ((Get-FileHash (Join-Path $bk 'ML00000001')).Hash -ne (Get-FileHash $live).Hash) { "backup does not match the live slot, not restoring"; exit 1 }
Copy-Item $src $live -Force
"restored; live hash " + (Get-FileHash $live).Hash.Substring(0,12) + " source " + (Get-FileHash $src).Hash.Substring(0,12)
