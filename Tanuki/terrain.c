#include "reference_terrain.h"
#include "roads.h"
#include "hydrology.h"
#include "../Leaf/precision.h"
#include "world.h"
#include "village_plan.h"
#include "../Leaf/architecture.h"
#include "dungeons.h"
#include "climate.h"
#include "models.h"
#include "model_architecture.h"
#include "woodland.h"
#include <string.h>
const TownDef town_defs[TOWN_COUNT] = {
    {"Petalbrook", "Lanterns and orchards", {-310, 1.2f, -95}, ORCHARD, false},
    {"Sunreed", "Textiles and commerce", {320, 3, 100}, STEPPE, true},
    {"Whitepine", "Timber and mountain tools", {-80, 9, 330}, SNOW, true},
    {"Lotus Landing", "Rice and fishing", {185, 1, -310}, FEN, false},
    {"Goldgrain", "Grain and flour", {-535, 2.1f, 260}, ORCHARD, true},
    {"Ironvale", "Stone and metal tools", {535, 5, -260}, CRAGS, false}};
const Landmark ruin_defs[3] = {{"Moss Archive", {-85, 3, -65}, "Verdant Seal"},
                               {"Sunken Script", {257, 5, 33}, "Amber Seal"},
                               {"Frost Observatory", {-160, 10, 282}, "Winter Seal"}};
const Landmark cave_defs[3] = {{"Jade Crystal Cave", {1395, 29, -535}, "Jade crystal"},
                               {"Sable Sandstone Cave", {-1440, 32, -480}, "Amber crystal"},
                               {"Crown Frost Cave", {-185, 42, 1360}, "Frost crystal"}};
const Landmark harbour_defs[4] = {{"Mainland Landing", {660, 2, -390}, ""},
                                  {"Jade Landing", {875, 2, -530}, ""},
                                  {"Sable Landing", {-850, 2, -480}, ""},
                                  {"Crown Landing", {40, 2, 1015}, ""}};
typedef struct {
    float x, z, rx, rz;
} Continent;
static const Continent continents[] = {
    {0, 0, 830, 760}, {1250, -530, 420, 470}, {-1240, -480, 430, 440}, {20, 1330, 565, 350}};
typedef struct {
    float x, z, r, lift, hills, ridge, swell, u, v;
} Region;
static const Region regions[] = {
    {-150,-40,58,-3.3f,.9f,.1f,0,0,1},   {155,45,58,2.4f,.5f,.3f,3.2f,1,0},
    {-20,160,56,11,1.6f,3.2f,0,1,1},    {-110,112,52,1,1,.6f,0,0,.2f},
    {110,-112,56,1.5f,.4f,2.2f,0,.75f,.55f}, {96,140,38,0,0,0,0,0,0},
    {-310,-95,102,1.2f,.65f,.4f,0,0,0}, {320,100,103,3,.6f,.7f,2.8f,1,0},
    {-80,330,101,9,1.4f,2.4f,0,1,1},    {185,-310,104,-2,.9f,.15f,0,0,1},
    {-535,260,114,2.1f,.32f,.18f,0,.18f,.08f}, {535,-260,114,5,1.1f,2.1f,0,.85f,.28f},
    {1250,-530,365,4,1,1,0,.12f,.55f}, {-1240,-480,360,4,1,1,0,.96f,.08f},
    {20,1330,300,8,1,2,0,.95f,.94f}
};
static float region_weight(Region r,float x,float z) {
    if(fabsf(x-r.x)>=r.r || fabsf(z-r.z)>=r.r) return 0;
    return 1-smoothstep(.45f*r.r,r.r,hypotf(x-r.x,z-r.z));
}
typedef struct {
    float x, z, r, ramp, h;
} Site;
static const Site sites[] = {
    {0, 0, 11, 9, 0},         {0, 32, 12, 5, -4},        {0, 32, 3.5f, 2, .65f},
    {0, 65, 13, 4, 1.8f},     {96, 140, 15, 8, 2.0f},     {0, 65, 5, 2, 7.8f},       {-85, -65, 29, 8, 3},
    {257, 33, 29, 8, 5},      {-160, 282, 29, 8, 10},    {660, -390, 15, 24, 2},
    {875, -530, 15, 24, 2},   {-850, -480, 15, 24, 2},   {40, 1015, 15, 24, 2},
    {1395, -535, 22, 24, 29}, {-1440, -480, 22, 24, 32}, {-185, 1360, 22, 24, 42},
    {-16,62,2.5f,5,3}, {-245,-155,2.5f,5,4},
    {245,145,13,4,5}, {245,145,5,2,11},
    {-5,365,13,4,12}, {-5,365,5,2,18},
    {255,-258,12,5,-4}, {255,-258,3.5f,2,.65f},
    /* shrine-sites in the original: the four Hollow courts, then Margins. */
    {-30,18,13,10,0}, {30,20,13,10,0}, {-8,-38,13,10,0}, {36,-40,13,10,0},
    {-152,-38,13,10,0}, {156,40,13,10,2.4f}, {-22,164,13,10,11},
    {-112,108,13,10,1}
};
static float continental(float x, float z) {
    float depth = -10;
    for (unsigned i = 0; i < sizeof continents / sizeof *continents; i++) {
        Continent c = continents[i];
        depth = fmaxf(depth, 1 - hypotf((x - c.x) / c.rx, (z - c.z) / c.rz));
    }
    float coast = depth + .085f * leaf_fbm(x * .005f, z * .005f, 3),
          land = smoothstep(-.035f, .16f, coast), ridge = leaf_ridged(x * .008f, 71 + z * .008f, 4);
    float h = lerpf(-29, 5, land) +
              land * smoothstep(.10f, .55f, coast) * (25 + 105 * ridge * ridge) +
              land * 7 * leaf_fbm(x * .022f, z * .022f, 3);
    float channel=water_channel_distance(x,z,NULL);
    return lerpf(h, fminf(h, -5), 1 - smoothstep(10, 58, channel));
}
#include "terrain_reference.h"
/* The original world uses an ordered list of influence pads and authored
 * trail segments. All source data remain parameters of a pure generator. */
