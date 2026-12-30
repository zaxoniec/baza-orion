/* ORION BASE - first-person engine for a 64K Atari XL/XE with an A8PicoCart.
   The Pico casts one ray per column (88x114 pixels, 16 luminances + 16 hues in GTIA modes 9/11)
   and writes the picture into the cartridge window. Integer maths only.
   Positions Q16 (one map cell = 65536), directions Q14, angles 0-4095. */
#include <string.h>
#include "game.h"
#include "tab.h"
#ifdef PICO_ON_DEVICE
#include "hardware/structs/sio.h"
static inline int32_t sdiv(int32_t a,int32_t b){
  sio_hw->div_sdividend=a; sio_hw->div_sdivisor=b;
  __asm volatile("b 1f\n1: b 1f\n1: b 1f\n1: b 1f\n1:");
  return (int32_t)sio_hw->div_quotient; }
#else
static inline int32_t sdiv(int32_t a,int32_t b){ return b?a/b:0; }
#endif
#define W 88
#define H 114
#define HALF 57
#define SIN(a) sint[(a)&4095]
#define COS(a) sint[((a)+1024)&4095]
#define DOOR 7
#define MAXD 16

static uint8_t map0[MAPN*MAPN], mfloor[MAPN*MAPN], mceil[MAPN*MAPN], mlight[MAPN*MAPN], mflick[MAPN*MAPN];   /* the level in play */
static const Level *LV; static int curlev=-1;
static const uint8_t dith[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
static uint8_t L[H][W], U[H][W];              /* luminance 0-255 and hue of every pixel */
static uint8_t lt[MAPN*MAPN];                 /* light per cell, this frame */
static int16_t top[W], bot[W];                /* wall span of every column */
/* everything that makes up a game, so the demo can borrow the screen and give it back */
typedef struct { uint8_t type, hp, t; int x,y; } Thing;                      /* hp 0 = gone */
typedef struct { uint8_t type, hp, st, see, loot, anim, flash; int8_t side; int16_t t; int x,y; } Bot;   /* hp 0 = wreck */
typedef struct { int x,y,dx,dy; uint8_t t,dmg; } Bolt;
#define NBOLT 12
typedef struct { int px,py,ang,walk,hp,ammo,cards,disks,shots,hits,kills,time,total,mode, level, diff, score, combat, ammo0, score0; uint32_t seed,tick; Thing th[NTHINGS]; Bot bot[NBOTS]; Bolt bolt[NBOLT]; int open[MAXD]; } Game;
static Game G, saved;
#define px G.px
#define py G.py
#define ang G.ang
#define walk G.walk
enum { PLAY, DEAD, WON, MENU, END };
enum { IDLE, CHASE, AIM, PAIN };
static int isdemo, hurtdir;
static int bob, muzzle, glow;
static int zb[W];                             /* wall distance per column */
static struct { uint8_t x,y,ew,lock; } door[MAXD]; static int nd;
static uint8_t doorat[MAPN*MAPN];
static int dirx,diry,plx,ply;
int game_us, game_mhz;

static void setlevel(int n){ if(n==curlev) return; curlev=n; LV=&levels[n];
  memcpy(map0,LV->map,sizeof map0); memcpy(mfloor,LV->fl,sizeof mfloor); memcpy(mceil,LV->ce,sizeof mceil); memcpy(mlight,LV->li,sizeof mlight); memcpy(mflick,LV->fk,sizeof mflick);
  nd=0; for(int y=0;y<MAPN;y++) for(int x=0;x<MAPN;x++) if(map0[y*MAPN+x]==DOOR){
    door[nd].x=x; door[nd].y=y; door[nd].ew=map0[y*MAPN+x-1]!=0; door[nd].lock=0; for(unsigned i=0;i<sizeof LV->locks;i+=3) if(LV->locks[i+2]&&LV->locks[i]==x&&LV->locks[i+1]==y) door[nd].lock=LV->locks[i+2]; doorat[y*MAPN+x]=nd++; } }

/* ---- walls: one ray per column ---- */
static void FAST(walls)(int hor){
  for(int c=0;c<W;c++){
    int cam=(2*c-(W-1)), rx=dirx+((plx*cam)>>7), ry=diry+((ply*cam)>>7);     /* Q14 */
    int ax=rx<0?-rx:rx, ay=ry<0?-ry:ry; if(ax<32)ax=32; if(ay<32)ay=32;
    int ddx=sdiv(1<<30,ax), ddy=sdiv(1<<30,ay);                              /* Q16 */
    int mx=px>>16, my=py>>16, sx=rx<0?-1:1, sy=ry<0?-1:1;
    int fx=rx<0?(px&65535):65536-(px&65535), fy=ry<0?(py&65535):65536-(py&65535);
    int tx=(fx>>8)*(ddx>>8), ty=(fy>>8)*(ddy>>8), t=0, side=0, cell=0, u=0, li=lt[my*MAPN+mx], jamb=0;
    for(int n=0;n<48;n++){
      if(tx<ty){ t=tx; tx+=ddx; mx+=sx; side=0; } else { t=ty; ty+=ddy; my+=sy; side=1; }
      int m=my*MAPN+mx; cell=map0[m];
      if(cell==0){ li=lt[m]; jamb=0; continue; }
      if(cell==DOOR){                                                        /* thin sliding door in the middle of its cell */
        int d=doorat[m], ew=door[d].ew;
        if(side==ew){ int th=t+((side?ddy:ddx)>>1), un=side?tx:ty;
          if(th<un){ int p=side?px+(((th>>5)*rx)>>9):py+(((th>>5)*ry)>>9); p&=65535;
            if(p>=G.open[d]){ t=th; u=p-G.open[d]; if(door[d].lock) cell=door[d].lock==1?BDOOR:RDOOR; break; } } }
        li=lt[m]; jamb=1; continue; }
      u=(side?px+(((t>>5)*rx)>>9):py+(((t>>5)*ry)>>9))&65535;
      if(jamb) cell=8;
      break; }
    if(t<2048) t=2048;
    if(cell!=DOOR&&cell!=BDOOR&&cell!=RDOOR&&((side==0&&rx>0)||(side==1&&ry<0))) u=65535-u;            /* never mirrored */
    const uint8_t *tx8=&tex[tbase[cell-1]][(u>>10)<<6], *pl=pal[tpal[cell-1]];
    int h=sdiv(H<<16,t>>1)>>2;                                               /* half height, rows */
    int st=((t>>4)*575)>>6;                                                  /* texture rows per screen row, Q16 */
    int y0=hor-h, y1=hor+h; if(y0<0)y0=0; if(y1>H)y1=H; if(y1<0)y1=0; if(y0>H)y0=H;
    top[c]=y0; bot[c]=y1; zb[c]=t;
    int fog=t>>14; li-=fog>>1; if(side) li-=3; li+=4; if(li<2)li=2; if(li>39)li=39;
    const uint8_t *sh=&shade[li<<4];
    int v=(32<<16)+(y0-hor)*st+(st>>1);
    for(int y=y0;y<y1;y++,v+=st){ int w=tx8[(v>>16)&63]; L[y][c]=sh[w&15]; U[y][c]=pl[w]; } } }

/* ---- floor and ceiling, row by row ---- */
static void FAST(planes)(int hor){
  int rx0=dirx-((plx*(W-1))>>7), ry0=diry-((ply*(W-1))>>7);
  for(int y=0;y<H;y++){
    int d=y<hor?hor-y:y-hor+1, t=sdiv(HALF<<17,2*d-1);                       /* Q16 distance */
    if(t>14<<16) t=14<<16;
    int k=t>>5, x=px+((k*rx0)>>9), z=py+((k*ry0)>>9), dx=(k*(plx>>1))>>14, dz=(k*(ply>>1))>>14;
    dx=(k*plx)>>15; dz=(k*ply)>>15;
    int fog=(t>>15)-4; uint8_t *l=L[y], *h=U[y];
    if(y<hor){                                                               /* ceiling */
      for(int c=0;c<W;c++,x+=dx,z+=dz) if(y<top[c]){
        unsigned m=(unsigned)(z>>16)*MAPN+(x>>16); if(m>=MAPN*MAPN) m=0; int cc=mceil[m];
        int li=lt[m]-fog; if(li<2)li=2; if(li>39)li=39;
        int w=tex[tbase[cc-1]][((x>>10)&63)<<6|((z>>10)&63)]; 
        l[c]=shade[li<<4|(w&15)]; h[c]=w>>4; }
    } else for(int c=0;c<W;c++,x+=dx,z+=dz) if(y>=bot[c]){                   /* polished floor */
        unsigned m=(unsigned)(z>>16)*MAPN+(x>>16); if(m>=MAPN*MAPN) m=0;
        int li=lt[m]-fog; if(li<2)li=2; if(li>39)li=39;
        int id=mfloor[m]-1, w=tex[tbase[id]][((x>>10)&63)<<6|((z>>10)&63)], a=shade[li<<4|(w&15)];
        int r=2*bot[c]-1-y; if(r<0) r=0;                                     /* mirror image of the wall and the lamps */
        int b=L[r][c]; a=(a*5+b*3)>>3; l[c]=a; h[c]=b>150?U[r][c]:pal[tpal[id]][w]; }
  } }

/* ---- billboards ---- */
static void FAST(sprite)(int type,int x,int y,int size,int lift,int hor,int self){   /* size, lift: Q8 of a cell */
  int dx=(x-px)>>6, dy=(y-py)>>6;                                            /* Q10 */
  int z=(dx*dirx+dy*diry)>>8, sd=(dy*dirx-dx*diry)>>8;                       /* Q16 */
  if(z<14000||z>20<<16) return;
  int k=sdiv(61<<20,z>>4);                                                   /* columns per cell, Q8 */
  int cx=W*128+(((sd>>8)*k)>>8), hw=(size*k)>>9;
  int rows=(k*478)>>8;                                                       /* 114/61: rows per cell Q8 */
  int hh=(size*rows)>>8, base=(hor<<8)+(rows>>1)-((lift*rows)>>8);           /* Q8 */
  int x0=(cx-hw)>>8, x1=(cx+hw)>>8, y1=base>>8, y0=(base-hh)>>8; if(hw<64||hh<128) return;
  int su=sdiv(32<<16,2*hw)<<8;                                                /* texel step Q16 per column */
  int sv=sdiv(32<<16,hh)<<8, m=(y>>16)*MAPN+(x>>16), li=self?39:lt[m]+4-(z>>15); if(li<4)li=4; if(li>39)li=39;
  const uint8_t *sh=&shade[li<<4];
  for(int c=x0<0?0:x0;c<=x1&&c<W;c++){ if(z>=zb[c]) continue;
    int u=((c*256+128-(cx-hw))>>4)*(su>>8)>>12; if(u<0||u>31) continue; const uint8_t*t=&spr[type][u<<5];
    int a=y0<0?0:y0, v=((a*256+128-(base-hh))>>4)*(sv>>8)<<4;                 /* Q16 */
    for(int r=a;r<=y1;r++,v+=sv){ int q=v>>16; if(q<0) continue; if(q>31) break; int w=t[q]; if(!w) continue;
      if(r<H){ L[r][c]=sh[w&15]; U[r][c]=w>>4; }
      if(!self&&!lift){ int n=2*y1+1-r; if(n>=0&&n<H&&n>=bot[c]){ L[n][c]=(L[n][c]*3+sh[w&15])>>2; if((w&15)>8) U[n][c]=w>>4; } } } } }

#define NDRAW (NTHINGS+NBOTS+NBOLT)
static void FAST(things_draw)(int hor,uint32_t v){
  static int o[NDRAW], d[NDRAW]; int n=0;                                    /* far to near */
  for(int i=0;i<NDRAW;i++){ int x,y;
    if(i<NTHINGS){ Thing*t=&G.th[i]; if(!t->hp&&!t->t) continue; x=t->x; y=t->y; }
    else if(i<NTHINGS+NBOTS){ if(G.bot[i-NTHINGS].type==255) continue; x=G.bot[i-NTHINGS].x; y=G.bot[i-NTHINGS].y; }
    else { Bolt*b=&G.bolt[i-NTHINGS-NBOTS]; if(!b->t) continue; x=b->x; y=b->y; }
    int z=((x-px)>>8)*(dirx>>6)+((y-py)>>8)*(diry>>6); if(z<=0) continue;
    int j=n++; while(j>0&&d[j-1]<z){ d[j]=d[j-1]; o[j]=o[j-1]; j--; } d[j]=z; o[j]=i; }
  for(int k=0;k<n;k++){ int i=o[k];
    if(i>=NTHINGS+NBOTS){ Bolt*b=&G.bolt[i-NTHINGS-NBOTS]; sprite(20,b->x,b->y,52+(v&2)*6,112,hor,1); continue; }
    if(i>=NTHINGS){ Bot*b=&G.bot[i-NTHINGS];
      if(!b->hp){ if(b->t){ int f=3-(b->t-1)/6; sprite(6+(f<0?0:f),b->x,b->y,b->type==2?420:300,b->type?20:60,hor,1); }
        else sprite(19,b->x,b->y,b->type==2?190:b->type?150:110,0,hor,0); continue; }
      int f=b->st==AIM, w=(b->anim>>3)&1;
      if(b->type==0) sprite(11+f,b->x,b->y,132,78+((SIN(v*40+i*900)*12)>>14),hor,b->flash);
      else sprite((b->type==1?13:16)+(f?2:w),b->x,b->y,b->type==1?196:238,0,hor,b->flash);
      continue; }
    Thing*t=&G.th[i];
    if(t->t){ int f=3-(t->t-1)/6; if(f<0)f=0; sprite(6+f,t->x,t->y,330,0,hor,1); continue; }
    int hover=t->type==3||t->type==4||t->type==5;
    static const uint8_t sz[6]={150,96,100,110,110,84};
    sprite(t->type,t->x,t->y,sz[t->type],hover?40+((SIN(v*48+i*700)*14)>>14):0,hor,hover); } }
static int spx,spy,spt;                                                      /* spark where a shot hit the wall */

static void FAST(weapon)(int li){
  int sway=(SIN(walk/2)*3)>>14, y0=H-36+(((SIN(walk)<0?-SIN(walk):SIN(walk))*3)>>14)+(muzzle>4?6:muzzle>0?3:0), x0=W/2-22+sway;
  li+=muzzle*3; if(li<14)li=14; if(li>39)li=39; const uint8_t*sh=&shade[li<<4];
  if(muzzle>3) for(int y=-9;y<=5;y++) for(int x=-6;x<=6;x++){ int r=x*x*3+y*y, yy=y0+y, xx=x0+22+x; if(r<78+(x*7&15)&&yy>=0){ L[yy][xx]=r<30?255:215; U[yy][xx]=r<30?10:9; } }
  for(int y=0;y<44&&y0+y<H;y++) for(int x=0;x<44;x++){ int w=gun[y*44+x]; if(w){ L[y0+y][x0+x]=sh[w&15]; U[y0+y][x0+x]=w>>4; } }
  if(muzzle<4){ L[HALF][W/2]=255; U[HALF][W/2]=12; } }

/* ---- mini map ---- */
static void minimap(void){
  for(int y=0;y<MAPN;y++) for(int x=0;x<MAPN;x++){ int m=map0[y*MAPN+x]; uint8_t*l=&L[4+y*2][W-4-MAPN+x], *h=&U[4+y*2][W-4-MAPN+x];
    int a=m==0?24:m==DOOR?200:120, b=m==DOOR?1:8; if(m==DOOR){ int k=door[doorat[y*MAPN+x]].lock; if(k) b=k==1?9:3; } if(m==EXITT){ a=255; b=12; }
    for(int k=0;k<NBOTS;k++){ Bot*q=&G.bot[k]; if(q->hp&&q->st&&q->x>>16==x&&q->y>>16==y){ a=230; b=3; } }
    if(x==px>>16&&y==py>>16){ a=255; b=12; }
    l[0]=l[W]=a; h[0]=h[W]=b; } }

/* ---- big letters painted over the picture: sx, sy = size of a dot ---- */
static int wide(const char*s,int sx){ int n=0; while(*s++) n++; return n*6*sx-sx; }
static void dot(int x,int y,int sx,int sy,int l,int h){ for(int b=0;b<sy;b++) for(int a=0;a<sx;a++) if((unsigned)(x+a)<W&&(unsigned)(y+b)<H){ L[y+b][x+a]=l; U[y+b][x+a]=h; } }
static void big(const char*s,int x,int y,int sx,int sy,int l,int h,int metal){
  if(x<0) x=(W-wide(s,sx))/2;
  for(int pass=0;pass<2;pass++){ int cx=x+(pass?0:1), cy=y+(pass?0:1);
    for(const char*p=s;*p;p++,cx+=6*sx){ if(*p<46||*p>93) continue; const uint8_t*f=font[*p-46];
      for(int c=0;c<5;c++) for(int q=0;q<7;q++) if(f[c]>>q&1){ if(!pass) dot(cx+c*sx,cy+q*sy,sx,sy,0,0);
        else if(!metal) dot(cx+c*sx,cy+q*sy,sx,sy,l,h);
        else for(int b=0;b<sy;b++){ int k=(q*sy+b)*16/(7*sy); static const uint8_t g[16]={255,240,225,205,185,165,140,110,60,120,150,175,200,220,235,250}; dot(cx+c*sx,cy+q*sy+b,sx,1,g[k],k<8?9:1); } } } } }
static void dim(int y0,int y1,int k){ for(int y=y0;y<y1;y++) for(int c=0;c<W;c++) L[y][c]=(L[y][c]*k)>>3; }

/* ---- display program: display list and kernel in the window ---- */
#define PMEAN 90
#define PMAX 50
#define PADD 0
#define HDIV 20
#define HMAX 8
#define TXT 0x3E00
#define MARK 0x3E3F
static uint16_t row_adr(int l){ return 0x1000+l*48+(l/85)*16; }              /* never crosses 4K */
static uint8_t *K; static int pokey_ofs, line_ofs;
static void k3(int o,int a){ *K++=o; *K++=a; *K++=a>>8; }
static void ki(int o,int v){ *K++=o; *K++=v; }
static void build(uint8_t *w,int sw){                                        /* sw: hue line above the bright line */
  uint8_t *d=w;
  for(int i=0;i<H*2;i++){ int a=0x8000+row_adr(i); if(i%85) *d++=0x0F; else { *d++=0x4F; *d++=a; *d++=a>>8; } }
  *d++=0x10; *d++=0x42; *d++=(0x8000+TXT)&255; *d++=(0x8000+TXT)>>8; *d++=0x41; *d++=0; *d++=0x80;
  K=w+0x100;
  ki(0xA9,0x00); k3(0x8D,0xD402); ki(0xA9,0x80); k3(0x8D,0xD403);
  ki(0xA9,0xE0); k3(0x8D,0xD409); ki(0xA9,0x02); k3(0x8D,0xD401);
  ki(0xA9,0x00); k3(0x8D,0xD018); k3(0x8D,0xD01A); ki(0xA9,0x0C); k3(0x8D,0xD017);
  pokey_ofs=K-w; for(int i=0;i<9;i++){ ki(0xA9,0); k3(0x8D,0xD200+i); }
  ki(0xA9,0x23); k3(0x8D,0xD400); ki(0xA2,0x00); ki(0xA0,0xC0);
  k3(0xAD,0xD40B); ki(0xC9,3); ki(0xD0,0xF9); k3(0x8D,0xD40A); k3(0x8D,0xD40A);
  line_ofs=K-w;                                                              /* 30 bytes per picture row: 14 hue line, 16 bright line */
  for(int i=0;i<H*2;i++){
    if((i^sw)&1){ k3(0x8C,0xD01B); ki(0xA9,0x06); k3(0x8D,0xD01A); k3(0x8D,0xD017); }                  /* hue line    */
    else        { ki(0xA9,0x40); k3(0x8D,0xD01B); k3(0x8E,0xD01A); ki(0xA9,0x08); k3(0x8D,0xD017); }   /* bright line */
    k3(0x8D,0xD40A); }
  k3(0x8E,0xD01B); k3(0x8E,0xD01A); ki(0xA9,0x0C); k3(0x8D,0xD017); k3(0x4C,0x0600);
  w[MARK]=sw; }
void game_window_init(uint8_t *w){ build(w,0); }

/* COLPF1 should not matter in GTIA modes, but on some XE machines every 1 bit of a pixel is shown with its luminance.
   So it is set on every line: on hue lines to the luminance of the line, on bright lines to a value that suits the row,
   and the pixel codes are chosen for what they really look like (table tone). xe=0: codes for a normal GTIA. */
static int xe=1;                                                             /* chosen on the title screen */
static void FAST(output)(uint8_t *w,int sw){
  for(int y=0;y<H;y++){
    uint8_t *pl=w+row_adr(2*y+sw)+2, *ph=w+row_adr(2*y+1-sw)+2; const uint8_t *di=dith[y&3], *l=L[y], *h=U[y]; int sum=0, top=0;
    for(int x=0;x<W;x+=2){ int a=l[x]; sum+=a; if(a>top) top=a; }
    int p=(PMEAN*(sum/(W/2))+PMAX*top+PADD)>>12; if(p>7) p=7; if(p<0) p=0;
    const uint8_t *tn=&tone[(xe?p:8)*192];
    for(int x=0;x<W;x+=2){
      int a=l[x], b=l[x+1], da=di[x&3], db=di[(x+1)&3];
      const uint8_t *s=tn+(a>>2)*3, *t=tn+(b>>2)*3;
      *pl++=s[s[2]>da]<<4|t[t[2]>db];
      *ph++=(a>4+da*2?h[x]:0)<<4|(b>4+db*2?h[x+1]:0); }
    int hl=(sum/(W/2))/HDIV; if(hl<2) hl=2; if(hl>HMAX) hl=HMAX;
    uint8_t *k=w+line_ofs+y*30; if(sw){ k[4]=hl&14; k[14+9]=p*2; } else { k[16+4]=hl&14; k[9]=p*2; } } }

/* ---- sound ---- */
enum { S_NONE, S_SHOT, S_BOOM, S_TAKE, S_CARD, S_DENY, S_EMPTY, S_WIN, S_HURT };
static int hiss, step, sfx, sfxt, bots, bott;                                /* bots: robot voice 1 alarm 2 shot */
static void play(int n){ if(sfx==S_WIN&&sfxt) return; if(n==S_SHOT&&sfx==S_BOOM&&sfxt>30) return; sfx=n; sfxt=0; static const uint8_t len[9]={0,14,56,14,30,18,5,90,12}; sfxt=len[n]; }
/* title tune: bass, broken chords, melody, drums; one step = 7 frames */
static uint32_t mus;                                                         /* frames since the tune began */
static void tune(uint8_t*r){
  static const uint8_t bass[4]={37,48,43,51}, arp[4][3]={{144,121,96},{182,144,121},{162,128,108},{193,162,128}};
  static const uint8_t lead[64]={47,0,0,60,64,0,72,0, 72,0,60,0,45,0,47,0, 53,0,0,64,81,0,64,0, 47,0,0,0,64,0,0,0,
                                 72,0,60,47,47,53,60,0, 45,0,47,60,72,0,60,0, 53,0,47,0,53,64,81,0, 64,0,0,0,96,0,0,0};
  static int note,age; int st=mus/7, f=mus%7, bar=(st>>3)&3, q=st&7; if(!mus){ note=0; age=0; }
  static const uint8_t bp[8]={1,0,1,1,0,1,1,0}, oct[4]={18,48,21,25}; if(bp[q]){ r[0]=q==6?oct[bar]:bass[bar]; r[1]=0xC0|(8-f); }
  r[2]=arp[bar][(st+(st>>1))%3]>>((st>>2)&1); r[3]=0xA0|(f<4?4-(f>>1):2);
  if(st>=32){ if(f==0){ int n=lead[st&63]; if(n){ note=n; age=0; } } int a=8-(age>>2); if(a<2) a=2; if(note){ r[4]=note+(age>14&&(age&4)?1:0); r[5]=0xA0|a; } age++; }
  if(q==0||q==5){ if(f<4){ r[6]=20+f*40; r[7]=0xC0|(10-f*2); } } else if(q==4){ r[6]=6+f; r[7]=0x80|(f<5?9-f*2:0); } else if(f<2) { r[6]=1; r[7]=0x80|(3-f); }
  mus++; }
static int bvol=9;
static void sound(uint8_t *k,uint32_t v){
  uint8_t r[9]={0};
  if(G.mode==MENU){ tune(r); if(sfxt>0){ r[4]=sfx==S_CARD?30:50; r[5]=0xA0|(sfxt>9?9:sfxt); } for(int i=0;i<9;i++) k[i*5+1]=r[i]; return; }
  mus=0;
  if(G.combat&&G.mode==PLAY){ static const uint8_t b[8]={37,37,0,37,48,0,43,51}; int n=b[(v/9)&7], f=v%9; if(n){ r[0]=n; r[1]=0xC0|(f<6?7-f:1); } }   /* robots about */
  else { r[0]=220+((v>>5)&3); r[1]=0xC2; int t=v%200; if(t<24){ r[0]=t<12?103:97; r[1]=0xC0|(5-(t%12>>2)); } }                          /* hum and a slow pulse */
  if(((v>>4)%23)==3){ r[2]=28+(v&4); r[3]=0xA0|(3-((v&15)>>2)); }            /* a console far away */
  if(bott>0){ if(bots==1){ r[2]=(bott&4)?50:36; r[3]=0xA0|bvol; } else { r[2]=12+(16-bott)*4; r[3]=0x40|(bott>bvol?bvol:bott); } }
  if(hiss>0){ r[4]=8+hiss/3; r[5]=0x80|(hiss>12?7:hiss>>1); }                /* door */
  if(step>0){ r[6]=70-step*4; r[7]=0x80|step; }                              /* footsteps */
  if(sfxt>0){ int t=sfxt; static const uint8_t win[6]={121,96,81,60,47,40};
    switch(sfx){
    case S_SHOT: r[4]=8+(14-t)*5; r[5]=0xA0|(t>12?12:t); r[6]=2+(14-t); r[7]=0x80|(t>>1); break;
    case S_BOOM: r[4]=30+(56-t); r[5]=0x80|(t>28?15:t>>1); r[6]=180-t*2; r[7]=0xC0|(t>>2); break;
    case S_TAKE: r[4]=t>9?60:t>4?47:40; r[5]=0xA9; break;
    case S_CARD: r[4]=(t&4)?40:30; r[5]=0xA0|(t>9?9:t); break;
    case S_DENY: r[4]=t>9?200:240; r[5]=0xC9; break;
    case S_EMPTY: r[4]=90; r[5]=0xA6; break;
    case S_WIN: r[4]=win[(90-t)/12<5?(90-t)/12:5]; r[5]=0xA0|(t>10?10:t); r[6]=r[4]*2; r[7]=0xA6; break;
    case S_HURT: r[4]=160-t*4; r[5]=0xC0|t; break; }
    }
  for(int i=0;i<9;i++) k[i*5+1]=r[i]; }

/* ---- game ---- */
static const char *msg; static int msgt, hurt, cool, deny;
static void say(const char*m){ msg=m; msgt=130; }
static int fcell=-1;                                                         /* cell for which the robots' map is valid */
static const uint8_t ammo1[3]={45,30,20}, hurtk[3]={5,8,11}; static const int8_t slow[3]={12,0,-6}; static const int16_t calm[3]={45,0,-20};
static void newgame(int level,int diff,int ammo,int score){ setlevel(level); memset(&G,0,sizeof G); G.level=level; G.diff=diff; G.score=G.score0=score; if(ammo<ammo1[diff]) ammo=ammo1[diff]; G.ammo0=G.ammo=ammo;
  px=(LV->start[0]<<16)+32768; py=(LV->start[1]<<16)+32768; ang=LV->start[2]*16; G.hp=100;
  for(int i=0;i<NTHINGS;i++){ Thing*t=&G.th[i]; const uint8_t*things=LV->things; if(i>=LV->nt){ t->type=255; continue; } t->type=things[i*3]; t->x=(things[i*3+1]<<16)+32768; t->y=(things[i*3+2]<<16)+32768; t->hp=t->type?1:2; }
  static const uint8_t bh[3]={2,4,12};
  for(int i=0;i<NBOTS;i++){ Bot*b=&G.bot[i]; const uint8_t*robots=LV->robots; if(i>=LV->nb){ b->type=255; continue; } b->type=robots[i*3]; b->x=(robots[i*3+1]<<16)+32768; b->y=(robots[i*3+2]<<16)+32768; b->hp=bh[b->type]; b->side=i&1?1:-1; b->loot=1; }
  G.seed=12345+level; fcell=-1; bott=0;
  muzzle=glow=hurt=cool=spt=0; }
static int solid(int x,int y){ int m=(y>>16)*MAPN+(x>>16), c=map0[m]; if(!c) return 0; return c!=DOOR||G.open[doorat[m]]<52000; }
static int barrel(int x,int y){ for(int i=0;i<NTHINGS;i++){ Thing*t=&G.th[i]; if(t->type||!t->hp) continue; int a=(t->x-x)>>8,b=(t->y-y)>>8; if(a*a+b*b<118*118){
    int c=(t->x-px)>>8,d=(t->y-py)>>8; if(a*a+b*b<c*c+d*d) return 1; } }
  for(int i=0;i<NBOTS;i++){ Bot*t=&G.bot[i]; if(!t->hp) continue; int a=(t->x-x)>>8,b=(t->y-y)>>8,R=t->type==2?140:110; if(a*a+b*b<R*R){
    int c=(t->x-px)>>8,d=(t->y-py)>>8; if(a*a+b*b<c*c+d*d) return 1; } } return 0; }
static void move(int dx,int dy){ const int R=17000;
  int x=px+dx, ex=x+(dx>0?R:-R); if(dx&&!solid(ex,py-R)&&!solid(ex,py+R)&&!barrel(x,py)) px=x;
  int y=py+dy, ey=y+(dy>0?R:-R); if(dy&&!solid(px-R,ey)&&!solid(px+R,ey)&&!barrel(px,y)) py=y; }
static void damage(int n,int x,int y){ if(G.mode!=PLAY) return; n=isdemo?(n+1)/2:(n*hurtk[G.diff]+7)>>3; G.hp-=n; hurt=10; if(sfx!=S_BOOM||sfxt<30) play(S_HURT);
  int a=(x-px)>>8, b=(y-py)>>8, z=(a*dirx+b*diry)>>8, q=(b*dirx-a*diry)>>8; hurtdir=q>(z<0?-z:z)?1:-q>(z<0?-z:z)?-1:0;
  if(G.hp<=0){ G.hp=0; G.mode=DEAD; G.time=0; } }
static int rnd(int n){ G.seed=G.seed*1103515245u+12345u; return (int)((G.seed>>16)%(unsigned)n); }
static uint8_t pdist[MAPN*MAPN];
static void wake(Bot*b){ if(b->hp&&b->st==IDLE){ b->st=CHASE; b->t=12+rnd(25); if(!bott){ bots=1; bott=20; } } }
static void noise(int r){ for(int i=0;i<NBOTS;i++){ Bot*b=&G.bot[i]; if(pdist[(b->y>>16)*MAPN+(b->x>>16)]<=r) wake(b); } }
static void hitbot(Bot*b,int n){ if(!b->hp||b->type==255) return; wake(b); b->flash=4;
  if(b->hp>n){ b->hp-=n; if(b->type<2||rnd(4)==0){ b->st=PAIN; b->t=b->type?9:14; } return; }
  b->hp=0; b->t=24; b->flash=0; G.kills++; { static const uint16_t p[3]={50,100,500}; G.score+=p[b->type]; } glow=12; play(S_BOOM); if(b->type==2) say("STRAZNIK ZNISZCZONY"); }
static void explode(int i){ Thing*t=&G.th[i]; if(!t->hp) return; t->hp=0; t->t=24; glow=20; fcell=-1; play(S_BOOM); noise(8);
  int a=(t->x-px)>>8, b=(t->y-py)>>8, d=a*a+b*b; if(d<512*512) damage(d<256*256?45:d<384*384?25:10,t->x,t->y);
  for(int k=0;k<NBOTS;k++){ Bot*q=&G.bot[k]; a=(t->x-q->x)>>8; b=(t->y-q->y)>>8; d=a*a+b*b; if(d<450*450) hitbot(q,d<300*300?6:3); }
  for(int k=0;k<NTHINGS;k++){ Thing*q=&G.th[k]; if(q->type||!q->hp) continue; a=(t->x-q->x)>>8; b=(t->y-q->y)>>8; if(a*a+b*b<400*400&&q->hp<9) q->hp=9; } }   /* 9: fuse lit */
static int aim(void){ int best=-1,bz=zb[W/2];                                /* what is in the cross-hair: barrel, or robot + NTHINGS */
  for(int i=0;i<NTHINGS+NBOTS;i++){ int x,y,r=15000;
    if(i<NTHINGS){ Thing*t=&G.th[i]; if(t->type||!t->hp) continue; x=t->x; y=t->y; }
    else { Bot*b=&G.bot[i-NTHINGS]; if(!b->hp) continue; x=b->x; y=b->y; r=b->type==2?27000:19000; }
    int dx=(x-px)>>6, dy=(y-py)>>6, z=(dx*dirx+dy*diry)>>8, s=(dy*dirx-dx*diry)>>8; if(s<0)s=-s; if(z>0&&z<bz&&s<r){ bz=z; best=i; } } return best; }
static void fire(void){ if(cool) return; cool=13;
  if(!G.ammo){ play(S_EMPTY); say("BRAK ENERGII DO BLASTERA"); return; }
  G.ammo--; G.shots++; muzzle=8; play(S_SHOT); noise(7); int i=aim();
  if(i>=NTHINGS){ Bot*b=&G.bot[i-NTHINGS]; G.hits++; spx=b->x-dirx; spy=b->y-diry; hitbot(b,1); }
  else if(i>=0){ G.hits++; Thing*t=&G.th[i]; if(t->hp<9&&--t->hp==0){ t->hp=1; explode(i); } spx=t->x-dirx; spy=t->y-diry; }
  else { int t=(zb[W/2]-4000)>>5; spx=px+((t*dirx)>>9); spy=py+((t*diry)>>9); }
  spt=8; }
static void pickup(void){ for(int i=0;i<NTHINGS;i++){ Thing*t=&G.th[i]; if(!t->type||!t->hp) continue;
    int a=(t->x-px)>>8,b=(t->y-py)>>8; if(a*a+b*b>120*120) continue;
    switch(t->type){
    case 1: if(G.ammo>=99) continue; G.ammo+=15; if(G.ammo>99)G.ammo=99; say("OGNIWA ENERGII"); play(S_TAKE); break;
    case 2: if(G.hp>=100) continue; G.hp+=30; if(G.hp>100)G.hp=100; say("APTECZKA"); play(S_TAKE); break;
    case 3: G.cards|=1; say("MASZ NIEBIESKA KARTE DOSTEPU"); play(S_CARD); break;
    case 4: G.cards|=2; say("MASZ CZERWONA KARTE DOSTEPU"); play(S_CARD); break;
    case 5: G.disks++; G.score+=250; say("DYSK Z DANYMI"); play(S_TAKE); break; }
    t->hp=0; fcell=-1; }
  for(int i=0;i<NBOTS;i++){ Bot*b=&G.bot[i]; if(b->type==255||b->hp||b->t||!b->loot||G.ammo>=99) continue; int a=(b->x-px)>>8,c=(b->y-py)>>8; if(a*a+c*c>130*130) continue;
    { static const uint8_t lo[3]={3,6,20}; G.ammo+=lo[b->type]; } if(G.ammo>99)G.ammo=99; b->loot=0; say("ENERGIA Z WRAKU ROBOTA"); play(S_TAKE); } }

/* way back to the tour from anywhere: distance of every cell to the target */
static uint8_t dist[MAPN*MAPN], shut[MAPN*MAPN];                              /* shut: closed to robots */
static void flood_to(uint8_t*dist,int tx,int ty,int bot){ static uint16_t q[MAPN*MAPN]; int a=0,b=0; memset(dist,255,MAPN*MAPN);
  q[b++]=ty*MAPN+tx; dist[ty*MAPN+tx]=0; static const int nb[4]={1,-1,MAPN,-MAPN};
  while(a<b){ int m=q[a++]; for(int i=0;i<4;i++){ int n=m+nb[i]; if(dist[n]==255&&(map0[n]==0||map0[n]==DOOR)&&!(bot&&shut[n])){ dist[n]=dist[m]<250?dist[m]+1:250; q[b++]=n; } } } }
static void flood(int x,int y){ flood_to(dist,x,y,1); if(dist[(py>>16)*MAPN+(px>>16)]==255) flood_to(dist,x,y,0); }   /* round the barrels if possible */
static int goal=-1;                                                          /* demo: cell it walks to */

/* ---- robots ---- */
static int len(int a,int b){ if(a<0)a=-a; if(b<0)b=-b; return a>b?a+(b*3>>3):b+(a*3>>3); }
static int los(int x,int y){ int a=px-x,b=py-y,n=(len(a,b)>>14)+1; a=sdiv(a,n); b=sdiv(b,n); while(--n>0){ x+=a; y+=b; if(solid(x,y)) return 0; } return 1; }
static int blocked(Bot*b,int x,int y){                                       /* only moves that bring it closer to something are refused */
  for(int i=-1;i<NTHINGS+NBOTS;i++){ int ox,oy,R=125;
    if(i<0){ ox=px; oy=py; R=150; } else if(i<NTHINGS){ Thing*t=&G.th[i]; if(t->type||!t->hp) continue; ox=t->x; oy=t->y; }
    else { Bot*q=&G.bot[i-NTHINGS]; if(q==b||!q->hp) continue; ox=q->x; oy=q->y; R=150; }
    int p=(ox-x)>>8,q=(oy-y)>>8; if(p>R||p<-R||q>R||q<-R||p*p+q*q>=R*R) continue; int c=(ox-b->x)>>8,d=(oy-b->y)>>8; if(p*p+q*q<c*c+d*d) return 1; }
  return 0; }
static int botmove(Bot*b,int dx,int dy){ const int R=15000; int ok=0;
  int x=b->x+dx, ex=x+(dx>0?R:-R); if(dx&&!solid(ex,b->y-R)&&!solid(ex,b->y+R)&&!blocked(b,x,b->y)){ b->x=x; ok=dx<0?-dx:dx; }
  int y=b->y+dy, ey=y+(dy>0?R:-R); if(dy&&!solid(b->x-R,ey)&&!solid(b->x+R,ey)&&!blocked(b,b->x,y)){ b->y=y; ok+=dy<0?-dy:dy; }
  return ok; }
static void botgo(Bot*b,int dx,int dy,int v){ int l=len(dx,dy)>>8; if(l<8) return; botmove(b,sdiv(dx>>4,l)*v>>4,sdiv(dy>>4,l)*v>>4); }
static void shoot_bolt(Bot*b,int spread){ for(int i=0;i<NBOLT;i++){ Bolt*q=&G.bolt[i]; if(q->t) continue;
    static const uint8_t dm[3]={6,9,12}; int dx=(px-b->x)>>6, dy=(py-b->y)>>6, l=len(dx,dy)>>4; if(l<1) l=1;
    int e=spread+rnd(41)-20, sx=dx-((dy*e)>>8), sy=dy+((dx*e)>>8);
    int v=(b->type==0?5200:6000)-slow[G.diff]*70; q->dx=sdiv(sx*(v>>4),l); q->dy=sdiv(sy*(v>>4),l); q->x=b->x+q->dx*3; q->y=b->y+q->dy*3; q->t=180; q->dmg=dm[b->type]; { int d=len(px-b->x,py-b->y)>>16; bvol=d>9?2:11-d; } bots=2; bott=16; return; } }
static void robots_tick(void){
  int cell=(py>>16)*MAPN+(px>>16)+(G.cards<<16);
  if(cell!=fcell){ if(fcell<0||(cell^fcell)>>16) goal=-1; fcell=cell; memset(shut,0,sizeof shut); for(int k=0;k<nd;k++) if(door[k].lock&&!(G.cards&door[k].lock)) shut[door[k].y*MAPN+door[k].x]=1;
    for(int k=0;k<NTHINGS;k++) if(!G.th[k].type&&G.th[k].hp) shut[(G.th[k].y>>16)*MAPN+(G.th[k].x>>16)]=1;
    flood_to(pdist,px>>16,py>>16,1); }
  Bot*e=&G.bot[G.tick++%NBOTS]; if(e->hp&&e->type<3) e->see=len(px-e->x,py-e->y)<(9<<16)&&los(e->x,e->y);
  static const uint8_t wind[3]={26,24,20}; static const int16_t rest[3]={70,60,45}, spd[3]={1500,1150,850};
  for(int i=0;i<NBOTS;i++){ Bot*b=&G.bot[i]; if(b->t) b->t--; if(b->flash) b->flash--; if(!b->hp) continue; if(b->st!=IDLE&&b->see) G.combat=200;
    int dx=px-b->x, dy=py-b->y, d=len(dx,dy), v=spd[b->type];
    switch(b->st){
    case IDLE: if(b->see) wake(b); break;
    case PAIN: if(!b->t){ b->st=CHASE; b->t=10+rnd(20); } break;
    case AIM: if(!b->t){ if(los(b->x,b->y)){ if(b->type==2){ shoot_bolt(b,-50); shoot_bolt(b,50); } shoot_bolt(b,0); } b->st=CHASE; b->t=rest[b->type]+calm[G.diff]/2+rnd(50); } break;
    case CHASE: { b->anim++;
      if(!b->t&&b->see){ if(d<(7<<16)&&los(b->x,b->y)){ b->st=AIM; b->t=wind[b->type]+slow[G.diff]; break; } }
      if(b->see&&d<(b->type==0?170000:210000)){                              /* close enough: side-step, drones faster */
        int x=b->x,y=b->y; if(d<90000) botgo(b,-dx,-dy,v); else botgo(b,-dy*b->side,dx*b->side,b->type==0?v:v>>1);
        if((x==b->x&&y==b->y)||rnd(150)==0) b->side=-b->side; break; }
      int m=(b->y>>16)*MAPN+(b->x>>16), q=m; static const int nb[4]={1,-1,MAPN,-MAPN};
      for(int k=0;k<4;k++) if(pdist[m+nb[k]]<pdist[q]) q=m+nb[k];
      if(q!=m) botgo(b,((q%MAPN)<<16)+32768-b->x,((q/MAPN)<<16)+32768-b->y,v); } break; } }
  for(int i=0;i<NBOLT;i++){ Bolt*q=&G.bolt[i]; if(!q->t) continue; q->t--; q->x+=q->dx; q->y+=q->dy;
    if(solid(q->x,q->y)){ q->t=0; continue; }
    int a=(q->x-px)>>8,b=(q->y-py)>>8; if(a*a+b*b<75*75){ q->t=0; damage(q->dmg,q->x-q->dx*8,q->y-q->dy*8); continue; }
    for(int k=0;k<NTHINGS;k++){ Thing*t=&G.th[k]; if(t->type||!t->hp) continue; a=(q->x-t->x)>>8; b=(q->y-t->y)>>8; if(a*a+b*b<70*70){ q->t=0; if(t->hp<9) t->hp=9; break; } } } }

static uint32_t lastv; static int vturn, vfwd, vside, idle, showmap, wp, was, held;
static void text(uint8_t *p,const char*s){ while(*s){ uint8_t c=*s++; *p++=c<32?c+64:c<96?c-32:c; } }
static void num(uint8_t *p,int v){ if(v>=100) p[0]=16+v/100; if(v>=10) p[1]=16+v/10%10; p[2]=16+v%10; }
static void digits(uint8_t*p,int v,int n){ while(n--){ p[n]=16+v%10; v/=10; } }
static const char*const sector2[NLEVELS]={"CENTRUM","LABORATORIA","HANGAR"};
static int record, sel=1, intro, demolev, quit;
static void backdrop(int lev){ newgame(lev,sel,0,0); G.mode=MENU; showmap=0; msgt=0; vfwd=vturn=vside=0; }
static void begin(int lev,int diff,int ammo,int score){ newgame(lev,diff,ammo,score); intro=140; vfwd=vturn=vside=0; msgt=0; showmap=0; wp=0; goal=-1; }

void FAST(game_frame)(uint8_t *w,uint32_t vbl,uint8_t kb,int fps){
  int dt=vbl-lastv; lastv=vbl; if(dt>6) dt=6;
  static uint8_t old; int start=0;
  int raw=kb, mkey=(kb&12)==12, space=(kb&3)==3; if(mkey&&(old&12)!=12&&G.mode==PLAY) showmap^=1;
  if(space) kb=(kb&~3)|0x10; if(mkey) kb&=~12;
  int hit=kb&~old; old=kb;                                                   /* keys that have just gone down */
  if(!LV) backdrop(0);
  if(raw){ if(was){ G=saved; setlevel(G.level); fcell=-1; bott=0; vfwd=vturn=vside=0; msgt=intro=0; was=0; held=1; } idle=0; } else { held=0; if(idle<1400) idle+=dt; }
  if(held) kb=hit=0;                                                         /* the key that ends the demo does nothing else */
  int demo=was||idle>=(G.mode==MENU?1000:1400); isdemo=demo;
  if(demo&&!was){ saved=G; begin(demolev%NLEVELS,1,0,0); demolev++; } was=demo;
  if((kb&0x60)==0x60&&G.mode!=MENU){ quit+=dt; kb&=~0x60; if(quit>25){ backdrop(G.level); quit=0; } } else quit=0;
  if(G.mode==MENU){ G.time+=dt; ang+=dt*2; int lev=G.level;
    if(hit&1&&sel>0){ sel--; play(S_TAKE); } if(hit&2&&sel<2){ sel++; play(S_TAKE); }
    if(hit&4) lev=(lev+NLEVELS-1)%NLEVELS; if(hit&8) lev=(lev+1)%NLEVELS; if(lev!=G.level){ backdrop(lev); play(S_TAKE); }
    if(hit&0x20){ xe^=1; play(S_TAKE); }                                     /* SELECT: kind of GTIA */
    if(sfxt) sfxt-=sfxt<dt?sfxt:dt;
    if(hit&0x10){ begin(G.level,sel,0,0); play(S_CARD); held=1; } start=1; }
  else if(G.mode!=PLAY){ G.time+=dt; if(!demo&&G.score>record) record=G.score;
    if(demo&&G.time>300){ G=saved; setlevel(G.level); fcell=-1; msgt=0; was=0; idle=0; isdemo=0; start=1; }   /* show over */
    else if(G.time>60&&hit&0x10){ start=held=1;
      if(G.mode==DEAD) begin(G.level,G.diff,G.ammo0,G.score0);
      else if(G.mode==END) backdrop(0);
      else if(G.level+1<NLEVELS) begin(G.level+1,G.diff,G.ammo,G.score);
      else { G.mode=END; G.time=0; play(S_WIN); } }
    kb=0; }
  for(int i=0;i<dt&&!start;i++){
    int f=0,s=0,r=0,shoot=0;
    if(G.mode==PLAY){ G.time++;
    if(!demo){ f=(kb&0x81?1:0)-(kb&2?1:0); r=(kb&8?1:0)-(kb&4?1:0); s=(kb&0x40?1:0)-(kb&0x20?1:0); shoot=kb&0x10; }
    else {                                                                   /* plays the level by itself */
      int gx=(LV->route[wp*2]<<16)+32768-px, gy=(LV->route[wp*2+1]<<16)+32768-py;
      if((gx<0?-gx:gx)+(gy<0?-gy:gy)<26000&&wp<LV->nr-1) wp++;
      int go=LV->route[wp*2+1]*MAPN+LV->route[wp*2], bd=G.hp<35||G.ammo<4?200:9;     /* fetch supplies when short of them */
      for(int k=0;k<NTHINGS;k++){ Thing*t=&G.th[k]; if(!t->hp||!(t->type==1&&G.ammo<18||t->type==2&&G.hp<65)) continue; int c=(t->y>>16)*MAPN+(t->x>>16); if(pdist[c]<bd){ bd=pdist[c]; go=c; } }
      if(go!=goal){ goal=go; flood(go%MAPN,go/MAPN); }
      gx=((go%MAPN)<<16)+32768-px; gy=((go/MAPN)<<16)+32768-py;
      int m=(py>>16)*MAPN+(px>>16), best=m; static const int nb[4]={1,-1,MAPN,-MAPN};
      for(int n=0;n<3&&dist[best]>0;n++){ int q=best; for(int k=0;k<4;k++) if(dist[best+nb[k]]<dist[q]) q=best+nb[k];   /* look up to 3 cells ahead while in line */
        if(n&&(q%MAPN!=m%MAPN)&&(q/MAPN!=m/MAPN)) break; best=q; }
      if(!dist[m]&&wp==LV->nr-1){ gx=(LV->exit[0]<<16)+32768-px; gy=(LV->exit[1]<<16)+32768-py; }
      if(dist[m]){ gx=((best%MAPN)<<16)+32768-px; gy=((best/MAPN)<<16)+32768-py; }
      int tgt=-1, tz=5<<16;                                                  /* a barrel worth shooting? */
      static int bore; if(bore>0) bore--; if(bore<0) bore++;                /* do not hesitate over a barrel for ever */
      if(G.ammo>14&&bore>=0) for(int k=0;k<NTHINGS;k++){ Thing*t=&G.th[k]; if(t->type||!t->hp) continue; int dx=(t->x-px)>>6,dy=(t->y-py)>>6; int z=(dx*dirx+dy*diry)>>8, sd=(dy*dirx-dx*diry)>>8; if(sd<0)sd=-sd;
          if(z>170000&&z<tz&&sd<z){ int c=W/2+(((dy*dirx-dx*diry)>>12)*61)/((z>>4)+1); if(c<0||c>=W||zb[c]<z) continue; tz=z; tgt=k; } }
      if(tgt>=0){ bore+=5; if(bore>440) bore=-500; }
      if(G.ammo){ int bd=9<<16; for(int k=0;k<NBOTS;k++){ Bot*t=&G.bot[k]; if(!t->hp||!t->see) continue; int l=len(t->x-px,t->y-py); if(l<bd){ bd=l; tgt=NTHINGS+k; } } }
      if(tgt>=NTHINGS){ gx=G.bot[tgt-NTHINGS].x-px; gy=G.bot[tgt-NTHINGS].y-py; s=(G.tick>>6)&1?1:-1; }
      else if(tgt>=0){ gx=G.th[tgt].x-px; gy=G.th[tgt].y-py; }
      gx>>=8; gy>>=8; int cr=(COS(ang)>>4)*gy-(SIN(ang)>>4)*gx, dot=(COS(ang)>>4)*gx+(SIN(ang)>>4)*gy, ac=cr<0?-cr:cr;
      if(dot<=0||ac>dot/24) r=cr>0?1:-1;
      if(tgt>=0){ if(dot>0&&ac<dot/(tgt>=NTHINGS?5:14)&&aim()>=0) shoot=1; } else if(dot>0&&ac<dot/2) f=1; } }
    vturn+=((r*(demo?20:30)*16)-vturn)/6; ang+=(vturn+8)>>4;
    vfwd+=((f*(demo?1900:2600))-vfwd)/6; vside+=((s*2000)-vside)/6;
    if(cool) cool--; if(muzzle) muzzle--; if(glow) glow--; if(spt) spt--; if(hurt) hurt--; if(msgt) msgt--; if(sfxt) sfxt--; if(deny) deny--;
    if(shoot&&G.mode==PLAY) fire();
    int c=COS(ang)>>2, z=SIN(ang)>>2;
    move((vfwd*c-vside*z)>>12,(vfwd*z+vside*c)>>12); if(intro) intro--; if(G.combat) G.combat--; if(G.mode==PLAY){ pickup(); robots_tick(); } if(bott) bott--;
    for(int k=0;k<NTHINGS;k++){ Thing*t=&G.th[k]; if(t->t) t->t--; if(!t->type&&t->hp>=9&&++t->hp>17){ t->hp=1; explode(k); } }
    int sp=(vfwd<0?-vfwd:vfwd)+(vside<0?-vside:vside); int o=walk>>11; walk+=sp>>4; if((walk>>11)!=o&&sp>800) step=6; else if(step>0) step--;
    if(hiss>0) hiss--;
    for(int k=0;k<nd;k++){ int ax=(door[k].x<<16)+32768-px, ay=(door[k].y<<16)+32768-py; if(ax<0)ax=-ax; if(ay<0)ay=-ay;
      int near=ax<115000&&ay<115000&&(ax<70000||ay<70000), *op=&G.open[k];
      if(!door[k].lock||*op) for(int b=0;b<NBOTS;b++){ Bot*q=&G.bot[b]; if(!q->hp||q->st==IDLE&&!*op) continue; int c=(door[k].x<<16)+32768-q->x, e=(door[k].y<<16)+32768-q->y; if(c<0)c=-c; if(e<0)e=-e; if(c+e<85000){ near|=2; break; } }
      if(near==1&&door[k].lock&&!(G.cards&door[k].lock)){ if((ax<90000&&ay<90000)&&!deny){ say(door[k].lock==1?"POTRZEBNA NIEBIESKA KARTA":"POTRZEBNA CZERWONA KARTA"); play(S_DENY); deny=140; } near=0; }
      if(near&&*op<60000){ if(!*op) hiss=30; *op+=1700; }
      else if(!near&&*op>0){ if(*op>59000) hiss=30; *op-=1700; if(*op<0) *op=0; } }
    int ea=(LV->exit[0]<<16)+32768-px, eb=(LV->exit[1]<<16)+32768-py; if(ea<0)ea=-ea; if(eb<0)eb=-eb;
    if(G.mode==PLAY&&((ea<62000&&eb<30000)||(eb<62000&&ea<30000))){ G.mode=WON; showmap=0; { int s=G.time/50; G.score+=G.hp*5+(s<600?(600-s)*2:0); } showmap=0; play(S_WIN); int t=G.time; G.time=0; G.total=t; } }
  bob=(SIN(walk)*2)>>14; { int sp=vfwd<0?-vfwd:vfwd; if(sp<500) bob=0; }
  /* lighting: two lamps are failing, shots and explosions light up the room */
  int fk=((vbl*0x9E37)>>9&7)<3&&((vbl>>5)&3)?1:8;
  for(int i=0;i<MAPN*MAPN;i++) lt[i]=mlight[i]+((mflick[i]*fk)>>3);
  if(muzzle||glow){ int mx=px>>16,my=py>>16; for(int y=my-5;y<=my+5;y++) for(int x=mx-5;x<=mx+5;x++) if(x>=0&&y>=0&&x<MAPN&&y<MAPN){
    int d=(x>mx?x-mx:mx-x)+(y>my?y-my:my-y), a=muzzle*2-d*2; if(glow-d>a) a=glow-d; if(a>0) lt[y*MAPN+x]+=a; } }
  dirx=COS(ang); diry=SIN(ang); plx=-(diry*133)>>7; ply=(dirx*133)>>7;       /* plane = 0.72 * 128/88 */
  int hor=HALF+bob; if(G.mode==DEAD){ int d=G.time/2; hor+=d>30?30:d; }
  walls(hor); planes(hor); things_draw(hor,vbl);
  if(spt) sprite(10,spx,spy,90,110,hor,1);
  if(G.mode==PLAY) weapon(lt[(py>>16)*MAPN+(px>>16)]+4);
  if(showmap&&G.mode==PLAY) minimap();
  { char sn[9]="SEKTOR 1"; sn[7]=49+G.level; int t=G.time;
    if(G.mode==MENU){ static const char*const d[3]={"LATWY","NORMALNY","TRUDNY"}; dim(0,H,4);
      big("BAZA",-1,3,1,1,215,1,0); big("ORION",-1,13,2,4,0,0,1);
      big(sn,-1,50,1,1,250,10,0); big(sector2[G.level],-1,60,1,1,200,10,0); if((t>>4)&1){ big(">",6,50,1,1,250,1,0); }
      for(int i=0;i<3;i++) big(d[i],22,75+i*11,1,1,i==sel?255:120,i==sel?1:8,0); big(">",12,75+sel*11,1,1,255,1,0); }
    else if(G.mode==PLAY&&intro>0&&!showmap){ int l=intro<30?intro*8:240; if(intro>12){ big(sn,-1,22,1,2,l,1,0); big(sector2[G.level],-1,40,1,1,l,10,0); } }
    else if(G.mode==WON){ dim(0,H,5); big("SEKTOR",-1,28,2,2,0,0,1); big("UKONCZONY",-1,52,1,2,240,12,0); }
    else if(G.mode==END){ dim(0,H,4); big("MISJA",-1,20,2,4,0,0,1); big("WYKONANA",-1,58,1,2,245,1,0); } }
  if(hurt||G.mode==DEAD){ int a=0,n=W; if(G.mode!=DEAD&&hurtdir){ n=W*2/5; if(hurtdir>0) a=W-n; } for(int y=0;y<H;y++) memset(U[y]+a,3,n); if(G.mode==DEAD){ dim(0,H,5); big("KONIEC",-1,28,2,4,250,3,0); } }   /* the side the hit came from */
  output(w,0);
  sound(w+pokey_ofs,vbl);
  uint8_t *t=w+TXT+4; memset(t,0,44);
  if(G.mode==WON&&(G.time/150)&1){ text(t,"ROBOTY   /   CELNOSC    %  PUNKTY       "); int a=G.shots?G.hits*100/G.shots:0;
    num(t+6,G.kills); digits(t+10,LV->nb,2); num(t+21,a); digits(t+34,G.score,5); }
  else if(G.mode==MENU){ switch((G.time/200)%5){ case 3: text(t+2,xe?"SELECT - OBRAZ: XE":"SELECT - OBRAZ: ZWYKLY"); break; case 0: text(t,"GORA/DOL-POZIOM TRUDNOSCI  SPACJA-START"); break; case 1: text(t+3,"LEWO/PRAWO - WYBOR SEKTORA"); break;
    case 2: text(t+1,"SPACJA-STRZAL M-MAPA SELECT/OPTION-BOK"); break; default: text(t+1,"REKORD        SELECT+OPTION - DO MENU"); digits(t+8,record,5); } }
  else if(G.mode==END){ text(t,"BAZA ORION OCALONA      PUNKTY"); digits(t+31,G.score,5); }
  else if(G.mode==WON){ text(t,"SEKTOR UKONCZONY  CZAS   :    DYSKI  /8 "); int s=G.total/50; t[23]=16+s/60/10; if(s/60<10) t[23]=0; t[24]=16+s/60%10; t[26]=16+s%60/10; t[27]=16+s%60%10; t[36]=16+G.disks; }
  else if(G.mode==DEAD) text(t+7,"SPACJA - SPROBUJ PONOWNIE");
  else if(msgt&&msg){ int n=strlen(msg); text(t+(40-n)/2,msg); }
  else if(demo&&(vbl&128)) text(t+7,"DEMO - NACISNIJ KLAWISZ");
  else { text(t,"ZYCIE     ENERGIA     KARTY    DYSKI  /8"); num(t+6,G.hp); num(t+18,G.ammo); if(G.hp<=25&&(vbl&16)) for(int i=0;i<9;i++) t[i]|=128; if(G.ammo<5&&(vbl&16)) for(int i=10;i<21;i++) t[i]|=128; t[28]=G.cards&1?'N'-32:13; t[29]=G.cards&2?'C'-32:13; t[37]=16+G.disks; }
  if(showmap&&G.mode==PLAY){ memset(t,0,44); text(t,"MAPA BAZY        KL/S    . MS PKT"); digits(t+34,G.score,5); if(fps>=10) t[15]=16+fps/10; t[16]=16+fps%10; int u=game_us/100; if(u>999)u=999; if(u>=100) t[23]=16+u/100; t[24]=16+u/10%10; t[26]=16+u%10; }
}
