// cape_physics.asi: cloth physics for "Darth Vader (cape physics 4)" and nobody else.
// It leaves the start of the game's pose routine alone (ViceHook and the emotes mod hold that) and points the five places that use it
// at itself, runs the game's own routine, then moves the cape bones. Any byte not as expected: it does nothing.
#include <windows.h>
#include <stdio.h>
#include "cape.h"
#include "skirt.h"
#include "robe.h"
typedef uint64_t (*Fn)(void*,void*,void*,void*);
static uint8_t*BASE; static Fn POSE,FAST; static char LOGP[MAX_PATH]; static LARGE_INTEGER HZ; static SRWLOCK LK=SRWLOCK_INIT;
static void note(const char*f,...){char b[400];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);FILE*o=fopen(LOGP,"a");if(!o)return;SYSTEMTIME t;GetLocalTime(&t);fprintf(o,"[%02d:%02d:%02d] %s\n",t.wHour,t.wMinute,t.wSecond,b);fclose(o);}
typedef struct {void*skel; LONGLONG last; SRWLOCK lk; Cape c; int rigid,told;} Slot; static Slot SL[16]; static int RIDES,TOLD; static LONGLONG COST; static int RUNS;

// Maul's skirt: the same bookkeeping as the cape's, in slots of its own
typedef struct {void*skel; LONGLONG last; SRWLOCK lk; Skirt c; int told;} SSlot; static SSlot SSL[16]; static int S_TOLD; static SRWLOCK SLK=SRWLOCK_INIT;
static void after_maul(uint8_t*sk,uint8_t*buf,int n,const uint8_t*recs){
    LARGE_INTEGER now; QueryPerformanceCounter(&now); SSlot*s=0;
    AcquireSRWLockExclusive(&SLK);
    if(!S_READY){float e=s_setup(recs);note("skirt bones found, joints off by %.5f m",e);if(!(e<.01f)){S_READY=0;ReleaseSRWLockExclusive(&SLK);return;}}
    for(int i=0;i<16;i++)if(SSL[i].skel==sk){s=&SSL[i];break;}
    if(!s){s=&SSL[0];for(int i=1;i<16;i++)if(SSL[i].last<s->last)s=&SSL[i]; if(!TryAcquireSRWLockExclusive(&s->lk)){ReleaseSRWLockExclusive(&SLK);return;} s->skel=sk;s->c.alive=0;s->last=now.QuadPart;s->told=0;}
    else AcquireSRWLockExclusive(&s->lk);
    ReleaseSRWLockExclusive(&SLK);
    const float*m=*(const float**)(sk+8); V a=v3(m[0],m[1],m[2]),b=v3(m[4],m[5],m[6]),c=v3(m[8],m[9],m[10]); Place w; int16_t t[2]; memcpy(t,&m[15],4);
    float la=len(a),lb=len(b),lc=len(c); int good=la>.5f&&la<2&&lb>.5f&&lb<2&&lc>.5f&&lc<2; Q id={0,0,0,1};
    w.turn=good?qaxes(mul(a,1/la),mul(b,1/lb),mul(c,1/lc)):id; w.pos[0]=m[12]+32.*t[0];w.pos[1]=m[13]+32.*t[1];w.pos[2]=m[14];
    float dt=(float)((double)(now.QuadPart-s->last)/HZ.QuadPart); const int16_t*rm=(const int16_t*)(buf+0x60*(size_t)n+0x30); Xf*g=(Xf*)(buf+0x30*((size_t)n+1));
    int ok=1; for(int i=0;i<S_NBONES;i++)if(rm[i]>=n){ok=0;break;}
    if(ok){ok=skirt_frame(&s->c,g,rm,&w,dt); if(!(dt<.001f))s->last=now.QuadPart;}
    if(!s->told||(ok&&s->told==2)){int off=0;for(int i=0;i<SB_N;i++)off+=rm[SB[i].i]<0; if(S_TOLD<40){S_TOLD++;note("%s: %d skirt bones off, %d bones active",ok?"skirt moving":"skirt only follows the hips",off,n);} s->told=ok?1:2;}
    ReleaseSRWLockExclusive(&s->lk);
}
// Yoda's robe: the same again
typedef struct {void*skel; LONGLONG last; SRWLOCK lk; Robe c; int told;} RSlot; static RSlot RSL[16]; static int R_TOLD; static SRWLOCK RLK=SRWLOCK_INIT;
static void after_yoda(uint8_t*sk,uint8_t*buf,int n,const uint8_t*recs){
    LARGE_INTEGER now; QueryPerformanceCounter(&now); RSlot*s=0;
    AcquireSRWLockExclusive(&RLK);
    if(!R_READY){float e=r_setup(recs);note("robe bones found, joints off by %.5f m",e);if(!(e<.01f)){R_READY=0;ReleaseSRWLockExclusive(&RLK);return;}}
    for(int i=0;i<16;i++)if(RSL[i].skel==sk){s=&RSL[i];break;}
    if(!s){s=&RSL[0];for(int i=1;i<16;i++)if(RSL[i].last<s->last)s=&RSL[i]; if(!TryAcquireSRWLockExclusive(&s->lk)){ReleaseSRWLockExclusive(&RLK);return;} s->skel=sk;s->c.alive=0;s->last=now.QuadPart;s->told=0;}
    else AcquireSRWLockExclusive(&s->lk);
    ReleaseSRWLockExclusive(&RLK);
    const float*m=*(const float**)(sk+8); V a=v3(m[0],m[1],m[2]),b=v3(m[4],m[5],m[6]),c=v3(m[8],m[9],m[10]); Place w; int16_t t[2]; memcpy(t,&m[15],4);
    float la=len(a),lb=len(b),lc=len(c); int good=la>.5f&&la<2&&lb>.5f&&lb<2&&lc>.5f&&lc<2; Q id={0,0,0,1};
    w.turn=good?qaxes(mul(a,1/la),mul(b,1/lb),mul(c,1/lc)):id; w.pos[0]=m[12]+32.*t[0];w.pos[1]=m[13]+32.*t[1];w.pos[2]=m[14];
    float dt=(float)((double)(now.QuadPart-s->last)/HZ.QuadPart); const int16_t*rm=(const int16_t*)(buf+0x60*(size_t)n+0x30); Xf*g=(Xf*)(buf+0x30*((size_t)n+1));
    int ok=1; for(int i=0;i<R_NBONES;i++)if(rm[i]>=n){ok=0;break;}
    if(ok){ok=robe_frame(&s->c,g,rm,&w,dt); if(!(dt<.001f))s->last=now.QuadPart;}
    if(!s->told||(ok&&s->told==2)){int off=0;for(int i=0;i<RB_N;i++)off+=rm[RB[i].i]<0; if(R_TOLD<40){R_TOLD++;note("%s: %d robe bones off, %d bones active",ok?"robe moving":"robe only follows the hips",off,n);} s->told=ok?1:2;}
    ReleaseSRWLockExclusive(&s->lk);
}
int bat_after(uint8_t*sk,uint8_t*buf,int n,const uint8_t*recs,int bike,void(*note)(const char*,...));
int rob_after(uint8_t*sk,uint8_t*buf,int n,const uint8_t*recs,int bike,void(*note)(const char*,...));
static volatile int FOOT;    // 1 once the ride check has seen him out of any vehicle
static volatile int LIMP;    // the game says he is ragdolling: the cape is cloth, not wings
#define N_LIMP 0xa7e3a4aab81b1688ull     // IS_PED_RAGDOLL
static volatile int EXTRA;   // Batman or Robin has been seen: the ride check must run for them too
static void after(uint8_t*sk){
    if(!sk)return; uint8_t*buf=*(uint8_t**)sk,**world=(uint8_t**)(sk+8); int n=*(int*)(sk+0x1D8); if(!buf||!*world||n<100||n>4000||*(int*)(sk+0x1D4)<NBONES||*(int*)(sk+0x14)<1)return;
    uint8_t*sub0=*(uint8_t**)(sk+0x18); if(!sub0||*(uint16_t*)(sub0+0x6C)!=NBONES)return; const uint8_t*recs=*(const uint8_t**)(sub0+0x28); if(!recs)return; if(!is_vader(recs)){if(is_maul(recs))after_maul(sk,buf,n,recs);else if(is_yoda(recs))after_yoda(sk,buf,n,recs);else if(bat_after(sk,buf,n,recs,BIKE|FOOT<<1|LIMP<<2,note)||rob_after(sk,buf,n,recs,BIKE|FOOT<<1|LIMP<<2,note))EXTRA=1;return;}
    LARGE_INTEGER now,end; QueryPerformanceCounter(&now); Slot*s=0;
    AcquireSRWLockExclusive(&LK);
    if(!READY){float e=setup(recs);note("cape bones found, joints off by %.5f m",e);if(!(e<.01f)){READY=0;ReleaseSRWLockExclusive(&LK);return;}}
    for(int i=0;i<16;i++)if(SL[i].skel==sk){s=&SL[i];break;}
    if(!s){s=&SL[0];for(int i=1;i<16;i++)if(SL[i].last<s->last)s=&SL[i]; if(!TryAcquireSRWLockExclusive(&s->lk)){ReleaseSRWLockExclusive(&LK);return;} s->skel=sk;s->c.alive=0;s->last=now.QuadPart;s->told=0;}
    else AcquireSRWLockExclusive(&s->lk);
    ReleaseSRWLockExclusive(&LK);
    const float*m=*(const float**)(sk+8); V a=v3(m[0],m[1],m[2]),b=v3(m[4],m[5],m[6]),c=v3(m[8],m[9],m[10]); Place w; int16_t t[2]; memcpy(t,&m[15],4);
    float la=len(a),lb=len(b),lc=len(c); int good=la>.5f&&la<2&&lb>.5f&&lb<2&&lc>.5f&&lc<2; Q id={0,0,0,1};
    w.turn=good?qaxes(mul(a,1/la),mul(b,1/lb),mul(c,1/lc)):id; w.pos[0]=m[12]+32.*t[0];w.pos[1]=m[13]+32.*t[1];w.pos[2]=m[14];
    float dt=(float)((double)(now.QuadPart-s->last)/HZ.QuadPart); const int16_t*rm=(const int16_t*)(buf+0x60*(size_t)n+0x30); Xf*g=(Xf*)(buf+0x30*((size_t)n+1));
    int ok=1; for(int i=0;i<NBONES;i++)if(rm[i]>=n){ok=0;break;}
    double was[2]={s->c.pos[0],s->c.pos[1]};
    if(ok){ok=cape_frame(&s->c,g,rm,&w,dt); if(!(dt<.001f))s->last=now.QuadPart;}
    if(ok&&s->c.calm>.5f&&!BIKE&&RIDES<10){static LONGLONG next; double v=dt>.001f?sqrt((w.pos[0]-was[0])*(w.pos[0]-was[0])+(w.pos[1]-was[1])*(w.pos[1]-was[1]))/dt:0; if(v>4&&v<150&&now.QuadPart>next){next=now.QuadPart+20*HZ.QuadPart;RIDES++;note("sitting and moving at %.0f m/s, no wind",v);}}
    if(!s->told||(ok&&s->told==2)){int off=0;for(int i=0;i<NB;i++)off+=rm[CAPE[i].i]<0; if(TOLD<40){TOLD++;note("%s: %d cape bones off, %d bones active, at %.1f %.1f %.1f, axes %.2f %.2f %.2f",ok?"cape moving":"cape only follows the chest",off,n,w.pos[0],w.pos[1],w.pos[2],la,lb,lc);} s->told=ok?1:2;}
    ReleaseSRWLockExclusive(&s->lk);
    QueryPerformanceCounter(&end); InterlockedAdd64(&COST,end.QuadPart-now.QuadPart); if(InterlockedIncrement((LONG*)&RUNS)==2000)note("2000 frames, %.0f microseconds each",1e6*COST/HZ.QuadPart/2000);
}
static uint64_t my_pose(void*a,void*b,void*c,void*d){uint64_t r=POSE(a,b,c,d);after(a);return r;}
static uint64_t my_fast(void*a,void*b,void*c,void*d){uint64_t r=FAST(a,b,c,d);after(*(uint8_t**)((uint8_t*)a+0x30));return r;}

