# Runs in the interactive desktop session (scheduled task pesprobe90 -> run90.cmd). Reads ui_cmd.txt, one command per line:
#   shot <file.png>          screenshot of the primary screen into probe6\
#   key <scancode-hex> [ms]  press and release a key by hardware scancode (hold ms, default 80)
#   wait <ms>
#   focus <process name>     bring that process's main window to the front
# Writes ui_done.txt when finished.
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class UI {
  [StructLayout(LayoutKind.Sequential)] public struct KI { public ushort vk, scan; public uint flags, time; public IntPtr extra; }
  [StructLayout(LayoutKind.Explicit, Size=40)] public struct INPUT { [FieldOffset(0)] public uint type; [FieldOffset(8)] public KI ki; }
  [DllImport("user32.dll")] public static extern uint SendInput(uint n, INPUT[] i, int size);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  public static void Key(ushort scan, bool up) {
    var i = new INPUT[1]; i[0].type = 1; i[0].ki.scan = (ushort)(scan & 0xFF);
    i[0].ki.flags = 8u | (up ? 2u : 0u) | ((scan & 0xE000) != 0 ? 1u : 0u);
    SendInput(1, i, 40);
  }
}
"@
$d = 'C:\games\PES2021\probe6'
Remove-Item "$d\ui_done.txt" -ErrorAction SilentlyContinue
foreach ($l in Get-Content "$d\ui_cmd.txt") {
  $p = $l.Trim() -split '\s+'
  switch ($p[0]) {
    'shot' {
      $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
      $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
      $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
      $bmp.Save("$d\$($p[1])", [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
    }
    'key' {
      $s = [Convert]::ToUInt16($p[1], 16); $ms = if ($p.Count -gt 2) { [int]$p[2] } else { 80 }
      [UI]::Key($s, $false); Start-Sleep -Milliseconds $ms; [UI]::Key($s, $true); Start-Sleep -Milliseconds 120
    }
    'wait' { Start-Sleep -Milliseconds ([int]$p[1]) }
    'focus' {
      $w = Get-Process $p[1] -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
      if ($w) { [UI]::ShowWindow($w.MainWindowHandle, 9) | Out-Null; [UI]::SetForegroundWindow($w.MainWindowHandle) | Out-Null }
    }
  }
}
'done' | Set-Content "$d\ui_done.txt"
