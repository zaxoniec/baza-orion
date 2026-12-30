/* Real-time ray tracer for Atari XL/XE + A8PicoCart.
   The Pico (one Cortex-M0+ core, integer maths only) traces 80x114 rays per frame and writes
   GTIA mode 9 (luminance) and mode 11 (hue) lines straight into the cartridge window.
   Camera space: x right, y down, z forward. Positions Q10, directions Q12. */
#include <string.h>
#include "ray.h"
#ifdef PICO_ON_DEVICE
#include "hardware/structs/sio.h"
static inline int32_t sdiv(int32_t a,int32_t b){      /* hardware divider: 8 cycles */
  sio_hw->div_sdividend=a; sio_hw->div_sdivisor=b;
  __asm volatile("b 1f\n1: b 1f\n1: b 1f\n1: b 1f\n1:");
  return (int32_t)sio_hw->div_quotient; }
#else
static inline int32_t sdiv(int32_t a,int32_t b){ return b?a/b:0; }
#endif
#define W 88
#define H 114
#define HOR 40
#define NS 7
#define FL 1700                         /* camera height above the floor, Q10, base value */

#include "tab.h"
static const uint8_t dith[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
typedef struct { int x,y,z,r,r2,ir; uint8_t hue; } Sph;   /* r2 = r^2 Q11 */
static Sph S[NS]; static int ns=1;
static int Lx,Ly,Lz, cs,sn, camd, fl;
static uint8_t lum[W], hue[W];
static int rowbase;                     /* background brightness of the row: sets the hue line's luminance */

static inline int isq(int d){ return d<(1<<17)?sq1[d>>6]:sq2[(d>>14)<2304?d>>14:2303]; }   /* Q22 -> Q11 */

static int FAST(in_shadow)(int x,int y,int z){
  for(int j=0;j<ns;j++){ int ax=S[j].x-x, ay=S[j].y-y, az=S[j].z-z;
    int b=(ax*Lx+ay*Ly+az*Lz)>>11; if(b<=0) continue;                       /* Q11 */
    int c=((ax*ax+ay*ay+az*az)>>9)-S[j].r2; if(b*b>(c<<11)) return 1; }
  return 0; }

/* what a ray that misses every sphere sees */
static int FAST(env)(int px,int py,int pz,int rx,int ry,int rz,int dd,int *hu,int sh){
  if(ry>60){
    int t=sdiv((fl-py)<<12,ry);                                              /* Q10 */
    if(t<20<<10){
      int x=px+((t*rx)>>12), z=pz+((t*rz)>>12), zz=z-camd;
      int u=(x*cs+zz*sn)>>12, v=(zz*cs-x*sn)>>12;
      int f=t>>5, l; if(f>256) f=256; { int g=256-f; g=(g*g)>>8;              /* far tiles melt into one tone */
      if((u^v)&1024){ l=170+((38*g)>>8); *hu=1; } else { l=170-((124*g)>>8); *hu=f>150?1:3; } }
      if(sh&&in_shadow(x,fl,z)) l=(l*3)>>3;
      return l; }
    *hu=1; return 180; }
  int s=(-ry*(int)ilen[dd>>3])>>17; if(s<0)s=0; if(s>127)s=127; *hu=(skyh[s]+8)>>4; return skyl[s]; }

static int FAST(shade)(int i,int ox,int oy,int oz,int dx,int dy,int dz,int b,int disc,int dd,int depth,int *hu){
  const Sph *s=&S[i];
  int t=sdiv((b-isq(disc))<<12,dd);                                          /* Q12 */
  int px=ox+((t*dx)>>14), py=oy+((t*dy)>>14), pz=oz+((t*dz)>>14);
  int nx=((px-s->x)*s->ir)>>10, ny=((py-s->y)*s->ir)>>10, nz=((pz-s->z)*s->ir)>>10;
  int k=(dx*nx+dy*ny+dz*nz)>>11;                                             /* 2 d.n */
  int rx=dx-((k*nx)>>12), ry=dy-((k*ny)>>12), rz=dz-((k*nz)>>12);
  int nl=(nx*Lx+ny*Ly+nz*Lz)>>12; if(nl<0) nl=0;
  /* mirror ray */
  int hit=-1,hb=0x7fffffff,hd=0,h2=0,e;
  if(depth<3) for(int j=0;j<ns;j++) if(j!=i){
    int ax=S[j].x-px, ay=S[j].y-py, az=S[j].z-pz;
    int bb=(rx*ax+ry*ay+rz*az)>>11; if(bb<=0||bb>=hb) continue;
    int c=((ax*ax+ay*ay+az*az)>>9)-S[j].r2; if(c<0) continue;
    int d=bb*bb-dd*c; if(d>0){ hit=j; hb=bb; hd=d; } }
  if(hit>=0){ e=shade(hit,px,py,pz,rx,ry,rz,hb,hd,dd,depth+1,&h2); *hu=e>70?h2:s->hue; }
  else { e=env(px,py,pz,rx,ry,rz,dd,&h2,depth<2); *hu=i?s->hue:h2; }
  int fr=2048+k; if(fr<0) fr=0;                                               /* brighter mirror at grazing angles */
  int l=i?((nl*88)>>12)+((e*(140+(fr>>5)))>>8)+6:((nl*24)>>12)+((e*(205+(fr>>6)))>>8);
  int rl=(rx*Lx+ry*Ly+rz*Lz)>>12;
  if(rl>0){ int c=(rl*(int)ilen[dd>>3])>>12; if(c>3000){ int sp=spec[(c-3000)>>4<79?(c-3000)>>4:79]; l+=sp; if(sp>150) *hu=1; } }
  return l>255?255:l; }

/* one row of a sphere; mir: seen as a reflection in the floor */
static void FAST(row_sphere)(int i,int dy,int dy2,int mir){
  const Sph *s=&S[i]; int oy=mir?2*fl:0, cy=s->y-oy;
  int c=((s->x*s->x+cy*cy+s->z*s->z)>>9)-s->r2; if(c<=0) return;
  /* horizontal extent, conservative */
  int cz=s->z, w=sdiv(s->r*1500,cz-(s->r>>1)), m=sdiv(s->x<<10,cz);          /* Q10 */
  int x0=(((m-w)*4)/92)+W/2-1, x1=(((m+w)*4)/92)+W/2+1; if(x0<0)x0=0; if(x1>W-1)x1=W-1;
  int by=dy*cy+(cz<<12), in=0, e1=(s->r2<<11)/5, e2=e1>>1;
  for(int x=x0;x<=x1;x++){ int dx=dxt[x];
    int b=(by+dx*s->x)>>11, dd=(dx*dx+dy2)>>13, d=b*b-dd*c;
    if(d<=0||b<=0){ if(in) break; continue; }
    in=1; int hu, l=shade(i,0,oy,0,dx,dy,4096,b,d,dd,mir?2:0,&hu);
    if(mir){ l=(lum[x]*9+l*7)>>4; lum[x]=l; hue[x]=hu; } else if(d>e1){ lum[x]=l; hue[x]=hu; }
    else if(d>e2){ lum[x]=(lum[x]+3*l)>>2; hue[x]=hu; } else { lum[x]=(lum[x]+l)>>1; hue[x]=hu; } } }                  /* smooth edge */

static void FAST(row_floor)(int dy,int y){
  int t=sdiv(fl<<12,dy); if(t>24<<10) t=24<<10;                              /* Q10 */
  int z=t-camd, f=t>>6; if(f>256) f=256;
  int x=(t*dxt[0])>>4, st=(t*(dxt[1]-dxt[0]))>>4;                            /* Q18 */
  int u=((x>>8)*cs)+z*sn, v=z*cs-((x>>8)*sn), du=((st>>4)*cs)>>4, dv=-(((st>>4)*sn)>>4);   /* Q22 */
  int g=256-f; g=(g*g)>>8; int la=184+((24*g)>>8), lb=184-((138*g)>>8), hb=f>150?1:f>95?2:3;     /* evening haze */
  rowbase=(la+lb)>>1; (void)y;
  for(int i=0;i<W;i++){ if((u^v)&(1<<22)){ lum[i]=la; hue[i]=1; } else { lum[i]=lb; hue[i]=hb; } u+=du; v+=dv; }
  /* the sun mirrored in the polished floor */
  if(Lz>0&&dy<3300){ int n=-dy*Ly+(Lz<<12), dn=(dxt[1]-dxt[0])*Lx, dy2=dy*dy+(1<<24); n+=dxt[0]*Lx;
    for(int i=0;i<W;i++,n+=dn){ int dx=dxt[i], c=((n>>12)*(int)ilen[(dx*dx+dy2)>>16])>>14; 
      if(c>768){ c-=768; if(c>255)c=255; int l=lum[i]+(glow[c]>>1); lum[i]=l>250?250:l; if(glow[c]>90) hue[i]=1; } } }
  /* shadows with a soft edge: along the row the squared distance to the light axis is a parabola */
  for(int j=0;j<ns;j++){ const Sph*s=&S[j];
    int ay=s->y-fl, k0=sdiv(ay<<12,Ly), ex=s->r*4;                       /* ellipse centre and half length */
    int cz=s->z-((Lz*k0)>>12), cx=s->x-((Lx*k0)>>12), az=s->z-t;
    if(t>cz+ex||t<cz-ex) continue;
    int i0=sdiv((cx-ex)*1024-x*4,st*4>>0), i1=sdiv((cx+ex)*1024-x*4,st*4)+1; if(i0<0)i0=0; if(i1>W)i1=W;
    int in=0, k=ay*Ly+az*Lz, m=ay*ay+az*az, r2=s->r2<<11, r3=r2-(r2>>2), xx=x+i0*st;
    for(int i=i0;i<i1;i++,xx+=st){ int ax=s->x-(xx>>8); if(ax>6000||ax<-6000) continue;
      int bq=(ax*Lx+k)>>11, pp=(((ax*ax+m)>>9)<<11)-bq*bq;
      if(pp<r3){ lum[i]=(lum[i]*3)>>3; in=1; } else if(pp<r2){ lum[i]=(lum[i]*11)>>4; in=1; } else if(in) break; } }
}

/* ---- display program: fixed display list and kernel, data at $9000 ---- */
#define TXT 0x3E00
static uint16_t row_adr(int l){ return 0x1000+l*48+(l/85)*16; }              /* never crosses 4K */
static uint8_t *K; static int pokey_ofs, line_ofs;
static void k3(int o,int a){ *K++=o; *K++=a; *K++=a>>8; }
static void ki(int o,int v){ *K++=o; *K++=v; }
static void FAST(build)(uint8_t *w,int sw){                                         /* sw: hue line above the bright line */
  uint8_t *d=w;
  for(int i=0;i<H*2;i++){ int a=0x8000+row_adr(i); *d++=0x4F; *d++=a; *d++=a>>8; }
  *d++=0x10; *d++=0x42; *d++=(0x8000+TXT)&255; *d++=(0x8000+TXT)>>8; *d++=0x41; *d++=0; *d++=0x80;
  K=w+0x400;
  ki(0xA9,0x00); k3(0x8D,0xD402); ki(0xA9,0x80); k3(0x8D,0xD403);
  ki(0xA9,0xE0); k3(0x8D,0xD409); ki(0xA9,0x02); k3(0x8D,0xD401);
  ki(0xA9,0x00); k3(0x8D,0xD018); k3(0x8D,0xD01A); ki(0xA9,0x0C); k3(0x8D,0xD017);
  pokey_ofs=K-w; for(int i=0;i<9;i++){ ki(0xA9,0); k3(0x8D,0xD200+i); }
  ki(0xA9,0x23); k3(0x8D,0xD400); ki(0xA2,0x00); ki(0xA0,0xC0);
  k3(0xAD,0xD40B); ki(0xC9,3); ki(0xD0,0xF9); k3(0x8D,0xD40A); k3(0x8D,0xD40A);
  line_ofs=K-w;                                                               /* every line is 11 bytes */
  for(int i=0;i<H*2;i++){
    if((i^sw)&1){ k3(0x8C,0xD01B); ki(0xA9,0x06); k3(0x8D,0xD01A); }               /* hue line    */
    else   { ki(0xA9,0x40); k3(0x8D,0xD01B); k3(0x8E,0xD01A); }               /* bright line */
    k3(0x8D,0xD40A); }
  k3(0x8E,0xD01B); k3(0x8E,0xD01A); k3(0x4C,0x0600);
}

void ray_window_init(uint8_t *w){ build(w,0); w[0x3E3F]=0; }

/* ---- a small tune for POKEY ---- */
static const uint8_t bassn[8]={121,121,91,91,102,102,81,81};                  /* AUDF, distortion $A */
static const uint8_t arp[4][4]={{60,50,40,30},{45,36,30,22},{50,40,33,25},{40,32,26,20}};
static void tune(uint8_t *k,uint32_t v){
  uint32_t st=v/6, fr=v%6; uint8_t r[9]={0};
  int bar=(st>>4)&3; const uint8_t*a=arp[bar];
  static const uint8_t pat[16]={0,1,2,3,2,1,2,3,0,2,1,3,2,3,1,2};
  r[0]=a[pat[st&15]]; r[1]=0xA0|(7-fr);                                       /* arpeggio */
  r[2]=a[pat[(st-3)&15]]; r[3]=0xA0|(fr<3?3-fr:0);                            /* echo */
  r[4]=bassn[bar*2+((st>>3)&1)]*2; r[5]=0xC0|((st&3)==3?0:7-(fr>>1)); 
  if((st&3)==2){ r[6]=2; r[7]=0x80|(fr<2?5-2*fr:0); } else if((st&7)==0){ r[6]=60+fr*40; r[7]=0xA0|(9-fr); } 
  for(int i=0;i<9;i++) k[i*5+1]=r[i]; }

static void text(uint8_t *p,const char*s){ while(*s){ uint8_t c=*s++; *p++=c<32?c+64:c<96?c-32:c; } }

#define SIN(a) sint[(a)&1023]
#define COS(a) sint[((a)+256)&1023]

int ray_us, ray_mhz;                    /* measured on the device, shown on screen */
static int yaw=0,hgt=FL,vyaw=0,paused,manual,weave,want=1; static uint8_t old=0xE0; static uint32_t lastv,tm,at;
static int grow[NS]={256}, phase[NS];                                         /* ball size 0-256, place on the orbit Q4 */
void FAST(ray_frame)(uint8_t *w,uint32_t vbl,uint8_t kb,int fps){
  int dt=vbl-lastv; lastv=vbl; if(dt>8) dt=8;
  if(kb&~old&2) weave^=1;
  uint8_t hit=old&~kb; old=kb;                                                /* newly pressed: START SELECT OPTION */
  int arrow=kb&0x10;
  if(hit&0x20){ if(manual) manual=0; else paused^=1; }                        /* START: back to the show, or pause */
  if((hit&0x40)&&want>1) { want--; manual=1; }
  if((hit&0x80)&&want<NS){ want++; manual=1; }
  if(arrow) manual=1;
  if(!manual&&!paused){                                                       /* the show runs by itself */
    static const uint8_t seq[10]={1,2,3,4,5,6,5,4,3,2};
    at+=dt; want=seq[(at/200)%10]; }
  int tgt=paused?0:5;
  if(!manual&&!paused) tgt=10+((SIN(at/2)*22)>>12);
  if(arrow&&!(kb&8)) tgt=kb&1?28:-28;
  int hg=2050+((SIN(at*5/8+700)*1050)>>12);
  for(int i=0;i<dt;i++){ vyaw+=((tgt<<4)-vyaw)/8; yaw+=vyaw;
    if(arrow&&(kb&8)){ if(kb&1){ if(hgt>900) hgt-=48; } else if(hgt<3300) hgt+=48; }
    if(!manual&&!paused){ int d=hg-hgt; hgt+=d>24?24:d<-24?-24:d; }
    for(int k=1;k<NS;k++){
      if(k<want){ int t=want>1?(k-1)*16384/(want-1):0;
        if(grow[k]==0) phase[k]=t; else phase[k]+=(t-phase[k])/16;
        if(grow[k]<256) grow[k]+=8; }
      else if(grow[k]>0) grow[k]-=8; } }
  if(!paused) tm+=2*dt;
  for(ns=1;ns<NS&&grow[ns]>=64;) ns++;
  int a=yaw>>5; cs=COS(a); sn=SIN(a); fl=hgt; camd=5600;
  /* spheres in the world, then turned into camera space */
  static const uint8_t hs[NS]={14,9,3,12,5,10,15}; static const int rs[NS]={1050,740,620,560,600,500,520};
  int T=tm*2;
  for(int i=0;i<ns;i++){ Sph*s=&S[i]; int r=(rs[i]*grow[i])>>8, wx=0,wz=0, bo;
    if(i){ int p=T+(phase[i]>>4); int o=1900+(i&1)*250; wx=(SIN(p)*o)>>12; wz=(COS(p)*o)>>12; }
    bo=SIN((tm*(9+i)+i*170)>>1&511); bo=(bo*(i?900:420))>>12;                /* bounce */
    s->x=(wx*cs-wz*sn)>>12; s->z=((wx*sn+wz*cs)>>12)+camd; s->y=fl-r-bo;
    s->r=r; s->r2=(r*r)>>9; s->ir=(1<<22)/r; s->hue=hs[i]; }
  { int lx=2200,lz=3300; Lx=(lx*cs-lz*sn)>>12; Lz=(lx*sn+lz*cs)>>12; Ly=-1025; }
  /* far to near: order by tangent length */
  int ord[NS],key[NS]; for(int i=0;i<ns;i++){ int k=((S[i].x*S[i].x+S[i].y*S[i].y+S[i].z*S[i].z)>>9)-S[i].r2, j=i;
    while(j>0&&key[j-1]<k){ key[j]=key[j-1]; ord[j]=ord[j-1]; j--; } key[j]=k; ord[j]=i; }
  int ym[NS],yn[NS],ye[NS];                                                    /* vertical extents */
  for(int i=0;i<ns;i++){ ye[i]=sdiv(S[i].r*1500,S[i].z-(S[i].r>>1))+24; ym[i]=sdiv(S[i].y<<10,S[i].z); yn[i]=sdiv((S[i].y-2*fl)<<10,S[i].z); }
  static uint8_t odd; odd^=1; int sw=weave&odd;                               /* SPACE: swap the line pairs every frame */
  if(w[0x3E3F]!=sw){ build(w,sw); w[0x3E3F]=sw; }
  int hor=HOR-((hgt-FL)>>6);
  for(int y=0;y<H;y++){
    int dy=(y-hor)*46+23, dy2=dy*dy+(1<<24);
    if(dy>60){ row_floor(dy,y);
      for(int o=0;o<ns;o++){ int i=ord[o], dq=-(dy>>2)-yn[i]; if(dq<=ye[i]&&dq>=-ye[i]) row_sphere(i,-dy,dy2,1); } }
    else { int n=dy*Ly+(Lz<<12)+dxt[0]*Lx, dn=(dxt[1]-dxt[0])*Lx; const uint8_t*di=dith[y&3];
      for(int x=0;x<W;x++,n+=dn){ int dx=dxt[x], il=ilen[(dx*dx+dy2)>>16];
        int e=(-dy*il)>>17; if(e<0)e=0; if(e>127)e=127;
        int l=skyl[e], h=(skyh[e]+di[x&3])>>4;
        if(n>0){ int c=((n>>12)*il)>>14; if(c>768){ c-=768; if(c>255)c=255; int g=glow[c]; l+=g; if(l>255)l=255; if(g>60) h=g>140?1:2; } }
        lum[x]=l; hue[x]=h; if(x==W/2) rowbase=skyl[e]; } }
    for(int o=0;o<ns;o++){ int i=ord[o], dq=(dy>>2)-ym[i]; if(dq<=ye[i]&&dq>=-ye[i]) row_sphere(i,dy,dy2,0); }
    w[line_ofs+(2*y+1-sw)*11+4]=(4+(rowbase*7)/205)&14;
    uint8_t *pl=w+row_adr(2*y+sw)+2, *ph=w+row_adr(2*y+1-sw)+2; const uint8_t*di=dith[y&3];
    for(int x=0;x<W;x+=2){
      int l0=(lum[x]*15+di[x&3]*16)>>8, l1=(lum[x+1]*15+di[(x+1)&3]*16)>>8;
      *pl++=l0<<4|l1; *ph++=(lum[x]>2+di[x&3]*2?hue[x]:0)<<4|(lum[x+1]>2+di[(x+1)&3]*2?hue[x+1]:0); }
  }
  tune(w+pokey_ofs,vbl);
  uint8_t *t=w+TXT+4; memset(t,0,40); text(t,"KULE:  ODBICIA:4    KL/S   . MS    MHZ");
  t[5]=16+want; if(fps>=10) t[18]=16+fps/10; t[19]=16+fps%10;
  int u=ray_us/100; if(u>999) u=999; if(u>=100) t[25]=16+u/100; t[26]=16+u/10%10; t[28]=16+u%10;
  t[32]=16+ray_mhz/100%10; t[33]=16+ray_mhz/10%10; t[34]=16+ray_mhz%10;
}
