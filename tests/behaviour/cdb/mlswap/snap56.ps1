# Probe 56: a consistent memory snapshot of PES 2021 at the Master League menu, for the emulation oracle (src/tools/oracles/emu_autoselect.py).
# Run on the VM while the game sits at the ML menu (no day advancing):
#   powershell -ExecutionPolicy Bypass -File C:\games\PES2021\probe6\snap56.ps1
# If the script is interrupted and the game stays frozen:  ... -File snap56.ps1 -ResumeOnly
#
# What it does: suspends every thread of PES2021.exe (NtSuspendProcess, the same pause a debugger break gives), reads memory with
# ReadProcessMemory, resumes in a finally block. It writes files only under -Out and never touches the game files or the exe.
# Two passes 5 s apart: the second re-reads the owner, its objects and EditData and compares hashes, as evidence that the menu state
# is static (consistent) rather than mid-update.
#
# Captured (sizes: exact = from the allocation sites, region = up to the end of the committed region holding the pointer, capped):
#   exe sections at run time: .rdata 0x14252F000+0xE6C000, .data 0x14339B000+0x72A000, .tls 0x143C97000+0x1000,
#     .bss 0x143C98000+0x9000, .data1 0x143CA1000+0x73000
#   EditData owner (pointer at 0x143705E10), 0xE0 exact (Memory_AllocFrom size at 0x1414B60B8)
#   owner+0x48 EditData 0x1877068 exact (0x1414B6F72); +0x50 0x40258 exact (0x1414B6FA9); +0x60 0x260554 exact (0x1414B6FDE);
#   +0x68 0x40 exact (0x1414B7013); +0xD8 0x130 exact (0x1414B589E)
#   owner+0x58 and +0x78 and every other non-null owner qword that points to committed memory: region, cap 4 MiB (+0x78 is read at
#     +0x3A2EC4, so its cap is 8 MiB)
#   game-mode manager (pointer at 0x143704E38): region, cap 64 KiB
#   level 2: for every qword inside the owner+0x50, +0x58, +0x60 objects that points to committed private readable memory outside the
#     ranges above, its whole region once (from the region base, cap 1 MiB per region, -Level2Cap in total, default 64 MiB (256 MiB took 274 s of suspension in the first run); the traversal stops at the cap
#     and says so in the manifest)
# Output: -Out\*.bin plus manifest.txt (one line per range: name, address, size, file, MD5, unreadable pages) and SNAP56 OK / FAIL.
param([string]$Out = 'C:\games\PES2021\probe6\snap56', [switch]$ResumeOnly, [long]$Level2Cap = 64MB)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class Snap {
  [DllImport("kernel32", SetLastError=true)] public static extern IntPtr OpenProcess(int access, bool inherit, int pid);
  [DllImport("kernel32", SetLastError=true)] public static extern bool ReadProcessMemory(IntPtr h, IntPtr addr, byte[] buf, IntPtr n, out IntPtr read);
  [DllImport("kernel32", SetLastError=true)] public static extern IntPtr VirtualQueryEx(IntPtr h, IntPtr addr, out MBI info, IntPtr len);
  [DllImport("kernel32")] public static extern bool CloseHandle(IntPtr h);
  [DllImport("ntdll")] public static extern int NtSuspendProcess(IntPtr h);
  [DllImport("ntdll")] public static extern int NtResumeProcess(IntPtr h);
  // level 2 in compiled code: committed, private, readable regions that qwords of `obj` point into, one entry {base, size} per region
  public static System.Collections.Generic.List<long[]> Level2(IntPtr h, byte[] obj, System.Collections.Generic.HashSet<long> seen) {
    var res = new System.Collections.Generic.List<long[]>();
    for (int i = 0; i + 8 <= obj.Length; i += 8) {
      long v = BitConverter.ToInt64(obj, i);
      if (v < 0x10000 || v > 0x7FFFFFFFFFFF) continue;
      MBI m; if (VirtualQueryEx(h, (IntPtr)v, out m, (IntPtr)48) == IntPtr.Zero) continue;
      if (m.State != 0x1000 || m.Type != 0x20000 || (m.Protect & 0xEE) == 0 || (m.Protect & 0x100) != 0) continue;
      if (!seen.Add((long)m.BaseAddress)) continue;
      res.Add(new long[] { (long)m.BaseAddress, (long)m.RegionSize, v, i });
    }
    return res;
  }
  [StructLayout(LayoutKind.Sequential)] public struct MBI {
    public ulong BaseAddress, AllocationBase; public uint AllocationProtect, PartitionPad; public ulong RegionSize;
    public uint State, Protect, Type, Pad; }
}
'@
$p = Get-Process PES2021 -ErrorAction SilentlyContinue
if (-not $p) { Write-Output 'SNAP56 FAIL PES2021 is not running'; exit 1 }
if ($p.Count -gt 1) { Write-Output 'SNAP56 FAIL more than one PES2021 process'; exit 1 }
$h = [Snap]::OpenProcess(0x0410 -bor 0x0800, $false, $p.Id)  # VM_READ | QUERY_INFORMATION | SUSPEND_RESUME
if ($h -eq [IntPtr]::Zero) { Write-Output 'SNAP56 FAIL OpenProcess (run in the same user session as the game)'; exit 1 }
if ($ResumeOnly) { [void][Snap]::NtResumeProcess($h); Write-Output 'resumed'; exit 0 }
$base = $p.MainModule.BaseAddress.ToInt64()
if ($base -ne 0x140000000) { Write-Output ('SNAP56 FAIL image base {0:X} is not 0x140000000' -f $base); exit 1 }
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$md5 = [Security.Cryptography.MD5]::Create()
$manifest = New-Object Collections.Generic.List[string]
$dumped = New-Object Collections.Generic.List[object]  # @(lo, hi)

