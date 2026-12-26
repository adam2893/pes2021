# VM input replayer (session 139; criteria docs/vm-input-replayer-criteria-2026-12-20.md, user decision "Session 139 direction").
# General tool: per-leg scripts live in their probe folders; nothing probe-specific here. Own code (idea source prospero-win
# pw_script_input.h, read only). Windows PowerShell 5.1 compatible. Never touches game memory, files or the game folder.
#
# Usage (VM, interactive session, e.g. from a probe's run .cmd before cdb starts the game, or a scheduled task):
#   powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File replay_input.ps1 -Script leg.txt -Watch out\run.log -OutDir out -Tag leg1
#   pwsh -NoProfile -File replay_input.ps1 -ParseOnly -Script leg.txt      (prints the parsed script as JSON; used by the Mac test)
# Exit codes: 0 script completed, 2 safe stop (see the last log record), 1 usage or parse error (no input sent).
#
# Script grammar (one statement per line; full-line '#' comments and blank lines ignored; keywords lower case):
#   Header (before the first statement):
#     max_runtime <seconds>        required; total run time limit
#     max_events <n>               required; limit on sent key transitions (a tap is 2)
#     focus_timeout <seconds>      default 30; how long to wait for the target window before stopping
#     window <process name>        default PES2021; input is sent only while this process owns the foreground window
#     abort_on <regex>             any number; a matching watched-log line stops the run at once
#   Statements:
#     <ms> key <vk> <1|0>          wait <ms>, then key down (1) or up (0)
#     <ms> tap <vk> [hold_ms]      wait <ms>, then down, hold (default 60 ms), up
#     <ms> wait <seconds>          wait <ms>, then <seconds> more
#     expect <regex> within <s>    consume watched-log lines until one matches; none within <s> seconds stops the run
#     repeat <n> {                 run the block n times (nesting allowed); the block ends with a line holding only '}'
#     quiet <regex> <s> within <t> consume watched-log lines until none matching <regex> has arrived for <s> seconds (the game
#                                  has paused); not quiet within <t> seconds stops the run
#     until <regex>                inside a repeat: leave the innermost repeat if a line consumed since its iteration began matched
#   <vk>: 0xNN, decimal, a single letter or digit, or ENTER ESC SPACE BACK TAB UP DOWN LEFT RIGHT HOME END PGUP PGDN DELETE INSERT
#   F1-F12 SHIFT CTRL ALT, and ARROWUP ARROWDOWN ARROWLEFT ARROWRIGHT: the real arrow keys, which are the left stick in a match. UP DOWN LEFT RIGHT
#   arrive in the game as the keys of the number block: they work in menus, not in a match.
#   Times are relative to the previous statement and never negative. A regex is the rest of the line (.NET syntax).
#
# Safety: a stop file replay.stop in OutDir, max_runtime, max_events, abort_on, an expect timeout or a focus timeout ends the run;
# after a stop no further input is sent (keys still held by 'key <vk> 1' are released, each release logged). There is no retry or skip.
# Every sent transition, every marker match and the final stop record go to OutDir\replay_<Tag>.log as JSON lines; the last record
# always has "ev":"stop" with time, step (script line), expected, observed and reason.
[CmdletBinding()]
param(
  [Parameter(Mandatory = $true)][string]$Script,
  [string]$Watch,
  [string]$OutDir,
  [string]$Tag = 'run',
  [switch]$ParseOnly
)
$ErrorActionPreference = 'Stop'

$VkNames = @{
  ENTER = 0x0D; ESC = 0x1B; SPACE = 0x20; BACK = 0x08; TAB = 0x09; UP = 0x26; DOWN = 0x28; LEFT = 0x25; RIGHT = 0x27
  HOME = 0x24; END = 0x23; PGUP = 0x21; PGDN = 0x22; DELETE = 0x2E; INSERT = 0x2D; SHIFT = 0x10; CTRL = 0x11; ALT = 0x12
  ARROWUP = 0x126; ARROWDOWN = 0x128; ARROWLEFT = 0x125; ARROWRIGHT = 0x127      # 0x100: sent with the prefix E0
}
for ($i = 1; $i -le 12; $i++) { $VkNames["F$i"] = 0x6F + $i }

function Fail-Line([int]$n, [string]$msg) { throw "line ${n}: $msg" }

