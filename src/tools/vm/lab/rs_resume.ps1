# Lab copy only: lets the threads of the lab game run again when a debugger has left them stopped.
Add-Type -Namespace Lab -Name Thread -MemberDefinition '[DllImport("kernel32.dll")] public static extern IntPtr OpenThread(uint access, bool inherit, uint id); [DllImport("kernel32.dll")] public static extern uint ResumeThread(IntPtr h); [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);'
$c = Get-CimInstance Win32_Process -Filter "Name='PES2021.exe'" | Where-Object ExecutablePath -eq 'C:\games\PES2021_lab\PES2021.exe'
if (-not $c) { 'the lab game is not running'; exit 1 }
$n = 0
foreach ($t in (Get-Process -Id $c.ProcessId).Threads) {
  if ($t.WaitReason -ne 'Suspended') { continue }
  $h = [Lab.Thread]::OpenThread(2, $false, $t.Id)
  if ($h -ne [IntPtr]::Zero) { [void][Lab.Thread]::ResumeThread($h); [void][Lab.Thread]::CloseHandle($h); $n++ }
}
"$n threads run again"
