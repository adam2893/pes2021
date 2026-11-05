# Top entries by size under a few VM folders (read-only).
foreach($r in 'C:\games','C:\pes',"$env:TEMP"){ "== $r"
 Get-ChildItem $r -Force -ErrorAction SilentlyContinue | ForEach-Object {
  $s=if($_.PSIsContainer){(Get-ChildItem $_.FullName -Recurse -Force -File -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum}else{$_.Length}
  '{0,8:N2} GB  {1}  {2}' -f ($s/1GB),$_.LastWriteTime.ToString('yyyy-MM-dd'),$_.FullName } | Sort-Object -Descending | Select-Object -First 8 }
