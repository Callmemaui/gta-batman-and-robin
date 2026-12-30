// Skirt cloth for "Darth Maul (cloth)". Uses cape.h's small maths and types; touches nothing of the cape's.
// A tube of cloth round the hips: row 0 is sewn to the pelvis, the legs are solid, wind and calm follow the cape's rules.
#include "bones_skirt.h"
#define SN (S_ROWS*S_COLS)
#define SB_N (SN-S_COLS)
#define SC S_NCAP
#define SID(r,c) ((r)*S_COLS+(c))
static int PAN(int c){int p=0;while(p<S_NPAN-1&&c>=SPS[p+1])p++;return p;}
static int beside(int c,int d){int p=PAN(c),k=c+d;return k>=SPS[p]&&k<SPS[p]+SPN[p];}   // is column c+d on the same flap?
// each flap keeps slightly different time: how hard it is damped, and how hard it is drawn back to its cut shape
// how far out each flap lies when laid over a leg or a seat, so that they stay in order (upper on lower)
static const float SLIFT[S_NPAN]={.024f,0.f,.001f,.001f,.034f,.022f,.022f};
static const float SDAMP[S_NPAN]={.90f,1.10f,.96f,1.08f,1.f,.92f,1.12f}, SHOLD[S_NPAN]={.82f,1.15f,.95f,1.08f,1.f,1.18f,.90f};
static Link SLINK[900]; static int S_NLINK; static float SMASS[SN],STETH[SN],SREACH[SN][SC],SMID[SN][SC]; static Q SBINDQ[SB_N],SRESTQ[SN],ANQ; static V ANP; static int S_READY;
static V snode(int k){return v3(SNODE[k][0],SNODE[k][1],SNODE[k][2]);}
static V s_out_dir(int c){V r=sub(snode(SID(0,c)),v3(0,SZC,snode(SID(0,c)).z));r.z=0;return unit(r,v3(0,-1,0));}
static int is_maul(const uint8_t*recs){
    for(int i=0;i<SB_N;i++){const uint8_t*r=recs+0x50*SB[i].i;const float*t=(const float*)(r+0x10);
        if(*(const uint16_t*)(r+0x4A)!=SB[i].tag) return 0;
        for(int k=0;k<3;k++) if(!(fabsf(t[k]-SB[i].t[k])<2e-3f)) return 0;}
    return 1;
}
static Q sframe(const V*x,int r,int c){
    V u=sub(x[SID(r,beside(c,1)?c+1:c)],x[SID(r,beside(c,-1)?c-1:c)]), d=sub(x[SID(r<S_ROWS-1?r+1:r,c)],x[SID(r?r-1:r,c)]);
    d=unit(d,v3(0,0,-1)); u=unit(mad(u,d,-dot(u,d)),v3(1,0,0));
    return qaxes(u,d,cross(u,d));
}
static void slink(int a,int b,float k,float push){SLINK[S_NLINK++]=(Link){(short)a,(short)b,len(sub(snode(a),snode(b))),k,push};}
static float s_setup(const uint8_t*recs){
    float worst=0; V p,n,x[SN]; Q q; for(int i=0;i<SN;i++)x[i]=snode(i);
    for(int i=0;i<SB_N;i++){bind_of(recs,SB[i].i,&SBINDQ[i],&p);float e=len(sub(p,x[i+S_COLS]));if(!(e<worst))worst=e;}
    bind_of(recs,S_ANCHOR,&ANQ,&ANP);
    for(int r=0;r<S_ROWS;r++)for(int c=0;c<S_COLS;c++){int i=SID(r,c);SRESTQ[i]=sframe(x,r,c);STETH[i]=r?STETH[i-S_COLS]+len(sub(x[i],x[i-S_COLS])):0;}
    S_NLINK=0;
    for(int r=0;r<S_ROWS;r++)for(int c=0;c<S_COLS;c++){int i=SID(r,c);
        // hanging strips, as the robe is cut: each column is a chain that keeps its length, its neighbours only lean on it
        if(r&&beside(c,1)){ // the front section's two outer strips are loose from the centre flap lower down
            int loose=PAN(c)==4&&(c==SPS[4]||c==SPS[4]+SPN[4]-2)&&r>=3; slink(i,SID(r,c+1),loose?.05f:.30f,loose?.03f:.20f);}
        if(r<S_ROWS-1) slink(i,SID(r+1,c),1,.25f);
        if(r&&beside(c,2)) slink(i,SID(r,c+2),.05f,.03f);
        if(r<S_ROWS-2) slink(i,SID(r+2,c),.05f,.03f);
        SMASS[i]=fmaxf(.0025f,len(sub(x[SID(r,beside(c,1)?c+1:c-1)],x[i]))*len(sub(x[SID(r<S_ROWS-1?r+1:r-1,c)],x[i])));}
    V AA[SC],BB[SC];for(int b=0;b<SC;b++){bind_of(recs,SCA[b],&q,&AA[b]);bind_of(recs,SCB[b],&q,&BB[b]);}
    for(int b=0;b<SC;b++){float R=SCR[b]+.014f;for(int i=0;i<SN;i++){float d=segdist(x[i],AA[b],BB[b],&n)-.004f;SREACH[i][b]=d<R?d:R;}}
    for(int r=0;r<S_ROWS-1;r++)for(int c=0;c<S_COLS;c++)if(beside(c,1))for(int b=0;b<SC;b++){V p=mul(add(add(x[SID(r,c)],x[SID(r,c+1)]),add(x[SID(r+1,c)],x[SID(r+1,c+1)])),.25f);
        float d=segdist(p,AA[b],BB[b],&n)-.004f,R=SCR[b]+.014f;SMID[SID(r,c)][b]=d<R?d:R;}
    S_READY=1; return worst;
}
typedef struct {V x[SN],v[SN],pin[SN],ca[SC],cb[SC]; Q turn; double pos[3]; int alive; float calm,time,run,sit,lift[2]; Xf rel[SB_N];} Skirt;
// Out of the legs. Cloth that a leg has passed through goes back to its own side of the leg: outward from the hips,
// and for a thigh raised to sitting, over it at the front and under it at the back.
static void s_out(Skirt*s,int i,V out,float side_,const V*A,const V*B){
    for(int b=0;b<SC;b++){V m;float d=segdist(s->x[i],A[b],B[b],&m),R=SREACH[i][b]; V e;
        if(b==SC-1){if(d>=R)continue;e=mul(m,R-d);}
        else{V ax_=unit(sub(B[b],A[b]),v3(0,0,-1)); float al=dot(out,ax_); V o=mad(out,ax_,-al),up=mad(v3(0,0,1),ax_,-ax_.z); V n=unit(mad(o,up,side_*fabsf(al)*1.5f),out);
            float t=dot(m,n); if(d>=R&&!(t<-.5f&&d<R+.10f))continue;
            float side=d*sqrtf(hold(1-t*t,0,1)); if(side>=R){if(d>=R)continue;e=mul(m,R-d);}else{float need=sqrtf(R*R-side*side)-d*t;if(need<=0)continue;e=mul(n,need>.01f?.01f:need);}}
        float l=len(e);if(l>.012f)e=mul(e,.012f/l); s->x[i]=add(s->x[i],e);}
}
// Running: the shape each strip is pulled toward. It hangs from its place on the waist, the front ones swinging with the
// thigh under them, the back ones trailing.
static void run_shape(V*G,const V*T,const V*A,const V*B,const V*out,V fwd){
    float al[2]; for(int k=0;k<2;k++){V u=unit(sub(B[2*k],A[2*k]),v3(0,0,-1));al[k]=atan2f(dot(u,fwd),-u.z);}
    for(int c=0;c<S_COLS;c++){float rx=SNODE[SID(0,c)][0],ry=-dot(out[c],fwd); int leg=dot(sub(A[0],A[2]),sub(T[c],mul(add(A[0],A[2]),.5f)))>0?0:1;
        float a=fabsf(rx)<.05f?fmaxf(al[0],al[1]):al[leg], b=fabsf(rx)<.05f?fminf(al[0],al[1]):al[leg];
        float wf=hold(-ry,0,1),wb=hold(ry,0,1),ws=1-wf-wb;
        float beta=wf*hold(a+.08f,.08f,1.05f)+wb*hold(b-.15f,-.9f,-.4f)+ws*hold(al[leg]*.6f-.1f,-.6f,.6f);
        V dir=unit(v3(fwd.x*sinf(beta),fwd.y*sinf(beta),-cosf(beta)),v3(0,0,-1)); V flare=v3(out[c].x,out[c].y,0);
        for(int r=0;r<S_ROWS;r++){int i=SID(r,c);G[i]=add(mad(T[c],dir,STETH[i]),mul(flare,.12f*STETH[i]));}}
}
// Sitting: where each strip lies. Front strips lie along the tops of the thighs as a lap, side strips fall over the outer
// side of the leg, back strips go down to the seat and spread back along it. Nothing goes below the seat.
static void seat_shape(V*G,const V*T,const V*A,const V*B){           // ped space: z up, front -y
    for(int c=0;c<S_COLS;c++){
        V r=s_out_dir(c);
        float th=atan2f(fabsf(r.x),-r.y), side=r.x>=0?1.f:-1.f; int leg=A[0].x*side>A[2].x*side?0:2;
        V hip=A[leg],u=unit(sub(B[leg],A[leg]),v3(0,-1,0)); float L=len(sub(B[leg],A[leg])),R=SCR[leg]+.052f+SLIFT[PAN(c)],seat=hip.z-SCR[leg]*.9f;
        for(int row=0;row<S_ROWS;row++){int i=SID(row,c); float s=STETH[i]; V start=T[c];
            float over=s-L*.92f, along=fminf(s,L*.92f); V ax=mad(hip,u,along);
            float ph=fminf(th,1.5708f), ang=-.5f+ph*1.27f, sp=ph/1.5708f;   // spread over the top of the thigh, then down its outer side
            float drop=hold((th-1.1f)/.47f,0,1)*fminf(s*.6f,R);
            V lap=v3(hip.x+side*R*sinf(ang), ax.y, ax.z+R*cosf(ang)-drop);
            if(over>0){float o=hold(over/.07f,0,1); lap.y-=R*.8f*o*(1-sp); lap.z-=fmaxf(0,over-.05f);}
            if(lap.z<seat)lap.z=seat;
            V q=lerp(start,lap,hold(s/.16f,0,1));
            float dz=fmaxf(0,start.z-seat),by=fmaxf(start.y,hip.y+.14f);
            float off=SLIFT[PAN(c)];V back=v3(start.x*(1.08f+2*off), off+(s<=dz?start.y+(by-start.y)*hold(s/(dz+1e-4f),0,1):by-(s-dz)*.6f), off*.6f+(s<=dz?start.z-s:seat-.004f*row));
            float wb=hold((th-1.5708f)/.7f,0,1); G[i]=row?lerp(q,back,wb):start;}}
}
static void drape_shape(V*G,float*K,const V*T,const V*A,const V*B,const float*lift){   // ped space
    for(int c=0;c<S_COLS;c++){
        V r=s_out_dir(c); float th=atan2f(fabsf(r.x),-r.y), front=PAN(c)<2?0:1-hold((th-1.5f)/.45f,0,1);   // the two back flaps are never pulled forward
        float tl=hold(r.x/.7f+.5f,0,1);                 // how much this column belongs to the left leg: the middle shares both
        for(int row=0;row<S_ROWS;row++){int i=SID(row,c); float s=STETH[i]; V sum=v3(0,0,0); float ws=0,k=0;
            for(int leg=0;leg<4;leg+=2){ float side=A[leg].x>A[2-leg].x?1.f:-1.f, share=side>0?tl:1-tl;
                if(share<=0)continue;
                V hip=A[leg],u=unit(sub(B[leg],A[leg]),v3(0,-1,0)); float L=len(sub(B[leg],A[leg])),R=SCR[leg]+.048f+SLIFT[PAN(c)];
                V up=unit(mad(v3(0,0,1),u,-u.z),v3(0,-1,0)),lat=unit(mad(v3(1,0,0),u,-u.x),v3(1,0,0));
                float over=s-L*.9f, ph=hold(r.x*side>0?th:-th,-.6f,1.5708f), ang=-.25f+ph*1.0f;
                V lap=mad(mad(mad(hip,u,fminf(s,L*.9f)),lat,side*R*sinf(ang)),up,R*cosf(ang));
                float drop=hold((th-1.0f)/.5f,0,1)*fminf(s*.5f,R); lap=mad(lap,up,-drop);
                if(over>0)lap.z-=over;
                V q=lerp(T[c],lap,hold(s/.18f,0,1)); float w=share*lift[leg/2];
                sum=mad(sum,q,w); ws+=w; k+=share*lift[leg/2];}
            if(row&&ws>1e-4f){G[i]=mul(sum,1/ws);K[i]=hold(k,0,1)*front;}else{G[i]=T[c];K[i]=0;}}}
}
static void s_step(Skirt*s,float h,const V*T,const V*A,const V*B,V wind,const V*out,const float*side_,float ground){
    V f[SN],old[SN]; memset(f,0,sizeof f);
    for(int r=0;r<S_ROWS-1;r++)for(int c=0;c<S_COLS;c++)if(beside(c,1))for(int t=0;t<2;t++){
        int i=SID(r,c),a=t?SID(r+1,c+1):SID(r,c+1),b=SID(r+1,c),d=t?SID(r,c+1):i; V N=cross(sub(s->x[b],s->x[d]),sub(s->x[a],s->x[d])); float A2=len(N); if(A2<1e-7f)continue; N=mul(N,1/A2);
        V w=sub(wind,mul(add(add(s->v[a],s->v[b]),s->v[d]),1/3.f)); float vn=dot(w,N),sp=len(w),ar=A2*.5f;
        V F=mad(mul(N,DRAG*ar*vn*fabsf(vn)/3),w,.03f*ar*sp/3); f[a]=add(f[a],F);f[b]=add(f[b],F);f[d]=add(f[d],F);}
    float damp[S_NPAN];for(int p=0;p<S_NPAN;p++)damp[p]=expf(-.6f*SDAMP[p]*h);   // as floaty as Vader's cape
    for(int i=0;i<SN;i++){old[i]=s->x[i]; if(i<S_COLS){s->x[i]=T[i];continue;}
        V a=mul(f[i],1/(SMASS[i]*DENSITY)); float l=len(a); if(l>400)a=mul(a,400/l); a.z-=9.81f; s->v[i]=mul(mad(s->v[i],a,h),damp[PAN(i%S_COLS)]); s->x[i]=mad(s->x[i],s->v[i],h);}
    V link_[SN]; memcpy(link_,s->x,sizeof link_); int hit[SN]; memset(hit,0,sizeof hit); V shove[SN]; memset(shove,0,sizeof shove);   // how far the legs pushed: not speed, or they fling it
    for(int i=S_COLS;i<SN;i++){float t=1-(float)(i/S_COLS)/S_ROWS; if(i/S_COLS==1)s->x[i]=lerp(s->x[i],T[i],hold(6*SHOLD[PAN(i%S_COLS)]*h,0,1));else (void)t;}   // cut to hang in its own shape
    for(int pass=0;pass<4;pass++){
        for(int j=0;j<S_NLINK;j++){Link L=SLINK[j];V d=sub(s->x[L.b],s->x[L.a]);float l=len(d);if(l<1e-6f)continue;float wa=L.a>=S_COLS,wb=L.b>=S_COLS,w=wa+wb;if(!w)continue;
            float e=(l-L.l)/l*(l>L.l?L.k:L.push)/w; s->x[L.a]=mad(s->x[L.a],d,e*wa); s->x[L.b]=mad(s->x[L.b],d,-e*wb);}
        for(int i=S_COLS;i<SN;i++){V a=T[i%S_COLS],d=sub(s->x[i],a);float l=len(d),m=STETH[i]*1.02f;if(l>m)s->x[i]=mad(a,d,m/l);
            d=sub(s->x[i],T[i]);l=len(d);{float up_=BIKE?1.f:hold(fmaxf(s->lift[0],s->lift[1]),0,1);m=.025f+.015f*up_+STETH[i]*(.34f+.31f*up_);}  // looser when a leg is raised, or the hanging shape pulls into it
           if(l>m)s->x[i]=mad(s->x[i],d,-.6f*(1-m/l));}
        // where one flap lies over another it stays on the outside; once they have parted sideways they are left alone
        for(int j=0;j<S_NLAY;j++){V p=v3(0,0,0),q=v3(0,0,0),n=v3(0,0,0);for(int k=0;k<4;k++){p=mad(p,s->x[SLAY[j].a[k]],SLAY[j].wa[k]);q=mad(q,s->x[SLAY[j].b[k]],SLAY[j].wb[k]);n=mad(n,out[SLAY[j].a[k]%S_COLS],SLAY[j].wa[k]);}
            n=unit(n,v3(0,-1,0));V d=sub(p,q);float along=dot(d,n),side=len(mad(d,n,-along));
            if(along>=SLAY[j].gap||side>.07f||along<-.09f)continue;float g=(SLAY[j].gap-along)*(1-side/.07f);if(g>.008f)g=.008f;
            for(int k=0;k<4;k++){int a=SLAY[j].a[k],b=SLAY[j].b[k];if(a>=S_COLS){s->x[a]=mad(s->x[a],n,g*.8f*SLAY[j].wa[k]);}if(b>=S_COLS){s->x[b]=mad(s->x[b],n,-g*.8f*SLAY[j].wb[k]);}}}
        // the legs have the last word in every pass
        for(int i=S_COLS;i<SN;i++){V b4=s->x[i];s_out(s,i,out[i%S_COLS],side_[i%S_COLS],A,B);if(len(sub(s->x[i],b4))>1e-6f){hit[i]=1;shove[i]=add(shove[i],sub(s->x[i],b4));}}
        // and a leg must not slip between two points: try the middle of every square and move its corners
        for(int r=0;r<S_ROWS-1;r++)for(int c=0;c<S_COLS;c++)if(beside(c,1)){int k[4]={SID(r,c),SID(r,c+1),SID(r+1,c),SID(r+1,c+1)};
            V p=mul(add(add(s->x[k[0]],s->x[k[1]]),add(s->x[k[2]],s->x[k[3]])),.25f);
            for(int b=0;b<SC-1;b++){V m;float d=segdist(p,A[b],B[b],&m),R=SMID[k[0]][b]-.006f;if(d>=R)continue;
                V n=unit(add(out[c],out[c+1]),out[c]); if(dot(m,n)<-.5f)m=n; float g=R-d;if(g>.008f)g=.008f; for(int j=r?0:2;j<4;j++){s->x[k[j]]=mad(s->x[k[j]],m,g);shove[k[j]]=mad(shove[k[j]],m,g);hit[k[j]]=1;}p=mad(p,m,g);}}
    }
    for(int i=S_COLS;i<SN;i++){ if(s->x[i].z<ground){s->x[i].z=ground;hit[i]=1;}
        s->v[i]=mul(sub(s->x[i],mad(old[i],shove[i],.85f)),1/h); if(hit[i])s->v[i]=mul(s->v[i],1-hold(3*h,0,1)); float l=len(s->v[i]);if(l>5)s->v[i]=mul(s->v[i],5/l);}
}
// As cape_frame(). Returns 0 when the skirt could only follow the hips.
static int skirt_frame(Skirt*s,Xf*g,const int16_t*remap,const Place*w,float dt){
    int an=remap[S_ANCHOR]; if(an<0)return 0;
    Q cq=qmul(qnorm(g[an].q),qinv(ANQ)); V cp=sub(slotp(g,an),qrot(cq,ANP)); int all=1;
    for(int i=0;i<SB_N;i++)all&=remap[SB[i].i]>=0; for(int b=0;b<SC;b++)all&=remap[SCA[b]]>=0&&remap[SCB[b]]>=0;
    all&=remap[S_THIGHL]>=0&&remap[S_THIGHR]>=0&&remap[S_CHEST]>=0;
    if(all&&!(dt<.001f&&s->alive)){
        V T[SN],A[SC],B[SC]; for(int i=0;i<SN;i++)T[i]=qrot(w->turn,add(cp,qrot(cq,snode(i))));
        for(int b=0;b<SC;b++){A[b]=qrot(w->turn,slotp(g,remap[SCA[b]]));B[b]=qrot(w->turn,slotp(g,remap[SCB[b]]));}
        V d=v3((float)(w->pos[0]-s->pos[0]),(float)(w->pos[1]-s->pos[1]),(float)(w->pos[2]-s->pos[2])); float dl=len(d);
        V up=unit(sub(slotp(g,remap[S_CHEST]),slotp(g,an)),v3(0,0,1)); float a=0; for(int k=0;k<2;k++){int t=remap[k?S_THIGHR:S_THIGHL],c=remap[k?S_CALFR:S_CALFL];a+=.5f*dot(unit(sub(slotp(g,t),slotp(g,c)),up),up);}
        float want=hold((.55f-a)/.3f,0,1);
        if(BIKE&&dt>.001f&&dl<3+90*dt)want*=1-hold((dl/dt-1.5f)/5,0,1);
        if(!s->alive||!(dl<3+90*hold(dt,0,.1f))||dt>.4f){memcpy(s->x,T,sizeof T);memset(s->v,0,sizeof s->v);memcpy(s->pin,T,sizeof T);memcpy(s->ca,A,sizeof A);memcpy(s->cb,B,sizeof B);s->turn=w->turn;s->calm=want;s->alive=1;dl=0;d=v3(0,0,0);dt=1/60.f;s->run=0;s->sit=0;s->lift[0]=s->lift[1]=0;}
        dt=hold(dt,0,.05f); s->calm+=(want-s->calm)*hold(dt*4,0,1); s->time=fmodf(s->time+dt,1000);
        float free_=1-s->calm,sp=dl/dt,eff=(sp>VMAX?VMAX/sp:1)*free_;
        // running and sitting get a shape of their own; walking, standing and bikes have neither
        float sitting=hold((.55f-a)/.3f,0,1), flat=sqrtf(d.x*d.x+d.y*d.y)/dt;
        float wrun=BIKE?0:hold((flat-2.6f)/1.6f,0,1)*(1-hold(sitting*2,0,1)), wsit=BIKE?0:hold((sitting-.75f)/.25f,0,1);
        {float lap=0;for(int k=0;k<2;k++){V u=unit(sub(B[2*k],A[2*k]),v3(0,0,-1));lap-=.5f*u.z;} wsit*=hold((.36f-lap)/.16f,0,1);} // thighs near level: a seat, not a crouch
        s->run+=(wrun-s->run)*hold(dt*5,0,1); s->sit+=(wsit-s->sit)*hold(dt*6,0,1);
        for(int k=0;k<2;k++){V u=unit(sub(B[2*k],A[2*k]),v3(0,0,-1)); float raise=57.3f*acosf(hold(-u.z,-1,1)), want_=hold((raise-32)/30,0,1)*(1-hold(s->run*2,0,1));
            s->lift[k]+=(want_-s->lift[k])*hold(dt*7,0,1);}
        if(s->calm>.01f){Q back=qmul(w->turn,qinv(s->turn)); for(int i=0;i<SN;i++){s->x[i]=lerp(s->x[i],qrot(back,s->x[i]),s->calm);s->v[i]=mul(s->v[i],1-s->calm*hold(6*dt,0,1));}}
        V sh=mul(d,-eff),wind; for(int i=0;i<SN;i++){s->x[i]=add(s->x[i],sh);s->pin[i]=add(s->pin[i],sh);} for(int b=0;b<SC;b++){s->ca[b]=add(s->ca[b],sh);s->cb[b]=add(s->cb[b],sh);}
        float t=s->time,gust=1.6f+.9f*sinf(.43f*t)+.7f*sinf(1.13f*t+1.7f)+.3f*sinf(2.9f*t),dir=.7f+.8f*sinf(.07f*t),e=.45f+.13f*hold(sp*free_,0,VMAX);
        wind=v3(gust*cosf(dir)+e*(sinf(5.3f*t+.7f)+.6f*sinf(8.9f*t)),gust*sinf(dir)+e*sinf(4.7f*t+2.1f),.35f*gust*sinf(.61f*t)+.8f*e*sinf(6.7f*t+4)); wind=mul(wind,free_);
        V out[S_COLS]; float side_[S_COLS]; for(int c=0;c<S_COLS;c++){V r=s_out_dir(c);out[c]=qrot(w->turn,qrot(cq,r));side_[c]=r.y<=.1f?1:-1;}
        int n=(int)ceilf(dt*360); if(n<1)n=1; if(n>18)n=21; float h=dt/n; V Ti[SN],Ai[SC],Bi[SC];
        for(int k=1;k<=n;k++){float u=(float)k/n; for(int i=0;i<SN;i++)Ti[i]=lerp(s->pin[i],T[i],u); for(int b=0;b<SC;b++){Ai[b]=lerp(s->ca[b],A[b],u);Bi[b]=lerp(s->cb[b],B[b],u);} if(s->run>.001f){V G[SN],fwd=qrot(w->turn,qrot(cq,v3(0,-1,0)));fwd.z=0;fwd=unit(fwd,v3(0,-1,0));run_shape(G,Ti,Ai,Bi,out,fwd);for(int i=S_COLS;i<SN;i++)Ti[i]=lerp(Ti[i],G[i],s->run);}
            s_step(s,h,Ti,Ai,Bi,wind,out,side_,-.985f);}
        memcpy(s->pin,T,sizeof T);memcpy(s->ca,A,sizeof A);memcpy(s->cb,B,sizeof B);s->turn=w->turn;for(int k=0;k<3;k++)s->pos[k]=w->pos[k];
        V m[SN]; Q back=qinv(w->turn); int ok=1; for(int i=0;i<SN;i++)m[i]=qrot(back,s->x[i]);
        if(s->lift[0]>.001f||s->lift[1]>.001f){V Tp[SN],Ap[SC],Bp[SC],G[SN];float K[SN];for(int i=0;i<SN;i++)Tp[i]=add(cp,qrot(cq,snode(i)));for(int b=0;b<SC;b++){Ap[b]=slotp(g,remap[SCA[b]]);Bp[b]=slotp(g,remap[SCB[b]]);}
            drape_shape(G,K,Tp,Ap,Bp,s->lift);for(int i=S_COLS;i<SN;i++){float k=K[i]*.9f*(1-s->sit);
                if(BIKE&&PAN(i%S_COLS)!=4)k*=hold((s->calm-.3f)/.6f,0,1);   // riding fast they trail; the front section stays on the lap
               m[i]=lerp(m[i],G[i],k);s->x[i]=qrot(w->turn,m[i]);s->v[i]=mul(s->v[i],1-k);}}
        if(s->sit>.001f){V Tp[SN],Ap[SC],Bp[SC],G[SN];for(int i=0;i<SN;i++)Tp[i]=add(cp,qrot(cq,snode(i)));for(int b=0;b<SC;b++){Ap[b]=slotp(g,remap[SCA[b]]);Bp[b]=slotp(g,remap[SCB[b]]);}
            seat_shape(G,Tp,Ap,Bp);for(int i=S_COLS;i<SN;i++){m[i]=lerp(m[i],G[i],s->sit);s->x[i]=qrot(w->turn,m[i]);s->v[i]=mul(s->v[i],1-s->sit);}}
        for(int i=0;i<SN;i++){ok&=len(sub(s->x[i],T[i]))<3;}
        if(ok){Q ci=qinv(cq);for(int i=0;i<SB_N;i++){int r=i/S_COLS+1,c=i%S_COLS;Q q=qmul(qmul(sframe(m,r,c),qinv(SRESTQ[i+S_COLS])),SBINDQ[i]);V p=qrot(ci,sub(m[i+S_COLS],cp));
            s->rel[i].q=qnorm(qmul(ci,q));s->rel[i].p[0]=p.x;s->rel[i].p[1]=p.y;s->rel[i].p[2]=p.z;}}
        else{s->alive=0;all=0;}
    }
    for(int i=0;i<SB_N;i++){int k=remap[SB[i].i];if(k<0)continue;Q q;V p;
        if(all){q=qmul(cq,s->rel[i].q);p=add(cp,qrot(cq,v3(s->rel[i].p[0],s->rel[i].p[1],s->rel[i].p[2])));}else{q=qmul(cq,SBINDQ[i]);p=add(cp,qrot(cq,snode(i+S_COLS)));}
        g[k].q=qnorm(q);g[k].p[0]=p.x;g[k].p[1]=p.y;g[k].p[2]=p.z;g[k].s[0]=g[k].s[1]=g[k].s[2]=1;}
    if(!all)s->alive=0;
    return all;
}
