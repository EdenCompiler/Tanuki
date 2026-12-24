#include "economy.h"
#include "community.h"
#include "climate.h"
#include "life.h"
#include "refugees.h"
#include "village_plan.h"
#include <stdio.h>
#include <string.h>

const TradeRoute trade_routes[TRADE_ROUTE_COUNT]={
    {4,1,0,12},{4,2,0,12},{3,5,0,15},{3,0,0,5},
    {5,4,1,3},{5,3,1,2},{5,0,1,2},{2,4,1,2},{2,3,1,1},{1,2,1,1}
};
/* Original civic profiles: population, local food, food per field,
 * tool production, number of authored farms. */
static const struct {int population,local,per_farm,tools,farms;} profile[TOWN_COUNT]={
    {48,2,4,0,2},{54,1,0,2,0},{48,0,0,4,0},
    {54,3,7,0,4},{72,0,9,0,6},{60,0,0,9,0}
};
int economy_demand(int population){return (population+5)/6;}
int economy_farm_capacity(int town){return town>=0&&town<TOWN_COUNT?profile[town].farms:0;}
static int demand(const Town *t){return economy_demand(t->population);}
CivicYield economy_calculate(int town,CivicInput in){
    CivicYield r={.population=in.population,.need=economy_demand(in.population)};
    if(town<0||town>=TOWN_COUNT)return r;
    int pop=in.population;
    float scale=in.founding?fminf(1,pop/5.f):fminf(1,1.1f*pop/profile[town].population);
    float tool_factor=in.tools>0?1:.60f;
    int local=profile[town].local+(in.founding?2+r.need:0);
    r.produced=in.closed?0:(int)floorf((local+profile[town].per_farm*in.farms)*tool_factor*in.weather*in.food_factor*in.workforce*scale);
    int harvest=(int)fminf(in.storage,in.food+r.produced);
    r.consumed=(int)fminf(r.need,harvest);r.deficit=r.need-r.consumed;r.food=harvest-r.consumed;
    r.hunger=(int)fmaxf(0,in.hunger+(r.deficit?r.deficit:-3));
    r.made_tools=in.closed?0:profile[town].tools+in.tool_bonus+(in.founding?2:0);
    r.used_tools=!in.closed&&profile[town].per_farm>0&&pop>0?1:0;
    r.tools=in.closed?0:(int)clampf(in.tools+r.made_tools-r.used_tools,0,60);
    if(pop>0&&(in.closed||r.hunger>=CIVIC_FAMINE)){
        r.refugees=(int)fminf(pop,in.closed?4:2);
        r.deaths=r.hunger>=CIVIC_MORTALITY&&pop>r.refugees?1:0;
        r.population-=r.refugees+r.deaths;
    }
    return r;
}
static int building_count(const Game *g,int town,int role){
    int n=0;for(int i=0;i<g->building_count;i++){const Building *b=&g->buildings[i];n+=b->town==town&&b->role==role&&b->built&&b->hp>0;}return n;
}
typedef struct {uint32_t id;float contribution;} EconomicWorker;
static float worker_effort(const ResidentLife *life){
    return life->stage==LIFE_CHILD?.20f:fmaxf(.30f,1.f-.045f*life->hunger-.035f*life->fatigue);
}
static void economic_worker_insert(EconomicWorker *workers,unsigned n,EconomicWorker w){
    unsigned j=n;while(j&&workers[j-1].id>w.id){workers[j]=workers[j-1];--j;}
    workers[j]=w;
}
float economy_workforce(const Game *g,int town){
    if(!g->towns[town].population)return 0;
    unsigned people=0;float effort=0;bool ref=g->terrain->reference_grid;
    EconomicWorker workers[MAX_CREATURES+COLD_CITIZEN_LIMIT];
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];if(c->town!=town)continue;
        const ResidentLife *l=life_record(g,c);if(!l)continue;
        float q=worker_effort(l);
        if(ref)economic_worker_insert(workers,people,(EconomicWorker){resident_reference_identity(g,c,l),q});
        else effort+=q;
        people++;
    }
    for(int i=0;i<g->cold_count;i++){
        const ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey||p->town!=town)continue;
        const ResidentLife *l=&p->life;float q=worker_effort(l);
        if(ref){Creature c;if(!life_cold_snapshot(p,&c))continue;
            economic_worker_insert(workers,people,(EconomicWorker){resident_reference_identity(g,&c,l),q});}
        else effort+=q;
        people++;
    }
    /* The Lisp source sums single floats in original entity order. This
       removes a platform-dependent rounding/floor boundary on streaming. */
    if(ref)for(unsigned i=0;i<people;i++)effort+=workers[i].contribution;
    return people?clampf(.65f+.50f*effort/people,.70f,1.15f):0;
}
void economy_begin(Game *g){
    for(int i=0;i<TOWN_COUNT;i++){
        TownEconomy *e=&g->economy[i];
        e->produced=e->fed=e->need=e->deficit=e->sent_food=e->sent_tools=e->made_tools=e->used_tools=0;
        e->received_food=e->pending_food;e->received_tools=e->pending_tools;e->pending_food=e->pending_tools=0;
    }
}
static void record_route(Game *g,int from,int to,int food,int tools,int which){
    for(int i=0;i<TRADE_ROUTE_COUNT;i++){
        const TradeRoute *r=&trade_routes[i];if(r->from!=from||r->to!=to)continue;
        unsigned n=r->tools?tools:food;TradeBalance *b=&g->trade_balance[i];
        if(which==0)b->sent+=n;else if(which==1)b->received+=n;else b->lost+=n;
    }
}
void economy_sent(Game *g,int from,int to,int food,int tools){
    if(from<0||from>=TOWN_COUNT||to<0||to>=TOWN_COUNT)return;
    g->economy[from].sent_food+=food;g->economy[from].sent_tools+=tools;
    record_route(g,from,to,food,tools,0);
}
void economy_received(Game *g,int from,int to,int food,int tools){
    if(from<0||from>=TOWN_COUNT||to<0||to>=TOWN_COUNT)return;
    TownEconomy *e=&g->economy[to];e->pending_food+=food;e->pending_tools+=tools;
    record_route(g,from,to,food,tools,1);
}
void economy_lost(Game *g,int from,int to,int food,int tools){
    if(from<0||from>=TOWN_COUNT||to<0||to>=TOWN_COUNT)return;
    g->economy[to].lost_food+=food;g->economy[to].lost_tools+=tools;
    record_route(g,from,to,food,tools,2);
}
int economy_incoming(const Game *g,int town,bool tools){
    int n=0;
    for(int i=0;i<TRADE_ROUTE_COUNT;i++)
        if(trade_routes[i].to==town&&(bool)trade_routes[i].tools==tools)n+=g->civic_pending[i];
    for(int i=0;i<MAX_CARAVANS;i++){const Caravan *c=&g->caravans[i];if(c->active&&c->to==town)n+=tools?c->tools:c->food;}return n;
}
static int route_incoming(const Game *g,int from,int to,bool tools){
    int n=0;for(int i=0;i<MAX_CARAVANS;i++){const Caravan *c=&g->caravans[i];if(c->active&&c->from==from&&c->to==to)n+=tools?c->tools:c->food;}return n;
}
const char *economy_status(const Game *g,int town){
    if(g->terrain->reference_grid){
        static const char *names[]={"Stable","Shortage","Famine","Ruined","Low stores"};
        return names[g->civic_status[town]<=CIVIC_LOW?g->civic_status[town]:CIVIC_STABLE];
    }
    const Town *v=&g->towns[town];if(v->destroyed)return "Ruined";
    if(v->hunger>=CIVIC_FAMINE)return "Famine";if(g->economy[town].deficit>0)return "Shortage";
    return v->food<demand(v)?"Low stores":"Stable";
}
void economy_ruin(Game *g,int town){
    Town *v=&g->towns[town];TownEconomy *e=&g->economy[town];if(v->destroyed)return;
    e->displaced+=v->population;e->refugees+=v->population;life_remove_people(g,town,v->population,0);v->population=0;
    v->food=v->tools=v->cargo_food=v->cargo_tools=0;v->destroyed=true;
}
void economy_produce(Game *g,int i,int farms,int workshops,int homes){
    Town *v=&g->towns[i];TownEconomy *e=&g->economy[i];
    bool source=g->terrain->reference_grid;
    if(v->destroyed&&!source)return;
    v->food+=v->cargo_food;v->tools+=v->cargo_tools;v->cargo_food=v->cargo_tools=0;
    Season season=season_at(g->time);float weather=season==WINTER?.75f:season==AUTUMN?1.15f:1;
    /* A mature native town relies on the original established-settlement
     * sector rules, rather than retaining founding subsistence forever.
     * This transition persists even if famine later shrinks the town. */
    if(!source&&v->population>=18)g->civic_established[i]=true;
    CivicYield r=economy_calculate(i,(CivicInput){
        .population=v->population,.food=v->food,.tools=v->tools,.hunger=v->hunger,
        .farms=farms,.storage=(int)community_food_storage(g,i),.tool_bonus=community_tool_bonus(g,i),
        .workforce=economy_workforce(g,i),.weather=weather,.food_factor=community_food_factor(g,i),.founding=source||!g->civic_established[i],.closed=source&&(v->destroyed||v->population==0)
    });
    e->produced=r.produced;e->need=r.need;e->fed=r.consumed;e->deficit=r.deficit;
    e->made_tools=r.made_tools;e->used_tools=r.used_tools;
    if(source)g->civic_status[i]=v->destroyed||!v->population?CIVIC_RUINED:
        r.hunger>=CIVIC_FAMINE?CIVIC_STATE_FAMINE:r.deficit?CIVIC_SHORTAGE:r.food<r.need?CIVIC_LOW:CIVIC_STABLE;
    bool new_famine=v->hunger<CIVIC_FAMINE&&r.hunger>=CIVIC_FAMINE;
    v->food=r.food;v->tools=r.tools;v->hunger=r.hunger;v->population=r.population;
    e->displaced+=r.refugees;e->refugees+=r.refugees;e->deaths+=r.deaths;
    life_remove_people(g,i,r.refugees,r.deaths);
    if(new_famine){char msg[96];snprintf(msg,sizeof msg,"Famine began in %s; families are fleeing.",town_defs[i].name);community_record(g,CIVIC_CONFLICT,i,msg);}
    /* Native city construction owns expansion; every new resident needs
       one of the source's four real beds per home. */
    if(!source&&v->population>1&&!v->hunger&&v->turns%2==0&&v->population<4*homes&&v->population<96&&v->food>=3+2*demand(v)){
        v->population++;v->food-=2;if(v->turns%6==0&&g->civic_birth_due[i]<96)g->civic_birth_due[i]++;
    }
    (void)workshops;
    e->received_food+=e->pending_food;e->received_tools+=e->pending_tools;e->pending_food=e->pending_tools=0;
}
/* R39 civic-growth-step: one displaced person per origin per turn,
 * first supplied same-culture village with a real free bed. Existing
 * physical refugee journeys from older saves remain independent. */