function ConvertTo-Vk([string]$tok, [int]$n) {
  if ($tok -cmatch '^0x[0-9A-Fa-f]{1,2}$') { $v = [Convert]::ToInt32($tok.Substring(2), 16) }
  elseif ($tok -cmatch '^[0-9]{2,3}$') { $v = [int]$tok }
  elseif ($tok -cmatch '^[A-Z0-9]$') { $v = [int][char]$tok }
  elseif ($VkNames.ContainsKey($tok)) { $v = $VkNames[$tok] }
  else { Fail-Line $n "unknown key '$tok'" }
  if ($v -lt 1 -or ($v -gt 254 -and -not $VkNames.ContainsKey($tok))) { Fail-Line $n "key out of range '$tok'" }
  return $v
}

function ConvertTo-Seconds([string]$tok, [int]$n, [string]$what) {
  if ($tok -notmatch '^[0-9]+(\.[0-9]+)?$') { Fail-Line $n "$what must be a non-negative number, got '$tok'" }
  return [double]::Parse($tok, [Globalization.CultureInfo]::InvariantCulture)
}

function Test-Regex([string]$rx, [int]$n) {
  if ($rx -eq '') { Fail-Line $n 'empty regex' }
  try { [void][regex]::new($rx) } catch { Fail-Line $n "invalid regex '$rx'" }
  return $rx
}

# Returns @{ options = @{...}; body = @(nodes) }. Node: @{ op; line; ... }; repeat nodes carry body.
function ConvertFrom-ReplayScript([string[]]$lines) {
  $opt = [ordered]@{ max_runtime = $null; max_events = $null; focus_timeout = 30.0; window = 'PES2021'; abort_on = @() }
  $root = New-Object System.Collections.ArrayList
  $stack = New-Object System.Collections.Stack   # entries: @{ list; line; node }
  $cur = $root
  $started = $false
  for ($i = 0; $i -lt $lines.Count; $i++) {
    $n = $i + 1
    $t = $lines[$i].Trim()
    if ($t -eq '' -or $t.StartsWith('#')) { continue }
    if ($t -cmatch '^(max_runtime|max_events|focus_timeout|window|abort_on)\s+(.+)$') {
      if ($started) { Fail-Line $n "'$($Matches[1])' must come before the first statement" }
      $k = $Matches[1]; $v = $Matches[2].Trim()
      switch ($k) {
        'max_runtime' { $opt.max_runtime = ConvertTo-Seconds $v $n 'max_runtime'; if ($opt.max_runtime -le 0) { Fail-Line $n 'max_runtime must be > 0' } }
        'max_events' { if ($v -notmatch '^[0-9]+$' -or [int]$v -le 0) { Fail-Line $n "max_events must be a positive integer, got '$v'" }; $opt.max_events = [int]$v }
        'focus_timeout' { $opt.focus_timeout = ConvertTo-Seconds $v $n 'focus_timeout' }
        'window' { if ($v -notmatch '^[A-Za-z0-9_.-]+$') { Fail-Line $n "invalid process name '$v'" }; $opt.window = $v }
        'abort_on' { $opt.abort_on += , (Test-Regex $v $n) }
      }
      continue
    }
    $started = $true
    if ($t -cmatch '^(\S+)\s+(key|tap|wait)(\s+.*)?$') {
      $ms = $Matches[1]; $op = $Matches[2]; $argv = @(if ($Matches[3]) { $Matches[3].Trim() -split '\s+' } else { @() })
      if ($ms -notmatch '^[0-9]+$') { Fail-Line $n "delay must be a non-negative integer (ms), got '$ms'" }
      $node = [ordered]@{ op = $op; line = $n; ms = [int]$ms }
      switch ($op) {
        'key' {
          if ($argv.Count -ne 2 -or $argv[1] -notmatch '^[01]$') { Fail-Line $n "expected '<ms> key <vk> <1|0>'" }
          $node.vk = ConvertTo-Vk $argv[0] $n; $node.down = ($argv[1] -eq '1')
        }
        'tap' {
          if ($argv.Count -lt 1 -or $argv.Count -gt 2) { Fail-Line $n "expected '<ms> tap <vk> [hold_ms]'" }
          $node.vk = ConvertTo-Vk $argv[0] $n; $node.hold = 60
          if ($argv.Count -eq 2) { if ($argv[1] -notmatch '^[0-9]+$') { Fail-Line $n "hold must be a non-negative integer (ms), got '$($argv[1])'" }; $node.hold = [int]$argv[1] }
        }
        'wait' {
          if ($argv.Count -ne 1) { Fail-Line $n "expected '<ms> wait <seconds>'" }
          $node.seconds = ConvertTo-Seconds $argv[0] $n 'wait'
        }
      }
      [void]$cur.Add($node); continue
    }
    if ($t -cmatch '^expect\s+(.+?)\s+within\s+(\S+)$') {
      [void]$cur.Add([ordered]@{ op = 'expect'; line = $n; regex = (Test-Regex $Matches[1] $n); within = (ConvertTo-Seconds $Matches[2] $n 'within') }); continue
    }
    if ($t -cmatch '^quiet\s+(.+?)\s+(\S+)\s+within\s+(\S+)$') {
      $node = [ordered]@{ op = 'quiet'; line = $n; regex = (Test-Regex $Matches[1] $n); seconds = (ConvertTo-Seconds $Matches[2] $n 'quiet'); within = (ConvertTo-Seconds $Matches[3] $n 'within') }
      if ($node.within -lt $node.seconds) { Fail-Line $n 'quiet: within must be at least the quiet time' }
      [void]$cur.Add($node); continue
    }
    if ($t -cmatch '^quiet\b') { Fail-Line $n "expected 'quiet <regex> <seconds> within <seconds>'" }
    if ($t -cmatch '^expect\b') { Fail-Line $n "expected 'expect <regex> within <seconds>'" }
    if ($t -cmatch '^until\s+(.+)$') {
      if ($stack.Count -eq 0) { Fail-Line $n "'until' outside a repeat" }
      [void]$cur.Add([ordered]@{ op = 'until'; line = $n; regex = (Test-Regex $Matches[1].Trim() $n) }); continue
    }
    if ($t -cmatch '^repeat\s+([0-9]+)\s*\{$') {
      if ([int]$Matches[1] -le 0) { Fail-Line $n 'repeat count must be positive' }
      $node = [ordered]@{ op = 'repeat'; line = $n; count = [int]$Matches[1]; body = (New-Object System.Collections.ArrayList) }
      [void]$cur.Add($node); $stack.Push(@{ list = $cur; node = $node }); $cur = $node.body; continue
    }
    if ($t -eq '}') {
      if ($stack.Count -eq 0) { Fail-Line $n "'}' without an open repeat" }
      $e = $stack.Pop(); if ($e.node.body.Count -eq 0) { Fail-Line $n 'empty repeat block' }
      $cur = $e.list; continue
    }
    Fail-Line $n "unknown statement '$t'"
  }
  if ($stack.Count -gt 0) { $e = $stack.Pop(); Fail-Line $e.node.line 'repeat not closed' }
  if ($null -eq $opt.max_runtime) { Fail-Line 0 'missing max_runtime' }
  if ($null -eq $opt.max_events) { Fail-Line 0 'missing max_events' }
  if ($root.Count -eq 0) { Fail-Line 0 'no statements' }
  return [ordered]@{ options = $opt; body = $root }
}