function Query([long]$a) { $m = New-Object Snap+MBI; $r = [Snap]::VirtualQueryEx($h, [IntPtr]$a, [ref]$m, [IntPtr]48); if ($r -eq [IntPtr]::Zero) { return $null }; return $m }
function Committed([long]$a) { $m = Query $a; return ($m -ne $null -and $m.State -eq 0x1000 -and ($m.Protect -band 0xEE) -ne 0 -and ($m.Protect -band 0x100) -eq 0) }
function ReadBytes([long]$a, [long]$n, [ref]$holes) {  # page by page where a bulk read fails; unreadable pages are zero and listed
  $buf = New-Object byte[] $n; $got = [IntPtr]::Zero
  if ([Snap]::ReadProcessMemory($h, [IntPtr]$a, $buf, [IntPtr]$n, [ref]$got) -and $got.ToInt64() -eq $n) { return $buf }
  $list = @(); $o = 0L
  while ($o -lt $n) {
    $pg = [Math]::Min(0x1000 - (($a + $o) % 0x1000), $n - $o); $tmp = New-Object byte[] $pg
    if ([Snap]::ReadProcessMemory($h, [IntPtr]($a + $o), $tmp, [IntPtr]$pg, [ref]$got)) { [Array]::Copy($tmp, 0, $buf, $o, $pg) } else { $list += ('{0:X}' -f ($a + $o)) }
    $o += $pg }
  $holes.Value = $list; return $buf }
function Dump([string]$name, [long]$a, [long]$n, [string]$how) {
  if ($a -eq 0 -or $n -le 0) { $manifest.Add("$name`t0`t0`t-`t-`tnull ($how)"); return $null }
  $holes = @(); $b = ReadBytes $a $n ([ref]$holes)
  $f = "$name.bin"; [IO.File]::WriteAllBytes((Join-Path $Out $f), $b)
  $hash = [BitConverter]::ToString($md5.ComputeHash($b)).Replace('-', '')
  $hl = $(if ($holes.Count) { $holes -join ',' } else { 'none' })
  $manifest.Add(("{0}`t{1:X}`t{2:X}`t{3}`t{4}`t{5}; unreadable pages: {6}" -f $name, $a, $n, $f, $hash, $how, $hl))
  $dumped.Add(@($a, $a + $n)); return $b }
function Region([long]$a, [long]$cap) { $m = Query $a; if ($m -eq $null -or $m.State -ne 0x1000) { return 0 }; $end = [long]$m.BaseAddress + [long]$m.RegionSize; return [Math]::Min($end - $a, $cap) }
function Covered([long]$a) { foreach ($r in $dumped) { if ($a -ge $r[0] -and $a -lt $r[1]) { return $true } }; return $false }
function Q([byte[]]$b, [int]$o) { return [BitConverter]::ToInt64($b, $o) }

