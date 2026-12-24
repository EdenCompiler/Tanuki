#include "../Tanuki/source_postfx.h"
#include <assert.h>
#include <stdio.h>
static void near(float a,float b){assert(fabsf(a-b)<1e-6f);}
int main(void){
    Mat4 vp={{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}};
    SourceVfxEvent e[]={
        {.origin={-.5f,.5f,0},.born=0,.size=2,.life=2,.kind=SV_SLASH,.active=1},
        {.origin={.5f,-.5f,0},.born=0,.size=5,.life=2,.kind=SV_SHOCK,.active=1},
        {.origin={.25f,.25f,0},.born=0,.size=3,.life=2,.kind=SV_PILLAR,.active=1},
        {.origin={10,10,0},.born=3,.size=20,.life=1,.kind=SV_SHOCK,.active=1}
    };
    for(int i=0;i<=100;i++){
        float t=.02f*i,l=1-t/2;
        SourcePostFields p=source_post_fields(e,4,t,vp);
        near(p.aberration,fmaxf(.008f*l*l,.015f*l));near(p.radial,.03f*l);
        if(l>0){near(p.focus[0],.625f);near(p.focus[1],.625f);near(p.shock[0],.75f);near(p.shock[1],.25f);near(p.shock[2],.9f*(1-l*l));}
        near(p.shock[3],.03f*l);
    }
    SourcePostFields p=source_post_fields(e,4,5,vp);near(p.aberration,0);near(p.radial,0);near(p.shock[3],0);
    puts("R39 source post effects: 101 time samples, focus, radial, shock and aberration matched.");return 0;
}
