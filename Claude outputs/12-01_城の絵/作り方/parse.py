import numpy as np, sys
src=sys.argv[1]
V=[];T=[];N=[];F=[]
for line in open(src):
    if line.startswith('v '): V.append(line.split()[1:4])
    elif line.startswith('vt '): T.append(line.split()[1:3])
    elif line.startswith('vn '): N.append(line.split()[1:4])
    elif line.startswith('f '):
        p=line.split()[1:]
        idx=[q.split('/') for q in p]
        for k in range(1,len(idx)-1):
            F.append([idx[0],idx[k],idx[k+1]])
V=np.array(V,np.float32);T=np.array(T,np.float32);N=np.array(N,np.float32)
F=np.array(F,np.int64)-1  # (nf,3,3) v/vt/vn
np.savez('mesh.npz',V=V,T=T,N=N,F=F)
print(V.shape,T.shape,N.shape,F.shape)
print('bbox',V.min(0),V.max(0))
P=V[F[:,:,0]]
area3=0.5*np.linalg.norm(np.cross(P[:,1]-P[:,0],P[:,2]-P[:,0]),axis=1)
UV=T[F[:,:,1]]
e1=UV[:,1]-UV[:,0];e2=UV[:,2]-UV[:,0]
areauv=0.5*np.abs(e1[:,0]*e2[:,1]-e1[:,1]*e2[:,0])
print('area3 total',area3.sum(),'uv total',areauv.sum())
print('texels per unit (median)',np.median(np.sqrt(areauv*2048*2048/np.maximum(area3,1e-12))))
