#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/matter_props.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
typedef struct {int population,food,tools,wood,stone,weapons,troops;} Census;
typedef struct {int habitat;Species species;bool female;float x,z;} Animal;
typedef struct {ObjectKind kind;float x,z;} Prop;
typedef struct {float x,z;} Point;
typedef struct {float x,z,wx,wz;bool shore;float food,water;} WaterFood;
typedef struct {uint32_t seed;Census census[6];Animal animals[120];Prop props[18];Point wisps[9];WaterFood habitat[10];Point withers[22];} R39Oracle;
#include "fixtures/r39_world_start.h"
static bool point(Vec3 p,float x,float z){return fabsf(p.x-x)<.025f&&fabsf(p.z-z)<.025f;}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned bad=0;
    for(unsigned j=0;j<sizeof r39_oracles/sizeof *r39_oracles;j++){
        const R39Oracle *o=&r39_oracles[j];game_init(g,t,o->seed,TANUKI,STORY);
        assert(t->reference_grid);
        int towns=0,animals=0,props=0,wisps=0,withers=0,extra=0,habitats=0;
        int wildlife_count=0;bool animal_seen[120]={0},prop_seen[18]={0},wisp_seen[9]={0},tree_seen[22]={0};
        for(int i=0;i<TOWN_COUNT;i++){
            const Census *v=&o->census[i];const Town *a=&g->towns[i];
            if(a->population==v->population&&a->food==v->food&&a->tools==v->tools&&
               g->polity.research[i].wood==v->wood&&g->polity.research[i].stone==v->stone&&a->weapons==v->weapons&&a->army==v->troops)towns++;
            else fprintf(stderr,"census %d: expected %d/%d got %d/%d\n",i,v->population,v->food,a->population,a->food);
        }
        for(int i=0;i<g->creature_count;i++){
            const Creature *c=&g->creatures[i];if(!c->alive)continue;
            if(c->habitat){
                wildlife_count++;
                bool match=false;for(int k=0;k<120;k++){const Animal *a=&o->animals[k];
                    if(!animal_seen[k]&&a->habitat==c->habitat&&a->species==c->species&&a->female==c->eco_female&&point(c->body.pos,a->x,a->z)){animals++;animal_seen[k]=true;match=true;break;}}
                if(!match)fprintf(stderr,"mismatch H%d S%d F%d @ %.4f, %.4f\n",c->habitat,c->species,c->eco_female,c->body.pos.x,c->body.pos.z);
            }else if(c->species==WISP&&c->shrine){
                for(int k=0;k<9;k++)if(!wisp_seen[k]&&!c->hostile&&point(c->body.pos,o->wisps[k].x,o->wisps[k].z)){wisps++;wisp_seen[k]=true;break;}
            }else if(!c->citizen)extra++;
        }
        for(int i=0;i<g->object_count;i++){
            const WorldObject *p=&g->objects[i];if(p->kind==OBJECT_WITHERED)for(int k=0;k<22;k++)
                if(!tree_seen[k]&&point(p->body.pos,o->withers[k].x,o->withers[k].z)){withers++;tree_seen[k]=true;break;}
            if(p->shrine||!p->movable)continue;
            for(int k=0;k<18;k++)if(!prop_seen[k]&&p->kind==o->props[k].kind&&point(p->body.pos,o->props[k].x,o->props[k].z)){props++;prop_seen[k]=true;break;}
        }
        for(int i=0;i<HABITAT_COUNT;i++){
            const Habitat *h=&g->ecology.habitats[i];const WaterFood *a=&o->habitat[i];
            if(h->enabled&&h->shore==a->shore&&point(h->center,a->x,a->z)&&
               point(h->water_pos,a->wx,a->wz)&&h->food_cap==a->food&&h->water_cap==a->water)habitats++;
            else fprintf(stderr,"habitat %d: centers %.3f %.3f vs %.3f %.3f, water %.3f %.3f vs %.3f %.3f\n",
                         i,h->center.x,h->center.z,a->x,a->z,h->water_pos.x,h->water_pos.z,a->wx,a->wz);
        }
        printf("seed %u: towns %d/6, wildlife %d/120, movable bodies %d/18, peaceful shrine wisps %d/9, withered trees %d/22, extra actors %d, habitats %d/10\n",o->seed,towns,animals,props,wisps,withers,extra,habitats);
        bad+=(towns!=6||animals!=120||wildlife_count!=120||habitats!=10||props!=18||wisps!=9||withers!=22||extra);
    }
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
