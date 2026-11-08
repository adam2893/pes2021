# usage: python3 -I kotable.py <PES2021.exe> <out.json>
# Rebuilds Competition_KickoffConfig_Table (0x1434FDF00, 165 rows of 0x108 bytes, keyed by regulation id) by
# symbolically executing its straight-line static initialiser (immediate and lea-of-.rdata stores), then decodes
# per row: id (+0), prize list (+0x18 pointer, +0x20 count), kick-off lists (+0x70/+0x78, +0x80/+0x88, ...) and the
# share at +0x100. Reads only; prints a summary.
import json, re, struct, sys, mmap
import capstone

BASE, ROW, ROWS = 0x1434FDF00, 0x108, 165
f = open(sys.argv[1], 'rb'); m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
pe = struct.unpack_from('<I', m, 0x3c)[0]; ns = struct.unpack_from('<H', m, pe + 6)[0]
so = pe + 24 + struct.unpack_from('<H', m, pe + 20)[0]
secs = [struct.unpack_from('<8sIIII', m, so + 40 * i) for i in range(ns)]

def rd(va, n):
    rva = va - 0x140000000
    for name, vs, vaddr, rs, rp in secs:
        if vaddr <= rva < vaddr + max(vs, rs):
            off = rva - vaddr
            return bytes(m[rp + off: rp + off + n]) if off + n <= rs else b'\0' * n
    return None

table = bytearray(rd(BASE, ROW * ROWS) or b'\0' * (ROW * ROWS))
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
regs = {}
SIZES = {'byte': 1, 'word': 2, 'dword': 4, 'qword': 8}

def rip_target(ins):
    mm = re.search(r'\[rip ([+-]) (0x[0-9a-f]+)\]', ins.op_str)
    if not mm: return None
    d = int(mm.group(2), 16)
    return ins.address + ins.size + (d if mm.group(1) == '+' else -d)

def norm(r):
    return {'eax': 'rax', 'ecx': 'rcx', 'edx': 'rdx', 'r8d': 'r8', 'r9d': 'r9', 'ax': 'rax', 'al': 'rax'}.get(r, r)

start = 0x1401E7130
pc, stores, ended = start, 0, None
code = rd(start, 0x40000)
for ins in md.disasm(code, start):
    pc = ins.address
    op = ins.op_str
    if ins.mnemonic in ('ret', 'int3') or (ins.mnemonic == 'jmp'):
        ended = (hex(pc), ins.mnemonic, op); break
    if ins.mnemonic == 'lea':
        dst = op.split(',')[0].strip(); t = rip_target(ins)
        if t is not None: regs[norm(dst)] = t
        continue
    if ins.mnemonic in ('mov', 'movzx', 'movsxd'):
        dst, src = [x.strip() for x in op.split(',', 1)]
        t = rip_target(ins)
        if '[' in dst and t is not None:  # store
            size = SIZES[dst.split()[0]]
            if src.startswith('0x') or src.lstrip('-').isdigit():
                val = int(src, 0)
            else:
                val = regs.get(norm(src))
                if val is None: continue
            if BASE <= t < BASE + ROW * ROWS:
                table[t - BASE: t - BASE + size] = (val & ((1 << (8 * size)) - 1)).to_bytes(size, 'little')
                stores += 1
            continue
        if '[' in src and t is not None:  # load from the image
            size = SIZES[src.split()[0]]
            b = rd(t, size); regs[norm(dst)] = int.from_bytes(b, 'little') if b else 0
            continue
        if src.startswith('0x') or src.isdigit():
            regs[norm(dst)] = int(src, 0); continue
        if norm(src) in regs: regs[norm(dst)] = regs[norm(src)]
        continue
    if ins.mnemonic == 'xor':
        a, b = [x.strip() for x in op.split(',')]
        if a == b: regs[norm(a)] = 0
        continue
    # anything else (calls, arithmetic): stop tracking registers it may change
    if ins.mnemonic in ('call',):
        regs.clear()

def u32(o): return struct.unpack_from('<I', table, o)[0]
def u64(o): return struct.unpack_from('<Q', table, o)[0]
def arr(ptr, n):
    b = rd(ptr, 4 * n) if ptr and 0 < n < 400 else None
    return list(struct.unpack('<%di' % n, b)) if b else []
rows = []
for r in range(ROWS):
    o = r * ROW
    rid = struct.unpack_from('<H', table, o)[0]
    lists = {}
    for off in range(0x08, 0x100, 0x08):  # vectors are {pointer into the image, count}; any 8-aligned slot
        p, n = u64(o + off), u32(o + off + 8)
        if 0x140000000 <= p < 0x150000000 and 0 < n < 400: lists['%#x' % off] = arr(p, n)
    rows.append({'row': r, 'id': rid, 'w04': u32(o + 4), 'share': struct.unpack_from('<i', table, o + 0x100)[0], 'lists': lists})
json.dump({'stores': stores, 'ended': ended, 'rows': rows}, open(sys.argv[2], 'w'), indent=0)
print('stores', stores, 'ended at', ended, 'rows with an id', sum(1 for x in rows if x['id']))