typedef struct {uint32_t at; uint8_t op[3]; int nop; uint32_t to; int fast;} Spot;   // where, the bytes before the distance, what it points to
static const Spot SPOT[5]={{0x48AB436,{0xE8},1,0x4DA5740,0},{0x2BB4564,{0xE8},1,0x4DA5740,0},{0x4DA56C3,{0xE8},1,0x4DA5740,0},{0x329761,{0xE8},1,0x4DA5740,0},{0x48AA671,{0x48,0x8D,0x05},3,0x48AB040,1}};
static int as_expected(void){for(int i=0;i<5;i++){const Spot*s=&SPOT[i];uint8_t*p=BASE+s->at;int32_t d;memcpy(&d,p+s->nop,4);if(memcmp(p,s->op,s->nop)||(uint32_t)(s->at+s->nop+4+d)!=s->to)return 0;}
    return 1;}
static int swap4(uint8_t*p,int32_t v){                             // one write, so a thread never reads half an address
    DWORD o; if(!VirtualProtect(p,4,PAGE_EXECUTE_READWRITE,&o))return 0; int ok=0;
    uintptr_t q=(uintptr_t)p; if((q&7)<=4){volatile LONG64*w=(LONG64*)(q&~7ull);for(int k=0;k<100&&!ok;k++){LONG64 a=*w,b=a;memcpy((uint8_t*)&b+(q&7),&v,4);ok=InterlockedCompareExchange64(w,b,a)==a;}}
    else if((q&15)<=12){unsigned __int128 a,b,*w=(void*)(q&~15ull);for(int k=0;k<100&&!ok;k++){memcpy(&a,w,16);b=a;memcpy((uint8_t*)&b+(q&15),&v,4);ok=__sync_bool_compare_and_swap(w,a,b);}}
    VirtualProtect(p,4,o,&o); FlushInstructionCache(GetCurrentProcess(),p,4); return ok;
}
static uint8_t*near_page(uint8_t*from){
    for(uint64_t d=0x10000;d<0x70000000;d+=0x10000)for(int s=0;s<2;s++){uint8_t*p=(uint8_t*)(((uintptr_t)from&~0xFFFFull)+(s?d:-d));
        MEMORY_BASIC_INFORMATION m;if(VirtualQuery(p,&m,sizeof m)&&m.State==MEM_FREE){uint8_t*r=VirtualAlloc(p,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(r)return r;}}
    return 0;
}
static int hook(void){
    uint8_t*pg=near_page(BASE+0x48AB000); if(!pg)return note("no room near the game, nothing changed"),0;
    void*to[2]={(void*)my_pose,(void*)my_fast}; for(int i=0;i<2;i++){uint8_t*p=pg+32*i;memcpy(p,"\xFF\x25\0\0\0\0",6);memcpy(p+6,&to[i],8);}
    DWORD o; if(!VirtualProtect(pg,4096,PAGE_EXECUTE_READ,&o))return note("no permission, nothing changed"),0; FlushInstructionCache(GetCurrentProcess(),pg,4096);
    int64_t d[5]; for(int i=0;i<5;i++){const Spot*s=&SPOT[i];d[i]=(pg+32*s->fast)-(BASE+s->at+s->nop+4);if(d[i]!=(int32_t)d[i])return note("too far, nothing changed"),0;}
    for(int i=0;i<5;i++)if(!swap4(BASE+SPOT[i].at+SPOT[i].nop,(int32_t)d[i])){note("place %d would not change, putting the others back",i);
        while(i--)swap4(BASE+SPOT[i].at+SPOT[i].nop,(int32_t)(SPOT[i].to-SPOT[i].at-SPOT[i].nop-4));return 0;}
    return 1;
}
// Asks the game now and then whether the player is on a bike. ViceHook runs this on the game's own script thread and guards the calls.
static HMODULE ME; static void(*NINIT)(uint64_t); static void(*NPUSH)(uint64_t); static uint64_t*(*NCALL)(void); static int(*NHAS)(uint64_t); static void(*WAITMS)(unsigned long);
#define N_PED 0x6471f11ff69d8a77ull      // PLAYER_PED_ID, gives the 16 bytes that name a character
#define N_VEH 0xe5d157829f6b52feull      // GET_VEHICLE_PED_IS_USING (character, 0), 16 bytes
#define N_MODEL 0x6def2c9a2589560cull    // GET_ENTITY_MODEL
// IS_PED_ON_ANY_BIKE says no on motorcycles in this game, so it looks at the kind of vehicle instead: anything ridden in the open
static const struct {uint64_t h; const char*name;} KIND[4]={{0xdeda33888cce42e0ull,"motorcycle"},{0xd7ca5ae9d45f5198ull,"bicycle"},{0xeafceb0e8164eabfull,"quad bike"},{0xb9874e62fb539c94ull,"jet ski"}};
static void rider(void){int told=0,asked=0; uint64_t seen=0; for(;;WAITMS(150)){
    if(!READY&&!S_READY&&!R_READY&&!EXTRA)continue; if(!asked){asked=1;int m=!NHAS(N_PED)||!NHAS(N_VEH)||!NHAS(N_MODEL);char no[80]="";for(int i=0;i<4;i++)if(!NHAS(KIND[i].h)){strcat(no," ");strcat(no,KIND[i].name);}note("ride check running%s%s%s",m?", but the game does not know the calls it needs":"",*no?", cannot ask about:":"",no);if(m)asked=2;} if(asked==2)continue;
    uint64_t p[2]={0,0},v[2]={0,0},m=0,*r; NINIT(N_PED); r=NCALL(); if(r){p[0]=r[0];p[1]=r[1];}
    if(p[0]){NINIT(N_VEH);NPUSH(p[0]);NPUSH(p[1]);NPUSH(0);r=NCALL();if(r){v[0]=r[0];v[1]=r[1];}}
    if(v[0]){NINIT(N_MODEL);NPUSH(v[0]);NPUSH(v[1]);r=NCALL();if(r)m=r[0];}
    int limp=0; if(p[0]&&NHAS(N_LIMP)){NINIT(N_LIMP);NPUSH(p[0]);NPUSH(p[1]);r=NCALL();if(r)limp=(r[0]&0xFF)!=0;}
    {static int said; if(limp&&!LIMP&&said<20){said++;note("ragdoll: cape is cloth");}} LIMP=limp;
    FOOT=p[0]&&!v[0]; if(m==seen)continue; seen=m; int k=-1; if(m)for(int i=0;i<4&&k<0;i++)if(NHAS(KIND[i].h)){NINIT(KIND[i].h);NPUSH(m);r=NCALL();if(r&&(r[0]&0xFF)){k=i;if(!i&&NHAS(KIND[1].h)){NINIT(KIND[1].h);NPUSH(m);r=NCALL();if(r&&(r[0]&0xFF))k=1;}}}
    BIKE=k>=0; if(told<60){told++;if(!m)note("no vehicle");else note("vehicle %016llX: %s",(unsigned long long)m,k>=0?KIND[k].name:"closed or other, wind off");}}}
static void ask_bikes(HMODULE h){
    void(*reg)(HMODULE,void(*)(void))=(void*)GetProcAddress(h,"scriptRegister"); NINIT=(void*)GetProcAddress(h,"nativeInit"); NPUSH=(void*)GetProcAddress(h,"nativePush64"); NCALL=(void*)GetProcAddress(h,"nativeCall"); NHAS=(void*)GetProcAddress(h,"nativeExists"); WAITMS=(void*)GetProcAddress(h,"scriptWait");
    if(!reg||!NINIT||!NPUSH||!NCALL||!NHAS||!WAITMS){note("no way to ask about bikes");return;} reg(ME,rider);
}
static DWORD WINAPI begin(void*x){
    (void)x; QueryPerformanceFrequency(&HZ); int seen=0; note("cape physics 6 loaded (Vader as 4c, Maul as 5c, plus Yoda's robe, Batman and Robin)");
    for(int i=0;i<600;i++,Sleep(100)){HMODULE h=GetModuleHandleA("ViceHook.dll");if(!h)continue;uint8_t*(*f)(void)=(void*)GetProcAddress(h,"getGameBase");if(!f||!(BASE=f()))continue;
        IMAGE_NT_HEADERS*nt=(void*)(BASE+*(int*)(BASE+0x3C)); if(nt->OptionalHeader.SizeOfImage<0x4DA6000)break; seen=1;
        if(as_expected()){POSE=(Fn)(BASE+0x4DA5740);FAST=(Fn)(BASE+0x48AB040);int ok=hook();note(ok?"ready":"not started");if(ok)ask_bikes(h);return 0;}}
    note(seen?"this game version is different, nothing changed":"the game was not found, nothing changed"); return 0;
}
#ifndef TEST
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,void*r){
    (void)r; if(why==DLL_PROCESS_ATTACH){ME=h;HMODULE me;DisableThreadLibraryCalls(h);GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(char*)DllMain,&me); // stays loaded, the game points at it
        GetModuleFileNameA(h,LOGP,MAX_PATH-8);char*d=strrchr(LOGP,'.');if(d)strcpy(d,".log");DeleteFileA(LOGP);HANDLE t=CreateThread(0,0,begin,0,0,0);if(t)CloseHandle(t);}
    return TRUE;
}
#endif
