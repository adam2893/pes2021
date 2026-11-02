# usage: python3 -I -B one.py <pes_file_tools_lib_dir> <data_dir> <archive_stem> <entry_path>   -> "stem\tpath\tsha256"
import hashlib, sys
sys.path.insert(0, sys.argv[1])
from pes_file_tools import cpk
r = cpk.CpkReader(); r.open("%s/%s.cpk" % (sys.argv[2], sys.argv[3]))
f = next(f for f in r.files if f.name == sys.argv[4])
b = bytes(r.readFile(f))
assert len(b) == f.size, (len(b), f.size)
print("%s\t%s\t%s" % (sys.argv[3], f.name, hashlib.sha256(b).hexdigest()))
sys.stderr.write(b[:120].decode("utf-8", "replace") + "\n")