/* Habitat predicates share the stock terrain's authored input tables. */
int terrain_reference_region(float x,float z){
    int best=-1;float depth=1;
    for(unsigned i=0;i<sizeof reference_regions/sizeof *reference_regions;i++){
        Region r=reference_regions[i];float d=hypotf(x-r.x,z-r.z)/r.r;
        if(d<depth){depth=d;best=i;}
    }
    return best;
}
bool terrain_reference_near_site(float x,float z,float margin){
    for(unsigned i=0;i<sizeof reference_sites/sizeof *reference_sites;i++){
        Site s=reference_sites[i];float r=s.r+margin*s.ramp,dx=x-s.x,dz=z-s.z;
        if(dx*dx+dz*dz<r*r)return true;
    }
    return false;
}
bool terrain_reference_near_trail(float x,float z,float radius){
    for(unsigned i=1;i<sizeof reference_trail/sizeof *reference_trail;i++){
        const float *a=reference_trail[i-1],*b=reference_trail[i];
        if(x<fminf(a[0],b[0])-radius||x>fmaxf(a[0],b[0])+radius||
           z<fminf(a[1],b[1])-radius||z>fmaxf(a[1],b[1])+radius)continue;
        float dx=b[0]-a[0],dz=b[1]-a[1];
        float f=clampf(((x-a[0])*dx+(z-a[1])*dz)/fmaxf(.0001f,dx*dx+dz*dz),0,1);
        if(hypotf(x-a[0]-f*dx,z-a[1]-f*dz)<=radius)return true;
    }
    return false;
}
static float reference_base(float x,float z){
    float radius=hypotf(x,z),h;
    if(radius>780)h=continental(x,z);
    else{
        float lift=0,hills=1,ridge=1,swell=0,pass=0,angle=atan2f(z,x);
        for(unsigned i=0;i<sizeof reference_regions/sizeof *reference_regions;i++){
            Region q=reference_regions[i];float w=region_weight(q,x,z);
            lift+=w*q.lift;hills+=w*(q.hills-1);ridge+=w*(q.ridge-1);swell+=w*q.swell;
            /* Exclude the Hollow, dojo and six frontier villages. The
               three continental regions and optional Salt Flats also open passes. */
            if((i>=1&&i<=5)||i>=13){
                float d=fabsf(angle-atan2f(q.z,q.x));d=fminf(d,LEAF_TAU-d);
                pass=fmaxf(pass,expf(-d*d/(.42f*.42f)));
            }
        }
        h=1.2f+4.2f*fmaxf(0,hills)*leaf_fbm(x*.022f,z*.022f,4)+
          3*fmaxf(0,ridge)*leaf_ridged(31+x*.03f,z*.03f,3)+lift+
          swell*sinf(.15f*(x+.45f*z)+5*leaf_fbm(x*.012f,z*.012f,2))+
          9*expf(-powf((radius-108)/13,2))*(1-pass);
        if(radius>660)h=lerpf(h,continental(x,z),smoothstep(660,780,radius));
    }
    for(unsigned i=0;i<sizeof reference_sites/sizeof *reference_sites;i++){
        Site q=reference_sites[i];float reach=q.r+q.ramp,dx=x-q.x,dz=z-q.z;
        if(fabsf(dx)>=reach||fabsf(dz)>=reach)continue;
        float d2=dx*dx+dz*dz;if(d2>=reach*reach)continue;
        h=lerpf(q.h,h,smoothstep(q.r,reach,sqrtf(d2)));
    }
    if(h<.45f&&radius>60&&radius*radius<500000){
        float nearest=1000;
        for(unsigned i=1;i<sizeof reference_trail/sizeof *reference_trail;i++){
            const float *a=reference_trail[i-1],*b=reference_trail[i];
            if(x<fminf(a[0],b[0])-8||x>fmaxf(a[0],b[0])+8||z<fminf(a[1],b[1])-8||z>fmaxf(a[1],b[1])+8)continue;
            float dx=b[0]-a[0],dz=b[1]-a[1],len2=dx*dx+dz*dz;
            float u=clampf(((x-a[0])*dx+(z-a[1])*dz)/fmaxf(.00001f,len2),0,1);
            nearest=fminf(nearest,hypotf(x-a[0]-u*dx,z-a[1]-u*dz));
        }
        if(nearest<8)h=lerpf(.45f,h,smoothstep(2.5f,8,nearest));
    }
    return dungeon_foundation_height(h,x,z);
}
static float analytic(float x, float z, uint32_t seed) {
    float r = hypotf(x, z), h = 0, mask = 1;
    if (r < 780) {
        float lift = 0, hills = 1, ridge = 1, swell = 0;
        for (unsigned i = 0; i < sizeof regions / sizeof *regions; i++) {
            Region q = regions[i];
            float w = region_weight(q,x,z);
            lift += w * q.lift;
            hills += w * (q.hills - 1);
            ridge += w * (q.ridge - 1);
            swell += w * q.swell;
        }
        float pass = 0, a = atan2f(z, x);
        /* The basin opens toward its five old margin courts, not toward
           the later settlements beyond them. */
        for (int i = 0; i < 5; i++) {
            float d = fabsf(a - atan2f(regions[i].z, regions[i].x));
            d = fminf(d, LEAF_TAU - d);
            pass = fmaxf(pass, expf(-d * d / (.42f * .42f)));
        }
        h = 1.2f + 4.2f * fmaxf(0,hills) * leaf_fbm(x * .022f, z * .022f, 4) +
            3 * fmaxf(0,ridge) * leaf_ridged(31 + x * .03f, z * .03f, 3) + lift +
            swell * sinf(.15f * (x + .45f * z) + 5 * leaf_fbm(x * .012f, z * .012f, 2)) +
            9 * expf(-powf((r - 108) / 13, 2)) * (1 - pass);
        if (r > 660)
            h = lerpf(h, continental(x, z), smoothstep(660, 780, r));
    } else
        h = continental(x, z);
    for (int i = 0; i < TOWN_COUNT; i++) {
        Vec3 p = town_defs[i].pos;
        float d = hypotf(x - p.x, z - p.z);
        h = lerpf(p.y, h, smoothstep(91, 107, d));
        mask = fminf(mask, smoothstep(107, 122, d));
    }
    for (int i=0;i<TOWN_COUNT;++i) {
        Vec3 p=town_defs[i].pos;
        if(fabsf(x-.735f*p.x)>.10f*fabsf(p.x)+18 || fabsf(z-.735f*p.z)>.10f*fabsf(p.z)+18)
            continue;
        for(int j=0;j<4;++j) {
            float t=.65f+j*.055f;
            float sx=t*p.x,sz=t*p.z,d=hypotf(x-sx,z-sz);
            if(d>=17.5f) continue;
            float lift=0;
            for(unsigned k=0;k<sizeof regions/sizeof regions[0];++k)
                lift+=regions[k].lift*region_weight(regions[k],sx,sz);
            h=lerpf(fmaxf(.5f,lift),h,smoothstep(5.5f,17.5f,d));
            mask=fminf(mask,smoothstep(17.5f,25,d));
        }
    }
    for (unsigned i = 0; i < sizeof sites / sizeof *sites; i++) {
        Site s = sites[i];
        float d = hypotf(x - s.x, z - s.z);
        h = lerpf(s.h, h, smoothstep(s.r, s.r + s.ramp, d));
        mask = fminf(mask, smoothstep(s.r + s.ramp, s.r + s.ramp + 15, d));
    }
    if (seed)
        h += mask * (3 + 12 * smoothstep(20, 105, h)) * smoothstep(0, 8, fabsf(h - WATER_LEVEL)) *
             leaf_seed_field(seed, x, z);
    return dungeon_foundation_height(h,x,z);
}
bool terrain_generate(Terrain *t, uint32_t seed) {
    if (seed > 99999999)
        return false;
    t->seed = seed;
    t->land_count=t->scar_count=0;t->land_revision=0;t->road_revision=0;
    t->building_grid.cell_size = 0;
    memset(t->road_count,0,sizeof t->road_count);
    t->road_height_index.valid=false;
    t->reference_cells=0;t->reference_grid=reference_terrain_generate(t,seed);
    if(t->reference_grid)return true;
    if(!seed){
        for(int z=0;z<REFERENCE_STRIDE;z++)for(int x=0;x<REFERENCE_STRIDE;x++)
            t->reference_height[z*REFERENCE_STRIDE+x]=reference_base(x*REFERENCE_CELL-1800,z*REFERENCE_CELL-1800);
        for(int z=0;z<TERRAIN_STRIDE;z++)for(int x=0;x<TERRAIN_STRIDE;x++)
            t->height[z*TERRAIN_STRIDE+x]=t->reference_height[(2*z)*REFERENCE_STRIDE+2*x];
    }else{
        for(int z=0;z<TERRAIN_STRIDE;z++)for(int x=0;x<TERRAIN_STRIDE;x++)
            t->height[z*TERRAIN_STRIDE+x]=analytic(x*CELL_SIZE-1800,z*CELL_SIZE-1800,seed);
    }
    return true;
}
static float at(const Terrain *t, int x, int z) {
    return t->height[z * TERRAIN_STRIDE + x];
}
/* The little Quotation Wood ponds need finer sampling than the continent's
   10 m grid. Refine only their neighborhood, with the same 1 m triangulation
   for render and collision, and blend smoothly back to the coarse terrain. */