$t0 = Get-Date
[void][Snap]::NtSuspendProcess($h)
try {
  foreach ($s in @(@('rdata', 0x14252F000, 0xE6C000), @('data', 0x14339B000, 0x72A000), @('tls', 0x143C97000, 0x1000), @('bss', 0x143C98000, 0x9000), @('data1', 0x143CA1000, 0x73000))) {
    [void](Dump ('sec_' + $s[0]) $s[1] $s[2] 'exe section at run time') }
  $g = ReadBytes 0x143705E10 8 ([ref]$null); $owner = Q $g 0
  $g = ReadBytes 0x143704E38 8 ([ref]$null); $mgr = Q $g 0
  $manifest.Add(("ptr`towner`t{0:X}`tfrom 0x143705E10" -f $owner))
  $manifest.Add(("ptr`tmode_manager`t{0:X}`tfrom 0x143704E38" -f $mgr))
  if ($owner -eq 0) { throw 'owner pointer is null (not at the ML menu?)' }
  $ob = Dump 'owner' $owner 0xE0 'exact 0xE0'
  $known = @{ 0x48 = @('editdata', 0x1877068); 0x50 = @('owner_50', 0x40258); 0x60 = @('owner_60', 0x260554); 0x68 = @('owner_68', 0x40); 0xD8 = @('owner_d8', 0x130) }
  $objs = @{}
  for ($o = 0; $o -lt 0xE0; $o += 8) {
    $v = Q $ob $o
    $manifest.Add(("field`towner+{0:X2}`t{1:X}" -f $o, $v))
    if ($v -eq 0) { continue }
    if ($known.ContainsKey($o)) { $objs[$o] = Dump $known[$o][0] $v $known[$o][1] ('exact 0x{0:X}' -f $known[$o][1]); continue }
    if ($v -lt 0x10000 -or -not (Committed $v)) { continue }
    $cap = $(if ($o -eq 0x78) { 0x800000 } else { 0x400000 })
    $objs[$o] = Dump ('owner_{0:x2}' -f $o) $v (Region $v $cap) ('region, cap 0x{0:X}' -f $cap) }
  if ($mgr -ne 0) { [void](Dump 'mode_manager' $mgr (Region $mgr 0x10000) 'region, cap 0x10000') }
  $total = 0L; $n2 = 0; $stopped = $false; $regions = New-Object 'Collections.Generic.HashSet[long]'
  foreach ($o in @(0x50, 0x58, 0x60)) {
    $b = $objs[$o]; if ($b -eq $null) { continue }
    foreach ($r in [Snap]::Level2($h, $b, $regions)) {
      if (Covered $r[0]) { continue }
      $len = [Math]::Min($r[1], 0x100000)
      if ($total + $len -gt $Level2Cap) { $stopped = $true; break }
      [void](Dump ('l2_{0:x2}_{1:x6}' -f $o, $r[3]) $r[0] $len ('level 2: region of the pointer {2:X} at owner+0x{0:X}+0x{1:X}, from the region base, cap 0x100000' -f $o, $r[3], $r[2]))
      $total += $len; $n2++ }
    if ($stopped) { break } }
  $manifest.Add(("level2`t{0} ranges`t{1:X} bytes`tstopped at cap: {2}" -f $n2, $total, $stopped))
} catch { $manifest.Add("error`t$($_.Exception.Message)"); $err = $_.Exception.Message
} finally { [void][Snap]::NtResumeProcess($h) }
$t1 = Get-Date
$manifest.Add(("pass1`tsuspended {0:N1} s" -f ($t1 - $t0).TotalSeconds))
# pass 2: consistency
if (-not $err) {
  Start-Sleep 5
  [void][Snap]::NtSuspendProcess($h)
  try {
    $same = $true
    foreach ($line in @($manifest)) {
      $c = $line -split "`t"
      if ($c.Count -ge 5 -and ($c[0] -eq 'owner' -or $c[0] -eq 'editdata' -or $c[0] -like 'owner_*')) {
        $b = ReadBytes ([Convert]::ToInt64($c[1], 16)) ([Convert]::ToInt64($c[2], 16)) ([ref]$null)
        $hash = [BitConverter]::ToString($md5.ComputeHash($b)).Replace('-', '')
        if ($hash -ne $c[4]) { $same = $false; $manifest.Add("pass2`tchanged`t$($c[0])") } } }
    $manifest.Add("pass2`tstatic: $same")
  } finally { [void][Snap]::NtResumeProcess($h) } }
[IO.File]::WriteAllLines((Join-Path $Out 'manifest.txt'), $manifest)
if ($err) { Write-Output "SNAP56 FAIL $err (game resumed; see manifest.txt)"; exit 1 }
$sz = (Get-ChildItem $Out -Filter *.bin | Measure-Object Length -Sum).Sum
Write-Output ('SNAP56 OK {0} files, {1:N0} MB, owner {2:X}, {3}' -f (Get-ChildItem $Out -Filter *.bin).Count, ($sz / 1MB), $owner, ($manifest | Select-String 'pass2' | Select-Object -Last 1))
[void][Snap]::CloseHandle($h)
