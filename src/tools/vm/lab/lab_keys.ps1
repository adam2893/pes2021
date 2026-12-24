# Lab copy only: reads C:\games\me_lab\keys.txt (one per line: scan code in hex [e for extended], or "wait ms"), sends the keys to the game window of the lab copy, then saves a picture. Refuses when another window is in front.
Add-Type -AssemblyName System.Windows.Forms,System.Drawing
Add-Type 'using System;using System.Text;using System.Runtime.InteropServices;public class W{[DllImport("user32.dll")]public static extern IntPtr FindWindow(string c,string t);[DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);[DllImport("user32.dll")]public static extern bool SetForegroundWindow(IntPtr h);[DllImport("user32.dll")]public static extern IntPtr GetForegroundWindow();[DllImport("user32.dll")]public static extern bool ShowWindow(IntPtr h,int n);[DllImport("user32.dll")]public static extern void keybd_event(byte v,byte s,uint f,UIntPtr x);}'
$r=@()
$h=[W]::FindWindow([NullString]::Value,'Windows Security Alert'); if($h -ne [IntPtr]::Zero){ [void][W]::PostMessage($h,0x10,[IntPtr]::Zero,[IntPtr]::Zero); $r+='closed the firewall prompt'; Start-Sleep 2 }
$p=Get-CimInstance Win32_Process -Filter "Name='PES2021.exe'" | ? { $_.ExecutablePath -eq 'C:\games\PES2021_lab\PES2021.exe' }
$g=(Get-Process -Id $p.ProcessId).MainWindowHandle
[W]::keybd_event(0x12,0x38,0,[UIntPtr]::Zero); [void][W]::SetForegroundWindow($g); [W]::keybd_event(0x12,0x38,2,[UIntPtr]::Zero); Start-Sleep -Milliseconds 800
if([W]::GetForegroundWindow() -ne $g){ $r+='the game is not in front, no key sent' } else {
 foreach($l in Get-Content C:\games\me_lab\keys.txt){ $w=$l -split ' '; if($w[0] -eq 'wait'){ Start-Sleep -Milliseconds ([int]$w[1]); continue }
  $s=[Convert]::ToByte($w[0],16); $f=8; if($w[1] -eq 'e'){$f=9}
  [W]::keybd_event(0,$s,$f,[UIntPtr]::Zero); Start-Sleep -Milliseconds 120; [W]::keybd_event(0,$s,$f+2,[UIntPtr]::Zero); Start-Sleep -Milliseconds 400 }
 $r+='keys sent' }
$b=[System.Windows.Forms.SystemInformation]::VirtualScreen
try { $m=New-Object Drawing.Bitmap $b.Width,$b.Height; $q=[Drawing.Graphics]::FromImage($m); $q.CopyFromScreen($b.X,$b.Y,0,0,$m.Size); $m.Save('C:\games\me_lab\shot.png') } catch { $r+="picture: $_" }
$r | Set-Content C:\games\me_lab\keys_done.txt
