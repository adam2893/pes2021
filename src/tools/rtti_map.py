#!/usr/bin/env python3
"""Map MSVC x64 RTTI in a PE: class name -> complete object locator -> vtable -> virtual function addresses.

usage: python3 -I src/tools/rtti_map.py <exe> <out_dir>
Writes <out_dir>/vtables.tsv (vtable_va, class, col_offset, n_virtuals, first virtuals) and
<out_dir>/virtuals.tsv (function_va, class, slot). Output is derived from the exe: keep it under
private-reference/. Only data sections (not executable, not the huge relocated sections) are scanned
for locators and vtables. Template and nested names are left mangled after a simple demangle.
"""
import mmap, re, struct, sys, os
from collections import defaultdict

exe, out = sys.argv[1], sys.argv[2]
f = open(exe, "rb"); m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
pe = struct.unpack_from("<I", m, 0x3c)[0]
n = struct.unpack_from("<H", m, pe + 6)[0]; opt = struct.unpack_from("<H", m, pe + 20)[0]
base = struct.unpack_from("<Q", m, pe + 24 + 24)[0]
secs = []
for i in range(n):
    o = pe + 24 + opt + 40 * i
    name = m[o:o + 8].rstrip(b"\0").decode(errors="replace")
    vs, va, rs, ro = struct.unpack_from("<IIII", m, o + 8); ch = struct.unpack_from("<I", m, o + 36)[0]
    secs.append((name, va, rs, ro, ch))
code = [(base + va, base + va + rs) for (name, va, rs, ro, ch) in secs if ch & 0x20000000]
is_code = lambda a: any(lo <= a < hi for lo, hi in code)
# data sections worth scanning: not executable, under 64 MB (this exe flags .data oddly)
data = [(name, va, rs, ro) for (name, va, rs, ro, ch) in secs if not ch & 0x20000000 and rs < (64 << 20)]

LOCAL = re.compile(r"(\w+)@\?(\d)\?\?(\w+(?:@\w+)*)@@[A-Z0-9_$]+")  # Class@?N??Func@Scope@ns@@<signature>

def demangle(s):
    # strip .?AV / .?AU and the terminator: @@ for namespace-scoped classes, a single @ for function-local ones
    s = s[4:-2] if s.endswith("@@") else s[4:-1]
    if "?" not in s and "$" not in s:
        return "::".join(reversed(s.split("@")))
    loc = LOCAL.fullmatch(s)    # function-local class: scope::Func::`N'::Class (MSVC encodes discriminator N-1 as one digit)
    if loc:
        return "%s::`%d'::%s" % ("::".join(reversed(loc.group(3).split("@"))), int(loc.group(2)) + 1, loc.group(1))
    return s

td = {}  # type descriptor RVA -> class name
for name, va, rs, ro in data:
    blob = m[ro:ro + rs]
    for mt in re.finditer(rb"\.\?A[VU][A-Za-z0-9_@?$]{1,201}@\0", blob):  # same set as the old {1,200}@@ plus single-@ ends
        td[va + mt.start() - 0x10] = demangle(mt.group()[:-1].decode())
cols = {}  # COL VA -> (class, offset)
for name, va, rs, ro in data:
    blob = m[ro:ro + rs]
    for p in range(0, rs - 24, 4):
        if blob[p] != 1 or blob[p + 1:p + 4] != b"\0\0\0":
            continue
        sig, off, cd, ptd, pcd, pself = struct.unpack_from("<IIIIII", blob, p)
        if pself == va + p and ptd in td:
            cols[base + va + p] = (td[ptd], off)
rows, virt = [], []
for name, va, rs, ro in data:
    blob = m[ro:ro + rs]
    for p in range(0, rs - 16, 8):
        q = struct.unpack_from("<Q", blob, p)[0]
        if q not in cols:
            continue
        vt = base + va + p + 8; cls, off = cols[q]; fns = []
        k = p + 8
        while k + 8 <= rs:
            a = struct.unpack_from("<Q", blob, k)[0]
            if not is_code(a) or (k > p + 8 and struct.unpack_from("<Q", blob, k)[0] in cols):
                break
            fns.append(a); k += 8
        rows.append((vt, cls, off, fns))
        for s, a in enumerate(fns):
            virt.append((a, cls, s))
os.makedirs(out, exist_ok=True)
with open(os.path.join(out, "vtables.tsv"), "w") as w:
    w.write("# vtable_va\tclass\tcol_offset\tn_virtuals\tfirst_virtuals\n")
    for vt, cls, off, fns in sorted(rows):
        w.write("0x%x\t%s\t%d\t%d\t%s\n" % (vt, cls, off, len(fns), " ".join("0x%x" % a for a in fns[:6])))
with open(os.path.join(out, "virtuals.tsv"), "w") as w:
    w.write("# function_va\tclass\tslot\n")
    for a, cls, s in sorted(virt):
        w.write("0x%x\t%s\t%d\n" % (a, cls, s))
uniq = defaultdict(set)
for a, cls, s in virt:
    uniq[a].add(cls)
print("type descriptors %d, locators %d, vtables %d, virtual slots %d, distinct functions %d (single-class %d)" % (
    len(td), len(cols), len(rows), len(virt), len(uniq), sum(1 for v in uniq.values() if len(v) == 1)))
