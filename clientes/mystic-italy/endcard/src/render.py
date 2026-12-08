import numpy as np, math, sys, os, subprocess
from PIL import Image, ImageFilter
SRC=Image.open('logo.webp').convert('RGBA'); A=np.asarray(SRC)
lab=np.load('lab.npy')
W,H=1080,1920; FPS=30; DUR=6.0; N=int(FPS*DUR)
S=880/1590.0                      # base scale
CX0,CY0=868.5,453.0               # logo centre (source px)
CREAM=np.array([247,237,217]); GOLD=np.array([233,201,139])
preview = len(sys.argv)>1 and sys.argv[1]=='preview'

def ease_out_expo(t): return 1 if t>=1 else 1-2**(-10*t)
def ease_out_cubic(t): return 1-(1-t)**3
def ease_io(t): return t*t*(3-2*t)
def ease_back(t,s=1.4): t-=1; return t*t*((s+1)*t+s)+1
def prog(t,t0,d): return min(max((t-t0)/d,0),1)

# ---- build elements ----
ids=np.unique(lab); ids=ids[ids>0]
info={}
for i in ids:
    ys,xs=np.where(lab==i)
    if len(xs)<30: continue
    info[i]=(xs.min(),ys.min(),xs.max(),ys.max())
def sprite(idset):
    x0=min(info[i][0] for i in idset)-2; y0=min(info[i][1] for i in idset)-2
    x1=max(info[i][2] for i in idset)+3; y1=max(info[i][3] for i in idset)+3
    sub=A[y0:y1,x0:x1].copy(); keep=np.isin(lab[y0:y1,x0:x1],list(idset))
    # keep antialias fringe: dilate 1px
    k=keep.copy(); k[1:]|=keep[:-1]; k[:-1]|=keep[1:]; k[:,1:]|=keep[:,:-1]; k[:,:-1]|=keep[:,1:]
    sub[...,3]=np.where(k,sub[...,3],0); sub[...,:3]=CREAM
    im=Image.fromarray(sub)
    w,h=im.size; sm=im.resize((max(1,round(w*S)),max(1,round(h*S))),Image.LANCZOS)
    return dict(img=sm,x0=x0,y0=y0,w=w,h=h)
els=[]
letters=[[7],[11,12],[8],[3],[9],[10]]
for k,g in enumerate(letters):
    e=sprite(g); e.update(kind='letter',t0=0.45+0.085*k); els.append(e)
for k,g in enumerate([[1],[2]]):
    e=sprite(g); e.update(kind='dot',t0=1.40+0.12*k); els.append(e)
e=sprite([6,18]); e.update(kind='pill',t0=1.75); els.append(e)
tag=[i for i in info if info[i][1]>=530]
for i in tag:
    e=sprite([i]); cx=(info[i][0]+info[i][2])/2
    e.update(kind='tag',t0=2.35+(cx-362)/(1380-362)*0.75); els.append(e)
BASE_Y=482  # baseline clip (source px)

# ---- background ----
yy,xx=np.mgrid[0:H,0:W].astype(np.float32)
r=np.sqrt(((xx-W/2)/W)**2+((yy-H/2)/(H*0.62))**2)
bg_base=np.stack([np.full((H,W),c,np.float32) for c in (10,8,7)],-1)
glow=np.clip(1-r/0.75,0,1)**2
glowcol=np.array([44,34,24],np.float32)
vign=np.clip(1-0.55*np.clip(r-0.35,0,1)**1.4,0,1)[...,None]
rng=np.random.default_rng(7)

def place(e,G,dx,dy,op,blur,clip_y=None,wipe=None):
    """return (layer RGBA image, ox, oy) placed on canvas"""
    gx=540+(e['x0']-CX0)*S*G+dx; gy=960+(e['y0']-CY0)*S*G+dy
    im=e['img']; g=G
    ox,oy=math.floor(gx),math.floor(gy); fx,fy=gx-ox,gy-oy
    pad=int(blur*3)+3
    ow,oh=int(im.width*g)+2*pad+2,int(im.height*g)+2*pad+2
    inv=(1/g,0,-(fx+pad)/g,0,1/g,-(fy+pad)/g)
    L=im.transform((ow,oh),Image.AFFINE,inv,resample=Image.BICUBIC)
    a=np.asarray(L).copy()
    if blur>0.25:
        L=Image.fromarray(a).filter(ImageFilter.GaussianBlur(float(blur))); a=np.asarray(L).copy()
    al=a[...,3].astype(np.float32)*op
    if clip_y is not None:
        cy=clip_y-(oy-pad)
        rows=np.arange(oh)[:,None]
        al*=np.clip(cy-rows,0,1)
    if wipe is not None:
        wx,soft=wipe; cols=np.arange(ow)[None,:]+(ox-pad)
        al*=np.clip((wx-cols)/soft,0,1)
    a[...,3]=np.clip(al,0,255).astype(np.uint8)
    return Image.fromarray(a),ox-pad,oy-pad

