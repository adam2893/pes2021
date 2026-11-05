# Histogram Player.bin bytes 12..19 for run-21 returners vs stayers and run-22 returners.
exec(open('scratch/loandate22.py').read().split("for p in r22:")[0])
from collections import Counter
off={struct.unpack_from('<I',P,i*312+8)[0]: i*312 for i in range(len(P)//312)}
for o in range(12,20):
    for nm,g in (('R21',r21),('S21',s21),('R22',r22)):
        c=Counter(P[off[p]+o] for p in g)
        print(o,nm,c.most_common(8))
