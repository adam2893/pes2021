# The same pictures of two systems side by side (pics.bat makes them): python3 -I picdiff.py <folder> <other folder> <folder for the sheets>
import struct,sys,os
import numpy as np
from PIL import Image
for n in ['menu','demoa','demob','demob-goal','demob-st016','plain']:
    a=np.asarray(Image.open(f'{sys.argv[1]}/{n}.bmp').convert('RGB')).astype(int); b=np.asarray(Image.open(f'{sys.argv[2]}/{n}.bmp').convert('RGB')).astype(int)
    if a.shape!=b.shape: print(n,a.shape,b.shape); continue
    d=abs(a-b).max(2); print(f'{n:12} {a.shape} mean {abs(a-b).mean():.3f}  equal {(d==0).mean():.3f}  over 8: {(d>8).mean():.4f}  over 40: {(d>40).mean():.4f}')
    w=np.concatenate([a,b,np.clip(np.repeat(d[:,:,None],3,2)*4,0,255)],1).astype(np.uint8); Image.fromarray(w).resize((1800,int(1800*w.shape[0]/w.shape[1]))).save(f'{sys.argv[3]}/{n}.png')
