# Set the primary display mode on the probe VM. Must run in the signed-in session (session 1), e.g. via a schtasks /it task.
# usage: powershell -NoProfile -File vm_set_mode.ps1 [-W 2560] [-H 1600] [-Hz 60]   (writes the result to vm_set_mode.log next to it)
param([int]$W = 2560, [int]$H = 1600, [int]$Hz = 60)
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Disp {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
  public struct DEVMODE {
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
    public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra; public int dmFields;
    public int dmPositionX, dmPositionY, dmDisplayOrientation, dmDisplayFixedOutput;
    public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
    public short dmLogPixels; public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
    public int dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth, dmPanningHeight;
  }
  [DllImport("user32.dll")] public static extern bool EnumDisplaySettings(string dev, int mode, ref DEVMODE dm);
  [DllImport("user32.dll")] public static extern int ChangeDisplaySettings(ref DEVMODE dm, int flags);
}
'@
$log = Join-Path $PSScriptRoot 'vm_set_mode.log'
$dm = New-Object Disp+DEVMODE; $dm.dmSize = [Runtime.InteropServices.Marshal]::SizeOf($dm)
$found = $false; $i = 0
while ([Disp]::EnumDisplaySettings([NullString]::Value, $i, [ref]$dm)) { if ($dm.dmPelsWidth -eq $W -and $dm.dmPelsHeight -eq $H -and $dm.dmDisplayFrequency -eq $Hz) { $found = $true; break }; $i++ }
if (-not $found) {
  $modes = @(); $j = 0; $m = New-Object Disp+DEVMODE; $m.dmSize = $dm.dmSize
  while ([Disp]::EnumDisplaySettings([NullString]::Value, $j, [ref]$m)) { $modes += "$($m.dmPelsWidth)x$($m.dmPelsHeight)@$($m.dmDisplayFrequency)"; $j++ }
  "mode ${W}x${H}@${Hz} not offered by the display; offered: $(($modes | Select-Object -Unique) -join ' ')" | Out-File $log; exit 1
}
$dm.dmFields = 0x00080000 -bor 0x00100000 -bor 0x00400000   # PELSWIDTH | PELSHEIGHT | DISPLAYFREQUENCY
$r = [Disp]::ChangeDisplaySettings([ref]$dm, 1)              # CDS_UPDATEREGISTRY
"ChangeDisplaySettings ${W}x${H}@${Hz} -> $r (0 = ok)" | Out-File $log
