# Plays matches of the computer against itself in the lab copy of the game, without a person (docs/me/vm-lab.md). Lab copy only:
# it stops at once when the original game or a debugger that it did not start is running, and never touches C:\games\PES2021.
#
# usage (elevated, on the signed-in desktop; task me_lab_run): lab_run.ps1 -Tag night1 [-Count 10] [-Seeds 1000003,1000003] [-SceneWait 90] [-DumpKind 24:1.3,18:0.4]
#   Each match starts from a fresh start of the game and the same saved settings (me_lab\clean_saves), is recorded by me_record.ps1 into
#   me_lab\rec\<tag>_<nn>\ and ends with one line in me_lab\runs_<tag>.log: "complete" or "FAILED" with the reason and a picture.
#   -Seeds   a debugger puts fixed numbers in place of the clock at match start (sd_*.txt). The list holds the match number of each match, from the
#            front again when it ends; equal numbers give equal matches. Such recordings are never reference captures.
#   -SceneWait   with -Seeds: every scene (goal, free kick, penalty) loads for this many frames. Without it the time differs and equal numbers part there.
#   -Options   pk, teams, rain (with commas): the lines of lab_menu.txt with that name in brackets are used too.
#   -Kicks   with -Seeds: 1500:SHOOT:9:270:0.6 gives the match one released kick button in frame 1500, for player 9 (0 to 21), 270 degrees, power 0.6. Only
#            outside scenes, and only when that player has the ball. The same message as in src/tools/me/kick_experiment.py. The match is no reference capture.
#   -DumpKind   memory images of headers, volleys and set pieces, 5 GB each: see me_record.ps1.
#   Stop: create me_lab\lab_run.stop (ends after the match that is running).
param([Parameter(Mandatory = $true)][string]$Tag, [int]$Count = 1, [ValidatePattern('^(\d{1,9}(,\d{1,9})*)?$')][string]$Seeds = '', [ValidateRange(0, 600)][int]$SceneWait = 0, [string]$DumpKind = '', [ValidatePattern('^((pk|teams|rain)(,(?=\w)|$))*$')][string]$Options = '',
  [ValidatePattern('^(\d{1,6}:(LONG_PASS|SHORT_PASS|THROUGH_PASS|SHOOT|CENTERING):([01]?\d|2[01]):([0-2]?\d{1,2}|3[0-5]\d):(0(\.\d+)?|1)(,(?=\d)|$))*$')][string]$Kicks = '')