void economy_reference_resettle(Game *g){
    for(int from=0;from<TOWN_COUNT;from++){
        TownEconomy *e=&g->economy[from];if(!e->refugees)continue;
        int dest=-1;
        for(int i=0;i<TOWN_COUNT;i++){
            Town *v=&g->towns[i];
            if(i!=from&&town_defs[from].human==town_defs[i].human&&!v->destroyed&&
               v->population>0&&!v->hunger&&v->food>6&&v->population<4*building_count(g,i,HOME)){
                dest=i;break;
            }
        }
        if(dest<0)continue;
        e->refugees--;g->towns[dest].population++;g->economy[dest].resettled++;
        if(g->terrain->reference_grid){g->source_immigrants[dest]++;continue;}
        uint32_t id=++g->refugee_serial;if(!id||id==UINT32_MAX)id=g->refugee_serial=1;
        life_claim_refugees(g,from,id,1);
        Vec3 p=village_world(dest,0,-51);p.y=terrain_height(g->terrain,p.x,p.z);
        life_arrive_refugees(g,id,dest,p);
    }
}
void economy_refugees(Game *g){refugee_tick(g);}
/* Native implementation of civic-deliver-cargo: each debit is a
 * route-specific saved liability until the immediately following turn. */
void economy_reference_deliver(Game *g){
    for(int i=0;i<TRADE_ROUTE_COUNT;i++){
        const TradeRoute *r=&trade_routes[i];unsigned qty=g->civic_pending[i];
        if(!qty)continue;
        g->civic_pending[i]=0;
        Town *dest=&g->towns[r->to];
        if(dest->destroyed||dest->population==0){
            economy_lost(g,r->from,r->to,r->tools?0:qty,r->tools?qty:0);
            continue;
        }
        if(r->tools)dest->tools+=qty;else dest->food+=qty;
        economy_received(g,r->from,r->to,r->tools?0:qty,r->tools?qty:0);
    }
}
static void economy_reference_dispatch(Game *g){
    /* This order is the original +civic-routes+ order: do not reprioritize
       by destination stock or charge for geometric travel time. */
    for(int i=0;i<TRADE_ROUTE_COUNT;i++){
        const TradeRoute *r=&trade_routes[i];
        Town *a=&g->towns[r->from],*b=&g->towns[r->to];
        if(a->destroyed||b->destroyed||!a->population||!b->population||
           g->border_war[r->from][r->to]||g->border_war[r->to][r->from])continue;
        int *stock=r->tools?&a->tools:&a->food;
        int reserve=r->tools?3:5+3*demand(a);
        int quota=r->quota+community_trade_bonus(g,r->from);
        int n=*stock-reserve;
        if(n>quota)n=quota;
        if(n<=0)continue;
        *stock-=n;g->civic_pending[i]=(uint16_t)n;
        economy_sent(g,r->from,r->to,r->tools?0:n,r->tools?n:0);
    }
}
void economy_dispatch(Game *g){
    if(g->terrain->reference_grid){economy_reference_dispatch(g);return;}
    bool done[TRADE_ROUTE_COUNT]={0};
    for(int pass=0;pass<TRADE_ROUTE_COUNT;pass++){
        int pick=-1;float best=-1e9f;
        for(int k=0;k<TRADE_ROUTE_COUNT;k++){
            const TradeRoute *r=&trade_routes[k];if(done[k])continue;
            Town *a=&g->towns[r->from],*b=&g->towns[r->to];
            if(a->destroyed||b->destroyed||g->border_war[r->from][r->to])continue;
            int reserve=r->tools?3:g->civic_established[r->from]?demand(a)*2:demand(a)*3+5,stock=r->tools?a->tools:a->food;
            if(stock<=reserve)continue;
            int inbound=economy_incoming(g,r->to,r->tools),target=r->tools?18+building_count(g,r->to,FARM)*2:demand(b)*5+12;
            int needed=target-(r->tools?b->tools:b->food)-inbound;
            if(needed<=0)continue;
            float priority=needed+(r->tools?0:4*b->hunger)-.01f*k;
            if(priority>best){best=priority;pick=k;}
        }
        if(pick<0)break;done[pick]=true;const TradeRoute *r=&trade_routes[pick];Town *a=&g->towns[r->from],*b=&g->towns[r->to];
        int *stock=r->tools?&a->tools:&a->food,reserve=r->tools?3:g->civic_established[r->from]?demand(a)*2:demand(a)*3+5;
        int quota=r->quota+community_trade_bonus(g,r->from);
        int inbound=route_incoming(g,r->from,r->to,r->tools);
        /* Longer live journeys use up to two shipments' worth of cargo;
           the destination's actual stock and outstanding cargo prevent flooding. */
        int target=r->tools?18+building_count(g,r->to,FARM)*2:demand(b)*5+12;
        int needed=target-(r->tools?b->tools:b->food)-economy_incoming(g,r->to,r->tools);
        if(inbound>=2*quota)continue;
        int n=(int)fminf(fminf(*stock-reserve,quota),needed);
        if(n>0&&community_caravan_ship(g,r->from,r->to,r->tools?0:n,r->tools?n:0,0,0))*stock-=n;
    }
}
void economy_suppliers(const Game *g,int town,char *out,size_t size){
    if(!size)return;out[0]=0;bool first=true;size_t used=0;
    for(int k=0;k<TRADE_ROUTE_COUNT;k++){
        const TradeRoute *r=&trade_routes[k];if(r->to!=town||r->tools)continue;
        int n=snprintf(out+used,size-used,"%s%s%s",first?"":", ",town_defs[r->from].name,
             g->towns[r->from].destroyed?" (ruined)":g->border_war[r->from][town]?" (blocked)":"");
        if(n<0||(size_t)n>=size-used)return;used+=(size_t)n;first=false;
    }
    if(first)snprintf(out,size,"Local harvest");
}
