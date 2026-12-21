#include "scenery_layout.h"
#include "dungeons.h"
#include "land_use.h"
#include <string.h>

typedef struct {
    int area;
    FloraKind kind;
    unsigned attempts, seed;
    float x,z,extent,margin,lo,hi,radius;
} FloraPass;
#include "scenery_reference.h"

static float segment_distance(float x,float z,const float *a,const float *b){
    float dx=b[0]-a[0],dz=b[1]-a[1];
    float u=clampf(((x-a[0])*dx+(z-a[1])*dz)/fmaxf(.0001f,dx*dx+dz*dz),0,1);
    return hypotf(x-a[0]-u*dx,z-a[1]-u*dz);
}
static bool rail_clearance(float x,float z,float radius){
    if(x<-550||x>335||z<150||z>415)return false;
    static const float stations[][2]={{320,166},{-80,397},{-535,326}};
    for(int i=0;i<3;i++)
        if(fabsf(x-stations[i][0])<8+radius&&fabsf(z-stations[i][1]-3.25f)<4+radius)return true;
    for(int route=0;route<2;route++)for(int i=1;i<91;i++)
        if(segment_distance(x,z,flora_rail_samples[route][i-1],flora_rail_samples[route][i])<radius)return true;
    return false;
}
static bool frontier_clearance(float x,float z,float radius){
    for(int i=0;i<TOWN_COUNT;i++){
        Vec3 p=town_defs[i].pos;
        float t=(x*p.x+z*p.z)/(p.x*p.x+p.z*p.z);
        if(t<.60f||t>.98f)continue;
        float len=hypotf(p.x,p.z),side=1.1f*sinf(35*t);
        if(hypotf(x-(p.x*t+p.z/len*side),z-(p.z*t-p.x/len*side))<=radius)return true;
    }
    return false;
}
static float source_road_rise(float x,float z){
    float paved;
    if(x*x+z*z<49||(x+30)*(x+30)+(z-18)*(z-18)<25||
       (x-23)*(x-23)+(z-43)*(z-43)<49||dungeon_floor_at(x,z,&paved))return 0;
    float rise=0;
    for(unsigned i=0;i<sizeof flora_road_segments/sizeof *flora_road_segments;i++){
        const float *s=flora_road_segments[i];float w=s[4];
        if(x<fminf(s[0],s[2])-w||x>fmaxf(s[0],s[2])+w||
           z<fminf(s[1],s[3])-w||z>fmaxf(s[1],s[3])+w)continue;
        float f=segment_distance(x,z,s,s+2)/w;
        if(f<1)rise=fmaxf(rise,s[5]*(1-.30f*f*f)*(1-smoothstep(.78f,1,f)));
    }
    return rise;
}
static float source_height(const Terrain *t,float x,float z){
    float y=terrain_visual_height(t,x,z)+source_road_rise(x,z),paved;
    return dungeon_floor_at(x,z,&paved)?fmaxf(y,paved):y;
}
static float density(FloraKind kind,float x,float z,unsigned seed){
    float grove=leaf_fbm(17+x*.018f,z*.018f-9,3);
    float patch=leaf_fbm(x*.043f+.007f*(seed%997),7+z*.043f,2);
    float base=.67f*grove+.33f*patch;
    switch(kind){
        case FLORA_PINE:case FLORA_SNOW_PINE:case FLORA_ROUND:case FLORA_QUOTE:case FLORA_WILLOW:
            return clampf(.58f+1.05f*base,.20f,1);
        case FLORA_CACTUS:case FLORA_SPIRE:case FLORA_ROCK:case FLORA_SANDSTONE:case FLORA_ICE_ROCK:
            return clampf(.68f+.72f*patch,.30f,1);
        case FLORA_MUSHROOM:case FLORA_REED:return clampf(.58f+1.10f*patch,.19f,1);
        default:return clampf(.79f+.54f*base,.42f,1);
    }
}
static unsigned bucket(int x,int z){return leaf_hash2(x,z)&(FLORA_BUCKETS-1);}
static bool reserved(const FloraLayout *l,float x,float z,float radius,float margin,const Terrain *t){
    int cx=(int)floorf(x/5),cz=(int)floorf(z/5);
    int reach=margin>0?1:(int)ceilf((radius+1.2f)/5);
    for(int i=cx-reach;i<=cx+reach;i++)for(int j=cz-reach;j<=cz+reach;j++)
        for(uint16_t n=l->head[bucket(i,j)];n;n=l->plants[n-1].next){
            const FloraPlacement *p=&l->plants[n-1];
            if((int)floorf(p->position.x/5)!=i||(int)floorf(p->position.z/5)!=j)continue;
            float dx=p->position.x-x,dz=p->position.z-z,r=p->radius+radius+margin;
            if(dx*dx+dz*dz<r*r&&(!t||!land_use_clearance(t,p->position.x,p->position.z,p->radius*1.45f)))return true;
        }
    return false;
}
void flora_reference_generate(FloraLayout *l,const Terrain *t){
    memset(l,0,sizeof *l);
    if(t->seed)return;
    for(unsigned k=0;k<sizeof flora_passes/sizeof *flora_passes;k++){
        FloraPass p=flora_passes[k];
        uint32_t state=leaf_hash(p.seed),key=p.seed%4000;
        for(unsigned i=0;i<p.attempts;i++){
            /* Source RNG range always consumes three values, regardless of
               acceptance. Match Lisp's lerp operation and pass order. */
            float x=p.x+lerpf(-p.extent,p.extent,leaf_rng(&state));
            float z=p.z+lerpf(-p.extent,p.extent,leaf_rng(&state));
            float roll=leaf_rng(&state);
            int owner=p.area==17?-1:p.area;
            if(x*x+z*z>=1782.f*1782.f||terrain_reference_region(x,z)!=owner)continue;
            if(x>-35&&x<37&&z>-24&&z<54)continue;
            if(terrain_reference_near_trail(x,z,3.4f+p.radius)||
               frontier_clearance(x,z,2.5f+p.radius)||
               source_road_rise(x,z)>0||rail_clearance(x,z,p.radius+3.25f)||
               terrain_reference_near_site(x,z,p.margin))continue;
            float y=source_height(t,x,z);
            if(y<p.lo||y>p.hi||roll>=density(p.kind,x,z,p.seed))continue;
            if(p.radius>0&&(reserved(l,x,z,p.radius,.7f,NULL)||
               fmaxf(fabsf(source_height(t,x+1,z)-y),fabsf(source_height(t,x,z+1)-y))>=.92f))continue;
            if(l->count>=FLORA_CAPACITY)return;
            FloraPlacement plant={V3(x,y,z),p.radius,(uint16_t)key++,0,(uint8_t)p.kind,(uint8_t)p.area};
            if(p.radius>0){
                unsigned cell=bucket((int)floorf(x/5),(int)floorf(z/5));
                plant.next=l->head[cell];l->head[cell]=(uint16_t)(l->count+1);
            }
            l->plants[l->count++]=plant;
        }
    }
}
const FloraLayout *flora_reference_layout(const Terrain *t){
    static FloraLayout cache;
    static bool ready;
    if(!ready&&!t->seed){flora_reference_generate(&cache,t);ready=true;}
    return &cache;
}
bool flora_reference_blocks(const Terrain *t,Vec3 p,float r){
    if(t->seed||p.y>terrain_height(t,p.x,p.z)+3.0f)return false;
    return reserved(flora_reference_layout(t),p.x,p.z,r,0,t);
}
float flora_reference_scale(FloraKind kind,uint32_t key){
    if(kind==FLORA_ROCK||kind==FLORA_ICE_ROCK)key+=100;
    float u=leaf_unit(leaf_hash2(key,3));
    switch(kind){
    case FLORA_QUOTE:case FLORA_CACTUS:return .8f+.8f*u;
    case FLORA_WILLOW:return .8f+.7f*u;
    case FLORA_SPIRE:return .7f+1.2f*u;
    case FLORA_ROCK:return .7f+1.5f*u;
    case FLORA_SANDSTONE:return .8f+1.4f*u;
    case FLORA_ICE_ROCK:return .7f+1.4f*u;
    case FLORA_GRASS:case FLORA_DRY_GRASS:case FLORA_FEN_GRASS:case FLORA_FROST_GRASS:
        return .7f+.9f*leaf_unit(leaf_hash2(key+500,3));
    default:return .8f+.9f*u;
    }
}