def frame(fi):
    t=fi/FPS
    G=1.0+0.035*ease_out_cubic(min(t/DUR,1))
    layer=Image.new('RGBA',(W,H),(0,0,0,0))
    def to_canvas(x,y): return 540+(x-CX0)*S*G, 960+(y-CY0)*S*G
    clipY=to_canvas(0,BASE_Y)[1]
    for e in els:
        k=e['kind']
        if k=='letter':
            p=prog(t,e['t0'],1.0); 
            if p<=0: continue
            q=ease_out_expo(p); hgt=e['h']*S*G
            L=place(e,G,0,(1-q)*hgt*1.05,min(1,p*2.5),(1-q)*3,clip_y=clipY)
        elif k=='dot':
            p=prog(t,e['t0'],0.75)
            if p<=0: continue
            q=ease_back(p,1.6)
            L=place(e,G,0,-(1-q)*150,min(1,p*3),(1-min(1,p*1.4))*2.5)
        elif k=='pill':
            p=prog(t,e['t0'],1.0)
            if p<=0: continue
            q=ease_out_expo(p)
            x0,_=to_canvas(e['x0'],0); x1,_=to_canvas(e['x0']+e['w'],0)
            L=place(e,G,-(1-q)*40,0,1,0,wipe=(x0+(x1-x0+60)*q,60))
        else:
            p=prog(t,e['t0'],0.8)
            if p<=0: continue
            q=ease_out_cubic(p)
            L=place(e,G,0,(1-q)*22,q,(1-q)*4)
        tmp=Image.new('RGBA',(W,H),(0,0,0,0)); tmp.paste(L[0],(int(L[1]),int(L[2])))
        layer.alpha_composite(tmp)
    la=np.asarray(layer).astype(np.float32)
    rgb=la[...,:3]; al=la[...,3:]/255
    # hairline horizon
    hp_in=prog(t,0.05,0.8); hp_out=prog(t,1.25,0.6)
    hl=np.zeros((H,W),np.float32)
    if hp_in>0 and hp_out<1:
        half=ease_out_expo(hp_in)*(880/2+20)*G
        yb=int(round(clipY))+6
        xsx=np.arange(W)
        prof=np.clip((half-np.abs(xsx-540))/40,0,1)*(1-ease_io(hp_out))
        hl[yb,:]=prof*0.9; hl[yb+1,:]=prof*0.35; hl[yb-1,:]=prof*0.2
    # shimmer
    sp=prog(t,3.45,1.1)
    if 0<sp<1:
        pos=-400+(W+800)*ease_io(sp)
        d=(xx*0.8+yy*0.6-960*0.6)-pos
        band=np.exp(-(d/55)**2)*0.75
        rgb=rgb+(255-rgb)*band[...,None]
    # glints at dot landing
    glint=np.zeros((H,W),np.float32)
    for e in els:
        if e['kind']!='dot': continue
        gp=prog(t,e['t0']+0.42,0.7)
        if 0<gp<1:
            cxs,cys=to_canvas(e['x0']+e['w']/2,e['y0']+e['h']/2)
            rr=np.sqrt((xx-cxs)**2+(yy-cys)**2)
            amp=math.sin(math.pi*gp)
            glint+=amp*(np.exp(-(rr/(40))**2)*0.55)
            # 4-point star rays
            ray=(np.exp(-((yy-cys)/1.2)**2)*np.exp(-(np.abs(xx-cxs)/(70*amp+1))))+(np.exp(-((xx-cxs)/1.2)**2)*np.exp(-(np.abs(yy-cys)/(70*amp+1))))
            glint+=amp*ray*0.9
    glint=np.clip(glint,0,1)
    return rgb,al,hl,glint,t

def compose_bg(t):
    breathe=0.85+0.15*math.sin(t*1.1)
    fade=ease_io(prog(t,0,0.6))
    bg=bg_base+glow[...,None]*glowcol*breathe*(0.4+0.6*fade)
    return bg*vign

outdir=sys.argv[2] if len(sys.argv)>2 else 'out'
os.makedirs(outdir,exist_ok=True)
frames=[int(x) for x in sys.argv[3].split(',')] if preview else range(N)
for fi in frames:
    rgb,al,hl,glint,t=frame(fi)
    bg=compose_bg(t)
    out=bg*(1-al)+rgb*al
    out=out+(CREAM-out)*hl[...,None]
    out=out+(GOLD*1.08-out)*glint[...,None]*0.9
    out=out+rng.normal(0,3.2,(H,W,1)).astype(np.float32)
    Image.fromarray(np.clip(out,0,255).astype(np.uint8)).save(f'{outdir}/f{fi:04d}.png' if not preview else f'{outdir}/p{fi:04d}.png')
    if not preview:
        # alpha version: logo + hairline + glint over transparency
        a2=np.clip(np.maximum(np.maximum(al[...,0],hl),glint),0,1)
        c2=rgb*al+CREAM*hl[...,None]*(1-al)+GOLD*glint[...,None]
        c2=np.where(a2[...,None]>0,c2/np.maximum(a2[...,None],1e-4),0)
        rgba=np.concatenate([np.clip(c2,0,255),a2[...,None]*255],-1).astype(np.uint8)
        Image.fromarray(rgba,'RGBA').save(f'{outdir}/a{fi:04d}.png')
    print(fi,end=' ',flush=True)
