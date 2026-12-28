#!/usr/bin/env python3
"""Which functions of a player's update matter for the match state: the original runs a match image offline with one function switched off (it returns at once) and
the recorded
areas are compared with the untouched run. "SAME" holds for these frames only.
usage: switch_off.py <exe> <image> <ucrtbase.img> <frames> <va>[=<return value>][+<va>...]..."""
import os,struct,sys,time,collections
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','oracle')); from match_frames import MatchFrames,PLAYERS
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import *
if len(sys.argv)<6: sys.exit(__doc__)
m=MatchFrames(*sys.argv[1:4]); N=int(sys.argv[4])
P=[m.pointer(PLAYERS+8*i) for i in range(22)]; ball=m.pointer(m.objects()['ballcontrol']+32)
def areas():
    r={}
    for i,p in enumerate(P):
        a=m.pointer(p+2008)
        for n,b,s in (('position',p+1572,12),('velocity',p+1596,12),('look',p+1728,12),('body',p+1560,860),('random',p+41832,24),('kickrandom',a+13008,24),('action',a+9300,44),('kicktype',a+10060,36),('kick',a+11200,80),
                      ('root',a+8,56),('clips',a+840,224),('clip',a+2784,4),('motion',a+15128,120),('move',a+10096,104)): r[n,i]=m.read(b,s)
        r['body',i]=r['body',i][:168]+r['body',i][180:]   # without the look target
    r['ball',-1]=m.read(ball+100,480); return r
def run(cuts):
    hits=collections.Counter(); hs=[]
    def skip(uc,address,size,value):
        sp=uc.reg_read(UC_X86_REG_RSP); hits[address]+=1
        if value is not None: uc.reg_write(UC_X86_REG_RAX,value)
        uc.reg_write(UC_X86_REG_RSP,sp+8); uc.reg_write(UC_X86_REG_RIP,struct.unpack('<Q',bytes(uc.mem_read(sp,8)))[0])
    m.rewind()
    for a,v in cuts: hs.append(m.mu.hook_add(UC_HOOK_CODE,skip,v,begin=a,end=a))
    out=[]; stop='returned'
    for f in range(N):
        stop=m.frame()
        if stop!='returned': break
        out.append(areas())
    for h in hs: m.mu.hook_del(h)
    return out,hits,stop
t=time.time(); base,_,s=run([]); print('untouched',len(base),s,'%.0fs'%(time.time()-t),flush=True)
for c in sys.argv[5:]:
    cuts=[(int(x.split('=')[0],16),int(x.split('=')[1]) if '=' in x else None) for x in c.split('+')]
    out,hits,s=run(cuts); first={}
    for f,(x,y) in enumerate(zip(base,out),1):
        for k in x:
            if x[k]!=y[k]: first.setdefault(k[0],(f,k[1]))
    print(c,'calls',sum(hits.values()),s if s!='returned' else '','SAME' if not first else 'first differences '+' '.join('%s:f%d/p%d'%(k,*v) for k,v in sorted(first.items(),key=lambda x:x[1])),'%.0fs'%(time.time()-t),flush=True)
