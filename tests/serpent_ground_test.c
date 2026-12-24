#include "../Tanuki/hero_models.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {float x,z;} Slope;
static float incline(const void *ctx,float x,float z) {
    const Slope *s=ctx;
    return s->x*x+s->z*z;
}
static float depth(const Mesh *m, HeightFn floor,const void *ctx) {
    float p=0;
    for(size_t i=0;i<m->count;i++) {
        Vec3 v=m->v[i].position;
        assert(isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z));
        p=fmaxf(p,floor(ctx,v.x,v.z)-v.y);
    }
    return p;
}
int main(void) {
    const Slope slope={0,-.22f}; /* original sloped-tail regression */
    Mesh raw={0},corrected={0},air={0};
    const ModelRoot r={V3(0,0,0),0,1};
    assert(hero_models_init());
    model_serpent_grounded(&raw,r,1,.2f,0,0,0,false,NULL,(HeroMotion){0},incline,&slope,false);
    assert(depth(&raw,incline,&slope)>.20f);
    model_serpent_grounded(&corrected,r,1,.2f,0,0,0,false,NULL,(HeroMotion){0},incline,&slope,true);
    assert(raw.count>0&&raw.count==corrected.count);
    assert(depth(&corrected,incline,&slope)<.006f);
    float lift=corrected.v[0].position.y-raw.v[0].position.y;
    assert(lift>.20f);
    for(size_t i=0;i<raw.count;i++) {
        Vertex a=raw.v[i],b=corrected.v[i];
        assert(fabsf(a.position.x-b.position.x)<.00001f);
        assert(fabsf(a.position.z-b.position.z)<.00001f);
        assert(fabsf(b.position.y-a.position.y-lift)<.00001f);
        assert(vlen(vsub(a.normal,b.normal))<.00001f);
    }
    const HeroMotion poses[]={
        {.air=1,.vertical_speed=6},
        {.combo=1,.slash_progress=.46f},
        {.combo=2,.slash_progress=.46f},
        {.combo=3,.slash_progress=.46f},
        {.drumming=true,.drum_progress=.46f},
        {.dodging=true,.dodge_progress=.46f}
    };
    for(size_t n=0;n<sizeof poses/sizeof *poses;n++) {
        mesh_clear(&air);
        model_serpent_grounded(&air,r,1,.2f,0,0,0,false,NULL,poses[n],incline,&slope,n!=0);
        assert(air.count>0);
        if(n!=0) assert(depth(&air,incline,&slope)<.006f);
        else assert(depth(&air,incline,&slope)>.10f); /* no ground snap in air */
    }
    /* Several actual warped terrain samples, following the same rendered
       terrain triangles as the player. */
    Terrain *terrain=calloc(1,sizeof *terrain);
    assert(terrain);
    Game *g=calloc(1,sizeof *g);
    assert(g);
    game_init(g,terrain,12345678,SERPENT,SANDBOX);
    for(int n=0;n<8;n++) {
        mesh_clear(&corrected);
        float x=-150+13*n,z=110+7*n;
        ModelRoot t={V3(x,terrain_height(terrain,x,z),z),n*.78f,1.15f};
        model_serpent_grounded(&corrected,t,.2f*n,.8f,0,0,0,false,NULL,(HeroMotion){0},
                             terrain_height,terrain,true);
        assert(depth(&corrected,terrain_height,terrain)<.006f);
    }
    mesh_free(&raw);mesh_free(&corrected);mesh_free(&air);free(g);free(terrain);
    hero_models_destroy();
    puts("Serpent: exact slope clearance, rigid whole-pose correction and six articulated modes passed.");
    return 0;
}
