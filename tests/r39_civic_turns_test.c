#include "../Tanuki/world.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/life.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int pop,food,tools,wood,stone,hunger,produced,consumed,received,sent,births,settlers,refugees,refugee_stock,immigrants,lost,homes,farms,shops,stalls;} CivicTownRow;
typedef struct {CivicTownRow town[6];int pending[TRADE_ROUTE_COUNT];} CivicTurn;
typedef struct {unsigned seed;int start;CivicTurn turns[8];} CivicScenario;
#include "fixtures/r39_civic_turns.h"
static int count(const Game *g,int t,BuildingKind type){int n=0;for(int k=0;k<g->building_count;k++){const Building *b=&g->buildings[k];n+=b->town==t&&b->role==type&&b->built&&b->hp>0;}return n;}
static unsigned compare(const Game *g,const CivicTurn *o,unsigned seed,int turn,const int initial[6]){
    unsigned bad=0;
    for(int i=0;i<TOWN_COUNT;i++){
        const Town *v=&g->towns[i];const TownResearch *r=&g->polity.research[i];
        const TownEconomy *e=&g->economy[i];const CivicTownRow *q=&o->town[i];
        CivicTownRow a={v->population,v->food,v->tools,r->wood,r->stone,v->hunger,e->produced,e->fed,e->received_food,e->sent_food,g->civic_birth_due[i],v->population-initial[i]-g->civic_birth_due[i]+e->displaced+e->deaths-e->resettled,e->displaced,e->refugees,e->resettled,e->deaths,count(g,i,HOME),count(g,i,FARM),count(g,i,SHOP),g->civic_stalls[i]};
        if(memcmp(&a,q,sizeof a)){
            fprintf(stderr,"seed %u turn %d town %d: ",seed,turn,i);
            const int *x=(const int*)&a,*y=(const int*)q;
            const char *fields[]={"pop","food","tools","wood","stone","hunger","produced","consumed","received","sent","births","settlers","refugees","refugee_stock","immigrants","lost","homes","farms","shops","stalls"};
            for(unsigned j=0;j<sizeof fields/sizeof *fields;j++)if(x[j]!=y[j])fprintf(stderr,"%s=%d/%d ",fields[j],x[j],y[j]);
            fputc('\n',stderr);bad++;
        }
    }
    for(int i=0;i<TRADE_ROUTE_COUNT;i++){
        if(g->civic_pending[i]!=o->pending[i]){fprintf(stderr,"seed %u turn %d route %d: %u/%d\n",seed,turn,i,g->civic_pending[i],o->pending[i]);bad++;}
        assert(g->trade_balance[i].sent==g->trade_balance[i].received+g->trade_balance[i].lost+g->civic_pending[i]);
    }
    return bad;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned bad=0;
    for(unsigned s=0;s<sizeof scenarios/sizeof *scenarios;s++){
        const CivicScenario *q=&scenarios[s];game_init(g,t,q->seed,TANUKI,STORY);
        if(q->seed==99999999)g->border_war[5][4]=g->border_war[4][5]=true;
        if(q->seed==31415926){g->towns[2].destroyed=true;g->towns[2].food=g->towns[2].tools=0;}
        int initial[6];for(int k=0;k<6;k++)initial[k]=g->towns[k].population;
        unsigned mismatches=0;
        for(int n=0;n<8;n++){
            g->time=q->start+20.f*(n+1);
            game_civic_reference_turn(g);
            mismatches+=compare(g,&q->turns[n],q->seed,n+1,initial);
            if(n==3){
                uint16_t cargo[TRADE_ROUTE_COUNT];memcpy(cargo,g->civic_pending,sizeof cargo);
                assert(game_save(g,"build/r39-civic-turns.dat")&&game_load(g,t,"build/r39-civic-turns.dat"));
                assert(!memcmp(cargo,g->civic_pending,sizeof cargo));
            }
        }
        printf("Seed %u, season clock %d: eight source civic turns, %u mismatching town/route rows\n",q->seed,q->start,mismatches);
        bad+=mismatches;
    }
    /* Verify the real gameplay entry point uses the same civic ledger.
       Other native simulation phases run normally here. */
    game_init(g,t,0,TANUKI,STORY);g->time=20;game_economy(g);
    for(int i=0;i<TRADE_ROUTE_COUNT;i++)assert(g->civic_pending[i]==scenarios[0].turns[0].pending[i]);
    for(int n=0;n<15;n++){
        g->time+=20;game_economy(g);
        for(int j=0;j<TOWN_COUNT;j++)
            assert(!g->towns[j].destroyed&&life_citizen_count(g,j)==g->towns[j].population);
        for(int i=0;i<TRADE_ROUTE_COUNT;i++){
            unsigned pending=g->civic_pending[i];
            const TradeRoute *r=&trade_routes[i];
            for(int k=0;k<MAX_CARAVANS;k++){
                const Caravan *c=&g->caravans[k];if(c->active&&c->from==r->from&&c->to==r->to)pending+=r->tools?c->tools:c->food;
            }
            assert(g->trade_balance[i].sent==g->trade_balance[i].received+g->trade_balance[i].lost+pending);
        }
    }
    /* The actual entry point must not remove the remaining inhabitants of
       a closed village all at once, nor strand a resettled identity. */
    game_init(g,t,31415926,TANUKI,STORY);
    int before=g->towns[2].population;
    for(int k=0;k<g->building_count;k++)if(g->buildings[k].town==2&&g->buildings[k].role==HALL){
        g->buildings[k].built=true;g->buildings[k].hp=0;
    }
    g->time=20;game_economy(g);
    assert(g->towns[2].destroyed&&g->towns[2].population==before-(before<4?before:4));
    for(int j=0;j<TOWN_COUNT;j++)assert(life_citizen_count(g,j)==g->towns[j].population);
    /* A v40 save predates the appended ledger. It remains loadable, with
       no new cargo conjured during migration. */
    game_init(g,t,0,TANUKI,STORY);
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},40,0,(uint32_t)offsetof(Game,civic_pending)};
    FILE *f=fopen("build/r39-civic-v40.dat","wb");assert(f);
    assert(fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1);assert(fclose(f)==0);
    assert(game_load(g,t,"build/r39-civic-v40.dat"));
    for(int i=0;i<TRADE_ROUTE_COUNT;i++)assert(!g->civic_pending[i]);
    remove("build/r39-civic-v40.dat");
    remove("build/r39-civic-turns.dat");free(g);free(t);reference_scenery_close();reference_terrain_close();
    return bad?1:0;
}
