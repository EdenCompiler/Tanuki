#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/landmarks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{Species species;Material material;uint8_t amount,xp;} SourceLootDef;
#include "../Tanuki/r39_gear.h"
typedef struct{int rankxp,item,ok,coins,xp,rice,pots,owned,mats[8];} CraftCase;
typedef struct{int node;float time;int amount;float ready;} ForageCase;
#include "fixtures/r39_gear.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    int xp=-1;unsigned bad=0;
    for(unsigned i=0;i<sizeof craft_cases/sizeof *craft_cases;i++){
        const CraftCase *q=craft_cases+i;if(xp!=q->rankxp){xp=q->rankxp;game_init(g,t,0,TANUKI,STORY);
            g->hero.coins=400;g->hero.gear_xp=xp;g->hero.rice=g->hero.pots=2;
            for(int j=0;j<MATERIAL_COUNT;j++)g->hero.materials[j]=25;}
        bool ok=gear_craft(g,q->item);
        if(ok!=q->ok||g->hero.coins!=q->coins||g->hero.gear_xp!=q->xp||g->hero.rice!=q->rice||g->hero.pots!=q->pots||g->hero.owned_gear!=q->owned||
           memcmp(g->hero.materials,q->mats,sizeof q->mats)){fprintf(stderr,"Craft row %u item %d rank XP %d success %d/%d owned %d/%d\n",i,q->item,xp,ok,q->ok,g->hero.owned_gear,q->owned);bad++;}
        assert(!g->hero.equipped[0]&&!g->hero.equipped[1]&&!g->hero.equipped[2]);
    }
    for(int id=0;id<RICE_BALL;id++){assert(gear_equip(g,id));int slot=gear_recipes[id].slot;assert(g->hero.equipped[slot]==id+1);assert(gear_equip_default(g,slot)&&!g->hero.equipped[slot]);}
    game_init(g,t,0,TANUKI,STORY);
    assert(gear_forage_count(g)==21);
    g->hero.hp=25;g->hero.rice=2;assert(gear_use(g,false)&&fabsf(g->hero.hp-62.5f)<.001f&&g->hero.rice==1);
    assert(!gear_use(g,false));
    for(unsigned i=0;i<sizeof forage_cases/sizeof *forage_cases;i++){
        const ForageCase *q=forage_cases+i;g->time=q->time;
        const ForageDef *p=gear_forage_def(g,q->node);
        g->hero.body.pos=p->pos;g->hero.body.pos.y=terrain_height(t,p->pos.x,p->pos.z);
        g->hero.materials[p->material]=0;assert(gear_near_forage(g)==q->node);
        if(!gear_forage(g)||g->hero.materials[p->material]!=q->amount||fabsf(gear_forage_ready(g,q->node)-q->ready)>.001f)bad++;
        assert(!gear_forage(g));
    }
    assert(game_save(g,"build/r39-gear.dat")&&game_load(g,t,"build/r39-gear.dat"));remove("build/r39-gear.dat");
    assert(g->source_forage_ready[20]==850.f);
    for(unsigned i=0;i<sizeof source_loot_defs/sizeof *source_loot_defs;i++){
        const SourceLootDef *q=source_loot_defs+i;g->hero.gear_xp=0;g->hero.materials[q->material]=0;
        Creature c={.species=q->species,.body={.pos=V3(0,0,0)}};
        c.minion=true;gear_loot(g,&c);assert(g->hero.gear_xp==0);c.minion=false;gear_loot(g,&c);
        assert(g->hero.gear_xp==q->xp&&g->loot[0].active&&g->loot[0].material==q->material&&g->loot[0].amount==q->amount);
        assert(fabsf(g->loot[0].pos.x-.75f)<.0001f&&fabsf(g->loot[0].pos.z+.70f)<.0001f);
        g->hero.body.pos=g->loot[0].pos;gear_collect(g,.016f);assert(g->loot[0].active);
        g->time+=.41f;gear_collect(g,.016f);assert(!g->loot[0].active&&g->hero.materials[q->material]==q->amount);
    }
    g->time+=1;Creature c={.species=IMP,.body={.pos=V3(0,0,0)}};gear_loot(g,&c);
    Vec3 pos=g->loot[0].pos;g->hero.body.pos=vadd(pos,V3(4,0,0));g->time+=.61f;gear_collect(g,.1f);assert(fabsf(g->loot[0].pos.x-pos.x-.9f)<.001f);
    g->time+=41.f;gear_collect(g,.1f);assert(!g->loot[0].active);
    printf("%zu actual crafting transactions; %zu seasonal harvests; 18 source loot types; %u mismatches. Defaults, pickup attraction, expiry and save passed.\n",sizeof craft_cases/sizeof *craft_cases,sizeof forage_cases/sizeof *forage_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
