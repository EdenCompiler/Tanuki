#include "caravans.h"
#include "economy.h"
#include "community.h"
#include "models.h"
#include "../Leaf/surface.h"
#include <stdio.h>
#include <string.h>

static bool valid(const Game *g,int i){return i>=0&&i<MAX_CARAVANS&&g->caravans[i].active;}
static Vec3 ground(const Game *g,Vec3 p){p.y=terrain_height(g->terrain,p.x,p.z);return p;}
enum { ROUTE_STEPS=24, LANES=13 };
typedef struct {Vec3 route[25];float distance[25],length;bool ready;} RouteCache;
static RouteCache route_cache[TOWN_COUNT][TOWN_COUNT];
static uint32_t route_seed=UINT32_MAX;
static float edge_cost(const Game *g,Vec3 a,Vec3 b){
    float d=xzdist(a,b),cost=d;Vec3 prev=a;
    int n=(int)ceilf(d/7);
    for(int i=1;i<=n;i++){Vec3 q=ground(g,vlerp(a,b,i/(float)n));
        float rise=fabsf(q.y-prev.y);cost+=rise*2;
        if(q.y<WATER_LEVEL+.15f)cost+=600+100*fabsf(q.y-WATER_LEVEL);
        if(rise>d/n*.7f)cost+=rise*8;prev=q;
    }
    return cost;
}
/* A deterministic, bounded terrain corridor search. Routes need not paint a
   permanent highway into an empty world: wagons choose the least costly lane. */
