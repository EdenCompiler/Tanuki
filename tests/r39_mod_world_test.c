#include "../Tanuki/mod_world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {const char*name;float gain,hp,ink;int mon,praise;} ModOracle;
#include "fixtures/r39_mod_world.h"
static bool closef(float a,float b){return fabsf(a-b)<.0001f;}
static float q(Game*g,const char*ns,const char*t,const char*p){float v=0;assert(mod_world_query(g,ns,t,p,&v));return v;}
static bool a(Game*g,const char*ns,const char*op,const char*target,const char*arg,float value,Vec3 pos){return mod_world_action(g,ns,op,target,arg,value,pos);}
int main(void){
 assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
 Game*g=calloc(1,sizeof *g),*loaded=calloc(1,sizeof *loaded);Terrain*t=calloc(1,sizeof *t),*terrain2=calloc(1,sizeof *terrain2);assert(g&&loaded&&t&&terrain2);
 game_init(g,t,0,TANUKI,STORY);g->hero.rank=1;g->hero.max_ink=8;
 Vec3 p=V3(g->hero.body.pos.x+3,0,g->hero.body.pos.z+3);
 for(unsigned i=0;i<sizeof mod_oracle/sizeof *mod_oracle;i++){
    const ModOracle*c=mod_oracle+i;g->hero.hp=50;g->hero.ink=4;g->hero.coins=7;g->deeds.praise=1;
    assert(a(g,"moon","gain",c->name,"",c->gain,p));assert(closef(q(g,"moon","hero","hp"),c->hp));assert(closef(g->hero.ink,c->ink)&&g->hero.coins==c->mon&&g->deeds.praise==c->praise);
 }
 g->hero.ink=4;assert(a(g,"moon","spend","ink","",1,p)&&closef(g->hero.ink,3));assert(!a(g,"moon","spend","ink","",4,p)&&closef(g->hero.ink,3));
 g->time=12;assert(a(g,"moon","ward","hero","",5,p)&&closef(g->hero.ward_until,17));
 assert(a(g,"moon","flag","awakening","",8,p)&&q(g,"moon","flag","awakening")==8);assert(q(g,"other","flag","awakening")==0);
 assert(a(g,"moon","story","welcome","",0,p));assert(g->mod_world.story_count==1&&g->mod_world.serial==1&&!strcmp(g->mod_world.stories[0].name,"moon/welcome"));
 assert(a(g,"moon","spawn","fox","friend",12,p));ModWorldEntity e;assert(mod_world_entity(g,"moon.friend",&e)&&e.id&&e.kind==MOD_ENTITY_ACTOR);char id[32];snprintf(id,sizeof id,"%u",e.id);assert(q(g,"moon",id,"hp")==12);
 assert(a(g,"moon","set","moon.friend","harmony",1,p)&&q(g,"moon",id,"harmony")==1);
 assert(a(g,"moon","spawn","stone","token",2,p));ModWorldEntity obj;assert(mod_world_entity(g,"moon.token",&obj)&&obj.kind==MOD_ENTITY_OBJECT&&obj.id!=e.id);
 assert(a(g,"moon","set","moon.token","custom-spark",7,p)&&q(g,"moon","moon.token","custom-spark")==7&&q(g,"other","moon.token","custom-spark")==0);
 Vec3 dest=vadd(p,V3(2,0,3));assert(a(g,"moon","move","moon.token","",0,dest));assert(mod_world_entity(g,"moon.token",&obj)&&xzdist(obj.position,dest)<.001f);
 assert(!a(g,"moon","move","moon.token","",0,V3(NAN,0,1)));
 assert(q(g,"moon","moon.token","mass")==2);assert(!a(g,"moon","set","moon.token","mass",999,p));
 ModWorldEntity list[16];unsigned n=mod_world_entities(g,MOD_ENTITY_NONE,obj.position,15,list,16);assert(n);for(unsigned i=1;i<n;i++)assert(list[i-1].distance<=list[i].distance);
 ModWorldAction batch[3]={{.op="spend",.target="ink",.value=1},{.op="flag",.target="paid",.value=1},{.op="set",.target="invalid",.arg="hp",.value=1}};
 assert(!mod_world_batch(g,"moon",batch,3,p));assert(closef(g->hero.ink,3)&&q(g,"moon","flag","paid")==0);
 assert(mod_world_batch(g,"moon",batch,2,p));assert(closef(g->hero.ink,2)&&q(g,"moon","flag","paid")==1);
 int food=g->towns[0].food;assert(a(g,"moon","town-add","town:0","food",3,p));assert(g->towns[0].food==food+3);
 assert(a(g,"moon","note","A moon rises","",0,p)&&strstr(g->notice,"moon"));assert(a(g,"moon","flourish","ring","leaf",2,p));
 assert(mod_world_state_valid(&g->mod_world));assert(game_save(g,"/tmp/r39-mod-world.sav"));assert(game_load(loaded,terrain2,"/tmp/r39-mod-world.sav"));
 assert(q(loaded,"moon","flag","paid")==1&&q(loaded,"moon","moon.token","custom-spark")==7);
 assert(mod_world_entity(loaded,"moon.friend",&obj)&&obj.id==e.id);assert(a(loaded,"moon","remove","moon.token","",0,p));assert(!mod_world_entity(loaded,"moon.token",&obj));
 assert(a(loaded,"moon","remove","moon.friend","",0,p));assert(!mod_world_entity(loaded,id,&e));
 remove("/tmp/r39-mod-world.sav");free(g);free(loaded);free(t);free(terrain2);reference_scenery_close();reference_terrain_close();
 printf("%zu original gain-handler outcomes plus stable identity, read-only physics, namespace isolation, bounded transaction rollback, save/migration and removal passed.\n",sizeof mod_oracle/sizeof *mod_oracle);
 return 0;
}