static float coarse_height(const Terrain *t,float x,float z) {
    float gx = clampf((x + 1800) / CELL_SIZE, 0, 359.999f),
          gz = clampf((z + 1800) / CELL_SIZE, 0, 359.999f);
    int ix = (int)gx, iz = (int)gz;
    float u = gx - ix, v = gz - iz;
    float a = at(t, ix, iz), b = at(t, ix + 1, iz), c = at(t, ix, iz + 1),
          d = at(t, ix + 1, iz + 1);
    return u + v <= 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v);
}
static bool quote_refinement(float x,float z) {
    return x>=-140 && x<=-80 && z>=70 && z<=130;
}
static float quote_height_node(const Terrain *t,float x,float z) {
    float h=coarse_height(t,x,z);
    if(!quote_refinement(x,z)) return h;
    /* Both pool centers and radii are the authored shrine entities. */
    static const float pool[2][2]={{-112,96},{-103,87}};
    for(int i=0;i<2;i++) {
        float dx=x-pool[i][0],dz=z-pool[i][1];
        float d=hypotf(dx,dz);
        float angle=atan2f(dz,dx);
        /* Shallow scallops, not a polygonal excavation. The broad soft
           shore follows the same height field that feet and water sample. */
        d+=smoothstep(0,4,d)*(.53f*sinf(3*angle+i)+.39f*cosf(5*angle));
        h=lerpf(-3.4f,h,smoothstep(4.1f,10.2f,d));
    }
    return h;
}
static float reference_sample(const Terrain *t,float x,float z){
    float gx=clampf((x+1800)*(REFERENCE_CELLS/TERRAIN_SIZE),0,REFERENCE_CELLS);
    float gz=clampf((z+1800)*(REFERENCE_CELLS/TERRAIN_SIZE),0,REFERENCE_CELLS);
    int ix=(int)fminf(REFERENCE_CELLS-1,floorf(gx)),iz=(int)fminf(REFERENCE_CELLS-1,floorf(gz));
    float u=gx-ix,v=gz-iz;
    size_t i=(size_t)iz*REFERENCE_STRIDE+ix;
    float a=t->reference_height[i],b=t->reference_height[i+1];
    float c=t->reference_height[i+REFERENCE_STRIDE],d=t->reference_height[i+REFERENCE_STRIDE+1];
    return u+v<=1?a+u*(b-a)+v*(c-a):d+(1-u)*(c-d)+(1-v)*(b-d);
}
float terrain_visual_height(const Terrain *t,float x,float z){
    if(t->reference_grid){
        if(t->reference_cells==720)return reference_sample(t,x,z);
        float gx=clampf((x+1800)*.1f,0,360),gz=clampf((z+1800)*.1f,0,360);
        int i=(int)fminf(359,floorf(gx)),j=(int)fminf(359,floorf(gz));float u=gx-i,v=gz-j;
        float a=at(t,i,j),b=at(t,i+1,j),c=at(t,i,j+1),d=at(t,i+1,j+1);
        return u+v<=1?a+u*(b-a)+v*(c-a):d+(1-u)*(c-d)+(1-v)*(b-d);
    }
    if(!t->seed)return reference_sample(t,x,z);
    if(!quote_refinement(x,z))return coarse_height(t,x,z);
    float bx=floorf(x),bz=floorf(z),u=x-bx,v=z-bz;
    float a=quote_height_node(t,bx,bz),b=quote_height_node(t,bx+1,bz),c=quote_height_node(t,bx,bz+1),d=quote_height_node(t,bx+1,bz+1);
    return u+v<=1?a+(b-a)*u+(c-a)*v:d+(c-d)*(1-u)+(b-d)*(1-v);
}
float terrain_height(const void *ctx,float x,float z) {
    const Terrain *t=ctx;
    float h=terrain_visual_height(t,x,z),paved;
    if(t->reference_grid){
        h+=fmaxf(civic_road_rise(t,x,z),opening_road_rise(x,z));
        return dungeon_floor_at(x,z,&paved)?fmaxf(h,paved):h;
    }
    if(dungeon_floor_at(x,z,&paved))return t->seed?paved:fmaxf(h,paved);
    return h+(t->seed&&quote_refinement(x,z)?0:fmaxf(civic_road_rise(t,x,z),t->seed?0:opening_road_rise(x,z)));
}
Biome terrain_biome(float x, float z, float h) {
    if (h < WATER_LEVEL)
        return OCEAN;
    if (z > 1000)
        return CROWN;
    if (x > 850)
        return JADE;
    if (x < -850)
        return SABLE;
    switch (region_at(V3(x, h, z))) {
    case REGION_COMMA: return FEN;
    case REGION_DUNES: return STEPPE;
    case REGION_PEAKS: return SNOW;
    case REGION_WOOD: return ORCHARD;
    case REGION_BARRENS: return CRAGS;
    default: break;
    }
    int best = -1;
    float dist = 150;
    for (int i = 0; i < TOWN_COUNT; i++) {
        float d = hypotf(x - town_defs[i].pos.x, z - town_defs[i].pos.z);
        if (d < dist) {
            best = i;
            dist = d;
        }
    }
    return best < 0 ? MEADOW : town_defs[best].biome;
}
/* Continuous ground paint coordinates. Each region adds its weighted
   pigment rather than imposing a dry color line at the region radius. */
