#include "../Tanuki/economy.h"
#include "../Tanuki/community.h"
#include "../Tanuki/life.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static void fixture(Game *g,Terrain *t){
    game_init(g,t,7104,TANUKI,SANDBOX);
    for(int i=0;i<g->building_count;i++){Building *b=&g->buildings[i];if(b->town==4&&b->role==FARM){b->built=true;b->hp=b->max_hp=100;}}
    g->towns[4].population=12;g->towns[4].food=100;g->towns[4].tools=30;
    g->towns[1].population=24;g->towns[1].food=3;
    for(int i=0;i<g->building_count;i++){Building *b=&g->buildings[i];if(b->town==2&&b->role==HOME){b->built=true;b->hp=b->max_hp=100;}}
    g->towns[2].food=100;
}
/* Actual original civic-tick oracle, with downstream engines and cargo
 * isolated. Fixtures exercise both founding and mature source rules. */
static void source_economy(void){
    const int expected[7][6][8]={
        {{4,24,6,7,1,0,0,0}, {5,21,9,4,1,0,0,0}, {6,20,11,3,1,0,0,0}, {4,27,6,10,1,0,0,0}, {5,29,6,12,1,0,0,0}, {6,20,16,3,1,0,0,0}},
        {{24,28,6,12,4,0,0,0}, {24,23,9,7,4,0,0,0}, {24,22,11,6,4,0,0,0}, {24,32,6,16,4,0,0,0}, {24,31,6,15,4,0,0,0}, {24,22,16,6,4,0,0,0}},
        {{24,4,6,8,4,8,0,0}, {24,3,9,7,4,8,0,0}, {24,2,11,6,4,8,0,0}, {24,5,6,9,4,8,0,0}, {24,2,6,6,4,8,0,0}, {24,2,16,6,4,8,0,0}},
        {{24,0,1,3,3,1,0,0}, {24,0,4,3,3,1,0,0}, {24,0,6,2,2,2,0,0}, {24,0,1,4,4,0,0,0}, {24,0,1,2,2,2,0,0}, {24,0,11,2,2,2,0,0}},
        {{21,4,6,8,4,25,2,1}, {21,3,9,7,4,25,2,1}, {21,2,11,6,4,25,2,1}, {21,5,6,9,4,25,2,1}, {21,2,6,6,4,25,2,1}, {21,2,16,6,4,25,2,1}},
        {{24,0,4,3,3,1,0,0}, {24,0,7,0,0,4,0,0}, {24,0,9,0,0,4,0,0}, {24,0,4,4,4,0,0,0}, {24,0,4,3,3,1,0,0}, {24,0,14,0,0,4,0,0}},
        {{24,0,4,1,1,3,0,0}, {24,0,7,0,0,4,0,0}, {24,0,9,0,0,4,0,0}, {24,0,4,1,1,3,0,0}, {24,0,4,0,0,4,0,0}, {24,0,14,0,0,4,0,0}}
    };
    for(int c=0;c<7;c++)for(int t=0;t<6;t++){
        CivicInput in={.population=c?24:4+t%3,.food=c==0?18:c==1?20:0,
            .tools=c==3?0:5,.hunger=c==4?28:c==2?11:0,
            .farms=(c<2||c==5)&&economy_farm_capacity(t)>0?1:0,
            .storage=200,.workforce=1,.weather=c==3?.75f:1,.food_factor=1,.founding=c<5};
        CivicYield r=economy_calculate(t,in);
        const int got[]={r.population,r.food,r.tools,r.produced,r.consumed,r.hunger,r.refugees,r.deaths};
        for(int j=0;j<8;j++)assert(got[j]==expected[c][t][j]);
    }
    puts("Source civic-tick oracle: 42 settlement turns, 336 values exactly match.");
}
int main(void){
    source_economy();
    Game *a=calloc(1,sizeof*a),*b=calloc(1,sizeof*b);Terrain *ta=calloc(1,sizeof*ta),*tb=calloc(1,sizeof*tb);assert(a&&b&&ta&&tb);
    game_init(a,ta,7104,TANUKI,STORY);
    for(int t=0;t<TOWN_COUNT;t++){
        int homes=0,farms=0,plots=0;
        for(int i=0;i<a->building_count;i++){
            Building *lot=&a->buildings[i];if(lot->town!=t)continue;
            if(lot->role==HOME&&lot->built)homes++;
            if(lot->role==FARM){plots++;if(lot->built)farms++;}
        }
        assert(a->towns[t].population==4+t%3&&a->towns[t].food==18&&a->towns[t].tools==5);
        assert(homes==2&&plots==economy_farm_capacity(t)&&farms==(plots>0));
    }
    for(int n=0;n<35;n++){a->time+=20;game_economy(a);}
    assert(a->towns[4].population>15&&a->civic_established[4]);
    for(int t=0;t<TOWN_COUNT;t++)assert(life_citizen_count(a,t)==a->towns[t].population);
    int houses=0;for(int i=0;i<a->building_count;i++)if(a->buildings[i].town==4&&a->buildings[i].role==HOME&&a->buildings[i].built&&a->buildings[i].hp>0)houses++;
    assert(houses>2&&4*houses>=a->towns[4].population);
    printf("Founding Goldgrain: 5 -> %d residents in 35 turns, %d homes.\n",a->towns[4].population,houses);
    fixture(a,ta);fixture(b,tb);
    for(int i=0;i<b->building_count;i++)if(b->buildings[i].town==4&&b->buildings[i].role==HALL)b->buildings[i].hp=0;
    for(int n=0;n<9;n++){a->time+=20;b->time+=20;game_economy(a);game_economy(b);}
    assert(b->towns[4].destroyed&&b->towns[4].population==0);
    assert(a->trade_balance[0].received>0&&b->trade_balance[0].sent==0);
    assert(a->towns[1].population>b->towns[1].population&&b->economy[1].displaced>a->economy[1].displaced);
    assert(b->economy[4].displaced==12&&b->economy[2].resettled>0);
    for(int i=0;i<TRADE_ROUTE_COUNT;i++){
        const TradeRoute *r=&trade_routes[i];unsigned pending=0;
        for(int k=0;k<MAX_CARAVANS;k++){const Caravan *c=&a->caravans[k];if(c->active&&c->from==r->from&&c->to==r->to)pending+=r->tools?c->tools:c->food;}
        assert(a->trade_balance[i].sent==a->trade_balance[i].received+a->trade_balance[i].lost+pending);
    }
    Game *g=b;g->towns[4].destroyed=false;
    for(int k=0;k<MAX_CARAVANS;k++)g->caravans[k].active=false;
    unsigned lost=g->economy[1].lost_food;assert(community_caravan_ship(g,4,1,8,0,0,0));
    community_damage_caravan(g,&g->caravans[0],100);assert(g->economy[1].lost_food==lost+8&&g->trade_balance[0].lost==8);
    char suppliers[128];economy_suppliers(g,1,suppliers,sizeof suppliers);assert(strstr(suppliers,"Goldgrain"));
    assert(game_save(g,"build/economy-save.bin")&&game_load(g,tb,"build/economy-save.bin"));
    assert(g->economy[1].lost_food==lost+8&&g->trade_balance[0].lost==8&&g->civic_established[1]);
    printf("Economy: control Sunreed %d people vs disrupted %d; %u displaced, %u shelter arrivals, %u imported food in control; shipment conservation and save verified.\n",a->towns[1].population,b->towns[1].population,b->economy[1].displaced,b->economy[2].resettled,a->trade_balance[0].received);
    remove("build/economy-save.bin");free(a);free(b);free(ta);free(tb);
}
