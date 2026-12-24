#ifndef TANUKI_SOURCE_POSTFX_H
#define TANUKI_SOURCE_POSTFX_H
#include "source_vfx_state.h"
#include <stddef.h>
/* Reference picture-space effects; no per-frame heap use. UV is bottom-left origin. */
typedef struct {float aberration,radial,focus[2],shock[4];} SourcePostFields;
static inline SourcePostFields source_post_fields(const SourceVfxEvent*events,size_t count,float time,Mat4 vp){
    SourcePostFields out={.focus={.5f,.5f},.shock={.5f,.5f,0,0}};
    const float *m=vp.m;
    for(size_t i=0;i<count;i++){
        const SourceVfxEvent *v=events+i;if(!v->active)continue;
        float e=(time-v->born)/fmaxf(.01f,v->life);if(e<0||e>1)continue;
        float left=1-e,x=v->origin.x,y=v->origin.y,z=v->origin.z;
        float w=m[3]*x+m[7]*y+m[11]*z+m[15];bool visible=w>0.0001f;
        float u=visible?.5f+.5f*(m[0]*x+m[4]*y+m[8]*z+m[12])/w:.5f;
        float vv=visible?.5f+.5f*(m[1]*x+m[5]*y+m[9]*z+m[13])/w:.5f;
        if(v->kind==SV_BURST||v->kind==SV_SLASH){
            float k=.004f*fminf(2,v->size)*left*left;
            if(k>out.aberration){out.aberration=k;if(visible){out.focus[0]=u;out.focus[1]=vv;}}
        }else if(v->kind==SV_SHOCK){
            float k=.03f*fminf(1.5f,v->size/5)*left;
            if(visible&&k>out.shock[3]){out.shock[0]=u;out.shock[1]=vv;out.shock[2]=.9f*(1-left*left);out.shock[3]=k;out.aberration=fmaxf(out.aberration,.5f*k);}
        }else if(v->kind==SV_PILLAR){
            float k=.03f*left;
            if(k>out.radial){out.radial=k;if(visible){out.focus[0]=u;out.focus[1]=vv;}}
        }
    }
    return out;
}
#endif
