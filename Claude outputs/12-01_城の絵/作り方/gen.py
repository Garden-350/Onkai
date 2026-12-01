import numpy as np, os, sys
from PIL import Image
S=2048
a=np.load('attrs.npz'); cov=a['cov']; P=a['P'].astype(np.float64); N=a['N'].astype(np.float64)
oc=np.load('orgcov.npy').astype(np.float64)
x,y,z=P[:,0],P[:,1],P[:,2]
def h3(ix,iy,iz,seed=0):
    h=(ix*73856093)^(iy*19349663)^(iz*83492791)^(seed*2654435761)
    h=h.astype(np.int64)&0xffffffff
    h=((h^(h>>13))*1274126177)&0xffffffff
    h=(h^(h>>16))
    return (h&0xffff)/65535.0
def vnoise(p,seed=0):
    f=np.floor(p); i=f.astype(np.int64); t=p-f; t=t*t*(3-2*t)
    r=0
    for dx in (0,1):
        for dy in (0,1):
            for dz in (0,1):
                w=(t[:,0] if dx else 1-t[:,0])*(t[:,1] if dy else 1-t[:,1])*(t[:,2] if dz else 1-t[:,2])
                r=r+w*h3(i[:,0]+dx,i[:,1]+dy,i[:,2]+dz,seed)
    return r
def fbm(p,oct=4,seed=0):
    s=0;a=0.5;tot=0
    for o in range(oct):
        s=s+a*vnoise(p*(2**o),seed+o); tot+=a; a*=0.5
    return s/tot
def ss(e0,e1,v):
    t=np.clip((v-e0)/(e1-e0),0,1); return t*t*(3-2*t)
def h2(a,b,seed): return h3(a.astype(np.int64),b.astype(np.int64),np.zeros_like(a,dtype=np.int64),seed)

# ---- 元の絵：色み（岩・草か、石の壁か）と陰影 ----
def blur_img(vals,rad):
    img=np.zeros((S,S,vals.shape[1]));w=np.zeros((S,S))
    img[cov]=vals;w[cov]=1
    def box(m):
        c=np.cumsum(np.cumsum(np.pad(m,((1,0),(1,0))+((0,0),)*(m.ndim-2)),0),1)
        yy=np.arange(S);y0=np.clip(yy-rad,0,S);y1=np.clip(yy+rad+1,0,S)
        return c[y1][:,y1]-c[y0][:,y1]-c[y1][:,y0]+c[y0][:,y0]
    bi=box(img);bw=box(w)
    return (bi/np.maximum(bw,1e-6)[...,None])[cov]
lum=oc.mean(1)+0.004
chroma=(oc.max(1)-oc.min(1))/lum
blr=blur_img(np.stack([chroma,lum],1),10)
chb=blr[:,0]; lumb=blr[:,1]
det=np.clip(lum/np.maximum(lumb,0.01),0.35,1.7)**0.55

