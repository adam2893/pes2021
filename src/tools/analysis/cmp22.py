import struct
# Compare every keyed team's squad (player-id sets) between two ML dumps.
E1=open('probes/edit21.bin','rb').read(); E2=open('probes/edit22.bin','rb').read()
keys=[int(l.split()[1],16) for l in open('../tests/behaviour/competition/team_keys_2026-11-05.txt') if l.startswith('KEY')]
def sq(E,h):
    t=0xadf4bc+(h&0x3fff)*0x690
    n=struct.unpack_from('<H',E,t+0x426)[0]&0x7f
    return {struct.unpack_from('<Q',E,t+0x14c+8*i)[0]>>32 for i in range(n)}
same=0;d=[]
for h in keys:
    a,b=sq(E1,h),sq(E2,h)
    if a==b: same+=1
    else: d.append((h,len(a),len(b),sorted(a-b),sorted(b-a)))
print('same',same,'diff',len(d))
for x in d[:20]: print(hex(x[0]),x[1],x[2],'only21',x[3][:8],'only22',x[4][:8])