$d = 'C:\games\me_lab'; $lab = 'C:\games\PES2021_lab'; $saves = 'C:\Users\peslab\Documents\KONAMI'
$cdb = 'C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -Namespace Lab -Name Win -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern void keybd_event(byte v, byte s, uint f, UIntPtr x);'
Add-Type @'
using System.Runtime.InteropServices;
public static class Screen1 {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct Mode {
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name; public short Spec, Driver, Size, Extra; public int Fields, X, Y, Turn, Fixed; public short Color, Duplex, YDots, TrueType, Collate;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Form; public short Dots; public int Bits, Width, Height, Flags, Rate, R1, R2, R3, R4, R5, R6, R7, R8; }
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplaySettings(string device, int number, ref Mode mode);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int ChangeDisplaySettings(ref Mode mode, int flags);
  public static int Set(int width, int height) {                            // until the next restart; 0 = done
    var m = new Mode(); m.Size = (short)Marshal.SizeOf(typeof(Mode)); if (!EnumDisplaySettings(null, -1, ref m)) return -99;
    if (m.Width == width && m.Height == height) return 0;
    m.Width = width; m.Height = height; m.Fields = 0x180000; return ChangeDisplaySettings(ref m, 0); }
}
'@
function Note($s) { Add-Content "$d\runs_$Tag.log" "$(Get-Date -Format s) $s" }
function Get-Game($folder) { Get-CimInstance Win32_Process -Filter "Name='PES2021.exe'" | Where-Object ExecutablePath -eq "$folder\PES2021.exe" }
function Save-Picture($path) {
  $b = [Windows.Forms.SystemInformation]::VirtualScreen; $m = New-Object Drawing.Bitmap $b.Width, $b.Height
  try { [Drawing.Graphics]::FromImage($m).CopyFromScreen($b.X, $b.Y, 0, 0, $m.Size); $m.Save($path) } catch { Note "no picture: $_" } finally { $m.Dispose() }
}
function Invoke-Match($name, $number) {                                    # returns '' when the match is complete, else the reason
  $o = "$d\rec\$name"; [void](New-Item -ItemType Directory $o); $game = $null; $rec = $null; $dbg = $null; $eye = $null; $screens = "$o\screens.log"
  try {
    robocopy "$d\clean_saves" $saves /MIR /R:1 /W:1 | Out-Null; if ($LASTEXITCODE -ge 8) { return 'saved settings not restored' }
    Start-ScheduledTask me_lab_start
    for ($k = 0; $k -lt 180 -and -not ($game -and $game.MainWindowHandle -ne 0); $k++) { Start-Sleep 1; $c = Get-Game $lab; if ($c) { $game = Get-Process -Id $c.ProcessId -EA SilentlyContinue } }
    if (-not $game -or $game.MainWindowHandle -eq 0) { return 'the game did not open a window' }
    $run = '-NoProfile', '-WindowStyle', 'Hidden', '-ExecutionPolicy', 'Bypass', '-File'
    $rec = Start-Process powershell.exe -PassThru -WindowStyle Hidden -ArgumentList ($run + "$d\me_record.ps1", '-Tag', $name, '-Out', $o, '-Folder', $lab, '-Minutes', 60 + $(if ($DumpKind) { '-DumpKind', $DumpKind }))
    $eye = Start-Process powershell.exe -PassThru -WindowStyle Hidden -ArgumentList ($run + "$d\lab_screen.ps1", '-Log', $screens)
    Start-Sleep 5; $game.Refresh()
    if ([Lab.Win]::GetForegroundWindow() -ne $game.MainWindowHandle) {   # Windows allows the change only right after a key; a needless ALT would open the window menu
      [Lab.Win]::keybd_event(0x12, 0x38, 0, [UIntPtr]::Zero); [void][Lab.Win]::SetForegroundWindow($game.MainWindowHandle); [Lab.Win]::keybd_event(0x12, 0x38, 2, [UIntPtr]::Zero)
    }
    foreach ($part in 'menu', 'match') {
      if ($Seeds -and $part -eq 'match') {                          # only now: an attached debugger slows the start of the game
        $types = @{ LONG_PASS = 0x50; SHORT_PASS = 0x52; THROUGH_PASS = 0x53; SHOOT = 0x55; CENTERING = 0x57 }     # sd_msgs.txt: read in every frame at 0x1404294C0, which takes the messages of the controllers
        $lines = foreach ($kick in $Kicks -split ',' -ne '') {
          $f, $kind, $player, $degrees, $power = $kick -split ':'
          $b = @($types[$kind], 0, 0, 0) + [BitConverter]::GetBytes([uint16]$degrees) + @(0, [byte][math]::Round(127 * [double]$power), 0, 0, 0, 0, 0xFF, [int]$player)
          '.if (dwo(poi(poi(0x1436F3DC8)+0n624)+0n4504) == 0n{0}) {{ eb poi(poi(@rcx+0n832)+0n16)+0n4 {1}; .printf "INPUT {0} {2} player {3}\n" }}' -f $f, (($b | ForEach-Object { '{0:x2}' -f $_ }) -join ' '), $kind, $player
        }
        [IO.File]::WriteAllLines("$d\sd_msgs.txt", [string[]](@($lines) + 'gc'))
        $dbg = Start-Process $cdb -PassThru -WindowStyle Hidden -ArgumentList '-pd', '-G', '-p', $game.Id, '-c', ('"r $t7 = 0n{0}; r $t8 = 0n{1}; r $t0 = {2}; $$>< C:/games/me_lab/sd_main.txt"' -f $number, $SceneWait, [int]($Kicks -ne '')), '-logo', "$o\seeds.log"; Start-Sleep 10
      }
      $log = $(if ($part -eq 'menu') { $screens } else { "$o\me_$name.log" })
      Get-Content "$d\lab_$part.txt" | ForEach-Object { if ($_ -notmatch '^\[(-?)(\w+)\] (.*)') { $_ } elseif (($Options -split ',' -contains $Matches[2]) -ne ($Matches[1] -eq '-')) { $Matches[3] } } | Set-Content "$o\keys_$part.txt"
      $keys = Start-Process powershell.exe -PassThru -Wait -WindowStyle Hidden -ArgumentList ($run + "$d\replay_input.ps1", '-Script', "$o\keys_$part.txt", '-Watch', $log, '-OutDir', $o, '-Tag', "$($name)_$part")
      if (-not $eye.HasExited) { Stop-Process -Id $eye.Id -Force }
      if ($keys.ExitCode -ne 0) { break }
    }
    Save-Picture "$o\end.png"
    if ($keys.ExitCode -ne 0) { return "keys stopped: $((Get-Content "$o\replay_$($name)_$part.log" -Tail 1 | ConvertFrom-Json).reason)" }
    if (-not (Select-String -Quiet 'match ended' "$o\me_$name.log")) { return 'no end of the match in the recording' }
    if ($Seeds) {
      $set = @(Select-String '^SEED (scene|match|official \d|sub|team 2|control|action \d+) ' "$o\seeds.log" | ForEach-Object { $_.Matches[0].Value } | Sort-Object -Unique).Count
      if ($set -lt 35) { return "only $set of 35 start numbers were set" }          # scenes, match, 5 officials, sub, team 2 (so also team 1), control, 25 actions (22 players, 3 officials)
    }
    return ''
  } finally {
    Set-Content "$o\me_record.stop" ''; if ($rec) { [void]$rec.WaitForExit(30000) }
    if ($game -and -not $game.HasExited) { Stop-Process -Id $game.Id -Force -EA SilentlyContinue; [void]$game.WaitForExit(30000) }
    if ($eye -and -not $eye.HasExited) { Stop-Process -Id $eye.Id -Force -EA SilentlyContinue }
    if ($dbg -and -not $dbg.WaitForExit(10000)) { Stop-Process -Id $dbg.Id -Force -EA SilentlyContinue }
  }
}
for ($n = 1; $n -le $Count; $n++) {
  $name = '{0}_{1:00}' -f $Tag, $n
  if (Test-Path "$d\lab_run.stop") { Note 'stopped: lab_run.stop exists'; break }
  if ((Get-Game 'C:\games\PES2021') -or (Get-Process cdb -EA SilentlyContinue)) { Note 'stopped: the original game or a debugger is running'; break }
  for ($k = 0; $k -lt 60 -and (Get-Game $lab); $k++) { Start-Sleep 1 }          # a closed game stays in the list for some seconds
  if (Get-Game $lab) { Note 'stopped: the lab game is already running'; break }
  $mode = [Screen1]::Set(1440, 900); if ($mode) { Note "stopped: the screen cannot be set to 1440 x 900 ($mode)"; break }      # lab_screens.txt is made for it; Windows starts with 1280 x 800
  if (Test-Path "$d\rec\$name") { Note "$name skipped: exists"; continue }
  if ((Get-PSDrive C).Free -lt 20GB) { Note 'stopped: less than 20 GB free'; break }
  Note "$name start$(if ($Options) { ", $Options" })$(if ($Seeds) { ", numbers $Seeds, scene wait $SceneWait$(if ($Kicks) { ", kicks $Kicks" })" })"
  $bad = try { Invoke-Match $name $(if ($Seeds) { $all = $Seeds -split ','; $all[($n - 1) % $all.Count] }) } catch { "error: $_" }
  Note "$name $(if ($bad) { "FAILED: $bad" } else { 'complete' })"
}
Note 'end'
