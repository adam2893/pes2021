# usage: python3 -I oracle.py <pes_file_tools_lib_dir> <archive.cpk> <out.txt>
import sys, hashlib
sys.path.insert(0, sys.argv[1])
from pes_file_tools import cpk
r = cpk.CpkReader(); r.open(sys.argv[2])
t = cpk.UtfTable(); hdr = cpk.UtfTable()
hdr.read(r.stream, 0, 'CPK ')
t.read(r.stream, hdr.rows[0]['TocOffset'], 'TOC ')
rows = []
for i, f in enumerate(r.files):
    id_ = t.rows[i].get('ID')
    line = "%s\t%d\t%d\t%d\t%s\n" % (f.name, f.offset, f.compressedSize, f.size, '-' if id_ is None else id_)
    rows.append((line, f))
rows.sort(key=lambda x: x[0].encode('utf-8'))
out = ["entries %d" % len(rows), "listing " + hashlib.sha256(''.join(l for l, _ in rows).encode('utf-8')).hexdigest()]
for _, f in rows:
    out.append(hashlib.sha256(bytes(r.readFile(f))).hexdigest())
open(sys.argv[3], 'w').write('\n'.join(out) + '\n')