static Color pigment_mix(Color a,Color b,float t) {
    return RGB(lerpf(a.r,b.r,t),lerpf(a.g,b.g,t),lerpf(a.b,b.b,t));
}
static void terrain_biome_weights(float x,float z,float *u,float *v) {
    *u=*v=0;
    for(unsigned i=0;i<sizeof regions/sizeof regions[0];++i) {
        float w=region_weight(regions[i],x,z);
        *u+=w*regions[i].u; *v+=w*regions[i].v;
    }
    *u=clampf(*u,0,1); *v=clampf(*v,0,1);
}
static void reference_biome_weights(float x,float z,float *u,float *v){
    *u=*v=0;
    for(unsigned i=0;i<sizeof reference_regions/sizeof *reference_regions;i++){
        float w=region_weight(reference_regions[i],x,z);*u+=w*reference_regions[i].u;*v+=w*reference_regions[i].v;
    }
    *u=clampf(*u,0,1);*v=clampf(*v,0,1);
}
/* Native copy of paint-opening-terrain: the pilgrimage is a continuous
   terrain pigment, never a raised decal. The narrow segment bounds prevent
   the route from imposing a cost over the rest of the continent. */
static void reference_pigment_node(float x,float z,float out[4]){
    reference_biome_weights(x,z,&out[0],&out[1]);
    opening_pigments(x,z,&out[2],&out[3]);
    if(x*x+z*z>=500000.f)return;
    float nearest=4.3f;
    for(unsigned i=1;i<sizeof reference_trail/sizeof *reference_trail;i++){
        const float *a=reference_trail[i-1],*b=reference_trail[i];
        if(x<fminf(a[0],b[0])-nearest||x>fmaxf(a[0],b[0])+nearest||
           z<fminf(a[1],b[1])-nearest||z>fmaxf(a[1],b[1])+nearest)continue;
        float dx=b[0]-a[0],dz=b[1]-a[1];
        float t=clampf(((x-a[0])*dx+(z-a[1])*dz)/fmaxf(.0001f,dx*dx+dz*dz),0,1);
        nearest=fminf(nearest,hypotf(x-a[0]-t*dx,z-a[1]-t*dz));
    }
    out[2]=fmaxf(out[2],1-smoothstep(1.25f,4.3f,nearest));
}
void terrain_reference_paint(float x,float z,float out[4]){
    /* All source terrain attributes are linearly interpolated on the same
       5 m triangular grid. Subdividing the mesh must not change its paint. */
    float gx=floorf(x/5)*5,gz=floorf(z/5)*5,u=(x-gx)/5,v=(z-gz)/5;
    float a[4],b[4],c[4];
    if(u+v<=1){
        reference_pigment_node(gx,gz,a);
        reference_pigment_node(gx+5,gz,b);
        reference_pigment_node(gx,gz+5,c);
        for(int k=0;k<4;k++)out[k]=(1-u-v)*a[k]+u*b[k]+v*c[k];
    }else{
        reference_pigment_node(gx+5,gz+5,a);
        reference_pigment_node(gx+5,gz,b);
        reference_pigment_node(gx,gz+5,c);
        for(int k=0;k<4;k++)out[k]=(u+v-1)*a[k]+(1-v)*b[k]+(1-u)*c[k];
    }
}
static uint8_t paint_byte(float v) {return (uint8_t)lroundf(255*clampf(v,0,1));}
/* Terrain has no object material. Its packed channels carry the original
   biome blend coordinates and independent worn-path/courtyard masks. */