static void plan_route(Game *g,int slot){
    Caravan *c=&g->caravans[slot];CaravanJourney *j=&g->journeys[slot];
    if(route_seed!=g->seed){memset(route_cache,0,sizeof route_cache);route_seed=g->seed;}
    RouteCache *cache=&route_cache[c->from][c->to];
    if(cache->ready){memcpy(j->route,cache->route,sizeof j->route);memcpy(j->distance,cache->distance,sizeof j->distance);j->length=cache->length;return;}
    travel_plan(g,town_defs[c->from].pos,town_defs[c->to].pos,j->route,j->distance);
    j->length=j->distance[ROUTE_STEPS];
    memcpy(cache->route,j->route,sizeof j->route);memcpy(cache->distance,j->distance,sizeof j->distance);cache->length=j->length;cache->ready=true;
}
void travel_plan(const Game *g,Vec3 start,Vec3 end,Vec3 route[25],float distance[25]){
    Vec3 a=ground(g,start),b=ground(g,end),d=vsub(b,a);
    Vec3 across=vunit(V3(d.z,0,-d.x));Vec3 nodes[ROUTE_STEPS+1][LANES];
    float cost[ROUTE_STEPS+1][LANES];uint8_t prev[ROUTE_STEPS+1][LANES];
    for(int k=0;k<=ROUTE_STEPS;k++)for(int l=0;l<LANES;l++){
        nodes[k][l]=ground(g,vadd(vlerp(a,b,k/(float)ROUTE_STEPS),vmul(across,(l-LANES/2)*24)));
        cost[k][l]=1e20f;prev[k][l]=LANES/2;
    }
    cost[0][LANES/2]=0;
    for(int k=1;k<=ROUTE_STEPS;k++)for(int l=0;l<LANES;l++){
        if(k==ROUTE_STEPS&&l!=LANES/2)continue;
        for(int q=l-2;q<=l+2;q++)if(q>=0&&q<LANES&&cost[k-1][q]<1e19f){
            float trial=cost[k-1][q]+edge_cost(g,nodes[k-1][q],nodes[k][l])+.12f*fabsf((float)(l-LANES/2));
            if(trial<cost[k][l]){cost[k][l]=trial;prev[k][l]=q;}
        }
    }
    int lane=LANES/2;for(int k=ROUTE_STEPS;k>=0;k--){route[k]=nodes[k][lane];lane=prev[k][lane];}
    distance[0]=0;
    for(int k=1;k<=ROUTE_STEPS;k++)distance[k]=distance[k-1]+xzdist(route[k-1],route[k]);
}
Vec3 travel_point(const Game *g,const Vec3 route[25],const float distance[25],float t){
    float along=clampf(t,0,1)*distance[ROUTE_STEPS];int segment=1;
    while(segment<ROUTE_STEPS&&distance[segment]<along)segment++;
    float u=(along-distance[segment-1])/fmaxf(.001f,distance[segment]-distance[segment-1]);
    return ground(g,vlerp(route[segment-1],route[segment],clampf(u,0,1)));
}
void caravan_depart(Game *g,int slot){
    CaravanJourney *j=&g->journeys[slot];memset(j,0,sizeof *j);j->serial=++g->caravan_serial;
    plan_route(g,slot);
    j->yaw=atan2f(town_defs[g->caravans[slot].to].pos.x-g->caravans[slot].pos.x,
                   town_defs[g->caravans[slot].to].pos.z-g->caravans[slot].pos.z);
}
static Creature *raider(Game *g,const CaravanJourney *j,int k){
    int i=j->raider[k]-1;if(i<0||i>=g->creature_count)return NULL;
    Creature *c=&g->creatures[i];return c->alive&&c->seed==j->raider_seed[k]?c:NULL;
}
void caravan_cancel(Game *g,int slot){
    CaravanJourney *j=&g->journeys[slot];for(int k=0;k<3;k++){Creature *c=raider(g,j,k);if(c)c->alive=false;}
    j->event=CARAVAN_TRAVEL;
}
static void finish(Game *g,int slot,bool success){
    Caravan *c=&g->caravans[slot];CaravanJourney *j=&g->journeys[slot];int kind=j->event;
    caravan_cancel(g,slot);
    if(success){
        int reward=kind==CARAVAN_REPAIR?6:12;g->hero.coins+=reward;if(g->terrain->reference_grid)community_source_reputation(g,c->from,kind==CARAVAN_REPAIR?6:10);else g->towns[c->from].trust+=kind==CARAVAN_REPAIR?6:10;
        j->outcome=1;game_notice(g,kind==CARAVAN_REPAIR?"Axle repaired! Supplies are moving again. +6 mon":"Caravan rescued! Supplies are safe. +12 mon");
        community_record(g,CIVIC_PLAYER,c->from,kind==CARAVAN_REPAIR?"The wanderer repaired a trade wagon.":"The wanderer rescued a trade caravan.");
    }else{
        economy_lost(g,c->from,c->to,c->food-c->food/2,c->tools-c->tools/2);
        market_cargo_loss(g,slot,true);c->food/=2;c->tools/=2;c->weapons/=2;c->armor/=2;j->outcome=2;
        community_record(g,CIVIC_SHIPMENT,c->from,"A stranded caravan escaped with half its cargo.");
    }
}
static void start_event(Game *g,int slot){
    Caravan *c=&g->caravans[slot];CaravanJourney *j=&g->journeys[slot];
    j->done=true;j->started=g->time;j->event=(j->serial+c->from+c->to)%3==0?CARAVAN_REPAIR:CARAVAN_AMBUSH;
    if(j->event==CARAVAN_REPAIR){game_notice(g,"A broken axle! Bring 2 briar fiber or 1 iron scale.");return;}
    static const Species foes[]={BRIAR_MAW,PAPER_MANTIS,LANTERN_MOTH};
    int spawned=0;
    for(int k=0;k<3;k++){
        float a=j->yaw+1.2f+k*LEAF_TAU/3;Vec3 p=ground(g,vadd(c->pos,V3(4*sinf(a),0,4*cosf(a))));
        Creature *r=game_spawn(g,foes[(c->from+k)%3],p,true,false,-1);
        if(r){j->raider[k]=(uint16_t)(r-g->creatures+1);j->raider_seed[k]=r->seed;spawned++;}
    }
    if(!spawned){j->event=CARAVAN_REPAIR;game_notice(g,"A broken axle! Bring 2 briar fiber or 1 iron scale.");}
    else game_notice(g,"Road encounter: defend the trading caravan!");
}
bool caravan_arrived(const Game *g,int slot){
    const CaravanJourney *j=&g->journeys[slot];
    /* Direct economy advances (headless world simulation) have no frame
       stepping. Live shipments must complete their actual journey. */
    return j->event==CARAVAN_TRAVEL&&(!j->moving||g->caravans[slot].progress>=1);
}
void caravan_advance(Game *g,float dt){
    for(int i=0;i<MAX_CARAVANS;i++){
        if(!valid(g,i))continue;
        Caravan *c=&g->caravans[i];CaravanJourney *j=&g->journeys[i];
        if(!j->serial)caravan_depart(g,i);
        if(g->towns[c->to].destroyed||g->border_war[c->from][c->to]){
            economy_lost(g,c->from,c->to,c->food,c->tools);
            market_cargo_loss(g,i,false);caravan_cancel(g,i);c->active=false;community_record(g,CIVIC_SHIPMENT,c->from,"A trade route closed; the shipment was lost.");continue;
        }
        const float distance=xzdist(g->hero.body.pos,c->pos);
        j->moving=true;
        if(j->event!=CARAVAN_TRAVEL){
            if(distance>56||g->time-j->started>40){finish(g,i,false);continue;}
            if(j->event==CARAVAN_AMBUSH){
                bool any=false;for(int k=0;k<3;k++)any|=raider(g,j,k)!=NULL;
                if(!any)finish(g,i,true);
            }
            continue;
        }
        if(!j->done&&distance<14&&c->progress>.15f&&c->progress<.86f){start_event(g,i);continue;}
        float total=fmaxf(24,j->length/12);
        Vec3 old=c->pos;c->progress=clampf(c->progress+dt/total,0,1);
        c->pos=travel_point(g,j->route,j->distance,c->progress);float moved=xzdist(old,c->pos);
        if(moved>.0001f)j->yaw=atan2f(c->pos.x-old.x,c->pos.z-old.z);j->wheel+=moved/.49f;
    }
}
int caravan_near(const Game *g,float reach){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return -1;int best=-1;
    for(int i=0;i<MAX_CARAVANS;i++)if(valid(g,i)){
        float d=xzdist(g->hero.body.pos,g->caravans[i].pos);if(d<reach){reach=d;best=i;}
    }
    return best;
}
const char *caravan_hint(const Game *g,int i){
    if(!valid(g,i))return NULL;
    switch(g->journeys[i].event){case CARAVAN_REPAIR:return "Repair wagon (2 fiber or 1 scale)";
    case CARAVAN_AMBUSH:return "Defend caravan";default:return "Trade with caravan";}
}
bool caravan_interact(Game *g,int i){
    if(!valid(g,i))return false;
    CaravanJourney *j=&g->journeys[i];
    if(j->event==CARAVAN_AMBUSH){game_notice(g,"Drive off the raiders first!");return true;}
    if(j->event==CARAVAN_REPAIR){
        if(g->hero.materials[1]>=2)g->hero.materials[1]-=2;
        else if(g->hero.materials[5]>=1)g->hero.materials[5]--;
        else{game_notice(g,"Repair needs 2 briar fiber or 1 iron scale.");return true;}
        finish(g,i,true);return true;
    }
    int t=g->caravans[i].from;
    if(g->towns[t].trust<0||community_source_suspicion(g,t)>=25){game_notice(g,"The traders do not trust you yet.");return true;}
    return false;
}

