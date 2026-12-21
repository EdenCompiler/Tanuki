#include "../Leaf/lighting.h"
#include "../Tanuki/climate.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    LeafAtmosphere a=leaf_atmosphere_default();
    assert(fabsf(vlen(a.sun_dir)-1)<1e-6f&&a.sun.b>1.f);
    Color p=RGB(.34f,.46f,.22f),lit=leaf_illustration_light(p,a.sun_dir,&a,1),dark=leaf_illustration_light(p,a.sun_dir,&a,0);
    /* Source shader numeric oracle: two bands, warmth and bounded light-k. */
    float k=clampf(.56f+.26f*sqrtf(.75f*.75f+.8f*.8f+1.1f*1.1f),.66f,1.03f);
    float warm=.91f+(1.12f-.91f)*.75f;
    assert(fabsf(lit.r-p.r*lerpf(.52f,warm,.97f)*k)<1e-6f);
    assert(dark.r<lit.r*.65f&&dark.g<lit.g*.65f);
    Color display=leaf_display_aces(lit,1);assert(display.r>lit.r&&display.r<1);
    assert(leaf_fog_amount(&a,V3(0,0,0),V3(0,0,0))==0);
    assert(leaf_fog_amount(&a,V3(0,0,0),V3(100,0,0))>leaf_fog_amount(&a,V3(0,50,0),V3(100,50,0)));
    Color gray=leaf_atmosphere_wash(p,0);assert(gray.r==gray.g&&gray.b==gray.r);
    Weather clear={WEATHER_CLEAR,0},mist={WEATHER_MIST,.8f},rain={WEATHER_RAIN,.9f};
    LeafAtmosphere night=valley_atmosphere(V3(0,0,0),0,clear,true),day=valley_atmosphere(V3(0,0,0),60,clear,true);
    assert(day.sun.r>night.sun.r*2&&day.stars==0&&night.stars>0);
    LeafAtmosphere wet=valley_atmosphere(V3(0,0,0),60,rain,true),m=valley_atmosphere(V3(0,0,0),60,mist,true);
    assert(wet.sun.r<day.sun.r&&wet.clouds[0]>.8f&&wet.density>day.density);
    assert(m.fog_layer[0]==1.5f&&m.density>day.density*2);
    puts("PASS: exact source sun bands, ACES, height fog, lunar/daylight, weather and chromatic atmosphere.");
}
