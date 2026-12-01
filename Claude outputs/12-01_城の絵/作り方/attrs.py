import numpy as np
from PIL import Image
S=2048
m=np.load('mesh.npz'); V=m['V'];N=m['N'];F=m['F']
r=np.load('raster.npz'); tid=r['tid']; b1=r['b1']; b2=r['b2']
cov=tid>=0
t=tid[cov]; l1=b1[cov]; l2=b2[cov]; l0=1-l1-l2
P=V[F[t,0,0]]*l0[:,None]+V[F[t,1,0]]*l1[:,None]+V[F[t,2,0]]*l2[:,None]
Nn=N[F[t,0,2]]*l0[:,None]+N[F[t,1,2]]*l1[:,None]+N[F[t,2,2]]*l2[:,None]
Nn/=np.linalg.norm(Nn,axis=1,keepdims=True)+1e-9
A=V[F[t,0,0]];B=V[F[t,1,0]];C=V[F[t,2,0]]
Fn=np.cross(B-A,C-A);Fn/=np.linalg.norm(Fn,axis=1,keepdims=True)+1e-12
np.savez('attrs.npz',cov=cov,P=P.astype(np.float32),N=Nn.astype(np.float32),Fn=Fn.astype(np.float32))
import os
org=np.asarray(Image.open(os.environ['HOME']+'/mnt/3Dゲーム作成1/assets/model/siro/texture_chateau_plus_claire_uv_conserve.png').convert('RGB'),np.float32)/255
oc=org[cov]
np.save('orgcov.npy',oc.astype(np.float32))
y=P[:,1]
for lo in np.arange(-4,7.5,1.0):
    s=(y>=lo)&(y<lo+1)
    if s.sum()==0: continue
    print('y %5.1f n=%7d col=%s up=%.2f'%(lo,s.sum(),np.round(oc[s].mean(0)*255).astype(int),Nn[s,1].mean()))
