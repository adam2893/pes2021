# Match recorder for the match-engine research (docs/me/vm-session-1.md). Reads PES2021 with ReadProcessMemory: never writes to the game,
# no debugger, no breakpoint. One optional full snapshot (-DumpAfter) pauses the game while the dump is written, then resumes it.
# Writes one recording per match, <Out>\me_<tag>_<time>_m<match>_<nnn>.bin.gz (decoder: src/tools/me/recording.py), <Out>\me_<tag>.dmp and <Out>\me_<tag>.log.
#
# usage: powershell -ExecutionPolicy Bypass -File me_record.ps1 [-Tag t] [-Out dir] [-DumpAfter seconds] [-Minutes m] [-SelfTest]
#   -DumpAfter s   one snapshot per run, in open play with the ball faster than 10 m/s, at least s seconds after recording starts; 0 = none
#   -DumpKind l    more snapshots, each taken once: list of kind:height, for example 24:1.3,18:0.4. Taken when a player starts an action of this
#                  kind (action object +9305) while the ball is higher than that: headers and volleys, 15 to 30 frames before the contact.
#                  Set pieces too, 20 to 100 frames before the kick, with height 0: 18 and 19 free kick or corner, 98 goal kick, 99 and 100 throw-in, 104 penalty.
#                  Height -1: only during a restart, for kinds that open play has too: 25:-1 is a free kick shot
#   -Folder dir    only the game started from this folder. For the lab copy (docs/me/vm-lab.md), which runs under another Windows account:
#                  the recorder then needs an elevated window. Never use such a recording as a reference capture.
#   -Follow list   for these players (0 to 21, with commas) also everything that src/tools/me/player_follow.py needs to follow them in portable code:
#                  about 19 KB for each player and frame, so only for scenes of a few minutes. player_follow.py live makes its recording from it, contact_follow.py live one of two who meet.
#   -SelfTest      runs the recorder on a made-up memory image (no game needed) and prints "selftest ok"
# Stops after -Minutes, or when <Out>\me_record.stop exists.
param([string]$Tag = 'me1', [string]$Out = 'C:\games\PES2021\probe6', [int]$DumpAfter = 0, [string[]]$DumpKind = @(), [int]$Minutes = 90, [string]$Folder = '', [ValidatePattern('^(\d{1,2}(,(?=\d)|$))*$')][string]$Follow = '', [switch]$SelfTest)
$ErrorActionPreference = 'Stop'
$code = @'
using System; using System.Collections.Generic; using System.IO; using System.IO.Compression; using System.Runtime.InteropServices;
using System.Text; using System.Threading; using System.Diagnostics;

public interface IMemory {
  bool Read(long address, byte[] into, int at, int size);
  IEnumerable<KeyValuePair<long, long>> Writable();          // private read-write regions: start, size
}