static Vertex terrain_paint_coords(Vertex v,float u,float w,float path,float court) {
    v.surface[0]=255; /* marked terrain, used only by terrain draw pass */
    v.optics[0]=paint_byte(u);v.optics[1]=paint_byte(w);
    v.optics[2]=paint_byte(path);v.optics[3]=paint_byte(court);
    return v;
}
Color terrain_color(Biome b, float x, float z, float h) {
    (void)b;
    float u,v;
    terrain_biome_weights(x,z,&u,&v);
    float wash=clampf(.50f+.82f*leaf_fbm(x*.10f,z*.10f,3),0,1);
    Color meadow=pigment_mix(RGB(.085f,.20f,.085f),RGB(.38f,.55f,.16f),wash);
    Color sand=pigment_mix(RGB(.48f,.24f,.12f),RGB(.80f,.53f,.26f),wash);
    Color marsh=pigment_mix(RGB(.055f,.22f,.18f),RGB(.25f,.46f,.30f),wash);
    Color frost=pigment_mix(RGB(.39f,.57f,.67f),RGB(.81f,.89f,.90f),wash);
    Color paint=pigment_mix(pigment_mix(meadow,sand,u),pigment_mix(marsh,frost,u),v);
    Color shore=pigment_mix(RGB(.81f,.62f,.39f),RGB(.24f,.32f,.23f),v*(1-u));
    return pigment_mix(paint,shore,.47f*(1-smoothstep(-1.35f,0,h)));
}
static Vertex vertex(const Terrain *t, int x, int z) {
    float wx = x * CELL_SIZE - 1800, wz = z * CELL_SIZE - 1800, h = at(t, x, z);
    int l = x ? x - 1 : x, r = x < 360 ? x + 1 : x, b = z ? z - 1 : z, f = z < 360 ? z + 1 : z;
    Vec3 n = vunit(V3(at(t, l, z) - at(t, r, z), 20, at(t, x, b) - at(t, x, f)));
    Color paint=terrain_color(MEADOW,wx,wz,h);
    paint=pigment_mix(paint,RGB(.45f,.39f,.37f),.8f*smoothstep(.30f,.65f,1-n.y));
    float u,v,path,court;
    if(t->reference_grid){float masks[4];reference_terrain_masks_for(t,wx,wz,masks);u=masks[0];v=masks[1];path=masks[2];court=masks[3];}
    else if(t->seed){terrain_biome_weights(wx,wz,&u,&v);opening_pigments(wx,wz,&path,&court);}
    else {float masks[4];reference_pigment_node(wx,wz,masks);u=masks[0];v=masks[1];path=masks[2];court=masks[3];}
    return terrain_paint_coords((Vertex){V3(wx,h,wz),n,paint},u,v,path,court);
}
static Vertex painted_vertex(Vertex a,Vertex b,Vertex c,Vertex d,float u,float v,bool opening) {
    /* Match the same diagonal split as terrain_height; adding pigment
       samples never changes the collision surface or lifts a decal above it. */
    float wa=1-u-v, wb=u, wc=v, wd=0;
    if (u+v>1) { wa=0; wb=1-v; wc=1-u; wd=u+v-1; }
    Vec3 p=vadd(vadd(vmul(a.position,wa),vmul(b.position,wb)),
                vadd(vmul(c.position,wc),vmul(d.position,wd)));
    Vec3 n=vunit(vadd(vadd(vmul(a.normal,wa),vmul(b.normal,wb)),
                       vadd(vmul(c.normal,wc),vmul(d.normal,wd))));
    Color base=RGB(a.color.r*wa+b.color.r*wb+c.color.r*wc+d.color.r*wd,
                   a.color.g*wa+b.color.g*wb+c.color.g*wc+d.color.g*wd,
                   a.color.b*wa+b.color.b*wb+c.color.b*wc+d.color.b*wd);
    float biome_u=(a.optics[0]*wa+b.optics[0]*wb+c.optics[0]*wc+d.optics[0]*wd)/255.f;
    float biome_v=(a.optics[1]*wa+b.optics[1]*wb+c.optics[1]*wc+d.optics[1]*wd)/255.f;
    if(!opening) return terrain_paint_coords((Vertex){p,n,base},biome_u,biome_v,0,0);
    float path,court;
    opening_pigments(p.x,p.z,&path,&court);
    float fleck=.5f+.5f*leaf_fbm(p.x*1.3f,p.z*1.3f,2);
    float dry=smoothstep(-1.45f,-.65f,p.y);
    /* opening-layout.lisp masks and terrain shader's clay/gravel pigments. */
    Color clay=pigment_mix(RGB(.25f,.20f,.23f),RGB(.59f,.43f,.30f),.67f+.22f*fleck);
    Color gravel=pigment_mix(RGB(.28f,.25f,.28f),RGB(.56f,.52f,.44f),.63f+.25f*fleck);
    base=pigment_mix(base,clay,path*dry*(.27f+.14f*fleck));
    base=pigment_mix(base,gravel,court*dry*(.61f+.16f*fleck));
    return terrain_paint_coords((Vertex){p,n,base},biome_u,biome_v,path,court);
}
static float tile_distance(int gx,int gz,int cells,Vec3 p) {
    float x=gx*CELL_SIZE-1800,z=gz*CELL_SIZE-1800;
    float right=fminf(1800.f,x+cells*CELL_SIZE);
    float back=fminf(1800.f,z+cells*CELL_SIZE);
    return hypotf(fmaxf(0,fmaxf(x-p.x,p.x-right)),
                  fmaxf(0,fmaxf(z-p.z,p.z-back)));
}
bool terrain_tile_wants_fine(int gx,int gz,int cells,Vec3 focus,
                             const Vec3 *visible_residents,size_t count) {
    if(cells<=0||gx<0||gz<0||gx>=360||gz>=360) return false;
    if(tile_distance(gx,gz,cells,focus)<=35.f) return true;
    /* A resident's footprint may straddle a tile edge. Pin both tiles;
       unlike a distance-only rule, this keeps support visible beyond the
       camera's fine radius while bounding work to rendered residents. */
    for(size_t i=0;i<count;i++)
        if(tile_distance(gx,gz,cells,visible_residents[i])<=2.f) return true;
    return false;
}
void terrain_tile_detail(const Terrain *t, Mesh *m, int gx, int gz, int cells,bool fine) {
    if (gx<0 || gz<0 || cells<=0) return;
    if(t->reference_grid){
        int factor=t->reference_cells/360,limit=t->reference_cells;
        float step=TERRAIN_SIZE/limit;
        int x0=gx*factor,z0=gz*factor,x1=(gx+cells)*factor,z1=(gz+cells)*factor;
        if(x1>limit)x1=limit;if(z1>limit)z1=limit;
        /* R38 32x32 desktop mesh (16x16 on the 10m mobile profile).
           Fetch each grid vertex once and retain the authored diagonal. */
        Vertex row[2][33];int width=x1-x0;
        if(width>32){ /* Uncommon tooling tiles: divide into bounded exact tiles. */
            int block=32/factor;
            for(int z=gz;z<360&&z<gz+cells;z+=block)
                for(int x=gx;x<360&&x<gx+cells;x+=block){
                    int end=gx+cells-x;int bottom=gz+cells-z;
                    if(end>block)end=block;if(bottom>block)bottom=block;
                    if(end!=bottom){for(int dz=0;dz<bottom;dz++)for(int dx=0;dx<end;dx++)
                        terrain_tile_detail(t,m,x+dx,z+dz,1,false);}
                    else terrain_tile_detail(t,m,x,z,end,false);
                }
            return;
        }
        for(int z=z0;z<=z1;z++){
            Vertex *cur=row[(z-z0)&1],*prev=row[1-((z-z0)&1)];
            for(int x=x0;x<=x1;x++){
                float h,masks[4];Vec3 normal;
                if(!reference_terrain_node(t,x,z,&h,&normal,masks))return;
                float wx=x*step-1800,wz=z*step-1800;
                Color paint=terrain_color(MEADOW,wx,wz,h);
                paint=pigment_mix(paint,RGB(.45f,.39f,.37f),.8f*smoothstep(.30f,.65f,1-normal.y));
                cur[x-x0]=terrain_paint_coords((Vertex){V3(wx,h,wz),normal,paint},masks[0],masks[1],masks[2],masks[3]);
            }
            if(z>z0)for(int x=0;x<width;x++){
                mesh_triangle(m,prev[x],cur[x],prev[x+1]);mesh_triangle(m,prev[x+1],cur[x],cur[x+1]);
            }
        }
        return;
    }
    for (int z=gz;z<360 && z-gz<cells;z++)
        for (int x=gx;x<360 && x-gx<cells;x++) {
            Vertex a=vertex(t,x,z), b=vertex(t,x+1,z), c=vertex(t,x,z+1),
                   d=vertex(t,x+1,z+1);
            bool quote=quote_refinement(a.position.x+5,a.position.z+5);
            bool opening=a.position.x>=-50 && a.position.x<50 && a.position.z>=-40 && a.position.z<60;
            if (quote || opening || fine) {
                enum { MAX_PAINT_GRID=10 };
                const int PAINT_GRID=quote||(!t->seed&&opening)?MAX_PAINT_GRID:opening?5:2;
                Vertex block[MAX_PAINT_GRID+1][MAX_PAINT_GRID+1];
                for(int j=0;j<=PAINT_GRID;j++)
                    for(int i=0;i<=PAINT_GRID;i++)
                        {
                            Vertex q=painted_vertex(a,b,c,d,i/(float)PAINT_GRID,j/(float)PAINT_GRID,opening);
                            if(!t->seed){
                                float px=q.position.x,pz=q.position.z;
                                q.position.y=reference_sample(t,px,pz);
                                q.normal=vunit(V3(reference_sample(t,px-5,pz)-reference_sample(t,px+5,pz),10,
                                                  reference_sample(t,px,pz-5)-reference_sample(t,px,pz+5)));
                                if(!opening)q.color=terrain_color(MEADOW,px,pz,q.position.y);
                                float masks[4];terrain_reference_paint(px,pz,masks);
                                for(int k=0;k<4;k++)q.optics[k]=paint_byte(masks[k]);
                            }else if(quote) {
                                float px=q.position.x,pz=q.position.z;
                                q.position.y=terrain_height(t,px,pz);
                                q.normal=vunit(V3(terrain_height(t,px-1,pz)-terrain_height(t,px+1,pz),2,
                                                  terrain_height(t,px,pz-1)-terrain_height(t,px,pz+1)));
                                q.color=terrain_color(MEADOW,px,pz,q.position.y);
                                float wear,court;woodland_pigment(px,pz,&wear,&court);
                                q.optics[2]=paint_byte(wear);q.optics[3]=paint_byte(court);
                            } else if(!opening && i>0 && i<PAINT_GRID &&
                                      j>0 && j<PAINT_GRID) {
                                /* Interior pigment samples retain exact
                                   coarse boundary colors across LOD edges. */
                                Color direct=terrain_color(MEADOW,q.position.x,q.position.z,q.position.y);
                                q.color=pigment_mix(q.color,direct,.38f);
                            }
                            block[j][i]=q;
                        }
                for(int j=0;j<PAINT_GRID;j++)
                    for(int i=0;i<PAINT_GRID;i++) {
                        mesh_triangle(m,block[j][i],block[j+1][i],block[j][i+1]);
                        mesh_triangle(m,block[j][i+1],block[j+1][i],block[j+1][i+1]);
                    }
            } else {
                mesh_triangle(m,a,c,b);
                mesh_triangle(m,b,c,d);
            }
        }
}

