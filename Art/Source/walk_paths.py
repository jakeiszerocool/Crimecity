"""Works out where townspeople can walk downtown: from the sidewalk to every counter, seat and front door, around walls, furniture and parked cars.

  python walk_paths.py     after build_kit.py. Needs numpy and scipy, not Blender

It reads the exported kit, the layout and the collision boxes, marks everything solid between knee and head height, and finds the cheapest way
that leaves room for a person. Writes Source/CrimeTown/Core/TownPaths.inl. Tests/CoreTests.cpp then walks everybody around for four days.
"""
import glob
import heapq
import json
import os
import re
import struct

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))) + os.sep

def load():
    M={}
    CT={5123:np.uint16,5125:np.uint32,5121:np.uint8}
    for f in sorted(glob.glob(ROOT+'Art/Export/*.glb')):
        d=open(f,'rb').read(); n=struct.unpack('<I',d[12:16])[0]; j=json.loads(d[20:20+n]); b=20+n+8
        def acc(i):
            a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; o=b+v.get('byteOffset',0)+a.get('byteOffset',0)
            if a['type']=='VEC3':
                st=v.get('byteStride',12)
                if st==12: return np.frombuffer(d,np.float32,a['count']*3,o).reshape(-1,3)
                raise Exception('stride')
            return np.frombuffer(d,CT[a['componentType']],a['count'],o)
        for nd in j['nodes']:
            if 'mesh' not in nd: continue
            T=[]
            for p in j['meshes'][nd['mesh']]['primitives']:
                v=acc(p['attributes']['POSITION'])[:, [0,2,1]]*100.
                T.append(v[acc(p['indices']).astype(int)].reshape(-1,3,3))
            M[nd['name']]=np.concatenate(T).astype(np.float32)
    return M
def layout():
    L=[]
    for l in open(ROOT+'Source/CrimeTown/World/CityKitLayout.inl'):
        m=re.match(r'\{TEXT\("(\w+)"\), (.*)\},',l)
        if m: L.append((m[1],[float(x.strip().rstrip('f')) for x in m[2].split(',')]))
    return L
def solid(n):
    s=n.startswith
    return s('SM_Ground')or s('SM_Blocks')or s('SM_House')or s('SM_Car')or s('SM_PowerPole')or n in('SM_UtilityPole','SM_WaterTower','SM_PoolRound','SM_FarmStore')or s('SM_Jail')or(s('SM_Shop')and n not in('SM_ShopTube','SM_ShopPendant'))
def boxes():
    B=[]
    for l in open(ROOT+'Source/CrimeTown/World/CityKitSolid.inl'):
        m=re.match(r'\{(.*)\},',l)
        if m:
            v=m[1].split(','); B.append([float(x.strip().rstrip('f')) for x in v[:6]])
    # typed by hand in TownProps.cpp
    for s in(-1,1): B+= [[s*287,787,38,425,25,76],[s*287,787,185,425,25,218],[s*320,1010,90,84,240,156],[s*340,1335,115,180,70,206]]
    B+=[[0,1150,60,272,75,97],[0,1400,150,1000,20,300],[-500,1100,150,20,600,300],[500,1100,150,20,600,300]]
    return B
