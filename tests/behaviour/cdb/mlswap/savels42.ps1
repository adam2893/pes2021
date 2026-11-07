# List ML save slot files (size, time) in the live save folder and two backups.
$s = (Get-ChildItem -Path "$env:USERPROFILE\Documents" -Recurse -Directory -Filter save -ErrorAction SilentlyContinue | Where-Object { $_.FullName -match 'PES 2021' } | Select-Object -First 1).FullName
"live: $s"
foreach ($d in @($s, 'C:\games\PES2021\probe6\save-backup-pre-exhibitions', 'C:\games\PES2021\probe6\save-backup-s2-preseason')) {
  Get-ChildItem $d -Recurse -File | Where-Object { $_.FullName -match 'ML0' } | ForEach-Object { "$($d.Substring($d.Length-12)) $($_.FullName.Substring($d.Length)) $($_.Length) $($_.LastWriteTime)" }
}