void terrain_tile(const Terrain *t, Mesh *m, int gx, int gz, int cells) {
    terrain_tile_detail(t,m,gx,gz,cells,false);
}

/* Reference village props: lantern lane and the square's enchanted well.
   The iron posts deliberately differ in silhouette from paper lanterns. */
void village_streetscape(Mesh *m,const Game *g,int town,Vec3 focus,float range) {
    if (town<0 || town>=TOWN_COUNT || (!g->terrain->reference_grid&&g->towns[town].destroyed))return;
    bool source=g->terrain->reference_grid;
    /* Built source stalls, gardens, and gates are stored independently of
       the housing/project pool. Only visible completed plots emit geometry. */
    if(source){
        size_t n;const SourceCivicPlot *plots=civic_source_plots(&n);
        for(size_t j=0;j<n;j++){
            const SourceCivicPlot *q=plots+j;
            if(q->town!=town||q->bit>=32||(q->role==CIVIC_PLOT_LANTERN&&civic_source_plot_intact(g,q))||
               !civic_source_plot_built(g,q))continue;
            Vec3 p=V3(q->x,0,q->z);if(xzdist(focus,p)>range)continue;
            p.y=terrain_height(g->terrain,p.x,p.z);ModelRoot root={p,q->yaw,1};
            Color wood=RGB(.40f,.26f,.16f),leaf=RGB(.38f,.66f,.29f),paint=RGB(.62f,.32f,.28f);
            if(!civic_source_plot_intact(g,q)){
                for(int k=0;k<5;k++)mesh_box(m,vadd(p,V3(.35f*k-.7f,.16f,.32f*sinf(k*2.4f))),V3(.38f,.14f,.28f),k*.7f,wood);
                continue;
            }
            if(q->role==CIVIC_PLOT_STALL&&model_source_structure(m,root,SOURCE_STALL,town,g->time))continue;
            if(q->role==CIVIC_PLOT_GARDEN&&model_source_structure(m,root,SOURCE_GARDEN,town,g->time))continue;
            if(q->role==CIVIC_PLOT_GATE&&model_source_structure(m,root,SOURCE_GATE,town,g->time))continue;
            if(q->role==CIVIC_PLOT_STALL){
                mesh_box(m,model_point(root,V3(0,.72f,0)),V3(1.75f,.65f,.85f),root.yaw,wood);
                for(int x=-1;x<=1;x+=2)model_bone(m,root,V3(x*1.55f,.03f,.65f),V3(x*1.55f,2.75f,.65f),.10f,.10f,wood);
                mesh_profile_roof(m,(ModelRoot){model_point(root,V3(0,2.75f,0)),root.yaw,1},2.08f,1.4f,.55f,ROOF_GABLE,paint);
                for(int k=-1;k<=1;k++){
                    mesh_box(m,model_point(root,V3(k*.52f,1.35f,-.28f)),V3(.23f,.15f,.28f),root.yaw,RGB(.56f,.39f,.24f));
                    model_ellipsoid(m,root,V3(k*.52f,1.56f,-.28f),V3(.18f,.16f,.19f),8,RGB(.94f,.63f,.30f));
                }
            }else if(q->role==CIVIC_PLOT_BENCH){
                mesh_box(m,model_point(root,V3(0,.96f,0)),V3(1.10f,.12f,.62f),root.yaw,wood);
                for(int x=-1;x<=1;x+=2)for(int z=-1;z<=1;z+=2)mesh_box(m,model_point(root,V3(.84f*x,.43f,.43f*z)),V3(.10f,.43f,.10f),root.yaw,wood);
                mesh_box(m,model_point(root,V3(.24f,1.17f,0)),V3(.26f,.13f,.22f),root.yaw,RGB(.41f,.43f,.47f));
            }else if(q->role==CIVIC_PLOT_GARDEN){
                mesh_box(m,model_point(root,V3(0,.06f,0)),V3(3.3f,.08f,2.6f),root.yaw,RGB(.40f,.28f,.20f));
                for(int k=-1;k<=1;k++){
                    mesh_box(m,model_point(root,V3(k*1.55f,.20f,0)),V3(.32f,.14f,2.1f),root.yaw,leaf);
                    for(int z=-1;z<=1;z++)model_ellipsoid(m,root,V3(k*1.55f,.35f,z*1.3f),V3(.43f,.25f,.42f),8,leaf);
                }
                for(int k=-1;k<=1;k+=2){
                    mesh_box(m,model_point(root,V3(k*3.2f,.16f,0)),V3(.12f,.12f,2.6f),root.yaw,wood);
                    mesh_box(m,model_point(root,V3(0,.16f,k*2.55f)),V3(3.3f,.12f,.12f),root.yaw,wood);
                }
                model_bone(m,root,V3(0,.18f,-1.1f),V3(.15f,2.65f,-1.08f),.23f,.10f,wood);
                for(int k=-1;k<=1;k++)model_ellipsoid(m,root,V3(k*.95f,2.58f+.35f*(k==0),-1.05f),V3(.81f,.48f,.72f),10,leaf);
            }else if(q->role==CIVIC_PLOT_GATE){
                for(int k=-1;k<=1;k+=2){
                    mesh_box(m,model_point(root,V3(k*4.02f,.2f,0)),V3(.86f,.22f,.58f),root.yaw,RGB(.57f,.50f,.45f));
                    mesh_box(m,model_point(root,V3(k*4.02f,2.8f,0)),V3(.43f,2.6f,.41f),root.yaw,wood);
                    model_ellipsoid(m,root,V3(k*4.f,3.45f,.63f),V3(.28f,.36f,.28f),10,RGB(1,.67f,.35f));
                }
                mesh_arch(m,root,V3(0,5.2f,0),4.02f,2.5f,.43f,.82f,16,paint);
                model_ellipsoid(m,root,V3(0,7.73f,.50f),V3(.45f,.43f,.12f),12,RGB(.78f,.60f,.37f));
            }
        }
    }else if(g->civic_stalls[town]){
        Vec3 p=village_world(town,-6.5f,-4.f);
        if(xzdist(p,focus)<range){
            p.y=terrain_height(g->terrain,p.x,p.z);
            ModelRoot root={p,village_yaw(town)+1.5708f,1};
            Color wood=RGB(.40f,.26f,.16f);
            mesh_box(m,model_point(root,V3(0,.83f,0)),V3(1.35f,.15f,.64f),root.yaw,wood);
            for(int x=-1;x<=1;x+=2)for(int z=-1;z<=1;z+=2)
                model_bone(m,root,V3(x*1.2f,0,z*.54f),V3(x*1.2f,2.12f,z*.54f),.07f,.07f,wood);
            mesh_profile_roof(m,(ModelRoot){model_point(root,V3(0,2.12f,0)),root.yaw,1},
                              1.5f,.8f,.28f,ROOF_GABLE,RGB(.62f,.32f,.28f));
        }
    }
    if(!source&&!g->towns[town].road_level)return;
    bool human=town_defs[town].human;
    float yaw=village_yaw(town);
    Color iron=RGB(.20f,.23f,.26f), wood=RGB(.34f,.22f,.15f);
    static const float row[]={-48,-35,-23,-11,12,24,36,48};
    for(int side=-1;side<=1;side+=2)
        for(unsigned j=0;j<sizeof row/sizeof row[0];++j) {
            Vec3 p=village_world(town,4.7f*side,row[j]);
            if(xzdist(p,focus)>range||(source?!civic_source_prop_at(g,town,CIVIC_PLOT_LANTERN,p.x,p.z):!civic_road_near(g,town,p,8))) continue;
            p.y=terrain_height(g->terrain,p.x,p.z);
            ModelRoot r={p,yaw+(side>0?LEAF_PI:0),1};
            if(source&&model_source_structure(m,r,SOURCE_LANTERN,town,g->time))continue;
            if(human) {
                model_bone(m,r,V3(0,0,0),V3(0,.14f,0),.22f,.20f,iron);
                model_bone(m,r,V3(0,.14f,0),V3(0,2.20f,0),.065f,.065f,iron);
                mesh_box(m,model_point(r,V3(.13f,2.16f,0)),V3(.20f,.035f,.045f),r.yaw,iron);
                model_ellipsoid(m,r,V3(.32f,2.02f,0),V3(.15f,.24f,.15f),11,RGB(.92f,.75f,.38f));
                model_ellipsoid(m,r,V3(.32f,2.20f,0),V3(.21f,.13f,.21f),11,iron);
                mesh_ring(m,model_point(r,V3(.32f,1.85f,0)),.15f,.045f,12,iron);
            } else {
                model_bone(m,r,V3(0,0,0),V3(0,.34f,0),.33f,.22f,RGB(.51f,.45f,.37f));
                model_bone(m,r,V3(0,.35f,0),V3(0,2.31f,0),.12f,.12f,wood);
                model_ellipsoid(m,r,V3(0,2.62f,0),V3(.32f,.35f,.32f),13,RGB(1,.74f,.32f));
                for(int i=0;i<6;++i) {
                    float a=i*LEAF_TAU/6,x=.32f*sinf(a),z=.32f*cosf(a);
                    model_bone(m,r,V3(.70f*x,2.29f,.70f*z),V3(x,2.62f,z),.025f,.025f,wood);
                    model_bone(m,r,V3(x,2.62f,z),V3(.72f*x,2.97f,.72f*z),.025f,.025f,wood);
                }
                mesh_profile_roof(m,(ModelRoot){model_point(r,V3(0,2.96f,0)),r.yaw,1},
                                  .45f,.45f,.36f,ROOF_LOTUS,RGB(.72f,.37f,.39f));
                model_bone(m,r,V3(0,3.27f,0),V3(0,3.57f,0),.09f,.035f,RGB(.80f,.69f,.38f));
            }
        }
    Vec3 p=village_world(town,7,0);
    if(xzdist(p,focus)>range||(!source&&!civic_road_near(g,town,p,10))) return;
    p.y=terrain_height(g->terrain,p.x,p.z);
    ModelRoot r={p,yaw,1};
    if(source&&g->source_well_damage[town]>=10){for(int k=0;k<6;k++)mesh_box(m,vadd(p,V3(cosf(k*1.05f),.14f,sinf(k*1.05f))),V3(.35f,.14f,.28f),k*.5f,RGB(.48f,.42f,.38f));return;}
    if(source&&model_source_structure(m,r,SOURCE_WELL,town,g->time))return;
    Color stone=RGB(.55f,.46f,.43f);
    Color glow=town==3?RGB(.54f,.92f,.68f):human?RGB(.96f,.65f,.28f):RGB(.63f,.65f,.98f);
    model_bone(m,r,V3(0,0,0),V3(0,.23f,0),1.62f,1.55f,stone);
    model_bone(m,r,V3(0,.23f,0),V3(0,.48f,0),1.24f,1.26f,stone);
    model_bone(m,r,V3(0,.47f,0),V3(0,.495f,0),1.13f,1.12f,glow);
    mesh_ring(m,model_point(r,V3(0,.50f,0)),1.23f,.12f,22,RGB(.70f,.62f,.49f));
    if(!human) {
        for(int i=0;i<4;++i) {
            float a=i*LEAF_TAU/4,x=1.23f*sinf(a),z=1.23f*cosf(a);
            if(!precision_column_part(m,r,V3(x,.34f,z),.13f,.78f,xzdist(p,focus)>18,stone))
                mesh_baluster(m,r,V3(x,.34f,z),V3(x,1.12f,z),.13f,stone);
            model_ellipsoid(m,r,V3(x,1.2f,z),V3(.14f,.23f,.14f),9,glow);
        }
        model_ellipsoid(m,r,V3(0,1.52f,0),V3(.29f,.58f,.29f),14,glow);
        mesh_ring(m,model_point(r,V3(0,1.52f,0)),.83f,.039f,23,glow);
    } else {
        model_bone(m,r,V3(.75f,.24f,0),V3(.75f,1.19f,0),.14f,.14f,iron);
        model_bone(m,r,V3(.75f,1.19f,0),V3(.17f,1.19f,0),.085f,.085f,iron);
    }
}
