#include "../Tanuki/world.h"
#include "../Tanuki/community.h"
#include "../Tanuki/life.h"
#include "../Tanuki/chronicle.h"
#include "../Tanuki/reference_terrain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int wood,stone,tools,project,work,researcher,known0,known1,inventor0,inventor1,food,tool,trade,storage,starts,discoveries,legends;} ResearchRow;
#include "fixtures/r39_research.h"
static void prepare(Game *g){
    for(int t=0;t<TOWN_COUNT;t++){
        Town *v=&g->towns[t];TownResearch *r=&g->polity.research[t];
        v->population=32;v->food=70;v->tools=10;r->wood=t?24:6;r->stone=24;
        bool present[8]={0};
        for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&g->creatures[i].citizen&&g->creatures[i].town==t&&g->creatures[i].role<8)present[g->creatures[i].role]=true;
        for(int k=0;k<8;k++)if(!present[k])community_spawn_resident(g,t,k);
        bool workshop=false,store=false;
        for(int i=0;i<g->building_count;i++){
            Building *b=&g->buildings[i];if(b->town!=t)continue;
            if(b->role==WORKSHOP&&!workshop){workshop=true;b->built=true;}
            if(b->role==STOREHOUSE&&!store){store=true;b->built=true;}
        }
        assert(workshop&&store);
    }
    /* Isolate the source's no-safe-yard branch, including exhausted physical capacity. */
    while(g->object_count<MAX_OBJECTS){
        WorldObject *o=&g->objects[g->object_count++];
        *o=(WorldObject){.kind=OBJECT_STONE,.active=true,.body={.pos=V3(1500,10,1500),.radius=.5f,.mass=1}};
    }
    for(int i=0;i<g->object_count;i++)g->objects[i].active=true;
}
static int events(const Game *g,int town,int kind){
    int n=0;for(int i=0;i<chronicle_count(g,town+2);i++){const ChronicleEvent *e=chronicle_event(g,town+2,i);if(e&&e->kind==kind)n++;}return n;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);prepare(g);unsigned bad=0;
    for(int n=0;n<18;n++){
        g->time=(n+1)*20.f;
        if(n==3)g->polity.research[0].wood=24;
        if(n==4)for(int i=0;i<g->creature_count;i++)if(life_record(g,&g->creatures[i])&&g->creatures[i].role==4)g->life[i].hunger=9;
        for(int town=0;town<TOWN_COUNT;town++)community_reference_research_step(g,town);
        for(int town=0;town<TOWN_COUNT;town++){
            const TownResearch *r=&g->polity.research[town];const Town *v=&g->towns[town];
            const CivicTechnology *p=r->project?&r->tech[r->project-1]:NULL;
            ResearchRow a={r->wood,r->stone,v->tools,r->project,p?p->work:0,p?(int)p->researcher:0,
                r->tech[0].completed,r->tech[1].completed,r->tech[0].inventor,r->tech[1].inventor,
                (int)roundf(100*community_food_factor(g,town)),community_tool_bonus(g,town),community_trade_bonus(g,town),
                community_food_storage(g,town),events(g,town,CH_RESEARCH),events(g,town,CH_INVENTION),events(g,town,CH_LEGEND)};
            const ResearchRow *b=&research_rows[n][town];
            if(memcmp(&a,b,sizeof a)){
                fprintf(stderr,"turn %d town %d: ",n+1,town);
                const int *x=(const int*)&a,*y=(const int*)b;
                for(int k=0;k<17;k++)if(x[k]!=y[k])fprintf(stderr,"field %d=%d/%d ",k,x[k],y[k]);
                fputc('\n',stderr);bad++;
            }
        }
    }
    printf("108 original research town-turns (1836 values), %u mismatching rows\n",bad);
    free(g);free(t);reference_terrain_close();return bad?1:0;
}
