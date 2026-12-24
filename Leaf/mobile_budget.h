#ifndef LEAF_MOBILE_BUDGET_H
#define LEAF_MOBILE_BUDGET_H
#include <stdbool.h>
#include <math.h>
/* Hysteretic wall-time governor. It cannot manufacture FPS; it keeps
   discretionary rendering work affordable under sustained GPU/thermal pressure.
   Resolution has its own bounds; simulation rate and collision are unchanged. */
typedef struct {float cost_ms,gpu_ms,slow_s,fast_s,age_s;unsigned level;} LeafMobileBudget;
static inline void leaf_mobile_budget_reset(LeafMobileBudget *b){*b=(LeafMobileBudget){0};}
static inline unsigned leaf_mobile_budget_update(LeafMobileBudget *b,float dt,float cost,float gpu,int thermal,bool enabled){
    if(!enabled){leaf_mobile_budget_reset(b);return 0;}
    if(!isfinite(dt)||dt<0)dt=0;if(dt>.25f)dt=.25f;
    if(!isfinite(cost)||cost<=0)cost=33.f;
    float blend=fminf(1.f,dt*4.f);
    b->cost_ms=b->cost_ms>0?b->cost_ms+(cost-b->cost_ms)*blend:cost;
    if(isfinite(gpu)&&gpu>0)b->gpu_ms=b->gpu_ms>0?b->gpu_ms+(gpu-b->gpu_ms)*blend:gpu;
    float stress=fmaxf(b->cost_ms,b->gpu_ms);
    unsigned floor=thermal>=3?2:thermal==2?1:0;
    if(b->level<floor)b->level=floor;
    /* Fast drop under sustained >40ms pressure; at the worst tier no extra
       scenery reductions below the explicit 17k budget. A single loading
       hitch doesn't immediately lower the visual profile. */
    if(stress>48.f||thermal>=2){
        b->slow_s+=dt;b->fast_s=0;
        float need=stress>85.f?.8f:stress>60.f?1.4f:2.5f;
        if(b->slow_s>=need&&b->level<3){b->level++;b->slow_s=0;b->age_s=0;}
    }else if(stress<33.5f&&thermal<2){
        b->fast_s+=dt;b->slow_s=0;
        if(b->fast_s>15.f&&b->age_s>15.f&&b->level>floor){b->level--;b->fast_s=0;b->age_s=0;}
    }else{b->slow_s=0;b->fast_s=0;}
    b->age_s+=dt;return b->level;
}
static inline unsigned leaf_mobile_scenery_budget(bool low,unsigned level){
    static const unsigned performance[]={45000,33000,24000,17500},economy[]={28000,22000,17000,13000};
    if(level>3)level=3;return low?economy[level]:performance[level];
}
#endif
