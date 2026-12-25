#!/usr/bin/env python3
"""A steered player offline: messages of a controller for given frames, one line per case with his action, clip and speed and the distance of the ball.
usage: steer.py <exe> <image> <ucrtbase.img> <frames> <case>...
    case   none, or <first>-<last>:<type, hex>:<bytes of the message from byte 4, hex>, several joined by +
           movement: word = degrees | strength (0 to 127) << 9, for example 46:f5fe0000 dribbles towards 245 degrees
Environment: PLAYER (5), EVERY (6 frames per line). Always run "none" too: the computer moves a steered player who gets no message."""
import os,struct,sys,time,math
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','oracle')); from match_frames import MatchFrames,PLAYERS
if len(sys.argv)<6: sys.exit(__doc__)
m=MatchFrames(*sys.argv[1:4])
at=[m.pointer(PLAYERS+8*i) for i in range(22)]; ball=m.pointer(m.objects()['ballcontrol']+32)+100; every=int(os.environ.get('EVERY',6)); p=int(os.environ.get('PLAYER',5))
P=lambda: struct.unpack('<3f',m.read(at[p]+1572,12)); C=lambda: struct.unpack('<H',m.read(m.pointer(at[p]+2008)+2784,2))[0]
for case in sys.argv[5:]:
    m.rewind(); parts=[]; line=[]; o=P(); was=None
    for q in case.split('+') if case!='none' else ():
        w=q.split(':'); a,b=map(int,w[0].split('-')); parts.append((a,b,bytes([int(w[1],16),0,0,0])+bytes.fromhex(w[2])))
    for f in range(1,int(sys.argv[4])+1):
        for a,b,t in parts:
            if a<=f<=b: m.messages[0]=t
        s=m.frame()
        if s!='returned': line.append(s); break
        k=(m.action(p).kind,C())
        if k!=was: line.append('f%d:a%d/clip%d'%(f,*k)); was=k
        if f%every==0:
            x=P(); b=struct.unpack('<3f',m.read(ball,12)); line.append('f%d %.0fkm/h@%.0f ball %.1fm'%(f,math.hypot(x[0]-o[0],x[2]-o[2])/every*54*3.6,math.degrees(math.atan2(x[0]-o[0],x[2]-o[2])),math.hypot(b[0]-x[0],b[2]-x[2]))); o=x
    print(case,'|',' '.join(line),flush=True)
