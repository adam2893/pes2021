# usage: python3 -I -B ftex_oracle.py <pes_file_tools_lib_dir> <data_dir> <out.txt> <stem>:<entry path>...
# Writes "stem\tpath\tsha256(ftexToDdsBuffer)\tformat id\twidth\theight\tmips" per entry. Hashes only.
import hashlib, struct, sys
sys.path.insert(0, sys.argv[1])
from pes_file_tools import cpk, ftex
lines = []
for spec in sys.argv[4:]:
    stem, path = spec.split(':', 1)
    r = cpk.CpkReader(); r.open("%s/%s.cpk" % (sys.argv[2], stem))
    f = next(f for f in r.files if f.name == path)
    b = bytes(r.readFile(f))
    dds = bytes(ftex.ftexToDdsBuffer(b))
    fmt, w, h, _d, mips = struct.unpack('<HHHHB', b[8:17])
    lines.append("%s\t%s\t%s\t%d\t%d\t%d\t%d" % (stem, path, hashlib.sha256(dds).hexdigest(), fmt, w, h, mips))
    print(lines[-1][:150], len(b), "->", len(dds))
open(sys.argv[3], 'w').write('\n'.join(lines) + '\n')