$lines = @(Get-Content -LiteralPath $Script -Encoding UTF8)
if ($ParseOnly) {
  try { $ast = ConvertFrom-ReplayScript $lines; [ordered]@{ ok = $true; script = $ast } | ConvertTo-Json -Depth 32 -Compress }
  catch { [ordered]@{ ok = $false; error = $_.Exception.Message } | ConvertTo-Json -Compress; exit 1 }
  exit 0
}

# ---------------------------------------------------------------- run mode (Windows only)
if (-not $OutDir) { 'usage: -OutDir is required to run'; exit 1 }
if (-not (Test-Path -LiteralPath $OutDir)) { [void](New-Item -ItemType Directory -Path $OutDir) }
$LogPath = Join-Path $OutDir "replay_$Tag.log"
$StopFile = Join-Path $OutDir 'replay.stop'
if (Test-Path -LiteralPath $LogPath) { "log exists: $LogPath (a rerun is a new run: use a new -Tag)"; exit 1 }
$Clock = [Diagnostics.Stopwatch]::StartNew()

function Write-Rec($h) {
  $h.t = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ'); $h.ms = $Clock.ElapsedMilliseconds
  [IO.File]::AppendAllText($LogPath, (($h | ConvertTo-Json -Compress -Depth 4) + "`r`n"))
}

