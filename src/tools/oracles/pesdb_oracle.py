# usage: python3 -I -B pesdb_oracle.py <FL tools dir> <dir with extracted *.bin> <dump out dir>
# Prints "table\tcount\tsha256(canonical dump)". Dumps go to <out dir> (a folder in private-reference/; names are derived data).
# Player fields use FootballLife's documented bit formula (docs/research/player-record.md), implemented here independently.
import hashlib, os, struct, sys
sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])
import pesdb  # FootballLife tools/pesdb.py (MIT)
src, out = sys.argv[2], sys.argv[3]
os.makedirs(out, exist_ok=True)

def bf(r, bit, w, add=0):
    return ((int.from_bytes(r, "little") >> bit) & ((1 << w) - 1)) + add

def emit(name, lines):
    data = "".join(l + "\n" for l in lines).encode("utf-8")
    open(os.path.join(out, name + ".txt"), "wb").write(data)
    print("%s\t%d\t%s" % (name, len(lines), hashlib.sha256(data).hexdigest()))

raw = pesdb.load("Player", src)
emit("Player", ["\t".join(str(x) for x in (struct.unpack_from("<I", r, 8)[0], bf(r, 233, 9), bf(r, 408, 6, 15),
     bf(r, 216, 7, 100), bf(r, 256, 7, 30), bf(r, 434, 4), bf(r, 155, 5))) + "\t" +
     "\t".join(pesdb.cstr(r[0x44 + k * 0x3d:0x44 + (k + 1) * 0x3d]) for k in range(4)) for r in pesdb.rows(raw, 312)])
raw = pesdb.load("Team", src)
emit("Team", ["%d\t%d\t%s" % (struct.unpack_from("<I", r, 8)[0], struct.unpack_from("<I", r, 0)[0], pesdb.cstr(r[368:438]))
              for r in pesdb.rows(raw, 1532)])
emit("Competition", ["%d\t%d\t%d\t%d\t%s" % (c["id"], c["area"], c["parent"], c["flags"], c["code"]) for c in pesdb.comp_rows(pesdb.load("Competition", src))])
emit("CompetitionEntry", ["%d\t%d\t%d\t%d" % (e["team"], e["rowid"], e["comp"], e["slot"]) for e in pesdb.entry_rows(pesdb.load("CompetitionEntry", src))])
emit("CompetitionKind", ["%d\t%s" % (r[0], pesdb.cstr(r[0x41:0x58])) for r in pesdb.rows(pesdb.load("CompetitionKind", src), 88)])
