# usage: python3 -I cpk_get.py <pes_file_tools_lib_dir> <archive.cpk> <name> <out>
import sys
sys.path.insert(0, sys.argv[1])
from pes_file_tools import cpk
r = cpk.CpkReader(); r.open(sys.argv[2])
f = next(f for f in r.files if f.name == sys.argv[3])
open(sys.argv[4], 'wb').write(bytes(r.readFile(f)))
