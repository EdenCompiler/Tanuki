#include "reference_scenery.h"
#include "woodland.h"
#include "scenery_layout.h"
#include "land_use.h"
#include "climate.h"
#include <string.h>

/* Site-to-site footpaths are quiet worn tracks, not prebuilt highways.
   They approach both pools on dry ground and preserve the echo puzzle. */
static const float paths[][4]={
    {-134,119,-119,112},{-119,112,-112,108},
    {-112,108,-120,101},{-120,101,-128,96},
    {-112,108,-103,104},{-103,104,-99,98},
    {-99,98,-93,91},{-93,91,-97,83},
    {-97,83,-106,78}
};
static float distance_segment(float x,float z,const float *p){
    float dx=p[2]-p[0],dz=p[3]-p[1],s=clampf(((x-p[0])*dx+(z-p[1])*dz)/(dx*dx+dz*dz),0,1);
    return hypotf(x-p[0]-s*dx,z-p[1]-s*dz);
}
float woodland_trail_distance(float x,float z){
    if(x<-142||x>-83||z<68||z>130)return 1000;
    float d=1000;for(unsigned k=0;k<sizeof paths/sizeof paths[0];k++)d=fminf(d,distance_segment(x,z,paths[k]));
    return d;
}
void woodland_pigment(float x,float z,float *wear,float *court){
    *wear=1-smoothstep(.55f,2.2f,woodland_trail_distance(x,z));
    *court=1-smoothstep(6.6f,9.2f,hypotf(x+112,z-108));
}
static float density(WoodlandKind k,float x,float z,uint32_t seed){
    float grove=leaf_fbm(17+x*.018f,z*.018f-9,3),
          patch=leaf_fbm(x*.043f+.007f*(seed%997),7+z*.043f,2);
    float base=.67f*grove+.33f*patch;
    if(k==WOOD_ROCK)return clampf(.68f+.72f*patch,.30f,1);
    if(k==WOOD_MUSHROOM)return clampf(.58f+1.10f*patch,.19f,1);
    if(k==WOOD_GRASS)return clampf(.79f+.54f*base,.42f,1);
    return clampf(.58f+1.05f*base,.20f,1);
}
void woodland_generate(WoodlandLayout *out,const Terrain *t,uint32_t seed){
    memset(out,0,sizeof *out);leaf_scatter_init(&out->occupancy,-185,36,5);
    /* Source region roster; pines supplement the region as the source's
       ambient wild flora do. The same SplitMix32 sequence advances on
       every attempt, accepted or not. */
    static const struct {WoodlandKind kind;unsigned attempts;float radius,min,max;} roster[]={
        {WOOD_QUOTE,260,.60f,-.8f,13},{WOOD_ROUND,50,.70f,-.8f,13},
        {WOOD_PINE,135,.70f,-.8f,13},{WOOD_MUSHROOM,50,0,-1.2f,13},
        {WOOD_GRASS,700,0,-.8f,9},{WOOD_ROCK,30,1.1f,-.8f,13},
        /* Ambient woodland layer on the expanded C terrain; original
           regional 260/50 pass remains distinct. */
        {WOOD_QUOTE,155,.60f,-.8f,13},{WOOD_ROUND,40,.70f,-.8f,13}};
    for(unsigned k=0;k<sizeof roster/sizeof roster[0];k++){
        WoodlandKind kind=roster[k].kind;float r=roster[k].radius;
        uint32_t salt=seed+1977+61*k,state=leaf_hash(salt);
        for(unsigned i=0;i<roster[k].attempts;i++){
            float x=-110+104*(leaf_rng(&state)-.5f),z=112+104*(leaf_rng(&state)-.5f),roll=leaf_rng(&state);
            uint32_t item=leaf_hash(salt+i*17u);float scale=.8f+.8f*leaf_unit(leaf_hash2(item,3));
            float d=hypotf(x+112,z-108),shore=fminf(hypotf(x+112,z-96),hypotf(x+103,z-87));
            if(region_at(V3(x,0,z))!=REGION_WOOD||roll>=density(kind,x,z,salt))continue;
            if(d<(r>0?13.5f:7.7f)||shore<(r>0?6.4f:4.5f)||woodland_trail_distance(x,z)<(r>0?2.5f+r:.9f))continue;
            float h=terrain_height(t,x,z);
            if(h<roster[k].min||h>roster[k].max)continue;
            if(r>0&&(fabsf(terrain_height(t,x+1,z)-h)>.92f||fabsf(terrain_height(t,x,z+1)-h)>.92f))continue;
            if(r>0&&!leaf_scatter_reserve(&out->occupancy,x,z,r*scale,.70f))continue;
            if(out->count<WOODLAND_MAX)out->plants[out->count++]=(WoodlandPlant){V3(x,h,z),scale,r*scale,item,kind};
        }
    }
}
const WoodlandLayout *woodland_layout(const Terrain *t){
    static WoodlandLayout cached;static const Terrain *last;static uint32_t seed;
    if(t!=last||t->seed!=seed){woodland_generate(&cached,t,t->seed);last=t;seed=t->seed;}
    return &cached;
}
bool woodland_blocks(const Terrain *t,Vec3 p,float r){
    if(reference_scenery_active(t)){if(reference_scenery_blocks(t,p,r))return true;}
    else if(!t->seed&&flora_reference_blocks(t,p,r))return true;
    if(hypotf(p.x+110,p.z-112)>57)return false;
    if(p.y>terrain_height(t,p.x,p.z)+2.2f)return false;
    const WoodlandLayout *w=t->seed&&!reference_scenery_active(t)?woodland_layout(t):NULL;
    if(w&&!leaf_scatter_clear(&w->occupancy,p.x,p.z,r,0)){
        for(size_t i=0;i<w->count;i++){
            const WoodlandPlant *plant=&w->plants[i];
            if(plant->radius>0&&xzdist(p,plant->position)<r+plant->radius&&
               !land_use_clearance(t,plant->position.x,plant->position.z,plant->radius*2.8f))return true;
        }
    }
    /* The original shrine's ten posts occupy the outer stone circle. */
    for(int i=0;i<10;i++){
        float a=i*LEAF_TAU/10,x=-112+12*cosf(a),z=108+12*sinf(a);
        if(hypotf(p.x-x,p.z-z)<r+.48f&&terrain_height(t,x,z)>WATER_LEVEL+.12f)return true;
    }
    return false;
}
