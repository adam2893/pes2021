# Restore ML slot ML00000001 from save-backup-pre-exhibitions, only if the live slot equals the s2-preseason backup (so nothing unbacked is lost).
$s = (Get-ChildItem -Path "$env:USERPROFILE\Documents" -Recurse -Directory -Filter save -ErrorAction SilentlyContinue | Where-Object { $_.FullName -match 'PES 2021' } | Select-Object -First 1).FullName
$live = Join-Path $s 'ML00000001'
$bak = 'C:\games\PES2021\probe6\save-backup-s2-preseason\ML00000001'
$src = 'C:\games\PES2021\probe6\save-backup-pre-exhibitions\ML00000001'
if ((Get-FileHash $live).Hash -ne (Get-FileHash $bak).Hash) { "live slot differs from the s2-preseason backup, not restoring"; exit 1 }
Copy-Item $src $live -Force
"restored; live hash " + (Get-FileHash $live).Hash.Substring(0,12) + " source " + (Get-FileHash $src).Hash.Substring(0,12)
