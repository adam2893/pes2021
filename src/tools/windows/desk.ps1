# Drives our own program in the desktop session: reads desk.txt line by line. Only for a program this script started.
$N='C:\games\pes_native'; $O="$N\out\desk"; New-Item -ItemType Directory -Force $O | Out-Null
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Runtime.InteropServices; using System.Drawing;
public static class D {
  [StructLayout(LayoutKind.Sequential)] public struct KI { public uint type; public uint pad0; public ushort vk; public ushort scan; public uint flags; public uint time; public IntPtr extra; public long pad1; }
  [DllImport("user32.dll")] static extern uint SendInput(uint n, KI[] i, int size);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] static extern void mouse_event(uint f, uint x, uint y, uint d, UIntPtr e);
  public static void Front(IntPtr h) { R r; GetWindowRect(h, out r); SetCursorPos(r.l + 200, r.t + 12); mouse_event(2, 0, 0, 0, UIntPtr.Zero); mouse_event(4, 0, 0, 0, UIntPtr.Zero); }
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool r);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
  public struct R { public int l, t, r, b; }
  public static uint Key(int scan, bool ext, bool up) { var k = new KI[1]; k[0].type = 1; k[0].scan = (ushort)scan; k[0].flags = 8u | (ext ? 1u : 0) | (up ? 2u : 0); return SendInput(1, k, Marshal.SizeOf(typeof(KI))); }
  public static string Shot(IntPtr h, string f) { R r; GetWindowRect(h, out r); using (var b = new Bitmap(r.r - r.l, r.b - r.t)) { using (var g = Graphics.FromImage(b)) g.CopyFromScreen(r.l, r.t, 0, 0, b.Size); b.Save(f, System.Drawing.Imaging.ImageFormat.Png); } return (r.r - r.l) + "x" + (r.b - r.t); }
}
'@
[D]::SetProcessDPIAware() | Out-Null
$env:PATH="$N\tools\SDL3-3.4.22\x86_64-w64-mingw32\bin;$N\tools\llvm-mingw-20261215-ucrt-x86_64\bin;$env:PATH"
$S=@{up=0x148;down=0x150;left=0x14B;right=0x14D;enter=0x1C;esc=1;tab=0xF;space=0x39;shift=0x2A;back=0xE;a=0x1E;b=0x30;c=0x2E;d=0x20;i=0x17;j=0x24;k=0x25;l=0x26;n=0x31;p=0x19;s=0x1F;v=0x2F;3=4;w=0x11;y=0x15;f11=0x57}
$p=$null; $log=@()
foreach ($line in Get-Content "$N\desk.txt") {
  $w=$line.Trim() -split ' ',2; $a=$w[1]
  switch ($w[0]) {
    'start' { $p=Start-Process "$N\build\pes_host.exe" -ArgumentList $a -PassThru -WorkingDirectory $N -RedirectStandardOutput "$O\host.out" -RedirectStandardError "$O\host.err"; $null=$p.Handle; for ($i=0;$i -lt 120;$i++) { Start-Sleep -m 500; $p.Refresh(); if ($p.HasExited -or $p.MainWindowHandle -ne 0) {break} }; $log+="window after $($i/2) s, handle $($p.MainWindowHandle)"; Start-Sleep -m 1500; [D]::Front($p.MainWindowHandle); Start-Sleep -m 300; $log+="in front: $([D]::GetForegroundWindow() -eq $p.MainWindowHandle)" }
    'press' { foreach ($k in $a -split ' ') { $c=$S[$k]; $null=[D]::Key($c -band 255,$c -gt 255,$false); Start-Sleep -m 90; $null=[D]::Key($c -band 255,$c -gt 255,$true); Start-Sleep -m 600 } }
    'down' { $c=$S[$a]; $null=[D]::Key($c -band 255,$c -gt 255,$false) }
    'up' { $c=$S[$a]; $null=[D]::Key($c -band 255,$c -gt 255,$true) }
    'wait' { Start-Sleep -m ([int]$a) }
    'size' { $q=$a -split ' '; $p.Refresh(); $null=[D]::MoveWindow($p.MainWindowHandle,0,0,[int]$q[0],[int]$q[1],$true); $log+="size $a" }
    'max' { $null=[D]::ShowWindow($p.MainWindowHandle,3) }
    'normal' { $null=[D]::ShowWindow($p.MainWindowHandle,9) }
    'min' { $null=[D]::ShowWindow($p.MainWindowHandle,6) }
    'shot' { $p.Refresh(); $log+="shot $a $([D]::Shot($p.MainWindowHandle,"$O\$a.png")) title '$($p.MainWindowTitle)'" }
    'mem' { $p.Refresh(); $log+="memory working $([int]($p.WorkingSet64/1MB)) MB, private $([int]($p.PrivateMemorySize64/1MB)) MB, peak $([int]($p.PeakWorkingSet64/1MB)) MB, processor $([math]::Round($p.TotalProcessorTime.TotalSeconds,1)) s" }
    'close' { $null=$p.CloseMainWindow(); if (-not $p.WaitForExit(15000)) { $log+='did not close by itself'; $p.Kill() } else { $log+="closed, code $($p.ExitCode)" } }
  }
  if ($p -and $p.HasExited) { $log+="ended at '$line', code $($p.ExitCode)"; break }
}
$log | Set-Content "$O\desk.log"; 'done' | Set-Content "$O\done.txt"