ax=np.abs(N)
up=N[:,1]
# ---- 石積み ----
jit=(fbm(P*6,2,11)-0.5)*0.03
wallS=np.where(ax[:,0]>ax[:,2],z,x)
top=ax[:,1]>0.72
U=np.where(top,x,wallS); W2=np.where(top,z,y)+jit
bh=np.where(top,0.24,0.11); bw=np.where(top,0.26,0.23)
row=np.floor(W2/bh)
off=h2(row,np.where(top,1,0)+np.zeros_like(row),5)*bw
col=np.floor((U+off)/bw)
fx=(U+off)/bw-col; fy=W2/bh-row
d=np.minimum(np.minimum(fx,1-fx)*bw,np.minimum(fy,1-fy)*bh)
mortar=1-ss(0.009,0.021,d)
r1=h2(row*3+7,col,1); r2=h2(row,col*5+3,2); r3=h2(row+11,col+13,3)
warm=np.array([0.66,0.59,0.47]); cool=np.array([0.56,0.55,0.52])
blk=warm[None]*(1-r2[:,None])+cool[None]*r2[:,None]
blk*= (0.80+0.36*r1)[:,None]
blk*= np.where(r3<0.08,0.72,1.0)[:,None]
grain=0.88+0.24*fbm(P*28,3,21)
speck=0.94+0.12*vnoise(P*110,31)
bevel=0.72+0.28*ss(0.0,0.05,d)
stone=blk*(grain*speck*bevel)[:,None]
mcol=np.array([0.33,0.31,0.27])*(0.85+0.3*fbm(P*40,2,41))[:,None]
mason=stone*(1-mortar[:,None])+mcol*mortar[:,None]
# 雨の筋（壁だけ）
other=np.where(ax[:,0]>ax[:,2],x,z)
streak=fbm(np.stack([wallS*14,y*1.1,other*14],1),3,51)
mason*= (1-0.32*ss(0.52,0.78,streak)*(1-top))[:,None]
# ---- 岩・土・草（城の下の山） ----
rbase=np.array([0.50,0.46,0.39])*(0.7+0.55*fbm(P*3,4,61))[:,None]
rid=1-np.abs(2*fbm(P*9,3,71)-1)
crack=ss(0.91,0.985,rid)
rock=rbase*(0.9+0.2*fbm(P*30,3,81))[:,None]*(1-0.4*crack)[:,None]
grass=np.array([0.27,0.34,0.15])*(0.75+0.5*fbm(P*12,3,91))[:,None]
dirt=np.array([0.40,0.33,0.24])*(0.8+0.4*fbm(P*18,3,95))[:,None]
gm=ss(0.45,0.8,up+0.35*(fbm(P*5,3,99)-0.5))
ground=grass*ss(0.4,0.6,fbm(P*4,3,97))[:,None]+dirt*(1-ss(0.4,0.6,fbm(P*4,3,97)))[:,None]
natural=rock*(1-gm[:,None])+ground*gm[:,None]
# ---- どちらを使うか：元の絵が灰色＝城の石、色がある＝山 ----
mw=1-ss(0.42,0.85,chb)
mw=np.maximum(mw,ss(4.0,5.0,y))
mw=mw*ss(0.35,0.9,y)
col_=natural*(1-mw[:,None])+mason*mw[:,None]
# 苔：上向きの面と低い所
moss=np.array([0.30,0.37,0.19])
mk=mw*np.clip(ss(0.35,0.8,up)*0.7+ss(3.2,1.2,y)*0.35,0,1)*ss(0.45,0.7,fbm(P*7,3,111))
col_=col_*(1-mk[:,None])+moss*(0.8+0.4*grain[:,None]-0.4)*mk[:,None]
# すす・汚れ：下ほど少し暗く
col_*= (0.82+0.18*ss(0.5,4.5,y))[:,None]
# 元の絵の陰影（窓・くぼみ）
dmix=0.35+0.3*mw
col_*= (1-dmix+dmix*det)[:,None]
col_*= (1-0.6*mw*ss(0.02,0.0,lum-0.004)-0.25*(1-mw)*ss(0.02,0.0,lum-0.004))[:,None]
col_=np.clip(col_,0,1)
img=np.zeros((S,S,3));img[cov]=col_
# ---- すき間を周りの色で埋める（つなぎ目に線が出ないように） ----
filled=cov.copy()
for it in range(24):
    acc=np.zeros_like(img);cnt=np.zeros((S,S))
    for dy,dx in ((0,1),(0,-1),(1,0),(-1,0),(1,1),(-1,-1),(1,-1),(-1,1)):
        acc+=np.roll(np.roll(img*filled[...,None],dy,0),dx,1); cnt+=np.roll(np.roll(filled,dy,0),dx,1)
    new=(~filled)&(cnt>0)
    img[new]=acc[new]/cnt[new][:,None]; filled|=new
img[~filled]=img[filled].mean(0)
out=sys.argv[1]
Image.fromarray((img*255+0.5).astype(np.uint8)).save(out)
print('mean used',np.round(col_.mean(0)*255), 'mason frac',mw.mean())
