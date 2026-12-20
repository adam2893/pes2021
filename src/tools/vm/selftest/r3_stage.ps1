# R3 staging: refuses while cdb or PES2021 runs; records the MD5 of every live save file (pre) or compares them (post).
param([Parameter(Mandatory = $true)][ValidateSet('pre', 'post')][string]$Mode)
$ErrorActionPreference = 'Stop'
$d = 'C:\games\PES2021\probe6\vm\selftest\out_r3'
$s = Get-ChildItem -Path "$env:USERPROFILE\Documents" -Recurse -Directory -Filter save -EA SilentlyContinue | Where-Object { $_.FullName -match 'PES 2021' } | Select-Object -First 1
if (-not $s) { 'live save folder not found'; exit 1 }
$now = Get-ChildItem $s.FullName -File | ForEach-Object { "$($_.Name) $((Get-FileHash $_.FullName -Algorithm MD5).Hash)" }
if ($Mode -eq 'pre') {
  if (Get-Process cdb, PES2021 -EA SilentlyContinue) { 'cdb or PES2021 running: stopped'; exit 1 }
  if (Test-Path $d) { "exists: $d"; exit 1 }
  [void](New-Item -ItemType Directory $d); $now | Set-Content "$d\saves_pre.txt"; "pre: $($now.Count) files"
} else {
  if (Get-Process cdb, PES2021 -EA SilentlyContinue) { 'still running'; exit 1 }
  $pre = Get-Content "$d\saves_pre.txt"
  if ((Compare-Object $pre $now) -eq $null) { "saves unchanged ($($now.Count) files, MD5)" } else { 'SAVES DIFFER'; Compare-Object $pre $now; exit 1 }
}
