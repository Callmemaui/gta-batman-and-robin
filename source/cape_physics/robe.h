// Robe cloth for Yoda. Uses cape.h's small maths and types; touches nothing of the cape's or the skirt's.
// ONE piece of cloth, open down the front: column 0 is the left front edge, the columns go round his back, the last one is
// the right front edge, and nothing ties the two edges together. Row 0 is sewn round the shoulders to the chest.
// It moves like Vader's cape (same damping, no pull back to shape), with lengths, shapes, limits and breeze at his size.
#include "bones_robe.h"
#define RN (R_ROWS*R_COLS)
#define RB_N (RN-R_COLS)
#define RC R_NCAP
#define RLEGS 4                 // the first four shapes are the legs, the rest the trunk
#define RID(r,c) ((r)*R_COLS+(c))
#define RGRAV 7.0f              // a little under the world's: at a quarter of Vader's length full weight makes it flick like paper
#define RBREEZE .55f            // the idle breeze, for his size
#define RVMAX 9.f               // faster than this the air pulls no harder on so short a robe
#define RFLOOR -.995f           // the floor under him is -1.016
static Link RLINK[700]; static int R_NLINK; static float RMASS[RN],RTETH[RN],RREACH[RN][RC],RMID[RN][RC]; static Q RBINDQ[RB_N],RRESTQ[RN],RANQ; static V RANP; static int R_READY;
static V rnode(int k){return v3(RNODE[k][0],RNODE[k][1],RNODE[k][2]);}
static V r_out_dir(int c){V r=sub(rnode(RID(2,c)),v3(0,RZC,rnode(RID(2,c)).z));r.z=0;return unit(r,v3(0,-1,0));}
static int is_yoda(const uint8_t*recs){
    for(int i=0;i<RB_N;i++){const uint8_t*r=recs+0x50*RB[i].i;const float*t=(const float*)(r+0x10);
        if(*(const uint16_t*)(r+0x4A)!=RB[i].tag) return 0;
        for(int k=0;k<3;k++) if(!(fabsf(t[k]-RB[i].t[k])<2e-3f)) return 0;}
    return 1;
}
static Q rframe(const V*x,int r,int c){
    V u=sub(x[RID(r,c<R_COLS-1?c+1:c)],x[RID(r,c?c-1:c)]), d=sub(x[RID(r<R_ROWS-1?r+1:r,c)],x[RID(r?r-1:r,c)]);
    d=unit(d,v3(0,0,-1)); u=unit(mad(u,d,-dot(u,d)),v3(1,0,0));
    return qaxes(u,d,cross(u,d));
}
static void rlink(int a,int b,float k,float push){RLINK[R_NLINK++]=(Link){(short)a,(short)b,len(sub(rnode(a),rnode(b))),k,push};}
static float r_setup(const uint8_t*recs){
    float worst=0; V p,n,x[RN]; Q q; for(int i=0;i<RN;i++)x[i]=rnode(i);
    for(int i=0;i<RB_N;i++){bind_of(recs,RB[i].i,&RBINDQ[i],&p);float e=len(sub(p,x[i+R_COLS]));if(!(e<worst))worst=e;}
    bind_of(recs,R_ANCHOR,&RANQ,&RANP);
    for(int r=0;r<R_ROWS;r++)for(int c=0;c<R_COLS;c++){int i=RID(r,c);RRESTQ[i]=rframe(x,r,c);RTETH[i]=r?RTETH[i-R_COLS]+len(sub(x[i],x[i-R_COLS])):0;}
    R_NLINK=0;
    for(int r=0;r<R_ROWS;r++)for(int c=0;c<R_COLS;c++){int i=RID(r,c);
        if(r&&c<R_COLS-1) rlink(i,i+1,.7f,.08f);
        if(r<R_ROWS-1) rlink(i,i+R_COLS,1,.12f);
        if(r<R_ROWS-1&&c<R_COLS-1){rlink(i,i+R_COLS+1,.05f,.004f);rlink(i+1,i+R_COLS,.05f,.004f);}
        if(r&&c<R_COLS-2) rlink(i,i+2,.04f,.02f);
        if(r<R_ROWS-2) rlink(i,i+2*R_COLS,.03f,.012f);
        RMASS[i]=fmaxf(.0006f,len(sub(x[RID(r,c<R_COLS-1?c+1:c-1)],x[i]))*len(sub(x[RID(r<R_ROWS-1?r+1:r-1,c)],x[i])));}
    V AA[RC],BB[RC];for(int b=0;b<RC;b++){bind_of(recs,RCA[b],&q,&AA[b]);bind_of(recs,RCB[b],&q,&BB[b]);}
    for(int b=0;b<RC;b++){float R=RCR[b]+(b<RLEGS?.018f:.008f);for(int i=0;i<RN;i++){float d=segdist(x[i],AA[b],BB[b],&n)-.002f;RREACH[i][b]=d<R?d:R;}}
    for(int r=0;r<R_ROWS-1;r++)for(int c=0;c<R_COLS-1;c++)for(int b=0;b<RC;b++){V p=mul(add(add(x[RID(r,c)],x[RID(r,c+1)]),add(x[RID(r+1,c)],x[RID(r+1,c+1)])),.25f);
        float d=segdist(p,AA[b],BB[b],&n)-.002f,R=RCR[b]+(b<RLEGS?.018f:.008f);RMID[RID(r,c)][b]=d<R?d:R;}
    R_READY=1; return worst;
}
typedef struct {V x[RN],v[RN],pin[RN],ca[RC],cb[RC]; Q turn; double pos[3]; int alive; float calm,time,sit; Xf rel[RB_N];} Robe;
// Out of the body. A leg that has passed through the cloth: the point goes back out on its own side of the leg, and for a
// raised thigh over it at the front and under it at the back. The trunk just pushes straight out.
static void r_out(Robe*s,int i,V out,float side_,const V*A,const V*B){
    for(int b=0;b<RC;b++){V m;float d=segdist(s->x[i],A[b],B[b],&m),R=RREACH[i][b]; V e;
        if(b>=RLEGS){if(d>=R)continue;e=mul(dot(m,out)<-.5f?out:m,R-d);}
        else{V ax_=unit(sub(B[b],A[b]),v3(0,0,-1)); float al=dot(out,ax_); V o=mad(out,ax_,-al),up=mad(v3(0,0,1),ax_,-ax_.z); V n=unit(mad(o,up,side_*fabsf(al)*1.5f),out);
            float t=dot(m,n); if(d>=R)continue;
            float side=d*sqrtf(hold(1-t*t,0,1)); if(side>=R){if(d>=R)continue;e=mul(m,R-d);}else{float need=sqrtf(R*R-side*side)-d*t;if(need<=0)continue;e=mul(n,need>.006f?.006f:need);}}
        float l=len(e);if(l>.007f)e=mul(e,.007f/l); s->x[i]=add(s->x[i],e);}
}
static void r_step(Robe*s,float h,const V*T,const V*A,const V*B,V wind,const V*out,const float*side_,float ground,V lat){
    V f[RN],old[RN]; memset(f,0,sizeof f);
    for(int r=0;r<R_ROWS-1;r++)for(int c=0;c<R_COLS-1;c++)for(int t=0;t<2;t++){
        int i=RID(r,c),a=t?RID(r+1,c+1):RID(r,c+1),b=RID(r+1,c),d=t?RID(r,c+1):i; V N=cross(sub(s->x[b],s->x[d]),sub(s->x[a],s->x[d])); float A2=len(N); if(A2<1e-7f)continue; N=mul(N,1/A2);
        V w=sub(wind,mul(add(add(s->v[a],s->v[b]),s->v[d]),1/3.f)); float vn=dot(w,N),sp=len(w),ar=A2*.5f;
        V F=mad(mul(N,DRAG*ar*vn*fabsf(vn)/3),w,.03f*ar*sp/3); f[a]=add(f[a],F);f[b]=add(f[b],F);f[d]=add(f[d],F);}
    float damp=expf(-.6f*h);                                          // Vader's cape's
    for(int i=0;i<RN;i++){old[i]=s->x[i]; if(i<R_COLS){s->x[i]=T[i];continue;}
        V a=mul(f[i],1/(RMASS[i]*DENSITY)); float l=len(a); if(l>250)a=mul(a,250/l); a.z-=RGRAV;
        {float low=hold((ground+.05f-s->x[i].z)/.05f,0,1); if(low>0){V mid=mul(add(T[RID(0,0)],T[RID(0,R_COLS-1)]),.5f); float q=dot(sub(s->x[i],mid),lat),wide=fabsf(rnode(i).x)*1.1f+.02f,over=q>wide?q-wide:q<-wide?q+wide:0;
            a=mad(a,lat,-low*(60*hold(over,-.1f,.1f)+(over?4*dot(s->v[i],lat):0)));}} s->v[i]=mul(mad(s->v[i],a,h),damp); s->x[i]=mad(s->x[i],s->v[i],h);}
    int hit[RN]; memset(hit,0,sizeof hit); V shove[RN]; memset(shove,0,sizeof shove); V gather[RN]; memset(gather,0,sizeof gather);
    for(int pass=0;pass<4;pass++){
        for(int j=0;j<R_NLINK;j++){Link L=RLINK[j];V d=sub(s->x[L.b],s->x[L.a]);float l=len(d);if(l<1e-6f)continue;float wa=L.a>=R_COLS,wb=L.b>=R_COLS,w=wa+wb;if(!w)continue;
            float e=(l-L.l)/l*(l>L.l?L.k:L.push)/w; s->x[L.a]=mad(s->x[L.a],d,e*wa); s->x[L.b]=mad(s->x[L.b],d,-e*wb);}
        // never longer than it is cut, and near the shoulders only so far from the shape it was sewn in (free lower down)
        for(int i=R_COLS;i<RN;i++){V a=T[i%R_COLS],d=sub(s->x[i],a);float l=len(d),m=RTETH[i]*1.02f;if(l>m)s->x[i]=mad(a,d,m/l);
            d=sub(s->x[i],T[i]);l=len(d); float t=RTETH[i]; m=t<.17f?t*t/(2*.10f):.145f+(t-.17f)*1.1f; if(l>m)s->x[i]=mad(s->x[i],d,-.5f*(1-m/l));
            // and it does not sink into his back or front: never closer to the trunk's middle than it was cut, less a little
            V o=out[i%R_COLS]; float in_=dot(sub(T[i],s->x[i]),o)-(.02f+.10f*t); if(in_>0){float g=fminf(in_*.3f,.003f);s->x[i]=mad(s->x[i],o,g);gather[i]=mad(gather[i],o,g);}}
        for(int i=R_COLS;i<RN;i++){V b4=s->x[i];r_out(s,i,out[i%R_COLS],side_[i%R_COLS],A,B);if(len(sub(s->x[i],b4))>1e-6f){hit[i]=1;shove[i]=add(shove[i],sub(s->x[i],b4));}}
        // a leg must not slip between two points: try the middle of every square and move its corners
        for(int r=0;r<R_ROWS-1;r++)for(int c=0;c<R_COLS-1;c++){int k[4]={RID(r,c),RID(r,c+1),RID(r+1,c),RID(r+1,c+1)};
            static const float Q4[5][4]={{.25f,.25f,.25f,.25f},{.5625f,.1875f,.1875f,.0625f},{.1875f,.5625f,.0625f,.1875f},{.1875f,.0625f,.5625f,.1875f},{.0625f,.1875f,.1875f,.5625f}};
            for(int q=0;q<5;q++){V p=v3(0,0,0);for(int j=0;j<4;j++)p=mad(p,s->x[k[j]],Q4[q][j]);
            for(int b=0;b<(q?RLEGS:RC);b++){V m;float d=segdist(p,A[b],B[b],&m),R=RMID[k[0]][b]-.002f;if(d>=R)continue;
                V n=unit(add(out[c],out[c+1]),out[c]); if(dot(m,n)<-.5f)m=n; float g=R-d;if(g>.008f)g=.008f;if(q)g*=.5f; for(int j=r?0:2;j<4;j++){s->x[k[j]]=mad(s->x[k[j]],m,g);shove[k[j]]=mad(shove[k[j]],m,g);hit[k[j]]=1;}p=mad(p,m,g);}}
        }
    }
    for(int i=R_COLS;i<RN;i++){ if(s->x[i].z<ground){s->x[i].z=ground;hit[i]=1;}
        s->v[i]=mul(sub(s->x[i],add(mad(old[i],shove[i],.85f),gather[i])),1/h); if(hit[i])s->v[i]=mul(s->v[i],1-hold(3*h,0,1));
        {V p=add(shove[i],gather[i]); float pl=len(p); if(pl>1e-6f){p=mul(p,1/pl);float into=dot(s->v[i],p);if(into<0)s->v[i]=mad(s->v[i],p,-into);}}   // nothing keeps pushing into what pushed it out
        float l=len(s->v[i]);if(l>5)s->v[i]=mul(s->v[i],5/l);}
}
// As cape_frame(). Returns 0 when the robe could only follow the chest.
static int robe_frame(Robe*s,Xf*g,const int16_t*remap,const Place*w,float dt){
    int an=remap[R_ANCHOR]; if(an<0)return 0;
    Q cq=qmul(qnorm(g[an].q),qinv(RANQ)); V cp=sub(slotp(g,an),qrot(cq,RANP)); int all=1;
    for(int i=0;i<RB_N;i++)all&=remap[RB[i].i]>=0; for(int b=0;b<RC;b++)all&=remap[RCA[b]]>=0&&remap[RCB[b]]>=0;
    all&=remap[R_PELVIS]>=0&&remap[R_THIGHL]>=0&&remap[R_THIGHR]>=0;
    if(all&&!(dt<.001f&&s->alive)){
        V T[RN],A[RC],B[RC]; for(int i=0;i<RN;i++)T[i]=qrot(w->turn,add(cp,qrot(cq,rnode(i))));
        for(int b=0;b<RC;b++){A[b]=qrot(w->turn,slotp(g,remap[RCA[b]]));B[b]=qrot(w->turn,slotp(g,remap[RCB[b]]));}
        V d=v3((float)(w->pos[0]-s->pos[0]),(float)(w->pos[1]-s->pos[1]),(float)(w->pos[2]-s->pos[2])); float dl=len(d);
        V up=unit(sub(slotp(g,an),slotp(g,remap[R_PELVIS])),v3(0,0,1)); float a=0; for(int k=0;k<2;k++){int t=remap[k?R_THIGHR:R_THIGHL],c=remap[k?R_CALFR:R_CALFL];a+=.5f*dot(unit(sub(slotp(g,t),slotp(g,c)),up),up);}
        float want=hold((.55f-a)/.3f,0,1);
        if(BIKE&&dt>.001f&&dl<3+90*dt)want*=1-hold((dl/dt-1.5f)/5,0,1);
        if(!s->alive||!(dl<3+90*hold(dt,0,.1f))||dt>.4f){memcpy(s->x,T,sizeof T);memset(s->v,0,sizeof s->v);memcpy(s->pin,T,sizeof T);memcpy(s->ca,A,sizeof A);memcpy(s->cb,B,sizeof B);s->turn=w->turn;s->calm=want;s->alive=1;dl=0;d=v3(0,0,0);dt=1/60.f;s->sit=0;}
        dt=hold(dt,0,.05f); s->calm+=(want-s->calm)*hold(dt*4,0,1); s->time=fmodf(s->time+dt,1000);
        float free_=1-s->calm,sp=dl/dt,eff=(sp>RVMAX?RVMAX/sp:1)*free_;
        // on a seat: thighs near level and him not out in the wind
        float wsit=BIKE?0:hold((hold((.55f-a)/.3f,0,1)-.75f)/.25f,0,1);
        {float lap=0;for(int k=0;k<2;k++){V u=unit(sub(B[2*k],A[2*k]),v3(0,0,-1));lap-=.5f*u.z;} wsit*=hold((.36f-lap)/.16f,0,1);}
        s->sit+=(wsit-s->sit)*hold(dt*6,0,1);
        if(s->calm>.01f){Q back=qmul(w->turn,qinv(s->turn)); for(int i=0;i<RN;i++){s->x[i]=lerp(s->x[i],qrot(back,s->x[i]),s->calm);s->v[i]=mul(s->v[i],1-s->calm*hold(6*dt,0,1));}}
        V sh=mul(d,-eff),wind; for(int i=0;i<RN;i++){s->x[i]=add(s->x[i],sh);s->pin[i]=add(s->pin[i],sh);} for(int b=0;b<RC;b++){s->ca[b]=add(s->ca[b],sh);s->cb[b]=add(s->cb[b],sh);}
        float t=s->time,gust=1.6f+.9f*sinf(.43f*t)+.7f*sinf(1.13f*t+1.7f)+.3f*sinf(2.9f*t),dir=.7f+.8f*sinf(.07f*t),e=.45f+.13f*hold(sp*free_,0,RVMAX);
        wind=v3(gust*cosf(dir)+e*(sinf(5.3f*t+.7f)+.6f*sinf(8.9f*t)),gust*sinf(dir)+e*sinf(4.7f*t+2.1f),.35f*gust*sinf(.61f*t)+.8f*e*sinf(6.7f*t+4)); wind=mul(wind,free_*RBREEZE);
        V out[R_COLS]; float side_[R_COLS]; for(int c=0;c<R_COLS;c++){V r=r_out_dir(c);out[c]=qrot(w->turn,qrot(cq,r));side_[c]=r.y<=.1f?1:-1;}
        float ground=RFLOOR;
        int n=(int)ceilf(dt*360); if(n<1)n=1; if(n>18)n=21; float h=dt/n; V Ti[RN],Ai[RC],Bi[RC];
        for(int k=1;k<=n;k++){float u=(float)k/n; for(int i=0;i<RN;i++)Ti[i]=lerp(s->pin[i],T[i],u); for(int b=0;b<RC;b++){Ai[b]=lerp(s->ca[b],A[b],u);Bi[b]=lerp(s->cb[b],B[b],u);}
            r_step(s,h,Ti,Ai,Bi,wind,out,side_,ground,qrot(w->turn,qrot(cq,v3(1,0,0))));}
        memcpy(s->pin,T,sizeof T);memcpy(s->ca,A,sizeof A);memcpy(s->cb,B,sizeof B);s->turn=w->turn;for(int k=0;k<3;k++)s->pos[k]=w->pos[k];
        V m[RN]; Q back=qinv(w->turn); int ok=1; for(int i=0;i<RN;i++){m[i]=qrot(back,s->x[i]);ok&=len(sub(s->x[i],T[i]))<2;}
        if(ok){Q ci=qinv(cq);for(int i=0;i<RB_N;i++){int r=i/R_COLS+1,c=i%R_COLS;Q q=qmul(qmul(rframe(m,r,c),qinv(RRESTQ[i+R_COLS])),RBINDQ[i]);V p=qrot(ci,sub(m[i+R_COLS],cp));
            s->rel[i].q=qnorm(qmul(ci,q));s->rel[i].p[0]=p.x;s->rel[i].p[1]=p.y;s->rel[i].p[2]=p.z;}}
        else{s->alive=0;all=0;}
    }
    for(int i=0;i<RB_N;i++){int k=remap[RB[i].i];if(k<0)continue;Q q;V p;
        if(all){q=qmul(cq,s->rel[i].q);p=add(cp,qrot(cq,v3(s->rel[i].p[0],s->rel[i].p[1],s->rel[i].p[2])));}else{q=qmul(cq,RBINDQ[i]);p=add(cp,qrot(cq,rnode(i+R_COLS)));}
        g[k].q=qnorm(q);g[k].p[0]=p.x;g[k].p[1]=p.y;g[k].p[2]=p.z;g[k].s[0]=g[k].s[1]=g[k].s[2]=1;}
    if(!all)s->alive=0;
    return all;
}
