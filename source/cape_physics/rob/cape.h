// Cape cloth for "Darth Vader (cape physics)". Knows nothing of hooks: cape_frame() takes a posed skeleton and moves its cape bones.
#include <math.h>
#include <string.h>
#include <stdint.h>
#include "bones.h"
#define NN (ROWS*COLS)
#define NB (NN-COLS)       // the top row is sewn to the chest and has no bones
#define NC (NCAP+1)      // and one for the skirt, from between the hips to between the shins
#define LOW(i) (NODE[i][2]<.25f)
#define SKIRT_R .315f     // at the hem; narrower at the hips
#define ARM(b) ((b)==5||(b)==6||(b)==9||(b)==10)
#define ID(r,c) ((r)*COLS+(c))
typedef struct {float x,y,z;} V; typedef struct {float x,y,z,w;} Q;
typedef struct {Q q; float p[4], s[4];} Xf;                       // the game's bone transform, 0x30 bytes
static V v3(float x,float y,float z){V r={x,y,z};return r;}
static V add(V a,V b){return v3(a.x+b.x,a.y+b.y,a.z+b.z);} static V sub(V a,V b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static V mul(V a,float k){return v3(a.x*k,a.y*k,a.z*k);} static V mad(V a,V b,float k){return v3(a.x+b.x*k,a.y+b.y*k,a.z+b.z*k);}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;} static V cross(V a,V b){return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static float len(V a){return sqrtf(dot(a,a));} static V lerp(V a,V b,float t){return mad(a,sub(b,a),t);}
static V unit(V a,V or_){float l=len(a);return l>1e-6f?mul(a,1/l):or_;}
static Q qmul(Q a,Q b){Q r={a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};return r;}
static Q qinv(Q a){Q r={-a.x,-a.y,-a.z,a.w};return r;}
static V qrot(Q q,V v){V u=v3(q.x,q.y,q.z),t=mul(cross(u,v),2);return add(add(v,mul(t,q.w)),cross(u,t));}
static Q qnorm(Q q){float l=sqrtf(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);if(!(l>1e-6f)){Q i={0,0,0,1};return i;}l=1/l;q.x*=l;q.y*=l;q.z*=l;q.w*=l;return q;}
static Q qaxes(V a,V b,V c){                                       // the turn that takes x,y,z to a,b,c
    float t=a.x+b.y+c.z; Q q;
    if(t>0){float s=sqrtf(t+1)*2;q.w=s/4;q.x=(b.z-c.y)/s;q.y=(c.x-a.z)/s;q.z=(a.y-b.x)/s;}
    else if(a.x>b.y&&a.x>c.z){float s=sqrtf(1+a.x-b.y-c.z)*2;q.w=(b.z-c.y)/s;q.x=s/4;q.y=(b.x+a.y)/s;q.z=(c.x+a.z)/s;}
    else if(b.y>c.z){float s=sqrtf(1+b.y-a.x-c.z)*2;q.w=(c.x-a.z)/s;q.x=(b.x+a.y)/s;q.y=s/4;q.z=(c.y+b.z)/s;}
    else{float s=sqrtf(1+c.z-a.x-b.y)*2;q.w=(a.y-b.x)/s;q.x=(c.x+a.z)/s;q.y=(c.y+b.z)/s;q.z=s/4;}
    return qnorm(q);
}
static volatile int BIKE;
static volatile int LIMP;     // ragdolling
static volatile int FOOT;     // the game says he is in no vehicle: bent legs are a crouch, not a seat     // he is on a motorcycle or bicycle, out in the wind
static V node0(int k){return v3(NODE[k][0],NODE[k][1],NODE[k][2]);}

typedef struct {short a,b;float l,k,push;} Link;                   // k: share taken each pass; push: the share when squeezed
static Link LINK[900]; static int NLINK; static float MASS[NN],TETHER[NN],REACH[NN][NC]; static Q BINDQ[NB],RESTQ[NN],CHESTQ; static V CHESTP; static int READY;

#define DENSITY .6f     // kg a square metre
#define DRAG 0.72f        // half the air's density times the drag of a flat sheet
#define VMAX 25.f         // faster than this the air pulls no harder
// How far each point may leave the place it was sewn at: next to nothing under the helmet, then an even curve, then free from ARC on.
#define ARC .42f
static float LIMIT[NN];

static Q frame(const V*x,int r,int c){
    V u=sub(x[ID(r,c<COLS-1?c+1:c)],x[ID(r,c?c-1:c)]), d=sub(x[ID(r<ROWS-1?r+1:r,c)],x[ID(r?r-1:r,c)]);
    d=unit(d,v3(0,0,-1)); u=unit(mad(u,d,-dot(u,d)),v3(1,0,0)); if(fabsf(dot(u,d))>.1f) u=unit(cross(d,v3(0,1,0)),v3(1,0,0));
    return qaxes(u,d,cross(u,d));
}
static float segdist(V p,V a,V b,V*n){V ab=sub(b,a);float l=dot(ab,ab),t=l>1e-8f?dot(sub(p,a),ab)/l:0;t=t<0?0:t>1?1:t;V d=sub(p,mad(a,ab,t));float m=len(d);*n=m>1e-5f?mul(d,1/m):v3(0,1,0);return m;}
static void link_(int a,int b,float k,float push){LINK[NLINK++]=(Link){(short)a,(short)b,len(sub(node0(a),node0(b))),k,push};}

// RECS: the skeleton's 0x50-byte bone records. Is it our Vader?
static int is_vader(const uint8_t*recs){
    for(int i=0;i<NB;i++){const uint8_t*r=recs+0x50*CAPE[i].i;const float*t=(const float*)(r+0x10);
        if(*(const uint16_t*)(r+0x4A)!=CAPE[i].tag) return 0;
        for(int k=0;k<3;k++) if(!(fabsf(t[k]-CAPE[i].t[k])<2e-3f)) return 0;}
    return 1;
}
static V palm(V a,V b){return mad(b,unit(sub(b,a),v3(0,0,-1)),.16f);} // the forearm goes on to the middle of the hand
static void skirt(V*A,V*B){V a=mul(add(A[3],A[7]),.5f);B[NCAP]=mul(add(lerp(A[4],B[4],.6f),lerp(A[8],B[8],.6f)),.5f);A[NCAP]=a;}
static void bind_of(const uint8_t*recs,int b,Q*q,V*p){
    Q a=*(const Q*)(recs+0x50*b);const float*t=(const float*)(recs+0x50*b+0x10);V v=v3(t[0],t[1],t[2]);
    for(int i=*(const int16_t*)(recs+0x50*b+0x46),n=0;i>=0&&n<64;i=*(const int16_t*)(recs+0x50*i+0x46),n++){
        Q g=*(const Q*)(recs+0x50*i);const float*u=(const float*)(recs+0x50*i+0x10);v=add(qrot(g,v),v3(u[0],u[1],u[2]));a=qmul(g,a);}
    *q=qnorm(a);*p=v;
}
#define BENDX .0025f       // how much the cloth minds being folded
#define BENDY .0015f
static float setup(const uint8_t*recs){                            // returns how far the skeleton's joints are from the table's
    float worst=0; V p,n,x[NN]; Q q; for(int i=0;i<NN;i++)x[i]=node0(i);
    for(int i=0;i<NB;i++){bind_of(recs,CAPE[i].i,&BINDQ[i],&p);float e=len(sub(p,x[i+COLS]));if(!(e<worst))worst=e;}
    bind_of(recs,B_CHEST,&CHESTQ,&CHESTP);
    for(int r=0;r<ROWS;r++)for(int c=0;c<COLS;c++){int i=ID(r,c);RESTQ[i]=frame(x,r,c);TETHER[i]=r?TETHER[i-COLS]+len(sub(x[i],x[i-COLS])):0;}
    for(int i=0;i<NN;i++)LIMIT[i]=TETHER[i]<ARC?TETHER[i]*TETHER[i]/(2*.24f):99;
    memset(MASS,0,sizeof MASS); NLINK=0;
    for(int r=0;r<ROWS;r++)for(int c=0;c<COLS;c++){int i=ID(r,c);
        if(c<COLS-1&&r) link_(i,i+1,1,NODE[i][2]>.3f?.4f:.02f);
        if(r<ROWS-1) link_(i,i+COLS,1,.05f);
        if(r<ROWS-1&&c<COLS-1){link_(i,i+COLS+1,.06f,.004f);link_(i+1,i+COLS,.06f,.004f);
            float a=.5f*(len(cross(sub(x[i+1],x[i]),sub(x[i+COLS],x[i])))+len(cross(sub(x[i+1],x[i+COLS+1]),sub(x[i+COLS],x[i+COLS+1]))));
            MASS[i]+=a/4;MASS[i+1]+=a/4;MASS[i+COLS]+=a/4;MASS[i+COLS+1]+=a/4;}
        if(c<COLS-2&&r) link_(i,i+2,.02f,BENDX);
        if(r<ROWS-2) link_(i,i+2*COLS,.02f,BENDY);}
    V AA[NC],BB[NC];for(int b=0;b<NCAP;b++){bind_of(recs,CAPA[b],&q,&AA[b]);bind_of(recs,CAPB[b],&q,&BB[b]);} BB[6]=palm(AA[6],BB[6]);BB[10]=palm(AA[10],BB[10]);skirt(AA,BB);
    for(int b=0;b<NC;b++){V A=AA[b],B=BB[b];float R=b==NCAP?SKIRT_R+.03f:CAPR[b]+(b<3?.02f:.045f);
        for(int i=0;i<NN;i++){float d=segdist(x[i],A,B,&n)-.006f;if(ARM(b)&&i>=COLS)d+=LOW(i)?1:NODE[i][2]<.58f?.04f:0; REACH[i][b]=d<R?d:R;}}
    READY=1; return worst;
}

typedef struct {
    V x[NN],v[NN],pin[NN],ca[NC],cb[NC]; Q turn; double pos[3]; int alive; float calm,time,wing; Xf rel[NB];
} Cape;
typedef struct {Q turn; double pos[3];} Place;                     // the ped's own axes and place in the world

static float hold(float a,float lo,float hi){return a<lo?lo:a>hi?hi:a;}
// Pushes the point (u,v) of the square whose first corner is A out of the body. BACK: behind the ped; the cloth stays on that side of an arm.
static void push_out(Cape*s,int a,float u,float v,const V*A,const V*B,V back){
    int k[4]={a,a+1,a+COLS,a+COLS+1}; float w[4]={(1-u)*(1-v),u*(1-v),(1-u)*v,u*v},ww=0; V p=v3(0,0,0); int c=a%COLS;
    for(int j=0;j<4;j++)if(w[j]>0){p=mad(p,s->x[k[j]],w[j]);if(k[j]>=COLS)ww+=w[j]*w[j];} if(ww<=0)return;
    int inner=c+u>.11f*(COLS-1)&&c+u<.89f*(COLS-1);
    for(int b=0;b<NC;b++){V m;float d=segdist(p,A[b],B[b],&m),R=0; for(int j=0;j<4;j++)if(w[j]>0)R+=w[j]*REACH[k[j]][b];
        if(b==NCAP){V q=mad(p,m,-d);R*=.72f+.28f*len(sub(q,A[b]))/(len(sub(B[b],A[b]))+1e-4f);}
        V e; if(ARM(b)&&inner&&LOW(a)){float t=dot(m,back); if(d>=R&&!(t<0&&d<.30f))continue; // in front of the arm: over to its back, a little at a time
            float side=d*sqrtf(hold(1-t*t,0,1)); if(side>=R){if(d>=R)continue;e=mul(m,R-d);}else{float need=sqrtf(R*R-side*side)-d*t;if(need<=0)continue;e=mul(back,need>.03f?.03f:need);}}
        else{if(d>=R)continue;e=mul(m,R-d);}
        float l=len(e);if(l>.05f)e=mul(e,.05f/l); p=add(p,e); for(int j=0;j<4;j++)if(w[j]>0&&k[j]>=COLS)s->x[k[j]]=mad(s->x[k[j]],e,w[j]/ww);}
}
static void step(Cape*s,float h,const V*T,const V*A,const V*B,V wind,V back,float ground){
    V f[NN],old[NN]; memset(f,0,sizeof f);
    for(int r=0;r<ROWS-1;r++)for(int c=0;c<COLS-1;c++)for(int t=0;t<2;t++){
        int i=ID(r,c),a=t?i+COLS+1:i+1,b=i+COLS,d=t?i+1:i; V N=cross(sub(s->x[b],s->x[d]),sub(s->x[a],s->x[d])); float A2=len(N); if(A2<1e-7f)continue; N=mul(N,1/A2);
        V w=sub(wind,mul(add(add(s->v[a],s->v[b]),s->v[d]),1/3.f)); float vn=dot(w,N),sp=len(w),ar=A2*.5f;
        V F=mad(mul(N,DRAG*ar*vn*fabsf(vn)/3),w,.03f*ar*sp/3); f[a]=add(f[a],F);f[b]=add(f[b],F);f[d]=add(f[d],F);}
    // the upper cloth may only leave its sewn shape by so much, more and more further down, which makes it curve off the shoulders;
    // near an arm that reaches back it may leave by as much as the arm needs
    float room[NN]; for(int i=0;i<NN;i++){room[i]=0; if(i>=COLS&&LIMIT[i]<9)for(int b=0;b<NCAP;b++)if(ARM(b)){V m;float d=segdist(T[i],A[b],B[b],&m),R=REACH[i][b]+.02f,t=dot(m,back); if(d>=R&&t>=0)continue;
        float sd=d*sqrtf(hold(1-t*t,0,1)); if(sd<R&&d<.6f){float z=sqrtf(R*R-sd*sd)-d*t;if(z>room[i])room[i]=z;}}}
    for(int k=0;k<4;k++)for(int i=COLS;i<NN;i++){int c=i%COLS;float z=room[i];if(c&&room[i-1]-.05f>z)z=room[i-1]-.05f;if(c<COLS-1&&room[i+1]-.05f>z)z=room[i+1]-.05f;if(i>=2*COLS&&room[i-COLS]-.02f>z)z=room[i-COLS]-.02f;if(i<NN-COLS&&room[i+COLS]-.07f>z)z=room[i+COLS]-.07f;room[i]=z;}
    float damp=expf(-.6f*h);
    for(int i=0;i<NN;i++){old[i]=s->x[i]; if(i<COLS){s->x[i]=T[i];continue;}
        V a=mul(f[i],1/(MASS[i]*DENSITY)); float l=len(a); if(l>400)a=mul(a,400/l); a.z-=9.81f; s->v[i]=mul(mad(s->v[i],a,h),damp); s->x[i]=mad(s->x[i],s->v[i],h);}
    for(int pass=0;pass<3;pass++){
        for(int j=0;j<NLINK;j++){Link L=LINK[j];V d=sub(s->x[L.b],s->x[L.a]);float l=len(d);if(l<1e-6f)continue;float wa=L.a>=COLS,wb=L.b>=COLS,w=wa+wb;if(!w)continue;
            float e=(l-L.l)/l*(l>L.l?L.k:L.push)/w; s->x[L.a]=mad(s->x[L.a],d,e*wa); s->x[L.b]=mad(s->x[L.b],d,-e*wb);}
        for(int i=COLS;i<NN;i++){V d=sub(s->x[i],T[i%COLS]);float l=len(d),m=TETHER[i]*1.02f;if(l>m)s->x[i]=mad(T[i%COLS],d,m/l);
            d=sub(s->x[i],T[i]);l=len(d);m=LIMIT[i]+room[i];if(l>m)s->x[i]=mad(s->x[i],d,-.5f*(1-m/l));}
    }
    for(int i=COLS;i<NN;i++){float t=dot(sub(s->x[i],mul(add(T[0],T[COLS-1]),.5f)),back)+.10f; if(t<0)s->x[i]=mad(s->x[i],back,hold(-t*.12f,0,.02f));} // never round to his front
    V pre[NN]; memcpy(pre,s->x,sizeof pre);
    for(int r=0;r<ROWS-1;r++)for(int c=0;c<COLS-1;c++){int i=ID(r,c);push_out(s,i,.5f,.5f,A,B,back);}
    for(int i=COLS;i<NN;i++){{int c=i%COLS,q=c==COLS-1;push_out(s,i-COLS-q,q,1,A,B,back);} V e=sub(s->x[i],pre[i]); int hit=len(e)>1e-6f; if(s->x[i].z<ground){s->x[i].z=ground;hit=1;}
        s->v[i]=mul(sub(s->x[i],mad(old[i],e,.8f)),1/h); if(hit)s->v[i]=mul(s->v[i],1-hold(12*h,0,1)); float l=len(s->v[i]);if(l>40)s->v[i]=mul(s->v[i],40/l);}
}
static V slotp(const Xf*g,int s){return v3(g[s].p[0],g[s].p[1],g[s].p[2]);}
// G: the bones' places in the ped's space, REMAP: bone -> slot or -1. Returns 0 when the cape could only follow the chest.
// The gliding cape: the game's own wing shape (wing.h), carried by the chest, its hem stirring in the wind.
#include "wing.h"
static void wing_shape(V*W,V cp,Q cq,Q turn,float time){
    for(int r=0;r<ROWS;r++){float v=(float)r/(ROWS-1);for(int c=0;c<COLS;c++){int i=ID(r,c);
        V p=v3(WING[i][0],WING[i][1],WING[i][2]); p.y+=.02f*v*v*sinf(13*time+9.f*c/COLS+5*v);
        W[i]=qrot(turn,add(cp,qrot(cq,p)));}}
}
static int cape_frame(Cape*s,Xf*g,const int16_t*remap,const Place*w,float dt){
    int ch=remap[B_CHEST]; if(ch<0)return 0;
    Q cq=qmul(qnorm(g[ch].q),qinv(CHESTQ)); V cp=sub(slotp(g,ch),qrot(cq,CHESTP)); int all=1;
    for(int i=0;i<NB;i++)all&=remap[CAPE[i].i]>=0; for(int b=0;b<NCAP;b++)all&=remap[CAPA[b]]>=0&&remap[CAPB[b]]>=0;
    all&=remap[B_THIGHL]>=0&&remap[B_THIGHR]>=0;
    if(all&&!(dt<.001f&&s->alive)){
        V T[NN],A[NC],B[NC]; for(int i=0;i<NN;i++)T[i]=qrot(w->turn,add(cp,qrot(cq,node0(i))));
        for(int b=0;b<NCAP;b++){A[b]=qrot(w->turn,slotp(g,remap[CAPA[b]]));B[b]=qrot(w->turn,slotp(g,remap[CAPB[b]]));} B[6]=palm(A[6],B[6]);B[10]=palm(A[10],B[10]);skirt(A,B);
        V d=v3((float)(w->pos[0]-s->pos[0]),(float)(w->pos[1]-s->pos[1]),(float)(w->pos[2]-s->pos[2])); float dl=len(d);
        // sitting: both thighs well away from the line of the trunk
        V up=unit(sub(slotp(g,ch),slotp(g,remap[B_PELVIS])),v3(0,0,1)); float a=0; for(int k=0;k<2;k++){int t=remap[k?B_THIGHR:B_THIGHL],c=remap[k?B_CALFR:B_CALFL];a+=.5f*dot(unit(sub(slotp(g,t),slotp(g,c)),up),up);}
        float want=FOOT?0:hold((.55f-a)/.3f,0,1);
        if(BIKE&&dt>.001f&&dl<3+90*dt)want*=1-hold((dl/dt-1.5f)/5,0,1); // sitting in a car keeps the cape calm; on a bike it flies as the speed builds
        if(!s->alive||!(dl<3+90*hold(dt,0,.1f))||dt>.4f){memcpy(s->x,T,sizeof T);memset(s->v,0,sizeof s->v);memcpy(s->pin,T,sizeof T);memcpy(s->ca,A,sizeof A);memcpy(s->cb,B,sizeof B);s->turn=w->turn;s->calm=want;s->alive=1;dl=0;d=v3(0,0,0);dt=1/60.f;}
        dt=hold(dt,0,.05f); s->calm+=(want-s->calm)*hold(dt*4,0,1); s->time=fmodf(s->time+dt,1000);
        float free_=1-s->calm,sp=dl/dt,eff=(sp>VMAX?VMAX/sp:1)*free_;
        if(s->calm>.01f){Q back=qmul(w->turn,qinv(s->turn)); for(int i=0;i<NN;i++){s->x[i]=lerp(s->x[i],qrot(back,s->x[i]),s->calm);s->v[i]=mul(s->v[i],1-s->calm*hold(6*dt,0,1));}}
        V sh=mul(d,-eff),wind; for(int i=0;i<NN;i++){s->x[i]=add(s->x[i],sh);s->pin[i]=add(s->pin[i],sh);} for(int b=0;b<NC;b++){s->ca[b]=add(s->ca[b],sh);s->cb[b]=add(s->cb[b],sh);}
        // a light breeze, and eddies that grow with speed
        float t=s->time,gust=1.6f+.9f*sinf(.43f*t)+.7f*sinf(1.13f*t+1.7f)+.3f*sinf(2.9f*t),dir=.7f+.8f*sinf(.07f*t),e=.45f+.13f*hold(sp*free_,0,VMAX);
        wind=v3(gust*cosf(dir)+e*(sinf(5.3f*t+.7f)+.6f*sinf(8.9f*t)),gust*sinf(dir)+e*sinf(4.7f*t+2.1f),.35f*gust*sinf(.61f*t)+.8f*e*sinf(6.7f*t+4)); wind=mul(wind,free_);
        V back_=qrot(w->turn,qrot(cq,v3(0,1,0))); int n=(int)ceilf(dt*360); if(n<1)n=1; if(n>18)n=21; float h=dt/n; V Ti[NN],Ai[NC],Bi[NC];
        for(int k=1;k<=n;k++){float u=(float)k/n; for(int i=0;i<NN;i++)Ti[i]=lerp(s->pin[i],T[i],u); for(int b=0;b<NC;b++){Ai[b]=lerp(s->ca[b],A[b],u);Bi[b]=lerp(s->cb[b],B[b],u);} step(s,h,Ti,Ai,Bi,wind,back_,-.985f);}
                    {   // Gliding: on foot, off his feet's level (body well over), arms spread and moving fast. Then the cape is his wings.
                float span=len(sub(B[6],B[10])),stand=unit(sub(mul(add(A[5],A[9]),.5f),mul(add(A[3],A[7]),.5f)),v3(0,0,1)).z;
                int on=s->wing>.5f?span>1.0f&&stand<.82f&&sp>5:span>1.05f&&stand<.7f&&sp>7; on=on&&!BIKE&&FOOT&&!LIMP;
                s->wing+=((on?1.f:0.f)-s->wing)*hold(dt*(on?7:LIMP?20:5),0,1);
                if(s->wing>.003f){V W[NN];wing_shape(W,cp,cq,w->turn,s->time);float k_=s->wing*s->wing*(3-2*s->wing);
                    for(int i=COLS;i<NN;i++){s->x[i]=lerp(s->x[i],W[i],k_);s->v[i]=mul(s->v[i],1-k_);}}
            }
memcpy(s->pin,T,sizeof T);memcpy(s->ca,A,sizeof A);memcpy(s->cb,B,sizeof B);s->turn=w->turn;for(int k=0;k<3;k++)s->pos[k]=w->pos[k];
        V m[NN]; Q back=qinv(w->turn); int ok=1; for(int i=0;i<NN;i++){m[i]=qrot(back,s->x[i]);ok&=len(sub(s->x[i],T[i]))<4;}
        if(ok){Q ci=qinv(cq);for(int i=0;i<NB;i++){int r=i/COLS+1,c=i%COLS;Q q=qmul(qmul(frame(m,r,c),qinv(RESTQ[i+COLS])),BINDQ[i]);
            // Gliding, every bone keeps the chest's turn: turned each its own way, the stretched cloth creased into squiggles.
            float k_=s->wing;if(k_>0){Q u_=qmul(cq,BINDQ[i]);float sg=u_.x*q.x+u_.y*q.y+u_.z*q.z+u_.w*q.w<0?-1:1;
                q.x+=(sg*u_.x-q.x)*k_;q.y+=(sg*u_.y-q.y)*k_;q.z+=(sg*u_.z-q.z)*k_;q.w+=(sg*u_.w-q.w)*k_;q=qnorm(q);}V p=qrot(ci,sub(m[i+COLS],cp));
            s->rel[i].q=qnorm(qmul(ci,q));s->rel[i].p[0]=p.x;s->rel[i].p[1]=p.y;s->rel[i].p[2]=p.z;}}
        else{s->alive=0;all=0;}
    }
    for(int i=0;i<NB;i++){int k=remap[CAPE[i].i];if(k<0)continue;Q q;V p; // places are kept as seen from the chest
        if(all){q=qmul(cq,s->rel[i].q);p=add(cp,qrot(cq,v3(s->rel[i].p[0],s->rel[i].p[1],s->rel[i].p[2])));}else{q=qmul(cq,BINDQ[i]);p=add(cp,qrot(cq,node0(i+COLS)));}
        g[k].q=qnorm(q);g[k].p[0]=p.x;g[k].p[1]=p.y;g[k].p[2]=p.z;g[k].s[0]=g[k].s[1]=g[k].s[2]=1;}
    if(!all)s->alive=0;
    return all;
}
