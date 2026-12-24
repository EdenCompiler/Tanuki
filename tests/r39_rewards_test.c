#include "../Tanuki/world.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/deeds.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{int amount;float x,z;} RewardPosition;
typedef struct{Species species;uint32_t id;int count;RewardPosition reward[3];} RewardCase;
typedef struct{int kind;float age,distance;int active;float x;int mon;float ink;int hp;} PickupCase;
#include "fixtures/r39_rewards.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    unsigned bad=0;
    for(unsigned i=0;i<sizeof reward_cases/sizeof *reward_cases;i++){
        const RewardCase *q=reward_cases+i;
        memset(g->source_rewards,0,sizeof g->source_rewards);g->time=10;
        Creature c={.species=q->species,.seed=q->id,.body={.pos=V3(12,0,-9)}};
        gear_source_rewards(g,&c);
        unsigned n=0,mask=0;
        for(int j=0;j<MAX_SOURCE_REWARDS;j++)if(g->source_rewards[j].active){
            const SourceReward*d=g->source_rewards+j;const RewardPosition*p=q->reward+d->kind;
            n++;mask|=1u<<d->kind;
            if(d->amount!=p->amount||fabsf(d->pos.x-p->x)>.0001f||fabsf(d->pos.z-p->z)>.0001f)bad++;
        }
        unsigned expected=0;for(int j=0;j<3;j++)if(q->reward[j].amount)expected|=1u<<j;
        if(n!=(unsigned)q->count||mask!=expected){if(bad<10)fprintf(stderr,"Reward %u species %d id %u mask %u/%u count %u/%d\n",i,q->species,q->id,mask,expected,n,q->count);bad++;}
    }
    for(unsigned i=0;i<sizeof pickup_cases/sizeof *pickup_cases;i++){
        const PickupCase*q=pickup_cases+i;memset(g->source_rewards,0,sizeof g->source_rewards);
        g->hero.rank=1;g->hero.coins=18;g->hero.ink=3;g->hero.max_ink=4;g->hero.hp=62.5f;
        g->hero.body.pos=V3(q->distance,0,0);g->time=q->age;
        SourceReward *p=g->source_rewards;p[0]=(SourceReward){.pos=V3(0,0,0),.born=0,.amount=2,.kind=q->kind,.active=true};
        gear_source_collect(g,.1f);
        if(p->active!=q->active||(p->active&&fabsf(p->pos.x-q->x)>.0001f)||g->hero.coins!=q->mon||fabsf(g->hero.ink-q->ink)>.0001f||fabsf(g->hero.hp*.08f-q->hp)>.0001f){
            if(bad<15)fprintf(stderr,"Pickup %u age %.3f distance %.3f active %d/%d x %.3f/%.3f mon %d/%d ink %.2f/%.2f hp %.2f/%d\n",i,q->age,q->distance,p->active,q->active,p->pos.x,q->x,g->hero.coins,q->mon,g->hero.ink,q->ink,g->hero.hp*.08f,q->hp);bad++;
        }
    }
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    memset(g->source_rewards,0,sizeof g->source_rewards);g->time=10;g->hero.ink=0;
    g->hero.coins=18;g->hero.xp=0;g->colours=0;g->hero.gear_xp=0;
    Creature*c=game_spawn(g,SHELL,V3(0,0,8),true,false,-1);assert(c);c->seed=1;c->shield=false;
    game_damage_status(g,c,1000,DAMAGE_PIERCE);
    assert(!c->alive&&g->hero.coins==18&&g->hero.xp==0&&g->hero.gear_xp==2&&g->source_rewards[0].active&&g->source_rewards[0].amount==7);
    assert(g->colours==0&&g->combat.hitstop>=.07f);
    assert(game_save(g,"build/r39-rewards.dat")&&game_load(g,t,"build/r39-rewards.dat"));remove("build/r39-rewards.dat");
    g->hero.body.pos=g->source_rewards[0].pos;g->time+=.41f;gear_source_collect(g,.016f);
    assert(!g->source_rewards[0].active&&g->hero.coins==25);
    gear_source_collect(g,.016f);assert(g->hero.coins==25);
    /* Exact v52 prefix migration preserves existing game state and begins with an empty new drop pool. */
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},52,g->seed,offsetof(Game,source_rewards)};
    FILE *f=fopen("build/r39-prev.dat","wb");assert(f&&fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1);fclose(f);
    assert(game_load(g,t,"build/r39-prev.dat"));remove("build/r39-prev.dat");assert(g->hero.coins==25);
    for(int j=0;j<MAX_SOURCE_REWARDS;j++)assert(!g->source_rewards[j].active);
    printf("%zu source kill reward sets; %zu source pickup outcomes; %u mismatches. Integrated death, no instant coins, collection, saved drops and v52 migration passed.\n",sizeof reward_cases/sizeof *reward_cases,sizeof pickup_cases/sizeof *pickup_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