try { $Ast = ConvertFrom-ReplayScript $lines }
catch { Write-Rec ([ordered]@{ ev = 'stop'; step = 0; expected = 'valid script'; observed = $_.Exception.Message; reason = 'parse_error' }); exit 1 }
$Opt = $Ast.options
$NeedsWatch = ($Opt.abort_on.Count -gt 0) -or ((Get-Content -LiteralPath $Script -Raw) -cmatch '(?m)^\s*(expect|until|quiet)\s')
if ($NeedsWatch -and -not $Watch) { Write-Rec ([ordered]@{ ev = 'stop'; step = 0; expected = '-Watch'; observed = 'none'; reason = 'usage_error' }); exit 1 }

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class ReplayNative {
  [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort wVk; public ushort wScan; public uint dwFlags; public uint time; public IntPtr dwExtraInfo; }
  [StructLayout(LayoutKind.Sequential)] struct MOUSEINPUT { public int dx; public int dy; public uint mouseData; public uint dwFlags; public uint time; public IntPtr dwExtraInfo; }
  [StructLayout(LayoutKind.Explicit)] struct UNION { [FieldOffset(0)] public MOUSEINPUT mi; [FieldOffset(0)] public KEYBDINPUT ki; }
  [StructLayout(LayoutKind.Sequential)] struct INPUT { public uint type; public UNION u; }
  [DllImport("user32.dll", SetLastError = true)] static extern uint SendInput(uint n, INPUT[] inputs, int size);
  [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code, uint mapType);
  [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
  // Scan-code input (DirectInput games read scan codes); extended keys from MAPVK_VK_TO_VSC_EX's E0 prefix.
  public static uint Key(int vk, bool down) {
    uint sc = MapVirtualKey((uint)(vk & 0xFF), 4); if (vk > 0xFF) sc |= 0xE000u;
    uint flags = 0x0008u;                       // KEYEVENTF_SCANCODE
    if ((sc & 0xFF00u) == 0xE000u) flags |= 0x0001u;  // KEYEVENTF_EXTENDEDKEY
    if (!down) flags |= 0x0002u;                // KEYEVENTF_KEYUP
    INPUT[] a = new INPUT[1];
    a[0].type = 1; a[0].u.ki.wVk = (ushort)(vk & 0xFF); a[0].u.ki.wScan = (ushort)(sc & 0xFF); a[0].u.ki.dwFlags = flags;
    uint sent = SendInput(1, a, Marshal.SizeOf(typeof(INPUT)));
    return sent == 1 ? sc : 0xFFFFFFFFu;
  }
  public static int ForegroundPid() { uint pid; GetWindowThreadProcessId(GetForegroundWindow(), out pid); return (int)pid; }
}
'@

$Script:Queue = New-Object System.Collections.Generic.Queue[string]
$Script:Pos = [int64]0
$Script:Partial = ''
$Script:Events = 0
$Script:Held = @{}
$Script:Iter = New-Object System.Collections.Stack   # per repeat: List[string] of lines consumed in the current iteration

class StopRun : Exception { [hashtable]$Rec; StopRun([hashtable]$r) : base($r.reason) { $this.Rec = $r } }

function Stop-Run([int]$step, [string]$expected, [string]$observed, [string]$reason) {
  throw [StopRun]::new(@{ ev = 'stop'; step = $step; expected = $expected; observed = $observed; reason = $reason })
}

# Reads complete new lines of the watched log into the queue; every new line is checked against abort_on at once.
function Read-Watch([int]$step) {
  if (-not $Watch -or -not (Test-Path -LiteralPath $Watch)) { return }
  $fs = [IO.File]::Open($Watch, 'Open', 'Read', 'ReadWrite,Delete')
  try {
    if ($fs.Length -lt $Script:Pos) { Write-Rec ([ordered]@{ ev = 'truncated'; step = $step; was = $Script:Pos; now = $fs.Length }); $Script:Pos = 0; $Script:Partial = '' }
    if ($fs.Length -eq $Script:Pos) { return }
    [void]$fs.Seek($Script:Pos, 'Begin')
    $buf = New-Object byte[] ($fs.Length - $Script:Pos)
    $got = $fs.Read($buf, 0, $buf.Length); $Script:Pos += $got
  } finally { $fs.Dispose() }
  $text = $Script:Partial + [Text.Encoding]::UTF8.GetString($buf, 0, $got)
  $parts = $text -split "`n"
  $Script:Partial = $parts[-1]
  $mtime = (Get-Item -LiteralPath $Watch).LastWriteTimeUtc.ToString('yyyy-MM-ddTHH:mm:ss.fffZ')
  for ($k = 0; $k -lt $parts.Count - 1; $k++) {
    $ln = $parts[$k].TrimEnd("`r")
    foreach ($rx in $Opt.abort_on) {
      if ($ln -match $rx) { Write-Rec ([ordered]@{ ev = 'match'; kind = 'abort_on'; step = $step; regex = $rx; line = $ln; log_mtime = $mtime }); Stop-Run $step "no line matching abort_on $rx" $ln 'abort_on' }
    }
    $Script:Queue.Enqueue($ln)
  }
}

# Common checks for every wait slice: stop file, run time, watched log.
function Step-Idle([int]$step) {
  if (Test-Path -LiteralPath $StopFile) { Stop-Run $step 'no stop file' $StopFile 'stop_file' }
  if ($Clock.Elapsed.TotalSeconds -ge $Opt.max_runtime) { Stop-Run $step "run time < $($Opt.max_runtime) s" "$([int]$Clock.Elapsed.TotalSeconds) s" 'max_runtime' }
  Read-Watch $step
}

function Wait-Ms([double]$ms, [int]$step) {
  $end = $Clock.Elapsed.TotalMilliseconds + $ms
  do { Step-Idle $step; $left = $end - $Clock.Elapsed.TotalMilliseconds; if ($left -gt 0) { Start-Sleep -Milliseconds ([Math]::Min(50, [Math]::Ceiling($left))) } } while ($left -gt 0)
}

function Test-Focus { try { return (Get-Process -Id ([ReplayNative]::ForegroundPid()) -EA Stop).ProcessName -ieq $Opt.window } catch { return $false } }

function Wait-Focus([int]$step) {
  if (Test-Focus) { return }
  $fg = try { (Get-Process -Id ([ReplayNative]::ForegroundPid()) -EA Stop).ProcessName } catch { '?' }
  Write-Rec ([ordered]@{ ev = 'focus_wait'; step = $step; window = $Opt.window; foreground = $fg })
  $end = $Clock.Elapsed.TotalSeconds + $Opt.focus_timeout
  while (-not (Test-Focus)) {
    if ($Clock.Elapsed.TotalSeconds -ge $end) {
      $fg = try { (Get-Process -Id ([ReplayNative]::ForegroundPid()) -EA Stop).ProcessName } catch { '?' }
      Stop-Run $step "foreground $($Opt.window) within $($Opt.focus_timeout) s" "foreground $fg" 'focus_timeout'
    }
    Step-Idle $step; Start-Sleep -Milliseconds 50
  }
  Write-Rec ([ordered]@{ ev = 'focus_ok'; step = $step; window = $Opt.window })
}

function Send-Key([int]$vk, [bool]$down, [int]$step) {
  $Script:Events++
  $sc = [ReplayNative]::Key($vk, $down)
  if ($sc -eq [uint32]::MaxValue) { Stop-Run $step 'SendInput accepted the event' 'SendInput returned 0' 'send_failed' }
  if ($down) { $Script:Held[$vk] = $true } else { $Script:Held.Remove($vk) }
  Write-Rec ([ordered]@{ ev = 'send'; step = $step; vk = ('0x{0:X2}' -f $vk); down = $down; scan = ('0x{0:X}' -f $sc); n = $Script:Events })
}

function Need-Events([int]$k, [int]$step) {
  if ($Script:Events + $k -gt $Opt.max_events) { Stop-Run $step "at most $($Opt.max_events) events" "$($Script:Events) sent, $k more needed" 'max_events' }
}

function Note-Consumed([string]$ln) { foreach ($l in $Script:Iter) { [void]$l.Add($ln) } }

function Invoke-Body($body) {
  foreach ($s in $body) {
    $n = $s.line
    switch ($s.op) {
      'key' { Wait-Ms $s.ms $n; Need-Events 1 $n; Wait-Focus $n; Send-Key $s.vk $s.down $n }
      'tap' {
        Wait-Ms $s.ms $n; Need-Events 2 $n; Wait-Focus $n
        Send-Key $s.vk $true $n
        Start-Sleep -Milliseconds $s.hold   # atomic: the key is always released
        Send-Key $s.vk $false $n
      }
      'wait' { Wait-Ms ($s.ms + 1000.0 * $s.seconds) $n }
      'expect' {
        $end = $Clock.Elapsed.TotalSeconds + $s.within; $last = ''
        while ($true) {
          Step-Idle $n
          $hit = $false
          while ($Script:Queue.Count -gt 0) {
            $ln = $Script:Queue.Dequeue(); Note-Consumed $ln; $last = $ln
            if ($ln -match $s.regex) { $hit = $true; break }
          }
          if ($hit) {
            $mt = if (Test-Path -LiteralPath $Watch) { (Get-Item -LiteralPath $Watch).LastWriteTimeUtc.ToString('yyyy-MM-ddTHH:mm:ss.fffZ') } else { '' }
            Write-Rec ([ordered]@{ ev = 'match'; kind = 'expect'; step = $n; regex = $s.regex; line = $ln; log_mtime = $mt }); break
          }
          if ($Clock.Elapsed.TotalSeconds -ge $end) { Stop-Run $n "line matching $($s.regex) within $($s.within) s" $(if ($last) { "last line: $last" } else { 'no new line' }) 'expect_timeout' }
          Start-Sleep -Milliseconds 50
        }
      }
      'quiet' {
        $t0 = $Clock.Elapsed.TotalSeconds; $end = $t0 + $s.within; $lastHit = $t0; $hits = 0
        while ($true) {
          Step-Idle $n
          while ($Script:Queue.Count -gt 0) { $ln = $Script:Queue.Dequeue(); Note-Consumed $ln; if ($ln -match $s.regex) { $lastHit = $Clock.Elapsed.TotalSeconds; $hits++ } }
          $now = $Clock.Elapsed.TotalSeconds
          if ($now - $lastHit -ge $s.seconds) { Write-Rec ([ordered]@{ ev = 'quiet'; step = $n; regex = $s.regex; seconds = $s.seconds; lines = $hits }); break }
          if ($now -ge $end) { Stop-Run $n "no line matching $($s.regex) for $($s.seconds) s within $($s.within) s" "$hits matching lines, last $([Math]::Round($now - $lastHit, 1)) s ago" 'quiet_timeout' }
          Start-Sleep -Milliseconds 50
        }
      }
      'until' {
        $seen = $Script:Iter.Peek() | Where-Object { $_ -match $s.regex } | Select-Object -First 1
        if ($null -ne $seen) { Write-Rec ([ordered]@{ ev = 'match'; kind = 'until'; step = $n; regex = $s.regex; line = $seen }); return 'until' }
      }
      'repeat' {
        for ($r = 1; $r -le $s.count; $r++) {
          $Script:Iter.Push((New-Object System.Collections.ArrayList))
          try { $res = Invoke-Body $s.body } finally { [void]$Script:Iter.Pop() }
          if ($res -eq 'until') { Write-Rec ([ordered]@{ ev = 'repeat_end'; step = $n; iteration = $r; by = 'until' }); break }
        }
        if ($res -ne 'until') { Write-Rec ([ordered]@{ ev = 'repeat_end'; step = $n; iteration = $s.count; by = 'count' }) }
        $res = $null
      }
    }
  }
  return $null
}

Write-Rec ([ordered]@{ ev = 'start'; script = (Resolve-Path -LiteralPath $Script).Path; watch = $Watch; options = $Opt; pid = $PID })
$code = 0
try {
  if (Test-Path -LiteralPath $StopFile) { Stop-Run 0 'no stop file' $StopFile 'stop_file' }
  [void](Invoke-Body $Ast.body)
  Write-Rec ([ordered]@{ ev = 'stop'; step = 0; expected = 'script end'; observed = 'script end'; reason = 'completed'; events = $Script:Events })
} catch [StopRun] {
  $rec = $_.Exception.Rec
  foreach ($vk in @($Script:Held.Keys)) { try { [void][ReplayNative]::Key($vk, $false); Write-Rec ([ordered]@{ ev = 'release'; vk = ('0x{0:X2}' -f $vk) }) } catch { } }
  $o = [ordered]@{}; foreach ($k in 'ev', 'step', 'expected', 'observed', 'reason') { $o[$k] = $rec[$k] }; $o.events = $Script:Events
  Write-Rec $o; $code = 2
} catch {
  foreach ($vk in @($Script:Held.Keys)) { try { [void][ReplayNative]::Key($vk, $false); Write-Rec ([ordered]@{ ev = 'release'; vk = ('0x{0:X2}' -f $vk) }) } catch { } }
  Write-Rec ([ordered]@{ ev = 'stop'; step = 0; expected = 'no error'; observed = $_.Exception.Message; reason = 'error'; events = $Script:Events }); $code = 2
}
exit $code
