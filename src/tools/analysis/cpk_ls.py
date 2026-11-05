# usage: python3 -I cpk_ls.py <pes_file_tools_lib_dir> <archive.cpk> <substring>
import sys
sys.path.insert(0, sys.argv[1])
from pes_file_tools import cpk
r = cpk.CpkReader(); r.open(sys.argv[2])
for f in r.files:
    if sys.argv[3] in f.name: print(f.name, f.size)
