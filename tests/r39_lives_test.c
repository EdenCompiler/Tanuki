#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/life.h"
#include "../Tanuki/community.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/ecology.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {float time;uint32_t born,retire;int stage,status,activity,hunger,fatigue,savings,after_stage,after_hunger,after_fatigue,after_savings;} LifeSample;
typedef struct {int town;uint32_t id,work;} WorkSample;
typedef struct {float time;int habitat;float food,water;} RegrowSample;
typedef struct {float time,age,hunger,thirst;int hp;float x,z;int alive;float after_hunger,after_thirst;int after_hp;} AnimalSample;
typedef struct {float time,age,hunger,thirst,due,distance,after_due,after_breed;int births;} BreedSample;
#include "fixtures/r39_lives.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
static bool eq(float a,float b){return fabsf(a-b)<.0001f;}
int main(void){
    unsigned bad=0,matched=0;
    for(unsigned i=0;i<COUNT(life_samples);i++){
        const LifeSample *a=&life_samples[i];
        ResidentLife l={.born_day=a->born,.retire_day=a->retire,.stage=a->stage,.hunger=a->hunger,.fatigue=a->fatigue,.savings=a->savings,.live=true};
        life_reference_needs(&l,a->time,a->status,a->activity);
        bool ok=l.stage==a->after_stage&&l.hunger==a->after_hunger&&l.fatigue==a->after_fatigue&&l.savings==a->after_savings;
        matched+=ok;bad+=!ok;
        if(!ok&&bad<10)fprintf(stderr,"life %u: stage %u/%d hunger %u/%d fatigue %u/%d savings %u/%d\n",i,l.stage,a->after_stage,l.hunger,a->after_hunger,l.fatigue,a->after_fatigue,l.savings,a->after_savings);
    }
    printf("Life age/needs/pay: %u/%zu source cases (four fields each).\n",matched,COUNT(life_samples));
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    assert(t->reference_grid);
    Habitat base[HABITAT_COUNT];memcpy(base,g->ecology.habitats,sizeof base);
    g->time=40;life_needs_tick(g);matched=0;
    for(unsigned j=0;j<COUNT(work_samples);j++){
        const WorkSample *a=&work_samples[j];bool ok=false;
        for(int i=0;i<g->creature_count;i++){
            Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
            if(!l||c->town!=a->town||resident_reference_id(c,l)!=a->id)continue;
            uint32_t work=l->work?civic_source_building_id(g,l->work-1):0;
            ok=work==a->work;
            if(!ok)fprintf(stderr,"work %u expected %u got %u\n",a->id,a->work,work);
        }
        matched+=ok;bad+=!ok;
    }
    printf("Initial worksite assignment: %u/%zu original IDs.\n",matched,COUNT(work_samples));
    /* Age transitions must not delete an elder, and the saved actor must keep its identity. */
    int citizen=-1;for(int i=0;i<g->creature_count;i++)if(life_record(g,&g->creatures[i])){citizen=i;break;}
    assert(citizen>=0);uint32_t seed=g->creatures[citizen].seed;g->time=200*120.f;life_needs_tick(g);
    assert(g->creatures[citizen].alive&&g->life[citizen].stage==LIFE_ELDER);
    assert(game_save(g,"build/r39-lives-save.dat")&&game_load(g,t,"build/r39-lives-save.dat"));
    assert(g->creatures[citizen].alive&&g->creatures[citizen].seed==seed&&g->life[citizen].stage==LIFE_ELDER);
    remove("build/r39-lives-save.dat");
    g->creature_count=0;matched=0;
    for(unsigned i=0;i<COUNT(regrow_samples);i++){
        const RegrowSample *a=&regrow_samples[i];
        memcpy(g->ecology.habitats,base,sizeof base);
        for(int j=0;j<HABITAT_COUNT;j++){g->ecology.habitats[j].food=2;g->ecology.habitats[j].water=3;}
        g->time=a->time;g->ecology.timer=0;ecology_tick(g,20);
        const Habitat *h=&g->ecology.habitats[a->habitat];
        bool ok=eq(h->food,a->food)&&eq(h->water,a->water);matched+=ok;bad+=!ok;
        if(!ok&&bad<20)fprintf(stderr,"regrow %u/%d %.2f %.2f vs %.2f %.2f\n",i,a->habitat,h->food,h->water,a->food,a->water);
    }
    printf("Seasonal habitat regrowth: %u/%zu pairs.\n",matched,COUNT(regrow_samples));
    matched=0;
    for(unsigned i=0;i<COUNT(animal_samples);i++){
        const AnimalSample *a=&animal_samples[i];
        memset(g->ecology.habitats,0,sizeof base);g->ecology.habitats[0]=base[0];
        g->ecology.timer=0;g->time=a->time;g->creature_count=1;
        Creature *c=&g->creatures[0];*c=(Creature){.species=HARE,.alive=true,.habitat=1,.migration=1,
            .age=a->age-20,.hunger=a->hunger,.thirst=a->thirst,.eco_health=a->hp,.body.pos={a->x,0,a->z}};
        ecology_tick(g,20);
        bool ok=c->alive==a->alive&&(!c->alive||(eq(c->hunger,a->after_hunger)&&eq(c->thirst,a->after_thirst)&&c->eco_health==a->after_hp));
        bad+=!ok;matched+=ok;
        if(!ok&&bad<20)fprintf(stderr,"condition %u alive %d/%d hunger %.3f/%.3f thirst %.3f/%.3f hp %d/%d\n",i,c->alive,a->alive,c->hunger,a->after_hunger,c->thirst,a->after_thirst,c->eco_health,a->after_hp);
    }
    printf("Wildlife food, water, health and mortality: %u/%zu source cases.\n",matched,COUNT(animal_samples));
    matched=0;
    for(unsigned i=0;i<COUNT(breed_samples);i++){
        const BreedSample *a=&breed_samples[i];
        memset(g->ecology.habitats,0,sizeof base);g->ecology.habitats[0]=base[0];
        g->ecology.timer=0;g->time=a->time;g->creature_count=2;g->ecology.births=0;
        Creature *mother=&g->creatures[0],*mate=&g->creatures[1];
        *mother=(Creature){.species=HARE,.alive=true,.habitat=1,.age=a->age-20,.hunger=a->hunger,
            .thirst=a->thirst,.eco_health=4,.eco_female=true,.gestation=a->due,.seed=42,.body.pos=base[0].center};
        *mate=(Creature){.species=HARE,.alive=true,.habitat=1,.age=280,.hunger=2,.thirst=2,
            .eco_health=4,.seed=43,.body.pos=vadd(base[0].center,V3(a->distance,0,0))};
        ecology_tick(g,20);
        bool ok=eq(mother->gestation,a->after_due)&&eq(mother->breed,a->after_breed)&&g->ecology.births==(unsigned)a->births;
        if(a->births)ok=ok&&g->creature_count==3&&g->creatures[2].eco_parent_seed==42;
        bad+=!ok;matched+=ok;
        if(!ok&&bad<20)fprintf(stderr,"breed %u due %.1f/%.1f after %.1f/%.1f births %u/%d\n",i,mother->gestation,a->after_due,mother->breed,a->after_breed,g->ecology.births,a->births);
    }
    printf("Wildlife reproduction: %u/%zu source cases (gestation, cooldown, birth, parent link).\n",matched,COUNT(breed_samples));
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
