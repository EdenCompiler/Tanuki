#include "../Tanuki/world.h"
#include "../Tanuki/community.h"
#include "../Tanuki/life.h"
#include "../Tanuki/chronicle.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/room_plan.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{uint32_t id;int found;float x,z;} HistoryYard;
#include "fixtures/r39_history_yards.h"
static void demote(Game *g,Creature *c){
    assert(g->cold_count<COLD_CITIZEN_LIMIT);int i=c-g->creatures;
    ColdCitizen *p=&g->cold_people[g->cold_count++];
    *p=(ColdCitizen){.life=g->life[i],.mind=g->resident_minds[i],.pos=c->body.pos,
        .yaw=c->yaw,.hp=c->hp,.name_key=c->name_key,.home=g->households[i].home,
        .relation=c->relation,.town=c->town,.role=c->role,.species=c->species,.job=c->job,
        .temperament=c->temperament,.appearance=c->appearance,.flags=c->handborn?1:0};
    c->alive=false;memset(&g->life[i],0,sizeof g->life[i]);
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    size_t n;const SourceCivicPlot *plots=civic_source_plots(&n);unsigned bad=0,passed=0;
    for(unsigned i=0;i<sizeof source_history_yards/sizeof *source_history_yards;i++){
        const HistoryYard *q=source_history_yards+i;const SourceCivicPlot *p=NULL;
        for(size_t j=0;j<n;j++)if(plots[j].id==q->id){p=plots+j;break;}
        assert(p);
        Building site={.pos=V3(p->x,terrain_height(t,p->x,p->z),p->z),.yaw=p->yaw,.seed=p->seed,
            .town=p->town,.role=p->role,.source_room=0xA7,.source_cottage=p->cottage,.built=true,.hp=28};
        Vec3 size=room_blueprint(&site);site.width=size.x*p->sx;site.height=size.y*p->sy;site.length=size.z*p->sz;
        Vec3 found={0};bool ok=chronicle_reference_yard(g,&site,&found);
        if(ok!=q->found||(ok&&xzdist(found,V3(q->x,0,q->z))>.05f)){
            fprintf(stderr,"site %u role %d: got %d %.3f %.3f, source %d %.3f %.3f\n",q->id,site.role,ok,found.x,found.z,q->found,q->x,q->z);bad++;
        }else passed++;
    }
    printf("%u authored R39 research/memorial yard choices match source; %u mismatches.\n",passed,bad);
    /* A workshop researcher must continue the paid project even when the
       resident has no active actor, and the invention belongs to that
       actual citizen rather than to the temporary snapshot. */
    g->towns[0].population=32;g->towns[0].food=100;g->towns[0].tools=20;
    TownResearch *r=&g->polity.research[0];r->wood=r->stone=60;
    int slot=-1;for(int i=0;i<g->building_count;i++)if(g->buildings[i].town==0&&g->buildings[i].role==WORKSHOP){slot=i;break;}
    assert(slot>=0);g->buildings[slot].built=true;
    Creature *chosen=NULL;
    for(int i=0;i<g->creature_count;i++){Creature *c=g->creatures+i;const ResidentLife *l=life_record(g,c);
        if(!l||c->town!=0||c->job!=JOB_WORKSHOP)continue;
        g->life[i].stage=LIFE_CHILD;
        if(!chosen)chosen=c;
    }
    if(!chosen){chosen=community_spawn_resident_kind(g,0,4,false);assert(chosen);}
    int i=chosen-g->creatures;g->life[i].stage=LIFE_ADULT;g->life[i].hunger=g->life[i].fatigue=0;
    uint32_t seed=chosen->seed,life_id=g->life[i].id;g->time=40;demote(g,chosen);
    community_reference_research_step(g,0);assert(r->project==1&&r->tech[0].researcher==seed);
    assert(game_save(g,"build/r39-cold-research.dat")&&game_load(g,t,"build/r39-cold-research.dat"));
    r=&g->polity.research[0];
    for(int step=0;step<3;step++){g->time=160+120.f*step;community_reference_research_step(g,0);}
    assert(r->tech[0].completed&&r->tech[0].inventor==seed&&community_food_factor(g,0)>1.2f);
    bool legend=false;for(int j=0;j<g->chronicle.legend_count;j++)
        if(g->chronicle.legends[j].title==1&&g->chronicle.legends[j].actor==life_id)legend=true;
    assert(legend);remove("build/r39-cold-research.dat");
    printf("Dormant researcher completed three saved shifts; inventor and legend retained the same citizen.\n");
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
