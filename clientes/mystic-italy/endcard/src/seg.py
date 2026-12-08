from PIL import Image; import numpy as np
from collections import deque
a=np.asarray(Image.open('logo.webp').convert('RGBA'))[...,3]
m=a>8; H,W=m.shape
lab=np.zeros((H,W),np.int32); n=0; comps=[]
for y in range(H):
  for x in np.where(m[y]&(lab[y]==0))[0]:
    if lab[y,x]: continue
    n+=1; q=deque([(y,x)]); lab[y,x]=n; ys=[];xs=[]
    while q:
      cy,cx=q.popleft(); ys.append(cy); xs.append(cx)
      for dy,dx in ((1,0),(-1,0),(0,1),(0,-1),(1,1),(1,-1),(-1,1),(-1,-1)):
        ny,nx=cy+dy,cx+dx
        if 0<=ny<H and 0<=nx<W and m[ny,nx] and not lab[ny,nx]:
          lab[ny,nx]=n; q.append((ny,nx))
    comps.append((n,min(xs),min(ys),max(xs),max(ys),len(xs)))
np.save('lab.npy',lab)
for c in comps:
  if c[5]>30: print(c)
