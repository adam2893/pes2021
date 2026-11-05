# Loan-end hypothesis: compare file rows of run-22 returners with run-21 returners and stayers.
import struct, zlib
P=zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__Player.bin','rb').read()[16:])
A=zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__PlayerAssignment.bin','rb').read()[16:])
own={struct.unpack_from('<I',P,i*312+8)[0]: struct.unpack_from('<I',P,i*312+4)[0] for i in range(len(P)//312)}
rows={}
for i in range(len(A)//16):
    q=struct.unpack_from('<IIII',A,i*16); rows.setdefault(q[1],[]).append(q)
def mem(fn):
    E=open(fn,'rb').read(); m={}
    for ti in range(659):
        t=0xadf4bc+ti*0x690; h=struct.unpack_from('<I',E,t)[0]; n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
        m[h>>14]={struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32 for i in range(n)}
    return m
m21,m22=mem('probes/edit21.bin'),mem('probes/edit22.bin')
def classify(m):
    ret,stay=[],[]
    for p,o in own.items():
        if not o or o not in m: continue
        fr=[q[2] for q in rows.get(p,[]) if q[2]!=o and q[2] in m]
        if not fr: continue
        (ret if p in m[o] else stay).append(p)
    return ret,stay
r21,s21=classify(m21); r22,s22=classify(m22)
print('21 ret',len(r21),'stay',len(s21),' 22 ret',len(r22),'stay',len(s22))
for p in r22: print('R22',p,own[p],[hex(x) for x in rows[p][0]])
for p in r21[:6]: print('R21',p,own[p],[hex(x) for x in rows[p][0]])
for p in s21[:6]: print('S21',p,own[p],[hex(x) for x in rows[p][0]])
print('--- threshold search (value <= T returns), Player.bin and assignment row')
recs={struct.unpack_from('<I',P,i*312+8)[0]: int.from_bytes(P[i*312:(i+1)*312],'little') for i in range(len(P)//312)}
arow={p: int.from_bytes(struct.pack('<IIII',*rows[p][0]),'little') for p in rows}
for src,R,nbits in (('player',recs,312*8),('assign',arow,128)):
    for w in range(3,17):
        m=(1<<w)-1
        for b in range(0,nbits-w+1):
            a=[(R[p]>>b)&m for p in r21]; s=[(R[p]>>b)&m for p in s21]
            for lo,hi,d in ((max(a),min(s),'ret<=') ,(max(s),min(a),'stay<=')):
                if lo<hi:
                    a2=[(R[p]>>b)&m for p in r22]; s2=[(R[p]>>b)&m for p in s22]
                    print(src,'bit',b,'w',w,d,'21:',lo,hi,'22 ret',sorted(set(a2))[:8],'22 stay range',min(s2),max(s2))
