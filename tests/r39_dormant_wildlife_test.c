#include "../Tanuki/city.h"
#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/ecology.h"
#include "../Tanuki/life.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static ColdCitizen *demote(Game *g,Creature *c,Vec3 pos){
    int i=c-g->creatures;assert(life_record(g,c)&&g->cold_count<COLD_CITIZEN_LIMIT);
    ColdCitizen *p=&g->cold_people[g->cold_count++];
    *p=(ColdCitizen){.life=g->life[i],.mind=g->resident_minds[i],.pos=pos,.town=(uint8_t)c->town,
        .species=(uint8_t)c->species,.role=(uint8_t)c->role,.job=c->job,.name_key=c->name_key,
        .appearance=c->appearance,.temperament=c->temperament,.hp=c->hp,.flags=c->handborn?1:0};
    c->alive=false;g->life[i]=(ResidentLife){0};g->households[i]=(Household){0};
    return p;
}
static Creature *active_life(Game *g,uint32_t id){
    for(int i=0;i<g->creature_count;i++){const ResidentLife *l=life_record(g,&g->creatures[i]);if(l&&l->id==id)return &g->creatures[i];}
    return NULL;
}
static Vec3 at(Terrain *t,float x,float z){return V3(x,terrain_height(t,x,z),z);}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);assert(t->reference_grid);
    Creature *c[5]={0};unsigned n=0;
    for(int i=0;i<g->creature_count&&n<5;i++)if(life_record(g,&g->creatures[i])){c[n]=&g->creatures[i];c[n++]->town=0;}
    assert(n==5);
    for(int i=0;i<g->creature_count;i++){bool retain=false;for(unsigned j=0;j<n;j++)retain|=&g->creatures[i]==c[j];if(!retain)g->creatures[i].alive=false;}
    g->building_count=0;game_reindex_buildings(g);g->hero.body.pos=at(t,100,100);
    ColdCitizen *victim=demote(g,c[0],at(t,0,0)),*near=demote(g,c[1],at(t,7,0)),*far=demote(g,c[2],at(t,13,0)),*inside=demote(g,c[3],at(t,-.7f,0));
    inside->life.room=1;c[4]->body.pos=at(t,5,0);
    uint32_t vid=victim->life.id,nid=near->life.id,fid=far->life.id,iid=inside->life.id,aid=life_record(g,c[4])->id;
    int population=g->towns[0].population;unsigned lost=g->economy[0].deaths;
    Creature *wolf=game_spawn(g,WOLF,at(t,-1,0),false,false,-1);assert(wolf);int wi=wolf-g->creatures;
    wolf->habitat=1;wolf->hunger=10;wolf->thirst=2;wolf->age=300;wolf->eco_health=4;
    wolf->eco_parent=-1;wolf->eco_target=-1;wolf->eco_updated=18;g->time=20;
    ecology_reference_decide(g,wolf,false);assert(wolf->eco_state==4&&g->source_wild_citizen_target[wi]==vid);
    ecology_move(g,wolf,.016f);
    const CitizenInjury *r=ecology_citizen_injury(g,vid);assert(r&&r->hp==2&&r->until==32);
    assert(wolf->hunger==10&&victim->mind.panic_until==32&&!victim->mind.derived);
    ecology_reference_warnings(g);
    assert(ecology_citizen_injury(g,nid)->derived&&near->mind.panic_until==25);
    assert(ecology_citizen_injury(g,aid)->derived&&!ecology_citizen_injury(g,fid)&&!ecology_citizen_injury(g,iid));
    assert(near->mind.dangers[0].until==105);
    victim->pos=at(t,.5f,0); /* a noncoincident threat direction */
    const float escaped_from=victim->pos.x;g->cold_routes[0]=(ResidentRoute){.life_id=vid,.last_update=19};g->time=21;life_cold_step(g,.016f);
    assert(victim->pos.x>escaped_from&&victim->mind.activity==4);
    /* An indoor citizen is never a legal target, even by persistent ID. */
    g->time=23;inside->life.room=1;inside->pos=at(t,20,0);
    assert(!ecology_reference_feed_citizen(g,wolf,iid));
    /* Persist target and threat, then promote the target without losing the hunt. */
    victim->pos=at(t,0,0);wolf->body.pos=at(t,-1,0);g->time=24;ecology_reference_decide(g,wolf,false);
    assert(g->source_wild_citizen_target[wi]==vid);
    assert(game_save(g,"build/r39-dormant-wildlife.dat")&&game_load(g,t,"build/r39-dormant-wildlife.dat"));
    assert(g->source_wild_citizen_target[wi]==vid&&ecology_citizen_injury(g,vid)->hp==2);
    wolf=&g->creatures[wi];victim=&g->cold_people[0];inside=&g->cold_people[3];inside->pos=at(t,20,0);
    g->hero.body.pos=victim->pos;g->cold_stream_at=0;life_stream(g);
    Creature *promoted=active_life(g,vid);assert(promoted&&!victim->life.live);
    wolf->eco_updated=22;wolf->eco_decide=100;wolf->body.pos=at(t,-1,0);
    ecology_move(g,wolf,.016f);assert(ecology_citizen_injury(g,vid)->hp==1);
    /* Demote mid-life and complete the fatal third bite exactly once. */
    ColdCitizen *again=demote(g,promoted,at(t,0,0));g->time=27;
    assert(ecology_reference_feed_citizen(g,wolf,vid)&&!again->life.live);
    assert(g->towns[0].population==population-1&&g->economy[0].deaths==lost+1&&g->ecology.citizen_predation==1);
    assert(life_remembered(g,vid)&&!ecology_citizen_injury(g,vid)&&wolf->hunger==2);
    assert(!ecology_reference_feed_citizen(g,wolf,vid));
    printf("Dormant wolf hunt, indoor exclusion, direct non-relay warnings, escape, saved target, promotion and fatal bite passed.\n");
    remove("build/r39-dormant-wildlife.dat");free(g);free(t);reference_scenery_close();reference_terrain_close();return 0;
}