class Grid:
    def __init__(s,x0,x1,y0,y1,c,M,L,B,lo=42,hi=178):
        s.x0,s.y0,s.c=x0,y0,c; s.w=int((x1-x0)/c); s.h=int((y1-y0)/c); s.g=np.zeros((s.h,s.w),bool); s.who={}
        for b in B:
            if b[2]-b[5]/2<hi and b[2]+b[5]/2>lo:
                a0=int((b[0]-b[3]/2-x0)/c);a1=int((b[0]+b[3]/2-x0)/c)+1;c0=int((b[1]-b[4]/2-y0)/c);c1=int((b[1]+b[4]/2-y0)/c)+1
                if a1>0 and c1>0: s.g[max(c0,0):c1,max(a0,0):a1]=1
        for n,(X,Y,Z,yaw,sx,sy,sz) in L:
            if not solid(n) or n not in M: continue
            T=M[n]; r=np.abs(T[...,:2]).max()*1.5*max(sx,sy)
            if X+r<x0 or X-r>x1 or Y+r<y0 or Y-r>y1: continue
            t=np.radians(yaw); P=T*np.array([sx,sy,sz],np.float32)
            Q=np.stack([P[...,0]*np.cos(t)-P[...,1]*np.sin(t)+X,P[...,0]*np.sin(t)+P[...,1]*np.cos(t)+Y,P[...,2]+Z],-1)
            k=(Q[...,2].min(1)<hi)&(Q[...,2].max(1)>lo)&(Q[...,0].max(1)>x0)&(Q[...,0].min(1)<x1)&(Q[...,1].max(1)>y0)&(Q[...,1].min(1)<y1)
            s.tris(Q[k],lo,hi)
    def tris(s,Q,lo,hi):
        if not len(Q): return
        e=np.maximum(np.linalg.norm(Q[:,1]-Q[:,0],axis=1),np.maximum(np.linalg.norm(Q[:,2]-Q[:,0],axis=1),np.linalg.norm(Q[:,2]-Q[:,1],axis=1)))
        N=np.ceil(e/(s.c*.7)).astype(int)+1
        for n in np.unique(N):
            q=Q[N==n]; n=min(int(n),4000)
            i,j=np.meshgrid(np.arange(n+1),np.arange(n+1)); m=i+j<=n; u=(i[m]/n)[None,:,None]; v=(j[m]/n)[None,:,None]
            for k in range(0,len(q),max(1,int(4e6/len(i[m])))):
                a=q[k:k+max(1,int(4e6/len(i[m])))]
                p=(a[:,None,0]*(1-u-v)+a[:,None,1]*u+a[:,None,2]*v).reshape(-1,3)
                p=p[(p[:,2]>lo)&(p[:,2]<hi)]
                x=((p[:,0]-s.x0)/s.c).astype(int); y=((p[:,1]-s.y0)/s.c).astype(int); o=(x>=0)&(x<s.w)&(y>=0)&(y<s.h)
                s.g[y[o],x[o]]=1
    def dist(s):
        from scipy.ndimage import distance_transform_edt as d
        return d(~s.g)*s.c
    def cell(s,x,y): return int((y-s.y0)/s.c),int((x-s.x0)/s.c)
    def pos(s,r,q): return s.x0+(q+.5)*s.c, s.y0+(r+.5)*s.c

M = load(); L = layout(); B = boxes()
g = Grid(-21000, 14000, -5500, 4500, 10, M, L, B); d = g.dist()      # 5th Avenue and its shops
w = Grid(-22000, 24000, -26000, 26500, 20, M, L, B); dw = w.dist()   # the blocks around it
S,N=610.,-1560.
def clear(G,D,a,b,r):
    n=int(np.hypot(b[0]-a[0],b[1]-a[1])/(G.c*.5))+2
    t=np.linspace(0,1,n); x=a[0]+(b[0]-a[0])*t; y=a[1]+(b[1]-a[1])*t
    i=((y-G.y0)/G.c).astype(int); j=((x-G.x0)/G.c).astype(int)
    return D[i,j].min()>=r
def field(G,D,r,lines):
    """cheapest way from the sidewalk to everywhere"""
    cost=np.full(D.shape,np.inf); prev=np.full(D.shape,-1,np.int64); h=[]
    for y,x0,x1 in lines:
        i,_=G.cell(0,y)
        for j in range(G.cell(x0,0)[1],G.cell(x1,0)[1]):
            if D[i,j]>=r: cost[i,j]=0; h.append((0.,i,j))
    heapq.heapify(h); W=D.shape[1]
    pen=1+np.clip((90-D)/40,0,3)
    while h:
        c,i,j=heapq.heappop(h)
        if c>cost[i,j]: continue
        for di,dj,l in((1,0,1),(-1,0,1),(0,1,1),(0,-1,1),(1,1,1.42),(1,-1,1.42),(-1,1,1.42),(-1,-1,1.42)):
            a,b=i+di,j+dj
            if 0<=a<D.shape[0] and 0<=b<W and D[a,b]>=r:
                e=c+l*pen[a,b]
                if e<cost[a,b]-1e-9: cost[a,b]=e; prev[a,b]=i*W+j; heapq.heappush(h,(e,a,b))
    return cost,prev
