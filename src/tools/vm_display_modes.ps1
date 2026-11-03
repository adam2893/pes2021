# Add 16:10 modes (MacBook 2560x1600; 1680x1050, 1440x900, 1280x800 for readable scaled streaming) to the Virtual Display Driver on the probe VM, then restart it.
# Run from the Mac: B64=$(iconv -t UTF-16LE src/tools/vm_display_modes.ps1 | base64); src/tools/vm.sh "powershell -NoProfile -EncodedCommand $B64"
# Keeps a one-time backup at C:\VirtualDisplayDriver\vdd_settings.xml.bak. Idempotent.
$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'
$f = 'C:\VirtualDisplayDriver\vdd_settings.xml'
if (-not (Test-Path "$f.bak")) { Copy-Item $f "$f.bak" }
$x = Get-Content $f -Raw
foreach ($m in @(@(2560, 1600), @(1680, 1050), @(1440, 900), @(1280, 800))) {
  if ($x -notmatch "<width>$($m[0])</width>\s*<height>$($m[1])</height>") {
    $x = $x -replace '<resolutions>', "<resolutions>`r`n        <resolution>`r`n            <width>$($m[0])</width>`r`n            <height>$($m[1])</height>`r`n            <refresh_rate>60</refresh_rate>`r`n        </resolution>"
    "added $($m[0])x$($m[1])"
  }
}
Set-Content -Path $f -Value $x -Encoding UTF8
$d = Get-PnpDevice -Class Display | Where-Object FriendlyName -like 'Virtual Display Driver*'
$d | Disable-PnpDevice -Confirm:$false; Start-Sleep 3; $d | Enable-PnpDevice -Confirm:$false; Start-Sleep 5
Get-CimInstance Win32_VideoController | ForEach-Object { "$($_.Name) | $($_.CurrentHorizontalResolution)x$($_.CurrentVerticalResolution) | $($_.Status)" }
