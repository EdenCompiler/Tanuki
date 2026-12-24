#include "../Leaf/lighting.h"
#include "../Tanuki/climate.h"
#include <assert.h>
#include <stdio.h>
#include "fixtures/atmosphere_reference_v99.h"
#include "../Tanuki/landmarks.h"
#include <stdlib.h>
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
    const WeatherKind source_weather[]={WEATHER_CLEAR,WEATHER_RAIN,WEATHER_MIST,WEATHER_DUST,WEATHER_SNOW};
    float error=0;
    for(size_t i=0;i<sizeof source_atmosphere/sizeof *source_atmosphere;i++){
        const SourceAtmosphereFixture *q=&source_atmosphere[i];
        LeafAtmosphere l=valley_atmosphere(V3(q->x,0,q->z),q->clock,(Weather){source_weather[q->weather],q->strength},q->living);
        float v[]={l.sun_dir.x,l.sun_dir.y,l.sun_dir.z,l.sun.r,l.sun.g,l.sun.b,l.ambient.r,l.ambient.g,l.ambient.b,
          l.fog.r,l.fog.g,l.fog.b,l.horizon.r,l.horizon.g,l.horizon.b,l.zenith.r,l.zenith.g,l.zenith.b,
          l.water.r,l.water.g,l.water.b,l.density,l.stars,l.moon_size};
        for(int k=0;k<24;k++)error=fmaxf(error,fabsf(v[k]-q->v[k]));
    }
    printf("Original atmosphere: %zu scenarios, max component error %.7f\n",sizeof source_atmosphere/sizeof *source_atmosphere,error);
    assert(error<.0001f);
    Game *game=calloc(1,sizeof *game);Terrain *t=calloc(1,sizeof *t);
    assert(game&&t&&terrain_generate(t,0));game->terrain=t;game->mode=STORY;Vec3 light;
    assert(landmark_fragment_light(game,0,&light));assert(fabsf(light.y-terrain_height(t,6,10.2f)-1)<1e-5f);
    Mesh glow={0};landmark_fragment_glow(&glow,game,V3(0,0,8),18);size_t present=glow.count;assert(present>0);
    mesh_clear(&glow);game->lore_found|=1u;assert(!landmark_fragment_light(game,0,&light));
    landmark_fragment_glow(&glow,game,V3(0,0,8),18);assert(glow.count<present);
    mesh_free(&glow);free(game);free(t);
    puts("PASS: exact source sun bands, ACES, height fog, lunar/daylight, weather and chromatic atmosphere.");
}
