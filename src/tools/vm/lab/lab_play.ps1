# Lab copy only: brings its window to the front and plays one key script (grammar: replay_input.ps1) into a training or match that is running.
# Runs as the task me_lab_play, which has the arguments of the last scene (docs/me/vm-lab.md, "A scripted player").
param([Parameter(Mandatory = $true)][string]$Script, [Parameter(Mandatory = $true)][string]$Out, [Parameter(Mandatory = $true)][string]$Tag)
Add-Type -Namespace Lab -Name Win -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern void keybd_event(byte v, byte s, uint f, UIntPtr x);'
$c = Get-CimInstance Win32_Process -Filter "Name='PES2021.exe'" | Where-Object ExecutablePath -eq 'C:\games\PES2021_lab\PES2021.exe'
if (-not $c) { Add-Content "$Out\play_$Tag.log" 'the lab game is not running'; exit 1 }
$w = (Get-Process -Id $c.ProcessId).MainWindowHandle
if ([Lab.Win]::GetForegroundWindow() -ne $w) {                       # Windows allows the change only right after a key
  [Lab.Win]::keybd_event(0x12, 0x38, 0, [UIntPtr]::Zero); [void][Lab.Win]::SetForegroundWindow($w); [Lab.Win]::keybd_event(0x12, 0x38, 2, [UIntPtr]::Zero)
}
& "$PSScriptRoot\replay_input.ps1" -Script $Script -OutDir $Out -Tag $Tag
