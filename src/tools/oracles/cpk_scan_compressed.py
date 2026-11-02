# usage: python3 -I -B scan.py <pes_file_tools_lib_dir> <archive.cpk>...   TOC only; prints compressed counts
import os, sys
sys.path.insert(0, sys.argv[1])
from pes_file_tools import cpk
for p in sys.argv[2:]:
    r = cpk.CpkReader(); r.open(p)
    comp = [f for f in r.files if f.compressedSize != f.size]
    small = sorted(comp, key=lambda f: f.compressedSize)[:2]
    print("%-22s entries %6d compressed %6d  smallest %s" % (os.path.basename(p), len(r.files), len(comp),
          [(f.name, f.compressedSize, f.size) for f in small]), flush=True)
