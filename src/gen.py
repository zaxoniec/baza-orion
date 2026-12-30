import numpy as np, math, random
from PIL import Image
random.seed(7); rng=np.random.default_rng(7)
def T(l,h): t=np.zeros((64,64,2),int); t[...,0]=l; t[...,1]=h; return t
def box(t,x0,y0,x1,y1,l,h=None):
    t[y0:y1+1,x0:x1+1,0]=l
    if h is not None: t[y0:y1+1,x0:x1+1,1]=h
def bevel(t,x0,y0,x1,y1,l,h,d=2):
    box(t,x0,y0,x1,y1,l,h); t[y0,x0:x1+1,0]=min(12,l+d+1); t[y0:y1+1,x0,0]=min(12,l+d); t[y1,x0:x1+1,0]=max(1,l-d-1); t[y0:y1+1,x1,0]=max(1,l-d)
def rivets(t,pts,l=11):
    for x,y in pts: t[y:y+2,x:x+2,0]=l; t[y+1,x+1,0]=3
def noise(t,a=1): m=t[...,0]<13; t[...,0]=np.where(m,np.clip(t[...,0]+(rng.random((64,64))<.16)*-a,1,12),t[...,0])
S=8; tex=[]
# 1 steel panels
t=T(6,S); 
for y in(0,32):
    for x in(0,32): bevel(t,x,y,x+31,y+31,9 if (x+y)%64==0 else 8,S); rivets(t,[(x+3,y+3),(x+27,y+3),(x+3,y+27),(x+27,y+27)])
box(t,0,28,63,35,4,S); box(t,0,30,63,31,9,1); noise(t); tex.append(t)
# 2 light column
t=T(5,S); bevel(t,0,0,19,63,8,S); bevel(t,44,0,63,63,8,S); box(t,20,0,43,63,2,S); box(t,26,4,37,59,14,10); box(t,29,4,34,59,15,10); 
for y in range(8,60,10): box(t,24,y,39,y+1,3,S)
rivets(t,[(4,5),(12,5),(4,56),(12,56),(50,5),(58,5),(50,56),(58,56)]); noise(t); tex.append(t)
# 3 computers
t=T(6,S); bevel(t,0,0,63,63,7,S)
box(t,5,6,35,27,1,12); box(t,40,6,58,27,1,1)
for i in range(6,34):
    y=int(17-6*math.sin(i*.55)*math.exp(-((i-20)/12)**2)); box(t,i,y,i,y+1,14,12)
for y in range(9,26,4): box(t,42,y,42+rng.integers(5,15),y+1,14,1)
bevel(t,3,33,60,46,7,S)
for x in range(6,58,5):
    for y in(35,40): box(t,x,y,x+2,y+2,int(rng.choice([4,13,15])),int(rng.choice([3,12,1,10])))
