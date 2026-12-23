# Tells which menu the lab copy shows: writes "<time> screen <name>" to -Log each time another menu of lab_screens.txt appears ("other" in between).
# Only looks at the picture of the desktop. lab_run.ps1 starts it for the menus; replay_input.ps1 waits for its lines.
param([Parameter(Mandatory = $true)][string]$Log, [string]$Picture)
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class Look {
  const int Columns = 12, Rows = 6;
  // mean difference between the averages of a rectangle (ten-thousandths of the picture) and the stored ones
  public static double Distance(Bitmap m, int[] r, byte[] want) {
    var d = m.LockBits(new Rectangle(0, 0, m.Width, m.Height), ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb);
    try {
      var line = new byte[d.Stride]; double sum = 0; var total = new long[Rows, Columns, 3]; var count = new int[Rows, Columns];
      double x0 = r[0] * m.Width / 10000.0, y0 = r[1] * m.Height / 10000.0, w = (r[2] - r[0]) * m.Width / 10000.0, h = (r[3] - r[1]) * m.Height / 10000.0;
      for (int y = (int)y0; y < y0 + h && y < m.Height; y++) {
        Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), line, 0, d.Stride); int j = Math.Min(Rows - 1, Math.Max(0, (int)((y - y0) * Rows / h)));
        for (int x = (int)x0; x < x0 + w && x < m.Width; x++) { int i = Math.Min(Columns - 1, Math.Max(0, (int)((x - x0) * Columns / w))); count[j, i]++; for (int c = 0; c < 3; c++) total[j, i, c] += line[3 * x + 2 - c]; }
      }
      for (int j = 0, k = 0; j < Rows; j++) for (int i = 0; i < Columns; i++) for (int c = 0; c < 3; c++) sum += Math.Abs((double)total[j, i, c] / Math.Max(1, count[j, i]) - want[k++]);
      return sum / want.Length;
    } finally { m.UnlockBits(d); }
  }
}
'@
$known = foreach ($l in Get-Content (Join-Path $PSScriptRoot lab_screens.txt)) {
  if ($l -and -not $l.StartsWith('#')) { $n, $most, $r, $c = $l -split ' '; [pscustomobject]@{ Name = $n; Most = [double]$most; Box = [int[]]($r -split ','); Want = [byte[]]@(for ($i = 0; $i -lt $c.Length; $i += 2) { [Convert]::ToByte($c.Substring($i, 2), 16) }) } }
}
function Get-Screen($m) { foreach ($k in $known) { if ([Look]::Distance($m, $k.Box, $k.Want) -lt $k.Most) { return $k.Name } }; 'other' }     # the first that fits
if ($Picture) { $m = New-Object Drawing.Bitmap $Picture; Get-Screen $m; $known | ForEach-Object { "{0} {1:n1}" -f $_.Name, [Look]::Distance($m, $_.Box, $_.Want) }; exit 0 }      # test: one picture, with all distances
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$b = [Windows.Forms.SystemInformation]::VirtualScreen; $m = New-Object Drawing.Bitmap $b.Width, $b.Height, ([Drawing.Imaging.PixelFormat]::Format24bppRgb); $g = [Drawing.Graphics]::FromImage($m); $last = ''
while ($true) {
  try { $g.CopyFromScreen($b.X, $b.Y, 0, 0, $m.Size) } catch { Start-Sleep 1; continue }
  $now = Get-Screen $m
  if ($now -ne $last) { [IO.File]::AppendAllText($Log, "$(Get-Date -Format 'HH:mm:ss.fff') screen $now`r`n"); $last = $now }
  Start-Sleep -Milliseconds 300
}
