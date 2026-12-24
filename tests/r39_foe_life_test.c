#include "../Tanuki/world.h"
#include "../Tanuki/bestiary.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{Species species;int index,dying;float duration,age;int transitioned;} LifeCase;
#include "fixtures/r39_foe_life.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    for(int j=0;j<g->creature_count;j++)g->creatures[j].alive=false;
    unsigned bad=0;
    for(unsigned i=0;i<sizeof life_cases/sizeof*life_cases;i++){
        const LifeCase*q=life_cases+i;g->time=0;
        Creature*c=game_spawn(g,q->species,V3(0,0,8),true,false,-1);assert(c);c->role=q->index;
        if(q->dying){c->alive=false;source_foe_die(g,c);}
        g->time=q->age;
        bool done=q->dying?source_foe_dying_age(g,c)<0:source_foe_emerge_age(g,c)>source_foe_emerge_duration(c);
        if(done!=q->transitioned||(!q->dying&&fabsf(source_foe_emerge_duration(c)-q->duration)>.0001f)){
            if(bad<10)fprintf(stderr,"life %u species %d age %.3f limit %.3f transition %d/%d\n",i,q->species,q->age,q->duration,done,q->transitioned);bad++;
        }
        c->alive=false;
    }
    memset(g->source_foe_life,0,sizeof g->source_foe_life);g->time=10;
    Creature*c=game_spawn(g,IMP,V3(0,0,8),true,false,-1);assert(c);
    int slot=c-g->creatures;c->alive=false;source_foe_die(g,c);
    Creature*other=game_spawn(g,IMP,V3(0,0,9),true,false,-1);assert(other&&other!=c);
    g->time=10.81f;assert(source_foe_dying_age(g,c)<0);
    Creature*again=game_spawn(g,IMP,V3(0,0,9),true,false,-1);assert(again==g->creatures+slot);
    Creature*h=game_spawn(g,OPEN_PARENTHESIS,V3(0,0,10),true,false,-1);assert(h);
    h->hp=0;h->max_hp=28;h->role=5;assert(beast_begin_gape(g,h));
    g->time=g->source_foe_life[h-g->creatures].gape_until;Vec3 desired;float speed;
    assert(beast_step(g,h,.01f,&desired,&speed)&&h->gape>0&&h->hp==0);
    g->time+=.01f;assert(beast_step(g,h,.01f,&desired,&speed)&&h->gape==0&&h->hp==12&&fabsf(h->recover-3)<.001f);
    h->alive=false;source_foe_die(g,h);g->time+=.2f;
    assert(game_save(g,"build/life-preview.dat")&&game_load(g,t,"build/life-preview.dat"));remove("build/life-preview.dat");
    assert(source_foe_dying_age(g,h)>.19f&&source_foe_dying_age(g,h)<.21f);
    /* v53 migration: all old creatures remain, no invented emergence. */
    struct {char magic[8];uint32_t version,seed,size;} old={{'T','A','N','U','K','I','C',0},53,g->seed,offsetof(Game,source_foe_life)};
    FILE*f=fopen("build/life-old.dat","wb");assert(f&&fwrite(&old,sizeof old,1,f)==1&&fwrite(g,old.size,1,f)==1);fclose(f);
    assert(game_load(g,t,"build/life-old.dat"));remove("build/life-old.dat");
    assert(source_foe_emerge_age(g,again)<0&&source_foe_dying_age(g,h)<0);
    printf("%zu original emergence/death transitions; %u mismatches. Reserved dying slots, exact gape recovery, save and v53 migration verified.\n",sizeof life_cases/sizeof*life_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