for x in range(6,60,8): box(t,x,50,x+4,60,2,S)
noise(t); tex.append(t)
# 4 hazard band
t=T(6,S); bevel(t,0,0,63,40,8,S); 
for y in range(42,58):
    for x in range(64): t[y,x]=(12,1) if ((x+y)//8)%2 else (1,1)
box(t,0,41,63,41,10,S); box(t,0,58,63,63,3,S); bevel(t,8,8,28,30,7,S); bevel(t,35,8,55,30,7,S)
for y in range(11,29,3): box(t,37,y,53,y,2,S)
box(t,12,14,24,24,2,3); box(t,15,16,21,22,14,3); noise(t); tex.append(t)
# 5 window to space
t=T(6,S); bevel(t,0,0,63,63,7,S); box(t,6,8,57,51,0,6)
for _ in range(46): x,y=rng.integers(7,57),rng.integers(9,51); t[y,x]=(int(rng.choice([13,14,15])),int(rng.choice([8,1,10])))
for y in range(9,51):
    for x in range(7,57):
        dx,dy=x-43,(y-37)*1.0; r=math.hypot(dx,dy)
        if r<13: 
            v=(-dx*.6-dy*.6)/13; t[y,x]=(13+(v>.05)+(v>.5),4 if (y//3)%2 else 3) if v>-.35 else (1,4)
        elif 15<r<21 and abs(dy+dx*.45)<2.2: t[y,x]=(13,1)
box(t,30,8,32,51,7,S); rivets(t,[(2,3),(60,3),(2,58),(60,58),(30,3),(30,58)]); noise(t); tex.append(t)
# 6 pipes and vents
t=T(3,S)
for x,h,l in((3,1,7),(15,S,8),(27,S,6)):
    for i in range(10): t[:,x+i,0]=max(1,int(l+3-abs(i-3)*1.3)); t[:,x+i,1]=h
    for y in(10,42): box(t,x-1,y,x+10,y+4,9,h)
bevel(t,40,6,61,34,5,S)
for y in range(9,33,4): box(t,43,y,58,y+1,1,S)
bevel(t,40,40,61,58,6,S); box(t,45,45,56,50,14,3); noise(t); tex.append(t)
# 7 door
t=T(8,10); bevel(t,0,0,63,63,8,10); bevel(t,4,4,59,28,9,10); bevel(t,4,35,59,59,8,10)
for x in range(64):
    for y in range(29,35): t[y,x]=(12,1) if ((x+y)//6)%2 else (1,1)
bevel(t,22,9,41,23,3,S); box(t,25,12,38,20,14,10); box(t,28,42,35,52,14,12); noise(t); tex.append(t)
# 8 door frame side
t=T(4,S); 
for x in range(0,64,16): bevel(t,x,0,x+15,63,5,S)
box(t,28,0,35,63,13,3); tex.append(t)
# 9 floor
FH=9
t=T(5,FH); 
for y in(0,32):
    for x in(0,32): bevel(t,x,y,x+31,y+31,7 if (x+y)%64 else 5,FH,1)
for y in range(6,26,5):
    for x in range(6,26,5): t[y:y+2,x:x+2,0]=3; t[y+32:y+34,x+32:x+34,0]=3
noise(t); tex.append(t)
# 10 floor with guide lights
t=tex[8].copy(); box(t,29,0,34,63,2,1); 
for y in range(4,64,16): box(t,30,y,33,y+7,14,1)
tex.append(t)
# 11 ceiling
t=T(4,7)
for y in(0,32):
    for x in(0,32): bevel(t,x,y,x+31,y+31,4 if (x+y)%64 else 5,7,1)
noise(t); tex.append(t)
# 12 ceiling lamp
t=tex[10].copy(); bevel(t,10,10,53,53,7,7); box(t,14,14,49,49,14,9); box(t,18,18,45,45,15,9); box(t,31,14,32,49,4,S); tex.append(t)
# 13-15 crates, specimen tank, bulkhead
t=T(5,1)
for y in(0,32):
    for x in(0,32):
        bevel(t,x,y,x+31,y+31,7,1); box(t,x+4,y+4,x+27,y+27,5,1)
        for i in range(24): t[y+4+i,x+4+i]=(8,1); t[y+4+i,min(x+27,x+5+i)]=(3,1)
        box(t,x+9,y+12,x+22,y+19,10,1); box(t,x+11,y+14,x+20,y+15,2,1); rivets(t,[(x+2,y+2),(x+28,y+2),(x+2,y+28),(x+28,y+28)])
noise(t); tex.append(t); CRATE=13
t=T(5,S); bevel(t,0,0,63,63,7,S); box(t,14,6,49,57,1,12)
for x in range(16,48):
    k=(x-16)/31; t[8:56,x]=(int(4+7*math.sin(math.pi*k)),12)
for _ in range(26): x,y=rng.integers(18,46),rng.integers(9,54); t[y,x]=(15,12)
for y in range(20,48):                                       # something in the tank
    w=5+4*math.sin((y-20)/28*math.pi)+(2 if 24<y<30 else 0); box(t,int(31-w),y,int(32+w),y,2,12)
box(t,28,25,29,26,15,3); box(t,34,25,35,26,15,3); box(t,18,9,19,54,14,12); box(t,12,4,51,7,9,S); box(t,12,56,51,60,9,S)
noise(t); tex.append(t); TANK=14
t=T(6,S); bevel(t,0,0,63,63,7,S,3)
for x in range(8,56,12): bevel(t,x,6,x+7,57,5,S)
box(t,0,24,63,27,10,S); box(t,0,40,63,43,10,S); box(t,0,32,63,34,13,1); noise(t); tex.append(t); RIB=15
# doors and exit have pictures of their own; everything else is a palette over a picture
t=T(6,S); bevel(t,0,0,63,63,6,S); box(t,8,6,55,63,2,S); bevel(t,10,8,31,63,8,12); bevel(t,32,8,53,63,8,12); box(t,20,1,43,5,14,12)
for i in range(9): box(t,31-i,22+i,31-i,24+i,14,1); box(t,32+i,22+i,32+i,24+i,14,1)
box(t,30,24,33,44,14,1); tex.append(t); EXIT=len(tex)
for h,m in((8,{10:8,1:9}),(3,{10:3,1:3})):
    t=tex[6].copy()
    for a,b in m.items(): t[...,1]=np.where((tex[6][...,1]==a)&(tex[6][...,0]<13),b,t[...,1])
    box(t,25,12,38,20,14,h); box(t,28,42,35,52,14,h); tex.append(t)
BDOOR,RDOOR=EXIT+1,EXIT+2
ids=[(k,0) for k in range(len(tex))]; pals=[{}]
def tint(k,m):
    if m not in pals: pals.append(m)
    e=(k-1,pals.index(m))
    if e not in ids: ids.append(e)
    return ids.index(e)+1
N=24; levels=[]
def carve(M,x0,y0,x1,y1):
    for y in range(y0,y1+1):
        for x in range(x0,x1+1): M[y][x]=0
def near(x,y,r): return any(r[0]<=x+a<=r[2] and r[1]<=y+b<=r[3] for a,b in((1,0),(-1,0),(0,1),(0,-1)))
M=[[1]*N for _ in range(N)]
for r in((1,1,7,8),(9,1,14,8),(16,1,22,8),(1,10,22,11),(11,12,12,22),(1,13,9,22),(14,13,22,22)): carve(M,*r)
doors=[(4,9),(11,9),(19,9),(8,4),(15,4),(4,12),(18,12),(10,17),(13,17)]
for x,y in doors: M[y][x]=7
def put(k,*p):
    for x,y in p: M[y][x]=k
put(5,(2,0),(3,0),(5,0),(6,0),(17,0),(18,0),(20,0),(21,0),(0,15),(0,16),(0,18),(0,19),(23,15),(23,17),(23,19),(23,3),(23,5))
put(3,(10,0),(11,0),(12,0),(13,0),(0,3),(0,4),(0,5),(16,23),(17,23),(19,23),(20,23))
put(2,(1,9),(7,9),(9,9),(14,9),(17,9),(22,9),(0,10),(23,11),(8,2),(8,6),(15,2),(15,6),(3,23),(7,23),(10,14),(10,20),(13,14),(13,20),(1,12),(7,12),(15,12),(21,12))
put(4,(3,9),(5,9),(10,9),(12,9),(18,9),(20,9),(3,12),(5,12),(17,12),(19,12),(10,16),(10,18),(13,16),(13,18),(8,3),(8,5),(15,3),(15,5))
put(6,(23,10),(0,11),(11,23),(12,23),(4,0),(19,0),(0,13),(0,21),(23,13),(23,21),(5,23),(18,23),(0,7),(23,7))
put(2,(3,16),(3,19),(7,16),(7,19)); put(6,(16,16),(20,16),(16,20),(20,20)); put(3,(18,3)); put(1,(20,3))
lamps=[(4,2),(4,6),(11,3),(12,6),(18,6),(21,2),(3,10),(8,11),(14,10),(20,11),(11,14),(12,18),(11,21),(5,14),(5,18),(5,21),(18,14),(18,18),(18,21),(2,18),(8,18),(15,18),(21,18)]
flick={(8,11),(12,18),(21,2)}
F=[[9]*N for _ in range(N)]; C=[[11]*N for _ in range(N)]
for y in range(12,23): F[y][11]=10
for y in range(1,9): F[y][4]=10; F[y][19]=10
for y in range(13,23): F[y][5]=10; F[y][18]=10
SAND,RED={8:15},{8:3}
M[17][0]=EXIT
for y in range(N):
    for x in range(N):
        k=M[y][x]
        if k in(1,2,4,6):
            if near(x,y,(1,13,9,22)): M[y][x]=tint(k,SAND)
            elif near(x,y,(14,13,22,22)): M[y][x]=tint(k,RED)
        if 1<=x<=9 and 13<=y<=22: F[y][x]=tint(F[y][x],{9:1})
        if 14<=x<=22 and 13<=y<=22: F[y][x]=tint(F[y][x],{9:2})
B=0;E=1;H=2;D=5
levels.append(dict(M=M,F=F,C=C,lamps=lamps,flick=flick,lock=[(18,12,1),(13,17,1),(4,12,2),(10,17,2)],start=(2,10,0),exit=(0,17),
  route=[(2,10),(4,10),(4,7),(4,4),(2,2),(4,4),(7,4),(11,4),(14,4),(17,4),(18,6),(19,10),(18,10),(18,14),(18,18),(21,21),(18,18),(15,17),(12,17),(9,17),(5,17),(1,17)],
  things=[(3,2,2),(4,21,21),  (0,12,2),(0,13,2),(0,10,7),(0,21,6),(0,22,6),(0,2,7),(0,15,14),(0,16,22),(0,17,22),(0,21,16),(0,12,21),(0,8,21),(0,2,14),(0,21,11),
        (1,6,2),(1,13,7),(1,17,2),(1,15,21),(1,11,20),(1,8,14),(2,2,5),(2,22,2),(2,22,14),(2,2,21),(5,6,7),(5,9,1),(5,22,8),(5,22,18),(5,14,13),(5,12,22),(5,5,20),(5,8,22)],
  robots=[(0,6,5),(0,12,3),(0,18,2),(0,21,4),(0,15,11),(0,11,15),(0,17,21),(0,2,20),(0,5,17),(1,13,6),(1,20,6),(1,20,10),(1,12,20),(1,15,15),(1,21,18),(1,8,15),(1,4,21),(2,20,21)]))
# ---------- further levels: rooms by hand, wall panels, lamps and contents dealt out by the program ----------
def make(seed,rooms,extra,doors,lock,pillars,start,exitc,cards,flicks):
    q=random.Random(seed); M=[[1]*N for _ in range(N)]; F=[[9]*N for _ in range(N)]; C=[[11]*N for _ in range(N)]; lamps=[]; flick=set()
    for r,*_ in rooms: carve(M,*r)
    for x,y in extra: M[y][x]=0
    for x,y in doors: M[y][x]=7
    for x,y,k in pillars: M[y][x]=k
    dn={(x+a,y+b) for x,y in doors for a in(-1,0,1) for b in(-1,0,1)}
    things=[(3,)+cards[0],(4,)+cards[1]]; bots=[]; used={cards[0],cards[1],start[:2]}
    for y in range(N):
        for x in range(N):
            if M[y][x]!=1: continue
            for r,wall,fl,mix,_ in rooms:
                if near(x,y,r):
                    edge=x in(0,23) or y in(0,23)
                    k=4 if (x,y) in dn else q.choice(mix+([5,5,5] if edge else [])); M[y][x]=tint(k,wall) if wall and k not in(3,5,13) else k; break
    for i,(r,wall,fl,mix,cont) in enumerate(rooms):
        x0,y0,x1,y1=r; w,h=x1-x0+1,y1-y0+1
        for y in range(y0,y1+1):
            for x in range(x0,x1+1):
                g=10 if (w>=h and y==(y0+y1)//2 and h>2) or (w<h and x==(x0+x1)//2 and w>2) else 9
                F[y][x]=tint(g,fl) if fl else g
        nx,ny=max(1,round(w/4.6)),max(1,round(h/4.6))
        for a in range(nx):
            for b in range(ny):
                x,y=x0+int((a+.5)*w/nx),y0+int((b+.5)*h/ny)
                while M[y][x]: x+=1
                lamps.append((x,y)); C[y][x]=12
                if i in flicks and q.random()<.5: flick.add((x,y))
        free=[(x,y) for y in range(y0,y1+1) for x in range(x0,x1+1) if not M[y][x] and (x,y) not in dn and (x,y) not in used]; q.shuffle(free)
        side=lambda p:(p[0] in(x0,x1))+(p[1] in(y0,y1))
        for c in cont:
            if c in 'bemd':
                p=sorted(free,key=lambda p:-side(p))[0] if c=='b' else next(p for p in free if side(p) or c in 'em')
                things.append(({'b':0,'e':1,'m':2,'d':5}[c],)+p)
            else:
                p=next(p for p in free if abs(p[0]-start[0])+abs(p[1]-start[1])>5 and (c!='W' or side(p)==0 or min(w,h)<4)); bots.append(({'D':0,'G':1,'W':2}[c],)+p)
            free.remove(p)
    M[exitc[1]][exitc[0]]=EXIT; ex=[(exitc[0]+a,exitc[1]+b) for a,b in((1,0),(-1,0),(0,1),(0,-1)) if 0<=exitc[0]+a<N and 0<=exitc[1]+b<N and M[exitc[1]+b][exitc[0]+a]==0][0]
    # every place must be reachable round the barrels
    bar={(x,y) for k,x,y in things if k==0}; seen={start[:2]}; st=[start[:2]]
    while st:
        x,y=st.pop()
        for a,b in((1,0),(-1,0),(0,1),(0,-1)):
            p=(x+a,y+b)
            if p not in seen and p not in bar and M[p[1]][p[0]] in(0,7): seen.add(p); st.append(p)
    for y in range(N):
        for x in range(N): assert M[y][x] not in(0,7) or (x,y) in seen or (x,y) in bar,('unreachable',x,y)
    levels.append(dict(M=M,F=F,C=C,lamps=lamps,flick=flick,lock=lock,start=start,exit=exitc,route=[cards[0],cards[1],ex],things=things,robots=bots))
GRN,VIO,GRY,BLU={8:12},{8:5},{8:0},{8:9}
panel=[1,1,1,2,2,6]
make(11,[((1,17,7,22),SAND,{9:1},panel,'bbe'),((9,17,14,22),GRY,None,panel+[13,13],'bbbedDG'),((16,16,22,22),GRN,{9:12},[1,2,14,14,14,3],'bemdDGGW'),
  ((1,9,3,15),None,None,panel,'bD'),((5,9,18,14),None,None,panel+[3,3],'bbbbeemddDDGG'),((20,8,22,14),None,None,panel,'bDG'),
  ((1,1,8,7),GRN,{9:12},[1,2,14,14,14,3],'bbemmdDDGGW'),((10,1,15,7),VIO,{9:5},[3,3,3,2,1],'beedDGG'),((17,1,22,6),RED,{9:2},[15,15,2,6],'bbemdDG')],
  [(11,16)],[(8,19),(15,19),(2,16),(4,12),(19,11),(2,8),(9,4),(12,8),(16,3),(21,7),(21,15),(11,15)],[(2,8,1),(12,8,1),(16,3,2),(21,7,2)],
  [(8,10,2),(8,13,2),(15,10,2),(15,13,2)]+[(x,y,TANK) for x in(18,20) for y in(18,20)]+[(x,y,TANK) for x in(4,6) for y in(3,5)]+[(12,20,CRATE)],
  (2,20,0),(23,3),[(22,22),(1,1)],{1,6})
make(23,[((1,10,4,14),GRY,None,[15,15,2,1],'be'),((6,6,17,17),GRY,{9:0},[15,15,15,2,6,13],'bbbbbbbeeemmdddDDDGGGG'),((1,5,4,8),SAND,{9:1},panel,'bbemdG'),
  ((1,1,22,3),RED,{9:2},[15,15,2,6],'bbbemmDDGGWW'),((19,5,22,12),VIO,{9:5},[3,3,2,1],'bemdDGW'),((19,14,22,22),SAND,{9:1},[13,13,13,2,1],'bbeemdDGG'),
  ((6,19,17,22),None,None,panel+[13],'bbbemdDDGW'),((1,16,4,22),GRN,{9:12},[14,14,2,1],'bemdDG')],
  [(11,5)],[(5,12),(3,9),(3,4),(11,4),(18,9),(18,16),(21,13),(11,18),(18,20),(5,20),(3,15),(20,4)],[(18,9,1),(21,13,1),(3,4,2),(11,4,2),(20,4,2)],
  [(x,y,CRATE) for x,y in((8,8),(9,8),(8,9),(14,8),(15,8),(14,14),(15,14),(15,15),(8,14),(8,15),(12,11),(9,21),(14,20))],
  (2,12,0),(23,2),[(22,21),(21,7)],{1,3})
def lights(l):
    M=l['M']; light=np.zeros((N,N)); fl=np.zeros((N,N))
    def los(ax,ay,bx,by):
        n=int(max(abs(ax-bx),abs(ay-by))*6)+1
        for i in range(1,n):
            x=ax+(bx-ax)*i/n+.5; y=ay+(by-ay)*i/n+.5
            if M[int(y)][int(x)] and (int(x),int(y))!=(bx,by): return False
        return True
    for lx,ly in l['lamps']:
        for y in range(N):
            for x in range(N):
                if M[y][x] in(0,7) and los(lx,ly,x,y):
                    v=34/(1+.11*((x-lx)**2+(y-ly)**2)); (fl if (lx,ly) in l['flick'] else light)[y][x]+=v
    return np.clip(light+9,0,34).astype(int), np.clip(fl,0,24).astype(int)
# ---------- sprites, 32x32, 0 = transparent ----------
def P(): return np.zeros((32,32),int)
def sp(a,x0,y0,x1,y1,l,h): a[y0:y1+1,x0:x1+1]=h<<4|l
def cyl(a,x0,x1,y0,y1,l,h):
    w=x1-x0
    for x in range(x0,x1+1): 
        k=(x-x0)/w; v=l*(.35+.9*math.sin(math.pi*min(1,max(0,k*.9+.02)))); a[y0:y1+1,x]=h<<4|int(max(1,min(12,v)))
spr=[]
a=P(); cyl(a,6,25,4,31,10,3); 
for y in(4,5,16,17,30,31): cyl(a,5,26,y,y,12,8)
for x in range(8,24):
    for y in range(8,15): a[y,x]=(1<<4|13) if ((x+y)//3)%2 else (1<<4|1)
sp(a,13,20,18,27,14,1); sp(a,15,21,16,24,1,1); sp(a,15,26,16,26,1,1); spr.append(a)            # 0 barrel
a=P(); sp(a,8,20,23,31,6,8); sp(a,9,21,22,30,8,8); sp(a,11,22,13,29,14,12); sp(a,15,22,17,29,14,12); sp(a,19,22,21,29,14,12); sp(a,8,19,23,19,11,8); spr.append(a)  # 1 energy cells
a=P(); sp(a,7,18,24,31,11,1); sp(a,8,19,23,30,12,1); sp(a,14,20,17,29,14,3); sp(a,10,23,21,26,14,3); sp(a,12,16,19,17,6,8); spr.append(a)            # 2 medkit
for h in(8,3):
    a=P(); sp(a,8,13,23,23,12,h); sp(a,9,14,22,22,14,h); sp(a,10,15,14,18,1,h); sp(a,16,16,21,16,1,h); sp(a,16,18,20,18,1,h); sp(a,9,20,22,21,2,h); spr.append(a)         # 3,4 cards
a=P(); sp(a,10,16,22,28,13,10); sp(a,12,16,19,20,2,10); sp(a,16,17,17,19,14,10); sp(a,12,23,20,28,15,1); spr.append(a)                     # 5 data disk
for k,(r,hole) in enumerate(((6,0),(11,0),(15,5),(15,10))):
    a=P()
    for y in range(32):
        for x in range(32):
            d=math.hypot(x-15.5,y-15.5)+rng.random()*5-2.5
            if hole<d<r: a[y,x]=(1<<4|15) if d<r*.45 else (1<<4|13) if d<r*.75 else (3<<4|(13 if k<2 else 8))
    spr.append(a)                                                                              # 6-9 explosion
a=P(); 
for i in range(40):
    r=rng.random()*7; g=rng.random()*6.28; a[int(15.5+r*math.sin(g)),int(15.5+r*math.cos(g))]=(10<<4|15) if r<4 else (10<<4|13)
spr.append(a)                                                                                  # 10 spark
# ---------- robots: 11-12 drone, 13-15 guard, 16-18 warden, 19 wreck, 20 bolt ----------
def ball(a,cx,cy,rx,ry,l,h):
    for y in range(32):
        for x in range(32):
            u,v=(x-cx)/rx,(y-cy)/ry
            if u*u+v*v<=1: a[y,x]=h<<4|int(max(1,min(12,l*(1.05-.55*(u+.45)**2-.55*(v+.5)**2))))
def outline(a):
    b=a.copy()
    for y in range(32):
        for x in range(32):
            if a[y,x]==0 and any(0<=y+q<32 and 0<=x+p<32 and a[y+q,x+p]&15 for p,q in((1,0),(-1,0),(0,1),(0,-1))): b[y,x]=8<<4|1
    return b
for f in(0,1):
    a=P(); ball(a,4.5,14,3.5,6,12,13); ball(a,26.5,14,3.5,6,12,13); sp(a,7,13,24,15,5,13); ball(a,15.5,14,9.5,9.5,12,13)
    sp(a,8,19,23,19,3,8); sp(a,15,1,16,5,9,8); sp(a,15,1,16,1,15,3)
    ball(a,15.5,14,5,5,3,8); sp(a,13,12,18,16,13 if not f else 15,3 if not f else 1); sp(a,14,13,16,14,15,3 if not f else 1)
    sp(a,3,21,5,23,14,10); sp(a,26,21,28,23,14,10); sp(a,13,24,18,25,5,8)
    if f: sp(a,11,10,20,11,14,3); sp(a,11,17,20,18,14,3)
    spr.append(outline(a))
def robot(h,acc,eye,legs,fire,big):
    a=P(); w=9 if big else 7
    for k,x in enumerate((15-w+2,17)):                                       # legs
        up=2 if (legs==1 and k==0) or (legs==2 and k==1) else 0
        cyl(a,x,x+w-3,20,29-up,9,h); sp(a,x-1,29-up,x+w-3,31-up,7,8); sp(a,x,24-up,x+w-3,24-up,3,h)
    ball(a,15.5,14,w+1,8,12,h); sp(a,15-w+2,18,16+w-2,20,4,8)                  # torso
    sp(a,11,12,20,17,3,8); sp(a,13,13,18,16,14,acc)
    for x0,x1 in((15-w-4,15-w),(16+w,16+w+4)):
        ball(a,(x0+x1)/2,10,3.4,3.4,11,h); cyl(a,x0+1,x1-1,13,22,9,8); sp(a,x0+1,21,x1-1,23,5,8)
        if big or x0>15: sp(a,x0+1,18,x1-1,22,3,8); sp(a,x0+2,19,x1-2,21,15 if fire else 6,1 if fire else 8)
        if fire and (big or x0>15): sp(a,x0,17,x1,17,14,1); sp(a,x0,23,x1,23,14,1)
    if big: ball(a,15.5,4.5,6.5,4.5,11,h); sp(a,11,4,20,5,14,eye); sp(a,10,0,11,2,9,8); sp(a,20,0,21,2,9,8)
    else: ball(a,15.5,4,4.6,4.4,11,8); sp(a,12,3,19,5,2,8); sp(a,12,4,19,4,15,eye)
    return outline(a)
for legs,fire in((1,0),(2,0),(0,1)): spr.append(robot(1,10,3,legs,fire,0))
for legs,fire in((1,0),(2,0),(0,1)): spr.append(robot(4,12,1,legs,fire,1))
a=P(); ball(a,11,28,8,4,8,8); ball(a,21,29,7,3,7,1); sp(a,8,25,10,27,4,8); sp(a,18,24,19,27,9,8); sp(a,12,27,14,28,14,3); sp(a,22,27,22,27,14,1); sp(a,25,30,28,31,5,8); sp(a,3,30,5,31,5,8); spr.append(outline(a))
a=P()
for y in range(32):
    for x in range(32):
        d=math.hypot(x-15.5,y-15.5)
        if d<15: a[y,x]=(1<<4|15) if d<7 else (3<<4|14) if d<11 else (3<<4|13) if (x+y)%2 else 0
spr.append(a)
# blaster, 44x44
g=np.zeros((44,44),int)
def gp(x0,y0,x1,y1,l,h): g[y0:y1+1,x0:x1+1]=h<<4|l
for y in range(6,44):                                   # barrel widening towards the viewer
    w=4+(y-6)*9/38; c=21.5
    for x in range(44):
        d=(x-c)/w
        if abs(d)<=1: g[y,x]=8<<4|int(max(1,min(12,10*(1-.75*d*d)-(1.5 if y%9==0 else 0))))
for y in range(14,40): 
    w=1+(y-14)/18; g[y,int(21.5-w):int(22.5+w)+1]=(10<<4|(15 if (y//3)%2 else 13))              # glowing coil
gp(17,3,26,7,5,8); gp(19,4,24,6,1,8); gp(20,0,23,3,9,8)
for y in range(26,44):                                  # gloves
    for x0,x1 in((3+(43-y)//3,13+(43-y)//5),(30-(43-y)//5,40-(43-y)//3)): 
        for x in range(x0,x1+1): 
            if g[y,x]==0 or y>31: g[y,x]=1<<4|int(max(2,9-abs(x-(x0+x1)/2)*1.1-(y%5==0)*2))
f=lambda n,t,a:f"static const {t} {n}[{len(a)}]={{{','.join(map(str,a))}}};\n"
o="/* generated by gen.py */\n#define NTEX %d\n#define MAPN 24\n"%len(tex)
o+="static const uint8_t tex[%d][4096]={\n"%len(tex)+",\n".join("{"+",".join(str(int(t[y,x,1])<<4|int(t[y,x,0])) for x in range(64) for y in range(64))+"}" for t in tex)+"};   /* [x*64+y], hue<<4|luminance */\n"
flat=lambda A:[int(v) for r in A for v in r]
o+=f('tbase','uint8_t',[a for a,b in ids])+f('tpal','uint8_t',[b for a,b in ids])
o+="static const uint8_t pal[%d][256]={\n"%len(pals)+",\n".join("{"+",".join(str(m.get(w>>4,w>>4) if (w&15)<13 else w>>4) for w in range(256))+"}" for m in pals)+"};   /* texel -> hue */\n"
NT=max(len(l['things']) for l in levels); NB=max(len(l['robots']) for l in levels); NR=max(len(l['route']) for l in levels)
o+="#define NIDS %d\n#define NTHINGS %d\n#define NBOTS %d\n#define NLEVELS %d\n#define EXITT %d\n#define BDOOR %d\n#define RDOOR %d\n"%(len(ids),NT,NB,len(levels),EXIT,BDOOR,RDOOR)
o+="typedef struct { uint8_t map[576],fl[576],ce[576],li[576],fk[576],start[3],exit[2],nt,nb,nr,things[NTHINGS*3],robots[NBOTS*3],route[%d],locks[24]; } Level;\nstatic const Level levels[NLEVELS]={\n"%(NR*2)
A=lambda v:"{"+",".join(map(str,v))+"}"
for l in levels:
    lm,lf=lights(l); M=l['M']; cells=[(x,y) for k,x,y in l['things']+l['robots']]
    for k,x,y in l['things']+l['robots']: assert M[y][x]==0 and cells.count((x,y))==1,(k,x,y)
    o+="{"+",".join([A(flat(M)),A(flat(l['F'])),A(flat(l['C'])),A(flat(lm)),A(flat(lf)),A(l['start']),A(l['exit']),str(len(l['things'])),str(len(l['robots'])),str(len(l['route'])),A(flat(l['things'])),A(flat(l['robots'])),A(flat(l['route'])),A(flat(l['lock']))])+"},\n"
o+="};\n"
o+=f('sint','int16_t',[round(16384*math.sin(i*2*math.pi/4096)) for i in range(4096)])
# light 0-39 x texel luminance -> 0-255; 13-15 glow by themselves
sh=[]
for L in range(40):
    for v in range(16): sh.append([200,226,255][v-13] if v>=13 else min(235,round(v/12*235*(.10+.90*(L/39)**.95))))
o+=f('shade','uint8_t',sh)
# Codes for the brightness lines. Some XE machines show every 1 bit of a GTIA pixel with the luminance of COLPF1 (P).
# For P = 0,2..14 list what each code really looks like and mix neighbouring levels by dithering. Row 8: a normal GTIA.
tone=[]
for k in range(9):
    P=k*2; lv=[]
    for v in range(16):
        n=bin(v).count('1'); lv.append(((v*(4-n)+P*n)/4 if k<8 else v, (n*(4-n)/16*(v-P)**2) if k<8 else 0, v))
    keep=[]
    for b,t,v in sorted(lv,key=lambda q:q[1]):                              # calm patterns first
        if all(abs(b-q[0])>=.45 for q in keep): keep.append((b,t,v))
    keep.sort(); keep[0]=(0,0,0) if keep[0][0]<.5 else keep[0]
    for i in range(64):
        T=(i*4+2)/255*15; j=max([q for q in range(len(keep)) if keep[q][0]<=T] or [0])
        if j==len(keep)-1: tone+=[keep[j][2],keep[j][2],0]
        else: tone+=[keep[j][2],keep[j+1][2],int(round(16*(T-keep[j][0])/(keep[j+1][0]-keep[j][0])))]
o+=f('tone','uint8_t',tone)
o+="static const uint8_t spr[%d][1024]={\n"%len(spr)+",\n".join("{"+",".join(str(int(a[y,x])) for x in range(32) for y in range(32))+"}" for a in spr)+"};\n"
o+=f('gun','uint8_t',[int(v) for v in g.flatten()])
font={'A':'7E1111117E','B':'7F49494936','C':'3E41414122','D':'7F4141221C','E':'7F49494941','F':'7F09090901','G':'3E4149497A','H':'7F0808087F','I':'00417F4100','J':'2040413F01','K':'7F08142241','L':'7F40404040','M':'7F020C027F',
'N':'7F0608307F','O':'3E4141413E','P':'7F09090906','R':'7F09192946','S':'4649494931','T':'01017F0101','U':'3F4040403F','W':'3F4038403F','Y':'0708700807','Z':'6151494543','0':'3E5149453E','1':'00427F4000','2':'4261514946','3':'2141454B31',
'4':'1814127F10','5':'2745454539','6':'3C4A494930','7':'0171090503','8':'3649494936','9':'064949291E','>':'007F3E1C08','.':'0060600000','/':'2010080402'}
o+="static const uint8_t font[48][5]={"+",".join("{"+",".join(map(str,bytes.fromhex(font.get(chr(46+i),'0000000000'))))+"}" for i in range(48))+"};   /* columns, from '.' */\n"
open('tab.h','w').write(o)
sh2=np.concatenate([a for a in spr[11:]],1); Image.fromarray(((sh2&15)*17).astype(np.uint8)).resize((sh2.shape[1]*6,192),0).save('spr.png')
im=np.concatenate([np.concatenate([t[...,0]*17 for t in tex[i:i+6]],1) for i in(0,6,12)],0).astype(np.uint8); Image.fromarray(im).resize((1152,576),0).save('tex.png')
for l in levels:
    print()
    for y,r in enumerate(l['M']): print(''.join('.' if v==0 else '+' if v==7 else '#' for v in r),''.join(next(('bemBRd'[[0,1,2,3,4,5].index(k)] if 0 else 'bemBRd'[k] for k,a,b in l['things'] if (a,b)==(x,y)),next(('DGW'[k] for k,a,b in l['robots'] if (a,b)==(x,y)),'.' if v==0 else '#')) for x,v in enumerate(r)))
print(len(tex),'pictures',len(ids),'ids',len(pals),'palettes',[len(l['robots']) for l in levels],[len(l['things']) for l in levels])
