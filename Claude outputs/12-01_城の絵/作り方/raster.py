import numpy as np, time
S=2048
m=np.load('mesh.npz'); T=m['T']; F=m['F']
UV=T[F[:,:,1]].astype(np.float64)
X=UV[:,:,0]*S-0.5; Y=(1-UV[:,:,1])*S-0.5
tid=np.full((S,S),-1,np.int32); b1=np.zeros((S,S),np.float32); b2=np.zeros((S,S),np.float32)
t0=time.time()
x0s=np.clip(np.floor(X.min(1)).astype(int),0,S-1); x1s=np.clip(np.ceil(X.max(1)).astype(int),0,S-1)
y0s=np.clip(np.floor(Y.min(1)).astype(int),0,S-1); y1s=np.clip(np.ceil(Y.max(1)).astype(int),0,S-1)
for i in range(len(F)):
    xa,xb,xc=X[i]; ya,yb,yc=Y[i]
    d=(yb-yc)*(xa-xc)+(xc-xb)*(ya-yc)
    if abs(d)<1e-12: continue
    gx,gy=np.meshgrid(np.arange(x0s[i],x1s[i]+1),np.arange(y0s[i],y1s[i]+1))
    l0=((yb-yc)*(gx-xc)+(xc-xb)*(gy-yc))/d
    l1=((yc-ya)*(gx-xc)+(xa-xc)*(gy-yc))/d
    l2=1-l0-l1
    e=-1e-3
    ins=(l0>=e)&(l1>=e)&(l2>=e)
    if not ins.any(): continue
    yy=gy[ins]; xx=gx[ins]
    tid[yy,xx]=i; b1[yy,xx]=l1[ins]; b2[yy,xx]=l2[ins]
print('raster',time.time()-t0,'covered',(tid>=0).mean())
np.savez('raster.npz',tid=tid,b1=b1,b2=b2)
