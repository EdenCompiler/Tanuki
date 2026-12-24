#include "../Tanuki/source_vfx.h"
#include "../Tanuki/climate.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
typedef struct {int kind,hue;float time;unsigned count;LeafEmitter emit[4];} VfxCase;
typedef struct {int kind;float strength;unsigned count;LeafEmitter emit[1];} WeatherCase;
#include "fixtures/r39_vfx.h"
static bool near(float a,float b){return fabsf(a-b)<.0001f;}
static bool emitter_match(const LeafEmitter *a,const LeafEmitter *b){
    return a->kind==b->kind&&a->count==b->count&&vlen(vsub(a->origin,b->origin))<.0001f&&near(a->start,b->start)&&near(a->duration,b->duration)&&near(a->radius,b->radius)&&near(a->size,b->size)&&near(a->speed,b->speed)&&near(a->gravity,b->gravity)&&near(a->seed,b->seed)&&near(a->from.r,b->from.r)&&near(a->from.g,b->from.g)&&near(a->from.b,b->from.b)&&near(a->from.a,b->from.a)&&near(a->to.r,b->to.r)&&near(a->to.g,b->to.g)&&near(a->to.b,b->to.b)&&near(a->to.a,b->to.a);
}
int main(void){
    unsigned emitters=0;
    for(unsigned i=0;i<sizeof vfx_cases/sizeof *vfx_cases;i++){
        const VfxCase*q=vfx_cases+i;SourceVfxEvent e=source_vfx_event(q->kind,q->hue,V3(2,1.7f,3),V3(5,3,7),10,1.4f,.8f,0);e.seed=7;
        LeafEmitter out[4];unsigned n=source_vfx_emitters(&e,q->time,.8f,1.9f,out);assert(n==q->count);
        for(unsigned j=0;j<n;j++){
            if(!emitter_match(out+j,q->emit+j)){const LeafEmitter*a=out+j,*b=q->emit+j;fprintf(stderr,"case %u kind %d hue %d age %.3f layer %u: origin %.4f %.4f %.4f / %.4f %.4f %.4f count %u/%u radius %.4f/%.4f size %.4f/%.4f speed %.4f/%.4f gravity %.4f/%.4f seed %.4f/%.4f\n",i,q->kind,q->hue,q->time-10,j,a->origin.x,a->origin.y,a->origin.z,b->origin.x,b->origin.y,b->origin.z,a->count,b->count,a->radius,b->radius,a->size,b->size,a->speed,b->speed,a->gravity,b->gravity,a->seed,b->seed);return 1;}emitters++;
        }
    }
    for(unsigned i=0;i<sizeof weather_cases/sizeof *weather_cases;i++){
        const WeatherCase*q=weather_cases+i;LeafEmitter out;bool yes=climate_weather_emitter((Weather){q->kind,q->strength},V3(2,1,3),&out);assert(yes==(q->count!=0));if(yes){assert(emitter_match(&out,q->emit));emitters++;}
    }
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof *g);Terrain*t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);g->time=10;
    Vec3 p=g->hero.body.pos;source_vfx_emit(g,SV_SHOCK,SV_MOON,p,p,3.2f,.65f,0);assert(g->source_vfx[0].active);
    g->time=10.3f;Mesh shell={0},alpha={0},add={0};LeafVfxPass pass;leaf_vfx_begin(&pass,vadd(p,V3(0,5,-8)),p,true,72,42);
    source_vfx_paint(g,&pass,&shell,&alpha,&add,p,false);assert(shell.count&&add.count&&pass.particles.remaining<72);
    mesh_free(&shell);mesh_free(&alpha);mesh_free(&add);g->time=11;leaf_vfx_begin(&pass,vadd(p,V3(0,5,-8)),p,true,72,42);source_vfx_paint(g,&pass,&shell,&alpha,&add,p,false);assert(!shell.count&&!alpha.count&&!add.count);
    printf("%zu exact source effect painter cases, %zu weather cases, %u matched emitter descriptors; bounded live painter and expiry passed.\n",sizeof vfx_cases/sizeof *vfx_cases,sizeof weather_cases/sizeof *weather_cases,emitters);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return 0;
}