public class ProcessMemory : IMemory {
  [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
  [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadProcessMemory(IntPtr h, IntPtr a, IntPtr b, IntPtr n, out IntPtr done);
  [DllImport("kernel32.dll")] static extern IntPtr VirtualQueryEx(IntPtr h, IntPtr a, out Region r, IntPtr n);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  [DllImport("ntdll.dll")] static extern int NtSuspendProcess(IntPtr h);
  [DllImport("ntdll.dll")] static extern int NtResumeProcess(IntPtr h);
  [DllImport("dbghelp.dll", SetLastError = true)] static extern bool MiniDumpWriteDump(IntPtr h, int pid, IntPtr file, uint type, IntPtr a, IntPtr b, IntPtr c);
  [StructLayout(LayoutKind.Sequential)] struct Region { public long Base, AllocationBase; public uint AllocationProtect, Pad1; public long Size; public uint State, Protect, Type, Pad2; }
  readonly IntPtr h; readonly int pid;
  public ProcessMemory(int pid) {
    this.pid = pid;
    h = OpenProcess(0x0C10, false, pid);                      // QUERY_INFORMATION | SUSPEND_RESUME | VM_READ: no write access is asked for
    if (h == IntPtr.Zero) throw new Exception("OpenProcess failed: " + Marshal.GetLastWin32Error());
  }
  public void Close() { CloseHandle(h); }
  public bool Read(long a, byte[] into, int at, int n) {
    var pin = GCHandle.Alloc(into, GCHandleType.Pinned);
    try { IntPtr done; return ReadProcessMemory(h, new IntPtr(a), new IntPtr(pin.AddrOfPinnedObject().ToInt64() + at), new IntPtr(n), out done) && done.ToInt64() == n; }
    finally { pin.Free(); }
  }
  public IEnumerable<KeyValuePair<long, long>> Writable() {
    long a = 0x10000; Region r;
    while (a < 0x7FFFFFFF0000 && VirtualQueryEx(h, new IntPtr(a), out r, new IntPtr(Marshal.SizeOf(typeof(Region)))) != IntPtr.Zero) {
      if (r.State == 0x1000 && r.Type == 0x20000 && r.Protect == 4) yield return new KeyValuePair<long, long>(r.Base, r.Size);
      a = r.Base + r.Size;
    }
  }
  public void Suspend() { int s = NtSuspendProcess(h); if (s != 0) throw new Exception("suspend failed " + s); }
  public void Resume() { NtResumeProcess(h); }
  public string Dump(string path) {
    using (var f = new FileStream(path, FileMode.CreateNew))
      return MiniDumpWriteDump(h, pid, f.SafeFileHandle.DangerousGetHandle(), 0x1802, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero)   // full memory + memory info + thread info
        ? "ok" : "failed " + Marshal.GetLastWin32Error();
  }
  public System.Threading.Tasks.Task<string> DumpAside(string path) { return System.Threading.Tasks.Task.Run(() => Dump(path)); }
}

public class MatchRecorder {
  // addresses and offsets: docs/me/findings.md
  const long Image = 0x140000000, Registry = 0x1436F3DC8, Players = 0x1436F3FC0, Rate = 0x14351AE54;
  static readonly Dictionary<long, string> Tables = new Dictionary<long, string> {
    { 0x14259BC00, "random" }, { 0x142599D18, "command" }, { 0x1425988B0, "ballcontrol" }, { 0x142597580, "sub" }, { 0x1425984C0, "control" } };
  class Window { public string Name; public long Address; public int Size, At; }
  readonly IMemory m; readonly string prefix; readonly Action<string> say; readonly byte[] eight = new byte[8];
  List<Window> windows; byte[] now, before, again; Dictionary<string, long> objects; long registry, first, info, env, ball, seen; GZipStream file; int parts, inPart, match;
  // Metres per second of the ball in the last frame. A snapshot of a ball at rest is of little use: it holds no kick.
  public double BallSpeed() {
    foreach (var w in windows) if (w.Name == "ball.object") { double s = 0; for (int i = 0; i < 3; i++) { double v = BitConverter.ToSingle(now, w.At + 112 + 4 * i); s += v * v; } return Math.Sqrt(s); }
    return 0;
  }
  // The first kind of the list that a player is about to do with the ball above its height (below 0: only during a restart), or 0.
  public int Prepared(System.Collections.IDictionary heights) {
    double ball = 0; foreach (var w in windows) if (w.Name == "ball.object") ball = BitConverter.ToSingle(now, w.At + 104);
    foreach (var w in windows) if (w.Name.EndsWith(".action")) { int k = now[w.At + 5]; if (!heights.Contains(k)) continue; double h = (double)heights[k]; if (h < 0 ? Phase == 3 : ball > h) return k; }
    return 0;
  }
  public int[] Follow = new int[0];
  public int Frames, Unstable; public uint Frame, Phase; public bool Published; public double LostAfter = 5;

  // The registry holds the match information, the environment and the ball only during a part of every frame and is zero in the rest.
  // Their addresses stay the same during a match, so the last ones seen are kept.
  void Look() {
    long i = Pointer(registry + 624), e = Pointer(registry + 704), b = Pointer(registry + 64);
    Published = i != 0 && e != 0 && b != 0;
    if (Published) { info = i; env = e; ball = b; seen = Stopwatch.GetTimestamp(); }
    if (Published && Follow.Length > 0) {
      Keep(384); Keep(10920); Keep(Teams); Keep(Teams + 40);
      for (int k = 0; k < 22; k++) { Keep(Shown + 40 * k); Keep(Actions + 40 * k); }
      foreach (int k in Follow) Keep(Abilities + 40 * k);
    }
  }
  // Other registry entries that -Follow needs, kept in the same way.
  const int Shown = 40 * 0xBF, Actions = 6600, Abilities = 40 * 0xF3, Teams = 40 * 0xA1;
  readonly Dictionary<int, long> kept = new Dictionary<int, long>();
  void Keep(int entry) { long v = Pointer(registry + entry); if (v != 0) kept[entry] = v; }
  long Kept(int entry) { long v; return kept.TryGetValue(entry, out v) ? v : 0; }

  public MatchRecorder(IMemory memory, string pathPrefix, Action<string> log) { m = memory; prefix = pathPrefix; say = log; }
  long Pointer(long a) { return m.Read(a, eight, 0, 8) ? BitConverter.ToInt64(eight, 0) : 0; }
  uint Word(long a) { return m.Read(a, eight, 0, 4) ? BitConverter.ToUInt32(eight, 0) : 0; }

  void Add(List<Window> l, string name, long address, int size) { if (address > 0x10000) l.Add(new Window { Name = name, Address = address, Size = size }); }
  // a registry reference: +16 node, node +16 data
  long Referenced(long reference) { long node = Pointer(reference + 16); return node == 0 ? 0 : Pointer(node + 16); }

  // The search reads all private memory of the game (seconds, and slow when the game is partly in the page file). Later matches search only
  // the regions that held objects before, and all of them only when an object is missing there.
  readonly HashSet<long> homes = new HashSet<long>(); int known;
  Dictionary<string, long> FindObjects() {
    var found = homes.Count > 0 ? Search(true) : null;
    if (found == null || found.Count < known) found = Search(false);
    known = Math.Max(known, found.Count);
    foreach (var f in found) say("  " + f.Key + " at " + f.Value.ToString("x"));
    return found;
  }
  Dictionary<string, long> Search(bool homesOnly) {
    var found = new Dictionary<string, long>(); var chunk = new byte[1 << 20];
    foreach (var region in m.Writable()) if (!homesOnly || homes.Contains(region.Key))
      for (long a = region.Key; a < region.Key + region.Value; a += chunk.Length) {
        int n = (int)Math.Min(chunk.Length, region.Key + region.Value - a);
        if (!m.Read(a, chunk, 0, n)) continue;
        for (int i = 0; i + 8 <= n; i += 8) {
          if (chunk[i + 3] != 0x42 || chunk[i + 4] != 1 || chunk[i + 5] != 0) continue;
          string name; if (!Tables.TryGetValue(BitConverter.ToInt64(chunk, i), out name)) continue;
          if (found.ContainsKey(name)) say("second " + name + " object at " + (a + i).ToString("x")); else { found[name] = a + i; homes.Add(region.Key); }
        }
      }
    return found;
  }

  List<Window> Layout() {
    var l = new List<Window>(); long o;
    Add(l, "info.state", info + 4440, 144); Add(l, "info.restart", info + 5440, 112); Add(l, "info.play", info + 5940, 72);
    Add(l, "env", env, 128); Add(l, "rate", Rate, 4); Add(l, "ball.path", ball, 216); Add(l, "ball.now", ball + 10096, 480);
    for (int i = 0; i < 22; i++) {
      long p = Pointer(Players + 8 * i), a = Pointer(p + 2008);  // a: the action and animation object of the player
      Add(l, "player" + i + ".body", p + 1560, 860); Add(l, "player" + i + ".random", p + 41832, 24);
      Add(l, "player" + i + ".kickrandom", a + 13008, 24);
      Add(l, "player" + i + ".action", a + 9300, 44); Add(l, "player" + i + ".type", a + 10060, 36);   // type: kick type +10066, contact part, situation
      Add(l, "player" + i + ".kick", a + 11200, 80);
      // Animation: place of the root, list of running clips with their times, clip asked for, stature factor and last SetMotion arguments,
      // movement request kept from the frame before.
      Add(l, "player" + i + ".root", a + 8, 56); Add(l, "player" + i + ".clips", a + 840, 224);
      Add(l, "player" + i + ".clip", a + 2784, 4); Add(l, "player" + i + ".motion", a + 15128, 120); Add(l, "player" + i + ".move", a + 10096, 104);
    }
    for (int i = 0; i < 3; i++) { long q = Pointer(Players + 176 + 8 * i); if (q != 0) Add(l, "official" + i, q + 1560, 60); }
    if (objects.TryGetValue("random", out o)) { Add(l, "random", o, 136); long d = Referenced(o + 56); Add(l, "randominfo", d, 64); }
    if (objects.TryGetValue("sub", out o)) {
      Add(l, "sub.random", o + 24, 24);
      for (int t = 0; t < 2; t++) { long team = Pointer(o + 1104 + 8 * t); if (team != 0) { Add(l, "team" + t + ".random", team + 3040, 24); Add(l, "team" + t + ".random2", team + 27672, 24); } }
    }
    if (objects.TryGetValue("command", out o)) { Add(l, "pad", Referenced(o + 816), 4328); Add(l, "command", Referenced(o + 856), 2600); }
    if (objects.TryGetValue("ballcontrol", out o)) {
      long b = Pointer(o + 32); if (b != 0) { Add(l, "ball.object", b, 704); Add(l, "ball.random", b + 1192, 24); }
      for (int i = 0; i < 22; i++) Add(l, "touch" + i, Referenced(o + 48 + 40 * i + 280), 592);
    }
    if (Follow.Length > 0) {
      Add(l, "follow.cursors", Kept(384), 24 * 116); Add(l, "follow.pitch", Kept(10920), 72); Add(l, "follow.path", ball, 10608);
      for (int t = 0; t < 2; t++) { Add(l, "follow.team" + t, Kept(Teams + 40 * t) + 41600, 76); Add(l, "follow.squad" + t, Kept(Teams + 40 * t), 1900); }
      long all = Pointer(Pointer(Pointer(Players) + 2008) + 2744 + 0x3008);
      Add(l, "follow.touched", Pointer(all + 224) + 1574552, 20); Add(l, "follow.distances", Pointer(all + 24) + 141532, 14168);   // the last touch; what the match keeps of the distances
      Add(l, "follow.log", Pointer(all + 224), 12824);   // the last eight touches and the last eight who had the ball
      for (int i = 0; i < 22; i++) { Add(l, "follow.shown" + i, Kept(Shown + 40 * i) + 1364, 48); Add(l, "follow.doing" + i, Kept(Actions + 40 * i), 28);
        Add(l, "follow.data" + i, Kept(Shown + 40 * i), 1760); Add(l, "follow.acts" + i, Kept(Actions + 40 * i), 256); }   // all that everybody may know of him, with where he is sent and what for
    }
    foreach (int i in Follow) {
      long a = Pointer(Pointer(Players + 8 * i) + 2008); if (a == 0) continue;
      long animation = Pointer(a + 2568), shared = Pointer(a + 2744 + 0x3008);
      Add(l, "follow" + i + ".object", a, 15360); Add(l, "follow" + i + ".own", Pointer(a + 3136 + 5416 + 8 * 4), 1024);
      Add(l, "follow" + i + ".animation", animation, 1020); Add(l, "follow" + i + ".size", Pointer(animation + 240) + 192, 4);
      Add(l, "follow" + i + ".abilities", Kept(Abilities + 40 * i) + 0x70, 96);
      Add(l, "follow" + i + ".look", Pointer(Pointer(animation + 280) + 192), 232);      // the engine's layer that turns the waist to what he looks at
      Add(l, "follow" + i + ".touch", Pointer(shared + 224) + 1574552 + 16, 4); Add(l, "follow" + i + ".owner", Pointer(shared + 24) + 155676, 4);
      // for two players who meet (contact_follow.py live): trunk, the push of the frame, what the others see him do, legs, bones at rest
      long player = Pointer(Players + 8 * i), layers = Pointer(animation + 280);
      Add(l, "follow" + i + ".trunk", Pointer(Pointer(Pointer(Pointer(player + 2040) + 8) + 16)) + 60, 40);
      Add(l, "follow" + i + ".contact", Kept(Shown + 40 * i) + 1552, 84); Add(l, "follow" + i + ".state", Kept(Actions + 40 * i), 104);
      Add(l, "follow" + i + ".left", Pointer(layers + 240), 320); Add(l, "follow" + i + ".right", Pointer(layers + 232), 320);
      Add(l, "follow" + i + ".bones", Pointer(Pointer(animation + 392) + 240), 480); Add(l, "follow" + i + ".lookkind", player + 50968, 1);
    }
    int at = 0; foreach (var w in l) { w.At = at; at += w.Size; }
    return l;
  }

  static bool Same(List<Window> a, List<Window> b) {
    if (a == null || a.Count != b.Count) return false;
    for (int i = 0; i < a.Count; i++) if (a[i].Address != b[i].Address || a[i].Name != b[i].Name) return false;
    return true;
  }

  void OpenPart() {
    ClosePart();
    file = new GZipStream(new FileStream(prefix + "_m" + match + "_" + (parts++).ToString("000") + ".bin.gz", FileMode.CreateNew), CompressionLevel.Fastest);
    var s = new StringBuilder(); foreach (var w in windows) s.Append(w.Name).Append(' ').Append(w.Size).Append(' ').Append(w.Address.ToString("x")).Append('\n');
    var h = Encoding.ASCII.GetBytes(s.ToString());
    file.WriteByte((byte)'H'); file.Write(BitConverter.GetBytes(h.Length), 0, 4); file.Write(h, 0, h.Length);
    Array.Clear(before, 0, before.Length); inPart = 0;
  }
  public void ClosePart() { if (file != null) { file.Dispose(); file = null; } }

  // The touch areas are wider than their records. When a record lies at the end of a memory block, the part behind the last page border cannot be read: it is stored as zero.
  bool ReadAll(byte[] into) {
    foreach (var w in windows) if (!m.Read(w.Address, into, w.At, w.Size)) {
      long n = ((w.Address + w.Size) & ~4095L) - w.Address;
      if (n <= 0 || n >= w.Size || !m.Read(w.Address, into, w.At, (int)n)) return false;
      Array.Clear(into, w.At + (int)n, w.Size - (int)n);
    }
    return true;
  }

  // true when a match is live and its layout is known
  public bool Attach() {
    long r = Pointer(Registry), p = Pointer(Players);
    bool live = r != 0 && p != 0 && Pointer(Players + 8 * 21) != 0;
    if (live && registry == 0) { registry = r; Look(); if (!Published) { registry = 0; return false; } }
    else if (live && r == registry) Look();
    if (!live || (Stopwatch.GetTimestamp() - seen) / (double)Stopwatch.Frequency > LostAfter) { if (first != 0) { say("match ended, frames " + Frames); ClosePart(); } registry = 0; first = 0; windows = null; return false; }
    if (r != registry) { registry = 0; first = 0; ClosePart(); return false; }               // attached again at the next call
    bool restarted = inPart > 0 && Word(info + 4504) < Frame;                                // the frame counter went back
    if (p != first || restarted) { first = p; ClosePart(); match++; kept.Clear(); Look(); parts = 0; inPart = 0; Frame = 0; objects = FindObjects(); say("match " + match + " found; objects: " + string.Join(" ", new List<string>(objects.Keys).ToArray())); windows = null; }
    else if (inPart == 0 && Word(info + 4504) == 0 && objects.Count < Tables.Count) {        // found while the game was still creating the match: search again until the clock runs
      int had = objects.Count; objects = FindObjects(); if (objects.Count > had) say("more objects: " + string.Join(" ", new List<string>(objects.Keys).ToArray()));
    }
    var l = Layout();
    if (!Same(windows, l)) {
      windows = l; int size = l[l.Count - 1].At + l[l.Count - 1].Size; now = new byte[size]; before = new byte[size]; again = new byte[size];
      OpenPart(); say("layout: " + l.Count + " windows, " + size + " bytes per frame");
    }
    return true;
  }

  // one poll: returns true when a new frame was stored. A frame is stable when two whole reads in a row are equal.
  public bool Poll() {
    Look();
    uint f = Word(info + 4504); if (f <= Frame && Frames > 0) return false;       // a lower number is a new match: Attach starts its recording
    bool ok = false; int tries = 0;
    if (!ReadAll(now)) return false;
    while (!ok && tries++ < 6) { if (!ReadAll(again)) return false; ok = Equal(now, again); var t = now; now = again; again = t; }
    Frame = Word(info + 4504); Phase = Word(info + 4460);
    if (inPart >= 1800) OpenPart();
    for (int i = 0; i < now.Length; i++) before[i] ^= now[i];
    Look();                                                    // flags: 1 = stable, 2 = the registry entries were set after the read
    file.WriteByte((byte)'F'); file.Write(BitConverter.GetBytes(Frame), 0, 4); file.WriteByte((byte)tries); file.WriteByte((byte)((ok ? 1 : 0) + (Published ? 2 : 0)));
    file.Write(BitConverter.GetBytes(Stopwatch.GetTimestamp()), 0, 8); file.Write(before, 0, before.Length);
    Buffer.BlockCopy(now, 0, before, 0, now.Length);
    Frames++; inPart++; if (!ok) Unstable++;
    return true;
  }
  static bool Equal(byte[] a, byte[] b) { for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false; return true; }
  // the stored frame still stands in memory
  public bool Unchanged() { Look(); return ReadAll(again) && Equal(now, again); }
  public void Resumed() { seen = Stopwatch.GetTimestamp(); }                               // the pause for a snapshot does not count as a lost match
  public string Slots() { return "match information " + info.ToString("x") + ", environment " + env.ToString("x") + ", ball " + ball.ToString("x") + ", registry entries " + (Published ? "set" : "zero"); }
}
'@
if ($SelfTest) { $code += @'

public class FakeMemory : IMemory {
  public Dictionary<long, byte[]> Blocks = new Dictionary<long, byte[]>(); public int Tick; public bool Tear;
  public byte[] Block(long a, int n) { var b = new byte[n]; Blocks[a] = b; return b; }
  public void Put(long a, long v) { foreach (var k in Blocks) if (a >= k.Key && a + 8 <= k.Key + k.Value.Length) { BitConverter.GetBytes(v).CopyTo(k.Value, (int)(a - k.Key)); return; } throw new Exception("no block " + a.ToString("x")); }
  public bool Read(long a, byte[] into, int at, int n) {
    if (Tear) Put(0x40000000 + 1572, Tick++);
    foreach (var k in Blocks) if (a >= k.Key && a + n <= k.Key + k.Value.Length) { Buffer.BlockCopy(k.Value, (int)(a - k.Key), into, at, n); return true; }
    return false;
  }
  public IEnumerable<KeyValuePair<long, long>> Writable() { yield return new KeyValuePair<long, long>(0x30000000, 0x10000); }
}
'@
}
Add-Type -TypeDefinition $code
function Say($s) { $l = "$(Get-Date -Format 'HH:mm:ss.fff') $s"; $l; if (-not $SelfTest) { [IO.File]::AppendAllText("$Out\me_$Tag.log", "$l`r`n") } }     # not Add-Content: it locks out the reader (replay_input.ps1)

if ($SelfTest) {
  $m = New-Object FakeMemory; $said = ''
  [void]$m.Block(0x1436F3DC8, 0x400); [void]$m.Block(0x14351AE54, 4); [void]$m.Block(0x20000000, 0x4000); [void]$m.Block(0x21000000, 0x4000); [void]$m.Block(0x22000000, 0x100); [void]$m.Block(0x23000000, 0x4000)
  [void]$m.Block(0x30000000, 0x10000); [void]$m.Block(0x31000000, 0x4000)
  $m.Put(0x1436F3DC8, 0x20000000); $m.Put(0x20000000 + 624, 0x21000000); $m.Put(0x20000000 + 704, 0x22000000); $m.Put(0x20000000 + 64, 0x23000000)
  0..21 | ForEach-Object { [void]$m.Block(0x40000000 + 0x100000 * $_, 108000); $m.Put(0x1436F3FC0 + 8 * $_, 0x40000000 + 0x100000 * $_)
    [void]$m.Block(0x50000000 + 0x100000 * $_, 16000); $m.Put(0x40000000 + 0x100000 * $_ + 2008, 0x50000000 + 0x100000 * $_); $m.Put(0x50000000 + 0x100000 * $_ + 2784, 1000 + $_) }
  $m.Put(0x30000100, 0x14259BC00); $m.Put(0x30000100 + 72, 0x30008000); $m.Put(0x30008010, 0x31000000)
  $dir = Join-Path ([IO.Path]::GetTempPath()) ("me_selftest_" + [Guid]::NewGuid().ToString('N')); [void](New-Item -ItemType Directory $dir)
  $r = New-Object MatchRecorder($m, "$dir/me_t", [Action[string]] { param($s) $script:said += $s; Write-Host "  $s" })
  if (-not $r.Attach()) { 'selftest FAILED: no match'; exit 1 }
  $m.Put(0x30000200, 0x142597580); [void]$m.Block(0x33000000, 0x8000); $m.Put(0x30000200 + 72, 0x30008200); $m.Put(0x30008210, 0x33000000); [void]$r.Attach()
  if ($said -notmatch 'more objects: random sub') { 'selftest FAILED: an object that appears before the first frame is not found'; exit 1 }
  $m.Put(0x50000000 + 9305, 25)
  foreach ($f in 1..2000) { $m.Put(0x21000000 + 4504, $f); $m.Put(0x40000000 + 1572, 7 * $f); if (-not $r.Poll()) { "selftest FAILED: frame $f"; exit 1 } }
  if ($r.Poll()) { 'selftest FAILED: same frame stored twice'; exit 1 }
  $free = @{ 25 = -1.0 }; $r.Phase = 1; if ($r.Prepared($free) -ne 0) { 'selftest FAILED: image of a restart taken in open play'; exit 1 }
  $r.Phase = 3; if ($r.Prepared($free) -ne 25) { 'selftest FAILED: restart not seen'; exit 1 }
  $slots = @{ 624 = 0x21000000; 704 = 0x22000000; 64 = 0x23000000 }
  foreach ($k in $slots.Keys) { $m.Put(0x20000000 + $k, 0) }
  $m.Put(0x21000000 + 4504, 2001); if (-not $r.Attach() -or -not $r.Poll()) { 'selftest FAILED: match lost when the registry entries were zero'; exit 1 }
  if (Test-Path "$dir/me_t_m2_000.bin.gz") { 'selftest FAILED: zero registry entries started a second match'; exit 1 }
  $r.LostAfter = 0.2; Start-Sleep -Milliseconds 300; $r.Resumed(); if (-not $r.Attach()) { 'selftest FAILED: match lost after a pause'; exit 1 }
  $r.LostAfter = 0; if ($r.Attach()) { 'selftest FAILED: a match without registry entries never ends'; exit 1 }; $r.LostAfter = 5
  foreach ($k in $slots.Keys) { $m.Put(0x20000000 + $k, $slots[$k]) }
  if (-not $r.Attach()) { 'selftest FAILED: match not found again'; exit 1 }
  if ($r.Unstable -ne 0) { 'selftest FAILED: quiet memory called unstable'; exit 1 }
  $m.Tear = $true; $m.Put(0x21000000 + 4504, 2002); [void]$r.Poll(); $m.Tear = $false
  if ($r.Unstable -ne 1) { 'selftest FAILED: moving memory called stable'; exit 1 }
  $m.Put(0x21000000 + 4504, 5); if ($r.Poll()) { 'selftest FAILED: second match stored in the first'; exit 1 }; [void]$r.Attach(); [void]$r.Poll(); $r.ClosePart()
  if (-not (Test-Path "$dir/me_t_m3_000.bin.gz")) { 'selftest FAILED: second match not kept apart'; exit 1 }
  [void]$r.Attach(); $area = $m.Blocks[[long]0x31000000]; [void]$m.Blocks.Remove([long]0x31000000); $m.Put(0x21000000 + 4504, 6)
  if ($r.Poll()) { 'selftest FAILED: frame with an unreadable area stored'; exit 1 }
  $m.Blocks[[long]0x31000000] = $area; [void]$m.Block(0x32000FE0, 0x20); $m.Put(0x30000100 + 72, 0x30008100); $m.Put(0x30008110, 0x32000FE0); [void]$r.Attach()
  if (-not $r.Poll()) { 'selftest FAILED: an area that runs over the end of the memory stops the recording'; exit 1 }; $r.ClosePart()
  $m.Put(0x1436F3DC8, 0); if ($r.Attach()) { 'selftest FAILED: match end not seen'; exit 1 }
  "selftest ok $dir"; exit 0
}

Add-Type -Namespace Me -Name Clock -MemberDefinition '[DllImport("winmm.dll")] public static extern uint timeBeginPeriod(uint ms);'
[void][Me.Clock]::timeBeginPeriod(1)
if ($DumpAfter -gt 0 -and (Test-Path "$Out\me_$Tag.dmp")) { Say "me_$Tag.dmp exists: choose another -Tag"; exit 1 }
if ($Folder) { [Diagnostics.Process]::EnterDebugMode() }          # reading a program of another account needs the debug right
(Get-Process -Id $PID).PriorityClass = 'High'                   # the task scheduler starts programs below normal: the game then starves the recorder
Say "recorder start tag $Tag, snapshot after $DumpAfter s, limit $Minutes min, clock $([Diagnostics.Stopwatch]::Frequency) per second"
$kinds = @{}; foreach ($x in $DumpKind -split ',') { if ($x) { $k, $h = $x -split ':'; $kinds[[int]$k] = [double]$h } }
$until = (Get-Date).AddMinutes($Minutes); $mem = $null; $gpid = 0; $rec = $null; $dumped = $DumpAfter -le 0; $playing = 0; $check = 0; $g = $null
try {
  while ((Get-Date) -lt $until -and -not (Test-Path "$Out\me_record.stop")) {
    if (-not $g -or $g.HasExited) { $g = Get-Process PES2021 -EA SilentlyContinue | Where-Object { -not $Folder -or $_.Path -eq "$Folder\PES2021.exe" } | Sort-Object WorkingSet64 -Descending | Select-Object -First 1 }   # slow: not in every round
    if (-not $g) { if ($rec) { $rec.ClosePart(); $rec = $null; $mem.Close(); $gpid = 0; Say 'game closed' }; Start-Sleep 2; continue }
    if ($g.Id -ne $gpid) {
      $mem = New-Object ProcessMemory($g.Id); $gpid = $g.Id
      if ([int64]$g.MainModule.BaseAddress -ne 0x140000000) { Say "unexpected image base $($g.MainModule.BaseAddress)"; exit 1 }
      $rec = New-Object MatchRecorder($mem, "$Out\me_$($Tag)_$(Get-Date -Format 'HHmmss')", [Action[string]] { param($s) Say $s | Out-Null }); Say "process $gpid opened"
      $rec.Follow = [int[]]@($Follow -split ',' -ne '')
    }
    if (-not $rec.Attach()) { $playing = 0; Start-Sleep -Milliseconds 500; continue }
    $t0 = Get-Date; $had = $rec.Frames                         # one second of polling between layout checks
    while (((Get-Date) - $t0).TotalSeconds -lt 1) {
      if ($rec.Poll()) { if ($rec.Phase -eq 1) { $playing++ } } else { [Threading.Thread]::Sleep(1) }
      if ($rec.Phase -ne 1 -and -not ($rec.Phase -eq 3 -and $kinds.Count)) { continue }
      $file = ''
      if (-not $dumped -and $rec.Phase -eq 1 -and $playing -ge 60 * $DumpAfter -and $rec.BallSpeed() -gt 10) { $file = "me_$Tag.dmp" }
      elseif ($kinds.Count) { $k = $rec.Prepared($kinds); if ($k) { $file = "me_$($Tag)_k$k.dmp" } }
      if (-not $file) { continue }
      [Threading.Thread]::Sleep(3)                             # still the same frame 3 ms later: the simulation is between two updates
      if ($rec.Unchanged() -and ($rec.Published -or $file -match '_k' -or $playing -ge 60 * $DumpAfter + 600)) {   # with the registry entries set if that comes up in time
        $mem.Suspend()
        try {
          if ($rec.Unchanged()) {
            Say "snapshot $file at frame $($rec.Frame), $($rec.Slots())"; $job = $mem.DumpAside("$Out\$file")
            while (-not $job.Wait(1000)) { Say 'playing' | Out-Null }          # takes minutes: without these lines the match loop would think that a menu is open
            Say "snapshot $($job.Result)"
            if ($file -match '_k(\d+)') { $kinds.Remove([int]$Matches[1]) } else { $dumped = $true }
          }
        } finally { $mem.Resume(); $rec.Resumed() }
      }
    }
    if ($rec.Frames -gt $had) { Say 'playing' | Out-Null }     # the match loop (vm-lab.md) waits for these lines to stop: a menu is open
    if (++$check % 30 -eq 0) { Say "frames $($rec.Frames), unstable $($rec.Unstable), phase $($rec.Phase)" }
  }
} finally { if ($rec) { $rec.ClosePart(); Say "recorder end, frames $($rec.Frames), unstable $($rec.Unstable)" } }
