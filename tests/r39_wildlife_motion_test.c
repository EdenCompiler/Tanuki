#include "../Tanuki/city.h"
#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/ecology.h"
#include "../Tanuki/life.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {uint32_t id;Species species;int state;float time,dt,age,alt,gx,gz,x,y,z;} MotionSample;
typedef struct {uint32_t id;Species species;float now,hp,fear,damage;int alive;float after_hp,after_fear,until;} HitSample;
typedef struct {float time;int live,hp;float until,near_until,far_until,hunger;int population,lost;} BiteSample;
#include "fixtures/r39_wildlife_motion.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
static bool equal(float a,float b){return fabsf(a-b)<.0025f;}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);assert(t->reference_grid);
    g->creature_count=1;g->building_count=0;game_reindex_buildings(g);
    unsigned matched=0,bad=0;
    for(unsigned i=0;i<COUNT(motions);i++){
        const MotionSample *a=&motions[i];g->time=a->time;g->hero.body.pos=V3(0,0,0);
        Creature *c=&g->creatures[0];*c=(Creature){.seed=100+i,.alive=true,.species=a->species,.habitat=1,.age=a->age,
            .eco_health=4,.eco_state=a->state,.eco_decide=a->time+10,.eco_updated=a->time-a->dt,.eco_target=-1,.eco_parent=-1,
            .eco_goal=V3(a->gx,0,a->gz),.body.pos=V3(0,terrain_height(t,0,0)+a->alt,0),.body.radius=.24f};
        g->wildlife_minds[0]=(WildlifeMind){.seed=c->seed,.source_id=a->id};
        ecology_move(g,c,a->dt);float y=c->body.pos.y-terrain_height(t,c->body.pos.x,c->body.pos.z);
        bool ok=equal(c->body.pos.x,a->x)&&equal(y,a->y)&&equal(c->body.pos.z,a->z);
        bad+=!ok;matched+=ok;
        if(!ok&&bad<10)fprintf(stderr,"motion %u %.4f %.4f %.4f vs %.4f %.4f %.4f\n",i,c->body.pos.x,y,c->body.pos.z,a->x,a->y,a->z);
    }
    printf("Controlled clear-terrain source wildlife motion: %u/%zu.\n",matched,COUNT(motions));
    matched=0;
    for(unsigned i=0;i<COUNT(hits);i++){
        const HitSample *a=&hits[i];g->time=a->now;
        Creature *c=&g->creatures[0];*c=(Creature){.seed=1000+i,.alive=true,.species=a->species,.habitat=1,.eco_health=(uint8_t)ceilf(a->hp)};
        g->wildlife_experience[0]=(WildlifeExperience){.seed=c->seed,.hp=a->hp,.fear=a->fear};
        g->wildlife_minds[0]=(WildlifeMind){.seed=c->seed,.source_id=a->id};
        float dealt=ecology_reference_hit(g,c,a->damage,V3(-4,0,3));
        WildlifeExperience *x=&g->wildlife_experience[0];WildlifeMind *m=&g->wildlife_minds[0];
        bool ok=c->alive==a->alive&&equal(x->hp,a->after_hp)&&equal(dealt,fminf(a->hp,a->damage))&&
            (!c->alive||(equal(x->fear,a->after_fear)&&equal(x->flee_until,a->until)&&equal(m->alarm_until,g->time+4)&&m->memories[0].kind==WILD_ATTACK));
        bad+=!ok;matched+=ok;if(!ok&&bad<10)fprintf(stderr,"hit %u hp %.2f/%.2f fear %.2f/%.2f\n",i,x->hp,a->after_hp,x->fear,a->after_fear);
    }
    printf("Source fractional injury, mortality and fear: %u/%zu.\n",matched,COUNT(hits));
    game_init(g,t,0,TANUKI,STORY);
    Creature *c[3]={0};unsigned n=0;for(int i=0;i<g->creature_count&&n<3;i++)if(g->creatures[i].town==0&&life_record(g,&g->creatures[i]))c[n++]=&g->creatures[i];
    assert(n==3);for(int i=0;i<3;i++)c[i]->body.pos=V3(i==0?0:i==1?5:13,0,0);
    uint32_t ids[3];for(int i=0;i<3;i++)ids[i]=life_record(g,c[i])->id;
    Creature *wolf=game_spawn(g,WOLF,V3(-1,0,0),false,false,-1);assert(wolf);
    wolf->habitat=1;wolf->hunger=10;wolf->eco_health=4;wolf->eco_state=4;
    matched=0;
    for(unsigned i=0;i<COUNT(bites);i++){
        const BiteSample *a=&bites[i];g->time=a->time;
        if(i==2)ecology_reference_recover_citizens(g);
        else if(i<5)ecology_reference_feed(g,wolf,c[0]);
        ecology_reference_warnings(g);
        const CitizenInjury *v=ecology_citizen_injury(g,ids[0]),*near=ecology_citizen_injury(g,ids[1]),*far=ecology_citizen_injury(g,ids[2]);
        bool ok=c[0]->alive==a->live&&(!c[0]->alive||((v?v->hp:3)==a->hp&&equal(v?v->until:0,a->until)))&&
            equal(near?near->until:0,a->near_until)&&equal(far?far->until:0,a->far_until)&&
            equal(wolf->hunger,a->hunger)&&g->towns[0].population==a->population&&g->economy[0].deaths==(unsigned)a->lost;
        matched+=ok;bad+=!ok;if(!ok)fprintf(stderr,"bite %u live %d/%d hp %d/%d near %.1f/%.1f far %.1f/%.1f hunger %.1f/%.1f\n",i,c[0]->alive,a->live,v?v->hp:0,a->hp,near?near->until:0,a->near_until,far?far->until:0,a->far_until,wolf->hunger,a->hunger);
        if(i==1){assert(game_save(g,"build/r39-wildlife-save.dat")&&game_load(g,t,"build/r39-wildlife-save.dat"));assert(ecology_citizen_injury(g,ids[0]));}
    }
    printf("Citizen predation, warning and recovery sequence: %u/%zu.\n",matched,COUNT(bites));
    assert(equal(ecology_reference_delta(20,false,.11f,.016f,794,true),0));
    assert(equal(ecology_reference_delta(20,false,.12f,.016f,794,true),.12f));
    assert(equal(ecology_reference_delta(50,true,.2f,.016f,794,true),.016f));
    assert(equal(ecology_reference_delta(90,false,.9f,.016f,794,true),0));
    assert(equal(ecology_reference_delta(90,false,2,.016f,794,true),1.8f));
    remove("build/r39-wildlife-save.dat");free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