def path(G,D,prev,i,j,r):
    P=[]; W=D.shape[1]
    while True:
        P.append(G.pos(i,j)); k=prev[i,j]
        if k<0: break
        i,j=divmod(int(k),W)
    P=P[::-1]; out=[P[0]]; k=0
    while k<len(P)-1:
        m=k+1
        for q in range(len(P)-1,k,-max(1,len(P)//400)):
            if clear(G,D,P[k],P[q],r): m=q; break
        out.append(P[m]); k=m
    return out
r=39.
fd=field(g,d,r,[(S,-20400,13400),(N,-20400,13400)]); print('down field')
# rooms: door x range from the glb
rooms={}; tills={}
for n,p in L:
    if n.startswith('SM_ShopRoom'):
        q=M[n]; s=1 if p[1]>0 else -1
        x0,x1=q[...,0].min(),q[...,0].max(); y1=q[...,1].max()
        rooms[n[11:]]=(p[0]+s*x0 if s>0 else p[0]-x1, p[0]+s*x1 if s>0 else p[0]-x0, p[1], p[1]+s*y1, s)
for n,p in L:
    if n=='SM_ShopTill':
        for k,(x0,x1,ya,yb,s) in rooms.items():
            if x0<p[0]<x1 and min(ya,yb)<p[1]<max(ya,yb): tills.setdefault(k,[]).append((p[0],p[1],p[3]%360))
rooms['S701X']=(-490,490,800,1390,1); tills['S701X']=[(0,1145,0)]  # the corner store
def snap(x,y,lim=140,rr=r):
    i,j=g.cell(x,y); R=int(lim/g.c); best=None
    for a in range(i-R,i+R+1):
        for b in range(j-R,j+R+1):
            if np.isfinite(fd[0][a,b]) and d[a,b]>=rr:
                e=np.hypot(a-i,b-j)-min(d[a,b],70)/40
                if best is None or e<best[0]: best=(e,a,b)
    return best and (best[1],best[2])
out={}
for k,(x0,x1,ya,yb,s) in rooms.items():
    staff=[]
    for (x,y,yaw) in tills.get(k,[]):
        t={0:(0,1),180:(0,-1),270:(1,0),90:(-1,0)}[int(yaw)]
        c=snap(x+t[0]*85,y+t[1]*85,90)
        if c is None: print(k,'NO STAFF',x,y); continue
        staff.append((c,(-t[0],-t[1])))
    if k=='N722': staff=staff[1:4]
    hop=None
    if k=='S825': staff=[(snap(-12290,2110,150),(0,-1))]
    if k=='S831':  # the kitchen has no way in but a hatch: walk to the counter, then step across
        staff=[(snap(-13642,1590,150),(0,-1)),(snap(-13250,1590,150),(0,-1))]; hop={0:(-13642,1865),1:(-13250,1865)}
    if not staff:
        for (x,y) in {'N710':[((x0+x1)/2-120,ya-350)],'S701':[(x0+300,1600)]}.get(k,[]):
            c=snap(x,y,300); staff.append((c,(0,-s)))
    # customers: next to something, apart from each other, away from staff and door
    I0,J0=g.cell(x0+30,min(ya,yb)+30); I1,J1=g.cell(x1-30,max(ya,yb)-30)
    C=[]
    for a in range(I0,I1,2):
        for b in range(J0,J1,2):
            if np.isfinite(fd[0][a,b]) and 39<=d[a,b]:
                X,Y=g.pos(a,b)
                if abs(Y-ya)<230: continue
                if any(np.hypot(a-c[0],b-c[1])*g.c<150 for c,_ in staff): continue
                C.append((a,b))
    # not behind the counter: customer side of each till line
    keep=[]
    for a,b in C:
        X,Y=g.pos(a,b); ok=True
        for (x,y,yaw) in tills.get(k,[]):
            t={0:(0,1),180:(0,-1),270:(1,0),90:(-1,0)}[int(yaw)]
            if (X-x)*t[0]+(Y-y)*t[1]>-60: ok=False
        if ok: keep.append((a,b))
    C=np.array(keep if keep else C)
    want={'S823':5,'N814':7,'N714':7,'S831':7,'S825':6,'S701X':4,'N832':5}.get(k,4); pick=[]
    if len(C):
        D0=np.array([d[a,b] for a,b in C]); 
        if k=='S823': C=C[[abs(g.pos(a,b)[1]-ya)<900 for a,b in C]]; D0=np.array([d[a,b] for a,b in C])
        far=np.full(len(C),1e9); door=fd[0][C[:,0],C[:,1]]
        near=(D0<62)
        for q in range(want):
            score=np.minimum(far,420)*(near*0.35+1)+np.random.RandomState(q).rand(len(C))*20
            if q and far.max()<130: break
            z=int(np.argmax(np.where(far>=130,score,-1))); pick.append(tuple(C[z])); far=np.minimum(far,np.hypot(C[:,0]-C[z,0],C[:,1]-C[z,1])*g.c)
    rec=[]
    for q,(c,f) in enumerate(staff):
        P=path(g,d,fd[1],*c,r); P=P+[hop[q]] if hop else P; rec.append((1,round(float(np.degrees(np.arctan2(f[1],f[0])))),P))
    for c in pick:
        P=path(g,d,fd[1],*c,r); X,Y=g.pos(*c)
        # look at the nearest thing
        i,j=c; R=14; sub=g.g[i-R:i+R+1,j-R:j+R+1]; q=np.argwhere(sub)-R
        if len(q): z=q[np.argmin((q**2).sum(1))]; yaw=np.degrees(np.arctan2(z[0],z[1]))
        else: yaw=90*s
        rec.append((0,round(float(yaw)),P))
    out[k]=rec
    print(k,'staff',sum(a for a,_,_ in rec),'guests',sum(1-a for a,_,_ in rec),'longest',max(len(p) for _,_,p in rec),'ends',[tuple(round(v) for v in p[-1]) for a,_,p in rec if a])
# where the street can be crossed
X=[]
for x in range(-20300,13300,50):
    if clear(g,d,(x,N),(x,S),75): X.append(x)
runs=[];
for x in X:
    if runs and x-runs[-1][1]<=50: runs[-1][1]=x
    else: runs.append([x,x])
print('crossings',[(a,b) for a,b in runs if b-a>=100])
for y in range(-1700,-1400,20):
    if clear(g,d,(-20400,y),(13400,y),39): print('N free',y,end=' ')
for y in range(440,780,20):
    if clear(g,d,(-20400,y),(13400,y),39): print('S free',y,end=' ')
print()
# front doors
fw=field(w,dw,48.,[(S,-20800,22000),(N,-20800,22000)]); print('wide field')
H=[]
for l in open(ROOT+'Source/CrimeTown/World/CityKitHouses.inl'):
    m=re.findall(r'-?\d+(?:\.\d+)?',l)
    if len(m)==5: H.append([float(x) for x in m])
H.sort(key=lambda h:min(h[1]**2+h[2]**2,h[3]**2+h[4]**2))
def near(x,y,R,rr=48.):
    i,j=w.cell(x,y); best=None; R=int(R/w.c)
    for a in range(max(0,i-R),min(w.h,i+R+1)):
        for b in range(max(0,j-R),min(w.w,j+R+1)):
            if np.isfinite(fw[0][a,b]):
                e=np.hypot(a-i,b-j)
                if best is None or e<best[0]: best=(e,a,b)
    return best
homes=[]
for h in H:
    if int(h[0])==20042640 or not(-21500<h[3]<23500 and -25500<h[4]<26000): continue
    c=near(h[3],h[4],160)
    if c is None: print('no way to',h); continue
    P=path(w,dw,fw[1],c[1],c[2],48.); homes.append((int(h[0]),P))
    if len(homes)==60: break
print(len(homes),'homes; points',sum(len(p) for _,p in homes),'longest m',max(sum(np.hypot(b[0]-a[0],b[1]-a[1]) for a,b in zip(p,p[1:])) for _,p in homes)/100)
doors={}
for k,(x,y) in {'library':(-1100,-9360),'post':(-1000,12530)}.items():
    c=near(x,y,300); P=path(w,dw,fw[1],c[1],c[2],48.); doors[k]=P; print(k,P)

# places further out: somewhere to stand, reachable from outside
from scipy.ndimage import label
FAR={'Courthouse':(-9830,-38920),'Hospital':(114500,-18000),'Plant':(-38600,-155700),'Lanes':(53500,-128300),'PoliceStation':(-11500,-43600),'FireStation':(-21000,-20500),
'DairyFarm':(-165000,-133000),'CattleFarm':(-49500,-213000),'PotatoFarm':(-188500,-97500),'LumberMill':(-20000,-175300),'LoggingCamp':(-104100,-250000),'FarmSupply':(61980,-303040),'College':(148600,135600),
'CareHome':(156300,-75800),'Church':(53200,19250),'School':(-169000,77200),'Motel':(112100,-221400)}
far={}
for k,(x,y) in FAR.items():
    q=Grid(x-9000,x+9000,y-9000,y+9000,20,M,L,B); dd=q.dist(); l,_=label(dd>=60)
    edge=np.bincount(np.concatenate([l[0],l[-1],l[:,0],l[:,-1]])); edge[0]=0; o=l==edge.argmax()
    I,J=np.nonzero(o&(dd<260)) if (dd.max()>300 and (~q.g).mean()<1 and q.g.any()) else np.nonzero(o)
    X=q.x0+(J+.5)*q.c; Y=q.y0+(I+.5)*q.c; e=np.hypot(X-x,Y-y); pts=[]
    for z in np.argsort(e):
        if all(np.hypot(X[z]-a,Y[z]-b)>260 for a,b in pts): pts.append((X[z],Y[z]))
        if len(pts)==8: break
    far[k]=pts; print(k,'nearest',round(np.hypot(pts[0][0]-x,pts[0][1]-y)),'farthest',round(np.hypot(pts[-1][0]-x,pts[-1][1]-y)))
bench=[(7200,540),(-10800,-1520),(-3600,-1520),(6200,-1520),(10600,-1520)]
bench=[(7200,540),(-10800,-1520),(-3600,-1520),(6200,-1520),(10600,-1520)]
NAME={'N832':'Gym','N824':'Clothing','N818':'Thrift','N814':'PoolHall','N806':'Antiques','N800':'IceCream','N722':'Bank','N714':'Diner','N710':'Furniture','S839':'Barber','S831':'Burgers','S825':'Bar','S823':'Movies','S821':'Jewelry','S817':'Flowers','S813':'Records','S733':'Bridal','S731':'Salon','S725':'Candy','S709':'Arcade','S701':'Dentist','S701X':'Store'}
def worst(G,D,P):
    m=1e9
    for a,b in zip(P,P[1:]):
        n=int(np.hypot(b[0]-a[0],b[1]-a[1])/2)+2; t=np.linspace(0,1,n); x=a[0]+(b[0]-a[0])*t; y=a[1]+(b[1]-a[1])*t
        m=min(m,D[((y-G.y0)/G.c).astype(int),((x-G.x0)/G.c).astype(int)].min())
    return m
pt=lambda P:'{'+', '.join('{%d.f, %d.f}'%(round(x),round(y)) for x,y in P)+'}'
o=['// Made by Art/Source/walk_paths.py from the exported city kit. Do not edit by hand.','// where, whether you stand there to work, which way to face, and the way in from the sidewalk (centimeters)','#ifdef TOWN_STANDS']
bad=0; n=0
for k in out:
    for staff,yaw,P in sorted(out[k],key=lambda r:-r[0]):
        hop=k=='S831' and staff
        m=worst(g,d,P[:-1] if hop else P); n+=1
        if m<36: bad+=1; print('tight',k,m)
        o.append('{Site::%s, %s, %d, %s},'%(NAME[k],'true' if staff else 'false',yaw,pt(P)))
for k,P in doors.items(): o.append('{Site::%s, false, 0, %s},'%({'library':'Library','post':'PostOffice'}[k],pt(P)))
for x,y in bench:
    side=610 if y>0 else -1560
    for dx in (-110,110): o.append('{Site::Bench, false, %d, {{%d.f, %d.f}, {%d.f, %d.f}}},'%(-90 if y>0 else 90,x+dx,side,x+dx,side-30 if y>0 else side+20))
for k,P in far.items():
    for i,p in enumerate(P): o.append('{Site::%s, %s, %d, %s},'%(k,'true' if i%2==0 else 'false',(i*137)%360-180,pt([p])))
o+=['#endif','// house number, and the way to its front door from the sidewalk on 5th Avenue','#ifdef TOWN_DOORS']
for h,P in homes:
    m=worst(w,dw,P)
    if m<40: bad+=1; print('tight home',h,m)
    o.append('{%d, %s},'%(h,pt(P)))
o+=['#endif','// where 5th Avenue can be crossed without walking into a parked car','#ifdef TOWN_CROSSINGS']
c=[]
for a,b in runs:
    if b-a>=100:
        k=max(1,round((b-a)/1500)); c+= [round(a+(b-a)*(i+.5)/k) for i in range(k)]
o+=['%s'%', '.join('%d.f'%x for x in c),'#endif']
open(os.path.join(ROOT, 'Source', 'CrimeTown', 'Core', 'TownPaths.inl'),'w').write('\n'.join(o)+'\n')
print(n,'stands',len(homes),'homes',len(c),'crossings; tight:',bad)
