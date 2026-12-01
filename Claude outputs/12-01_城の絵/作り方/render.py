import numpy as np, sys
from PIL import Image
m=np.load('mesh.npz'); V=m['V'].astype(np.float64);T=m['T'];N=m['N'];F=m['F']
texs=[np.asarray(Image.open(p).convert('RGB'),np.float32)/255 for p in sys.argv[2:]]
W,H=960,540
import os
ev=[float(v) for v in os.environ.get('CAM','2.9,1.6,13,0.5,2.2,0').split(',')]
eye=np.array(ev[:3]); tgt=np.array(ev[3:])
fwd=tgt-eye;fwd/=np.linalg.norm(fwd);right=np.cross([0,1,0],fwd);right/=np.linalg.norm(right);upv=np.cross(fwd,right)
rel=V-eye; cx=rel@right; cy=rel@upv; cz=rel@fwd
f=1/np.tan(np.radians(55)/2)*H/2
sx=W/2-cx/cz*f; sy=H/2-cy/cz*f   # model is right-handed: mirror x so it matches LH game view
L=np.array([-0.5,0.65,0.55]);L/=np.linalg.norm(L)
zb=np.full((H,W),1e9);tid=np.full((H,W),-1,np.int64);B1=np.zeros((H,W));B2=np.zeros((H,W))
X=sx[F[:,:,0]];Y=sy[F[:,:,0]];Z=cz[F[:,:,0]]
for i in range(len(F)):
    if (Z[i]<0.1).any(): continue
    xa,xb,xc=X[i];ya,yb,yc=Y[i]
    x0=max(int(np.floor(min(X[i]))),0);x1=min(int(np.ceil(max(X[i]))),W-1)
    y0=max(int(np.floor(min(Y[i]))),0);y1=min(int(np.ceil(max(Y[i]))),H-1)
    if x0>x1 or y0>y1: continue
    d=(yb-yc)*(xa-xc)+(xc-xb)*(ya-yc)
    if abs(d)<1e-9: continue
    gx,gy=np.meshgrid(np.arange(x0,x1+1),np.arange(y0,y1+1))
    l0=((yb-yc)*(gx-xc)+(xc-xb)*(gy-yc))/d;l1=((yc-ya)*(gx-xc)+(xa-xc)*(gy-yc))/d;l2=1-l0-l1
    ins=(l0>=0)&(l1>=0)&(l2>=0)
    if not ins.any(): continue
    zz=l0*Z[i,0]+l1*Z[i,1]+l2*Z[i,2]
    gy_=gy[ins];gx_=gx[ins];z_=zz[ins]
    ok=z_<zb[gy_,gx_]
    gy_=gy_[ok];gx_=gx_[ok]
    zb[gy_,gx_]=z_[ok];tid[gy_,gx_]=i;B1[gy_,gx_]=l1[ins][ok];B2[gy_,gx_]=l2[ins][ok]
c=tid>=0;t=tid[c];l1=B1[c];l2=B2[c];l0=1-l1-l2
uv=T[F[t,0,1]]*l0[:,None]+T[F[t,1,1]]*l1[:,None]+T[F[t,2,1]]*l2[:,None]
n=N[F[t,0,2]]*l0[:,None]+N[F[t,1,2]]*l1[:,None]+N[F[t,2,2]]*l2[:,None];n/=np.linalg.norm(n,axis=1,keepdims=True)
sh=0.38+0.85*np.clip(n@L,0,1)
outs=[]
for tex in texs:
    S=tex.shape[0]
    px=np.clip((uv[:,0]*S).astype(int),0,S-1);py=np.clip(((1-uv[:,1])*S).astype(int),0,S-1)
    img=np.zeros((H,W,3));img[:]=[0.55,0.68,0.9]
    img[c]=np.clip(tex[py,px]*sh[:,None],0,1)
    outs.append(img)
img=np.concatenate(outs,0)
Image.fromarray((img*255).astype(np.uint8)).save(sys.argv[1],quality=88)
