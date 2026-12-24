#include "../Tanuki/world.h"
#include "../Tanuki/community.h"
#include "../Tanuki/city.h"
#include "../Tanuki/life.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/ecology.h"
#include "../Tanuki/objects.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/village_plan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include "fixtures/r39_entity_registry.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    assert(g->source_living_next==mixed_ids[0]);
    bool used[932]={0};unsigned bodies=0,withers=0,wisps=0;
    for(int i=0;i<g->object_count;i++){
        unsigned id=g->source_object_ids[i];
        if(!id)continue;assert(id<932&&!used[id]);used[id]=true;
        bodies+=id>=774&&id<792;withers+=g->objects[i].kind==OBJECT_WITHERED;
    }
    for(int i=0;i<g->creature_count;i++){
        Creature*c=g->creatures+i;uint32_t id=source_actor_identity(g,c);if(!id)continue;
        assert(id<932&&!used[id]);used[id]=true;wisps+=c->species==WISP&&c->shrine;
    }
    assert(bodies==18&&withers==22&&wisps==9);
    Creature *foe=game_spawn(g,SHELL,V3(0,0,8),true,false,-1);assert(foe);
    unsigned foeid=source_actor_identity(g,foe);assert(foeid==mixed_ids[0]&&g->source_living_next==mixed_ids[1]);
    game_shoot(g,NONE,4,13.5f);assert(g->source_shot_ids[0]==mixed_ids[1]&&g->source_living_next==mixed_ids[2]);
    object_conjure_boulder(g);assert(g->source_object_ids[g->object_count-1]==mixed_ids[2]&&g->source_living_next==mixed_ids[3]);
    g->towns[0].turns=1;g->towns[0].population++;g->civic_birth_due[0]=1;life_reconcile_town(g,0);
    assert(g->source_citizen_ids[25]==mixed_ids[3]&&g->source_living_next==mixed_ids[4]);
    Creature *mother=NULL;for(int i=0;i<g->creature_count;i++)if(g->creatures[i].habitat){
        if(ecology_source_identity(g,g->creatures+i)==794)mother=g->creatures+i;
        else g->creatures[i].alive=false;
    }
    assert(mother);g->time=20;mother->gestation=20;mother->hunger=mother->thirst=2;
    ecology_tick(g,20);assert(g->source_living_next==mixed_ids[5]);
    bool child=false;for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&g->creatures[i].habitat&&ecology_source_identity(g,g->creatures+i)==mixed_ids[4]){
        assert(g->source_wild_ids[i].parent==794&&g->creatures[i].eco_female==(mixed_ids[4]%2==0));child=true;}
    assert(child);
    int slot=-1;for(int i=0;i<g->building_count;i++)if(g->buildings[i].town==0&&!g->buildings[i].built&&g->buildings[i].role!=FARM){slot=i;break;}
    assert(slot>=0);
    g->towns[0].population=40;g->towns[0].food=100;
    for(int i=1;i<TOWN_COUNT;i++)g->towns[i].food=0;
    Vec3 p=village_world(0,0,65);p.y=terrain_height(t,p.x,p.z);
    Vec3 size=village_blueprint(HOME,false,10001);
    g->city_projects[0]=(CityProject){.building={.pos=p,.town=0,.role=HOME,.seed=10001,.hp=28,.max_hp=28,.width=size.x,.length=size.z,.height=size.y,.yaw=village_yaw(0)},.slot=slot+1,.district=1,.required=1,.active=true};
    g->time=40;city_growth_tick(g);
    assert(g->source_building_ids[slot]==mixed_ids[5]&&civic_source_building_id(g,slot)==mixed_ids[5]&&g->source_living_next==mixed_ids[6]);
    foe->shield=false;game_damage_status(g,foe,1000,DAMAGE_PIERCE);
    assert(g->source_living_next==mixed_ids[7]);
    for(unsigned k=0;k<sizeof mixed_drops/sizeof *mixed_drops;k++){
        unsigned id=mixed_ids[6]+k;bool found=false;
        if(mixed_drops[k]==3){for(int i=0;i<MAX_LOOT;i++)if(g->loot[i].active&&g->source_loot_ids[i]==id)found=true;}
        else {for(int i=0;i<MAX_SOURCE_REWARDS;i++)if(g->source_rewards[i].active&&g->source_reward_ids[i]==id&&g->source_rewards[i].kind==mixed_drops[k])found=true;}
        assert(found);
    }
    /* Reuse an expired projectile slot, then save it with the new ID. */
    g->shots[0].active=false;game_shoot(g,NONE,4,13.5f);assert(g->source_shot_ids[0]==mixed_ids[7]);
    uint32_t next=g->source_living_next;
    assert(game_save(g,"build/r39-mixed-entities.dat")&&game_load(g,t,"build/r39-mixed-entities.dat"));
    assert(g->source_living_next==next&&g->source_shot_ids[0]==mixed_ids[7]&&g->source_building_ids[slot]==mixed_ids[5]);
    remove("build/r39-mixed-entities.dat");
    printf("49 initial body/wisp/tree identities; mixed actor, projectile, boulder, citizen, animal, architecture and reward IDs match source; slot reuse and v61 save passed.\n");
    free(g);free(t);reference_scenery_close();reference_terrain_close();return 0;
}
