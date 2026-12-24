#include "../Tanuki/world.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/life.h"
#include "../Tanuki/city.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/community.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{
    int pop,food,tools,wood,stone,hunger,produced,consumed,received,sent,
        births,settlers,refugees,stock,immigrants,lost,homes,farms,workshops,
        storehouses,roads,city,tech;
} CivicEconomyTown;
typedef struct {CivicEconomyTown towns[TOWN_COUNT];int cargo[TRADE_ROUTE_COUNT];} CivicEconomyTurn;
#include "fixtures/r39_long_city_economy.h"
static int count(const Game *g,int town,BuildingKind role){
    int n=0;for(int i=0;i<g->building_count;i++){
        const Building *b=g->buildings+i;n+=b->town==town&&b->role==role&&b->built&&b->hp>0;
    }
    return n;
}
static const char *fields[]={"pop","food","tools","wood","stone","hunger","produce","consume",
    "receive","sent","births","settlers","refugees","stock","immigrants","lost","homes","farms",
    "workshops","storehouses","roads","city","tech"};
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);unsigned bad=0,total=0,cargo_bad=0,cargo_total=0;
    for(unsigned turn=0;turn<sizeof long_city_turns/sizeof *long_city_turns;turn++){
        g->time=20.f*(turn+1);game_economy(g);
        const CivicEconomyTurn *q=long_city_turns+turn;
        for(int j=0;j<TOWN_COUNT;j++){
            const Town *v=g->towns+j;const TownResearch *r=g->polity.research+j;
            const TownEconomy *e=g->economy+j;const LifeCensus *l=g->life_census+j;
            CivicEconomyTown a={v->population,v->food,v->tools,r->wood,r->stone,v->hunger,
                e->produced,e->fed,e->received_food,e->sent_food,l->births,l->settlers,
                e->displaced,e->refugees,e->resettled,e->deaths,count(g,j,HOME),count(g,j,FARM),
                count(g,j,WORKSHOP),count(g,j,STOREHOUSE),g->civic_roads[j].count,
                city_district_count(g,j,0),r->tech[0].completed+r->tech[1].completed};
            for(unsigned k=0;k<sizeof fields/sizeof *fields;k++){
                int x=((const int*)&a)[k],y=((const int*)&q->towns[j])[k];
                if(x!=y){if(bad<30)fprintf(stderr,"turn %u town %d %s %d/%d\n",turn+1,j,fields[k],x,y);bad++;}
                total++;
            }
            assert(life_citizen_count(g,j)==v->population);
        }
        for(int i=0;i<TRADE_ROUTE_COUNT;i++){
            if(g->civic_pending[i]!=q->cargo[i]){
                if(cargo_bad<20)fprintf(stderr,"turn %u route %d %u/%d\n",turn+1,i,g->civic_pending[i],q->cargo[i]);
                cargo_bad++;
            }
            assert(g->trade_balance[i].sent==g->trade_balance[i].received+g->trade_balance[i].lost+g->civic_pending[i]);
            cargo_total++;
        }
        if(turn==44||turn==179){
            assert(game_save(g,"build/r39-long-city-economy.dat")&&game_load(g,t,"build/r39-long-city-economy.dat"));
            remove("build/r39-long-city-economy.dat");
        }
    }
    printf("%u/%u source town values and %u/%u source cargo quantities across 360 full civic turns; save, census and conserved shipments passed.\n",
        total-bad,total,cargo_total-cargo_bad,cargo_total);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad||cargo_bad?1:0;
}
