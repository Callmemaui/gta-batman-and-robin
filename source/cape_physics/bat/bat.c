// Batman's cape: the same solver as Vader's (cape.h, unchanged) with his own tables (bones.h made by ../gen.py). Its own translation
// unit, so nothing of the other three characters' code or data is shared or changed.
#include <windows.h>
#include <stdio.h>
#include "cape.h"
typedef struct {void*skel; LONGLONG last; SRWLOCK lk; Cape c; int told;} Slot; static Slot SL[16]; static SRWLOCK LK=SRWLOCK_INIT; static int TOLD;
int bat_after(uint8_t*sk,uint8_t*buf,int n,const uint8_t*recs,int bike,void(*note)(const char*,...)){
    if(!is_vader(recs))return 0;                     // "is it our man", against Batman's table
    LARGE_INTEGER now,hz; QueryPerformanceCounter(&now); QueryPerformanceFrequency(&hz); Slot*s=0; BIKE=bike&1; FOOT=(bike>>1)&1; LIMP=(bike>>2)&1;
    AcquireSRWLockExclusive(&LK);
    if(!READY){float e=setup(recs);note("Batman cape bones found, joints off by %.5f m",e);if(!(e<.01f)){READY=0;ReleaseSRWLockExclusive(&LK);return 0;}}
    for(int i=0;i<16;i++)if(SL[i].skel==sk){s=&SL[i];break;}
    if(!s){s=&SL[0];for(int i=1;i<16;i++)if(SL[i].last<s->last)s=&SL[i]; if(!TryAcquireSRWLockExclusive(&s->lk)){ReleaseSRWLockExclusive(&LK);return 1;} s->skel=sk;s->c.alive=0;s->last=now.QuadPart;s->told=0;}
    else AcquireSRWLockExclusive(&s->lk);
    ReleaseSRWLockExclusive(&LK);
    const float*m=*(const float**)(sk+8); V a=v3(m[0],m[1],m[2]),b=v3(m[4],m[5],m[6]),c=v3(m[8],m[9],m[10]); Place w; int16_t t[2]; memcpy(t,&m[15],4);
    float la=len(a),lb=len(b),lc=len(c); int good=la>.5f&&la<2&&lb>.5f&&lb<2&&lc>.5f&&lc<2; Q id={0,0,0,1};
    w.turn=good?qaxes(mul(a,1/la),mul(b,1/lb),mul(c,1/lc)):id; w.pos[0]=m[12]+32.*t[0];w.pos[1]=m[13]+32.*t[1];w.pos[2]=m[14];
    float dt=(float)((double)(now.QuadPart-s->last)/hz.QuadPart); const int16_t*rm=(const int16_t*)(buf+0x60*(size_t)n+0x30); Xf*g=(Xf*)(buf+0x30*((size_t)n+1));
    int ok=1; for(int i=0;i<NBONES;i++)if(rm[i]>=n){ok=0;break;}
    if(ok){ok=cape_frame(&s->c,g,rm,&w,dt); if(!(dt<.001f))s->last=now.QuadPart;}
    if(!s->told||(ok&&s->told==2)){int off=0;for(int i=0;i<NB;i++)off+=rm[CAPE[i].i]<0; if(TOLD<40){TOLD++;note("%s: %d cape bones off, %d bones active",ok?"Batman cape moving":"Batman cape only follows the chest",off,n);} s->told=ok?1:2;}
    ReleaseSRWLockExclusive(&s->lk); return 1;
}