static void box(Mesh *m,ModelRoot r,Vec3 p,Vec3 h,Color c){mesh_beveled_box(m,model_point(r,p),h,.035f,r.yaw,c);}
static void tube(Mesh *m,ModelRoot r,Vec3 a,Vec3 b,float rad,Color c){mesh_tube(m,model_point(r,a),model_point(r,b),rad,rad,9,c);}
void caravan_model(Mesh *m,const Game *g,int i){
    const Caravan *c=&g->caravans[i];const CaravanJourney *j=&g->journeys[i];
    ModelRoot r={c->pos,j->yaw,1};Color wood=RGB(.48f,.28f,.15f),iron=RGB(.24f,.20f,.23f),gold=RGB(.80f,.59f,.33f);
    static const Color cloth[]={ { .81f,.48f,.57f,1 },{.81f,.65f,.34f,1},{.54f,.69f,.79f,1},{.49f,.70f,.62f,1},{.85f,.72f,.42f,1},{.65f,.48f,.38f,1} };
    box(m,r,V3(0,.76f,-.2f),V3(.74f,.16f,1.25f),wood);
    box(m,r,V3(0,1.02f,-.25f),V3(.69f,.27f,1.05f),gold);
    /* Cloth hoops arch over an open cargo bay. */
    for(int a=0;a<12;a++){
        float u=a*LEAF_PI/12,v=(a+1)*LEAF_PI/12;
        Vec3 p=V3(.80f*cosf(u),1.29f+.68f*sinf(u),0),q=V3(.80f*cosf(v),1.29f+.68f*sinf(v),0);
        Vec3 p0=model_point(r,vadd(p,V3(0,0,-1.4f))),p1=model_point(r,vadd(p,V3(0,0,.83f)));
        Vec3 q0=model_point(r,vadd(q,V3(0,0,-1.4f))),q1=model_point(r,vadd(q,V3(0,0,.83f)));
        Color tint=shade(cloth[c->from],.93f+.07f*(a%2));mesh_flat(m,p0,q0,q1,tint);mesh_flat(m,p0,q1,p1,tint);
        if(a%3==0)tube(m,r,vadd(p,V3(0,0,-1.41f)),vadd(p,V3(0,0,.84f)),.019f,gold);
        for(int e=0;e<2;e++){float z=e?.84f:-1.41f;tube(m,r,vadd(p,V3(0,0,z)),vadd(q,V3(0,0,z)),.032f,wood);}
    }
    for(int axle=0;axle<2;axle++){
        float z=axle?.66f:-.99f;tube(m,r,V3(-.95f,.53f,z),V3(.95f,.53f,z),.075f,iron);
        for(int side=-1;side<=1;side+=2){
            Vec3 hub=V3(side*.92f,.53f,z);
            for(int k=0;k<24;k++){
                float a=k*LEAF_TAU/24+j->wheel,b=(k+1)*LEAF_TAU/24+j->wheel;
                Vec3 p=vadd(hub,V3(0,.49f*cosf(a),.49f*sinf(a))),q=vadd(hub,V3(0,.49f*cosf(b),.49f*sinf(b)));
                tube(m,r,p,q,.055f,wood);
                if(k%4==0)tube(m,r,hub,p,.026f,gold);
            }
            mesh_ellipsoid(m,model_point(r,hub),V3(.12f,.14f,.14f),r.yaw,10,6,iron);
        }
    }
    if(c->food>0)mesh_ellipsoid(m,model_point(r,V3(.31f,1.16f,-1.25f)),V3(.29f,.30f,.23f),r.yaw,12,8,RGB(.83f,.73f,.48f));
    if(c->tools+c->weapons+c->armor>0)box(m,r,V3(-.33f,1.14f,-1.24f),V3(.26f,.25f,.24f),wood);
    /* Color-coded merchandise is visible through the open rear of the wagon. */
    static const Color cargo_colors[MARKET_GOOD_COUNT]={
        {.77f,.67f,.38f,1},{.30f,.42f,.76f,1},{.82f,.67f,.38f,1},
        {.45f,.47f,.51f,1},{.41f,.78f,.83f,1},{.87f,.65f,.24f,1},
        {.52f,.65f,.34f,1},{.83f,.77f,.60f,1},{.52f,.38f,.71f,1},{.50f,.55f,.64f,1}
    };
    int stacks=0;
    for(int k=0;k<MARKET_GOOD_COUNT&&stacks<4;k++)if(g->market_cargo[i][k]){
        Vec3 p=V3((stacks%2?1:-1)*.29f,1.32f+(stacks/2)*.28f,-1.12f);
        box(m,r,p,V3(.24f,.13f,.23f),cargo_colors[k]);
        box(m,r,vadd(p,V3(0,0,-.24f)),V3(.035f,.13f,.014f),wood);
        ++stacks;
    }
    for(int side=-1;side<=1;side+=2)tube(m,r,V3(side*.38f,.69f,.75f),V3(side*.32f,.69f,2.4f),.047f,wood);
    Vec3 animal=ground(g,model_point(r,V3(0,0,2.45f)));
    model_character(m,DEER,(ModelRoot){animal,r.yaw,.72f},j->wheel*.26f,j->event==CARAVAN_TRAVEL?1:0,0,false,false);
    mesh_ellipsoid(m,model_point(r,V3(.60f,1.70f,.86f)),V3(.12f,.20f,.12f),r.yaw,12,8,RGB(1,.78f,.34f));
}
