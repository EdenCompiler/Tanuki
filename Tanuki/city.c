#include "economy.h"
#include "chronicle.h"
#include "life.h"
#include "city.h"
#include "resources.h"
#include "village_plan.h"
#include "room_plan.h"
#include "community.h"
#include "railway.h"
#include <stdio.h>
#include <string.h>
const char *city_tier(int population){return population>=72?"City":population>=36?"Town":population>=14?"Village":"Hamlet";}
const char *city_district_name(int district){
    static const char *names[]={"Founding","Residential","Market","Industry","Supply","Agriculture","Civic"};
    return district>=0&&district<7?names[district]:"Unknown";
}
int city_district_count(const Game *g,int town,int district){
    int count=0;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];const CityLot *lot=&g->city_lots[i];
        count+=b->town==town&&b->built&&b->hp>0&&lot->assigned&&(!district||lot->district==district);
    }
    return count;
}
static int homes(const Game *g,int town){
    int count=0;for(int i=0;i<g->building_count;i++)count+=g->buildings[i].town==town&&g->buildings[i].role==HOME&&g->buildings[i].built&&g->buildings[i].hp>0;
    return count;
}
int city_demand_kind(const Game *g,int town){
    static const int thresholds[]={0,14,18,22,26,30,36};int pop=g->towns[town].population;
    if(pop>=14&&pop>=4*homes(g,town)-4)return CITY_RESIDENTIAL;
    for(int k=1;k<=CITY_CIVIC;k++){
        int target=k==CITY_RESIDENTIAL?pop/14:pop>=thresholds[k]?1+(pop-thresholds[k])/28:0;
        if(pop>=thresholds[k]&&city_district_count(g,town,k)<target)return k;
    }
    return CITY_NONE;
}
static BuildingKind role_of(int town,int d){
    switch(d){case CITY_MARKET:return SHOP;case CITY_INDUSTRY:return WORKSHOP;case CITY_STORAGE:return STOREHOUSE;
        case CITY_AGRICULTURE:return town==0||town==3||town==4?FARM:STOREHOUSE;case CITY_CIVIC:return HALL;default:return HOME;}
}
static float radius(const Building *b){return .5f*hypotf(b->width,b->length)+.6f;}
static bool is_reserved(const Building *b,int i){return (b->built&&b->hp>0)||i%24<12||b->role==FARM;}
static bool flat(const Game *g,Vec3 p,float r){
    bool ref=g->terrain->reference_grid;
    float h=ref?terrain_visual_height(g->terrain,p.x,p.z):terrain_height(g->terrain,p.x,p.z);
    if(h<=WATER_LEVEL+.6f)return false;
    for(int k=0;k<8;k++){float a=k*LEAF_TAU/8;
        float x=p.x+r*sinf(a),z=p.z+r*cosf(a);
        float y=ref?terrain_visual_height(g->terrain,x,z):terrain_height(g->terrain,x,z);
        if(ref?(y<=WATER_LEVEL+.5f||fabsf(y-h)>=.65f):(y<WATER_LEVEL+.5f||fabsf(y-h)>.65f))return false;}
    return true;
}
static bool clear_lot(const Game *g,Vec3 p,float r,int skip){
    if(chronicle_occupied(g,p,r+1)||resources_clearance(g,p.x,p.z,r+1))return false;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];if(i==skip||!is_reserved(b,i))continue;
        if(xzdist(p,b->pos)<r+radius(b)+1.8f)return false;
    }
    for(int t=0;t<TOWN_COUNT;t++)if(g->city_projects[t].active&&xzdist(p,g->city_projects[t].building.pos)<r+radius(&g->city_projects[t].building)+1.8f)return false;
    for(int t=0;t<TOWN_COUNT;t++)for(int i=0;i<g->civic_roads[t].count;i++){
        const CivicRoad *q=&g->civic_roads[t].built[i];
        if(village_segment_distance(p,V3(q->ax,0,q->az),V3(q->bx,0,q->bz))<r+q->half+.7f)return false;
    }
    for(int i=0;i<3;i++)if(xzdist(p,rail_stations[i].pos)<r+9)return false;
    for(int i=0;i<3;i++)if(xzdist(p,ruin_defs[i].pos)<r+15)return false;
    return true;
}
static bool link_clear(const Game *g,Vec3 a,Vec3 b,int skip){
    for(int i=0;i<g->building_count;i++){
        const Building *q=&g->buildings[i];
        if(i!=skip&&is_reserved(q,i)&&village_segment_distance(q->pos,a,b)<radius(q)+.5f)return false;
    }
    for(int i=0;i<9;i++){Vec3 p=vlerp(a,b,i/8.f);
        if(g->terrain->reference_grid?terrain_visual_height(g->terrain,p.x,p.z)<=WATER_LEVEL+.25f:
           terrain_height(g->terrain,p.x,p.z)<WATER_LEVEL+.25f)return false;}
    return true;
}
static bool rail_clear(const Railway *rail,Vec3 p,float r){
    if(p.x<-560-r||p.x>350+r||p.z<145-r||p.z>420+r)return true;
    for(int k=0;k<2;k++){const ArcPath *path=&rail->routes[k].rail;
        for(int j=1;j<path->count;j++)if(village_segment_distance(p,path->points[j-1],path->points[j])<r+1.5f)return false;}
    return true;
}
static bool choose_lot(Game *g,int town,int d,int slot,Building *out,Vec3 *out_anchor){
    uint32_t seed=10000+g->city_serial+1;BuildingKind role=role_of(town,d);
    Vec3 dims=village_blueprint(role,!g->terrain->reference_grid&&(seed%2)==0,seed);
    if(g->terrain->reference_grid&&role==HALL){Vec3 raw=village_blueprint(HALL,false,80u+(unsigned)town%4u);dims=V3(raw.x*1.22f,raw.y*1.12f,raw.z*1.12f);}
    Building base={.width=dims.x,.length=dims.z,.height=dims.y,.role=role,.town=town,.seed=seed,.source_room=g->terrain->reference_grid&&role!=FARM&&role!=SHRINE?0xA7:0,
        .hp=role==HALL?40:role==FARM?18:28,.max_hp=role==HALL?40:role==FARM?18:28};
    float r=radius(&base),best=1e9f;Vec3 center=town_defs[town].pos;
    enum { ANCHORS=64 };Vec3 anchors[ANCHORS];int count=0;
    for(int k=0;k<VILLAGE_STREET_COUNT;k++)if(k!=1){VillageStreet s=village_street(town,k);anchors[count++]=s.a;anchors[count++]=s.b;}
    for(int i=0;i<g->building_count&&count<ANCHORS;i++)if(g->city_lots[i].assigned&&g->buildings[i].built&&g->buildings[i].town==town)
        anchors[count++]=g->city_lots[i].anchor;
    const CivicRoadPlan *roads=&g->civic_roads[town];
    if(!g->terrain->reference_grid)for(int i=0;i<roads->count&&count+1<ANCHORS;i++){const CivicRoad *q=&roads->built[i];anchors[count++]=V3(q->ax,0,q->az);anchors[count++]=V3(q->bx,0,q->bz);}
    if(g->terrain->reference_grid){
        /* Source remove-duplicates retains the final matching anchor. */
        int out_count=0;
        for(int i=0;i<count;i++){bool later=false;for(int j=i+1;j<count;j++)if(xzdist(anchors[i],anchors[j])<.5f){later=true;break;}
            if(!later)anchors[out_count++]=anchors[i];}
        count=out_count;
    }
    Railway rail={0};railway_generate(&rail,g->terrain);
    const float offsets[]={16,21,28,35},turns[]={0,-.42f,.42f,-.85f,.85f,-1.25f,1.25f};
    for(int i=0;i<count;i++)for(int j=0;j<4;j++)for(int k=0;k<7;k++){
        Vec3 a=anchors[i];float yaw=atan2f(a.x-center.x,a.z-center.z)+turns[k];
        Vec3 p=vadd(a,V3(offsets[j]*sinf(yaw),0,offsets[j]*cosf(yaw)));
        float distance=xzdist(p,center),cluster=distance;
        if(distance>165)continue;
        bool have_cluster=false;
        for(int b=0;b<g->building_count;b++)if(g->city_lots[b].assigned&&g->city_lots[b].district==d&&g->buildings[b].town==town&&g->buildings[b].built&&g->buildings[b].hp>0){
            float near=xzdist(p,g->buildings[b].pos);
            cluster=g->terrain->reference_grid&&!have_cluster?near:fminf(cluster,near);have_cluster=true;
        }
        float bias=d==CITY_INDUSTRY?.12f:d==CITY_AGRICULTURE?(g->terrain->reference_grid?.15f:.12f):0.f;
        float score=.5f*distance+.6f*offsets[j]+.3f*cluster-bias*distance;
        if(score>=best||!clear_lot(g,p,r,slot)||!flat(g,p,r)||!rail_clear(&rail,p,r))continue;
        Building proposal=base;proposal.pos=p;proposal.pos.y=terrain_height(g->terrain,p.x,p.z);proposal.yaw=yaw+LEAF_PI;
        Vec3 door=g->terrain->reference_grid?vadd(p,V3(-r*sinf(yaw),0,-r*cosf(yaw))):
            room_world(&proposal,V3(0,0,room_front(room_plan(&proposal),false)+.75f));
        if(!link_clear(g,a,door,slot))continue;
        best=score;*out=proposal;*out_anchor=a;
    }
    return best<1e9f;
}
static bool project_cost(Game *g,int town,BuildingKind role,bool pay){
    int wood=7,stone=5,tools=1;
    if(role==HALL){wood=12;stone=11;tools=3;}
    else if(role==FARM){wood=5;stone=3;tools=2;}
    else if(role!=HOME){wood=9;stone=7;tools=2;}
    TownResearch *r=&g->polity.research[town];Town *v=&g->towns[town];
    if(r->wood<wood+5||r->stone<stone+3||v->tools<tools+1)return false;
    if(pay){r->wood-=wood;r->stone-=stone;v->tools-=tools;}
    return true;
}
static int worker(const Game *g,int town){
    if(g->terrain->reference_grid){
        int best=-1;bool best_shift=false;uint32_t id=UINT32_MAX;
        for(int i=0;i<g->creature_count;i++){
            const Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
            if(!l||c->town!=town||l->stage==LIFE_CHILD||l->hunger>8||
               (g->civic_roads[town].active&&g->civic_roads[town].builder==i+1))continue;
            bool shift=resident_schedule_kind(g,c)==1;
            if(best<0||(shift&&!best_shift)||(shift==best_shift&&l->id<id)){best=i;best_shift=shift;id=l->id;}
        }
        return best;
    }
    int fallback=-1;
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];
        if(!c->alive||!c->citizen||c->soldier||c->hostile||c->town!=town||c->hunger>=9||!life_can_work(g,c)||
           (g->civic_roads[town].active&&g->civic_roads[town].builder==i+1))continue;
        if(fallback<0)fallback=i;
        if(resident_schedule_kind(g,c)==1)return i;
    }
    return fallback;
}
void city_growth_tick(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    bool changed=false;
    for(int t=0;t<TOWN_COUNT;t++){
        Town *v=&g->towns[t];CityProject *p=&g->city_projects[t];
        if(v->destroyed||v->hunger||v->food<3+2*economy_demand(v->population))continue;
        int crew=worker(g,t);if(crew<0)continue;
        if(p->active){
            p->builder=crew+1;if(resident_schedule_kind(g,&g->creatures[crew])!=1)continue;
            if(++p->work<p->required)continue;
            int slot=p->slot-1;
            if(slot<0||slot>=g->building_count||g->buildings[slot].built){p->active=false;continue;}
            g->buildings[slot]=p->building;g->buildings[slot].built=true;
            g->city_lots[slot]=(CityLot){p->anchor,p->district,true};g->room_doors[slot]=(RoomDoorState){0};
            char msg[96];snprintf(msg,sizeof msg,"%s opened a new %s district building.",town_defs[t].name,city_district_name(p->district));
            community_record(g,CIVIC_REPAIR,t,msg);p->active=false;changed=true;
        }else{
            int d=city_demand_kind(g,t);if(!d||!project_cost(g,t,role_of(t,d),false))continue;
            int slot=-1;for(int i=g->building_count-1;i>=0;i--)if(g->buildings[i].town==t&&i%24>=12&&g->buildings[i].role!=FARM&&!g->buildings[i].built){slot=i;break;}
            if(slot<0)continue;
            Building proposal;Vec3 anchor;
            if(!choose_lot(g,t,d,slot,&proposal,&anchor)||!project_cost(g,t,(BuildingKind)proposal.role,true))continue;
            g->city_serial++;*p=(CityProject){.building=proposal,.anchor=anchor,.slot=slot+1,.builder=crew+1,
                .district=d,.required=proposal.role==HALL?4:2,.active=true};
        }
    }
    if(changed)game_reindex_buildings(g);
}
static bool home_valid(const Game *g,int town,int index){
    return index>=0&&index<g->building_count&&g->buildings[index].town==town&&g->buildings[index].built&&g->buildings[index].hp>0&&g->buildings[index].role==HOME;
}
void city_households(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    if(g->terrain->reference_grid){life_reference_households(g);return;}
    uint8_t occupancy[MAX_BUILDINGS]={0};
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];Household *h=&g->households[i];int b=h->home-1;
        if(!c->alive||!c->citizen||c->soldier||c->town<0){*h=(Household){0};continue;}
        if(h->seed!=c->seed||!home_valid(g,c->town,b)||occupancy[b]>=4)*h=(Household){.seed=c->seed};
        else occupancy[b]++;
    }
    for(int i=0;i<g->cold_count;i++){ColdCitizen *p=&g->cold_people[i];int b=p->home-1;
        if(!p->life.live||p->journey||!home_valid(g,p->town,b)||occupancy[b]>=4)p->home=0;
        else occupancy[b]++;}
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];Household *h=&g->households[i];
        if(!c->alive||!c->citizen||c->soldier||c->town<0||h->home)continue;
        for(int j=0;j<g->building_count;j++)if(home_valid(g,c->town,j)&&occupancy[j]<4){
            h->seed=c->seed;h->home=j+1;occupancy[j]++;break;}
    }
    for(int i=0;i<g->cold_count;i++){ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey||p->home)continue;
        for(int j=0;j<g->building_count;j++)if(home_valid(g,p->town,j)&&occupancy[j]<4){p->home=j+1;occupancy[j]++;break;}}
}
bool city_home_goal(const Game *g,const Creature *c,Vec3 *goal){
    int i=(int)(c-g->creatures);if(i<0||i>=g->creature_count)return false;
    const Household *h=&g->households[i];int b=h->home-1;
    if(h->seed!=c->seed||!home_valid(g,c->town,b))return false;
    const Building *home=&g->buildings[b];RoomPlan p=room_plan(home);
    *goal=room_world(home,V3((c->role%4-1.5f)*.55f,0,room_front(p,false)+1.25f));
    goal->y=terrain_height(g->terrain,goal->x,goal->z);return true;
}
bool city_worker_goal(const Game *g,const Creature *c,Vec3 *goal){
    if(c->town<0||c->town>=TOWN_COUNT)return false;const CityProject *p=&g->city_projects[c->town];
    if(!p->active||p->builder!=(uint16_t)(c-g->creatures+1))return false;
    *goal=room_world(&p->building,V3(0,0,room_front(room_plan(&p->building),false)+1.15f));
    goal->y=terrain_height(g->terrain,goal->x,goal->z);return true;
}
bool city_road_anchor(const Game *g,int building,Vec3 *anchor){
    if(building<0||building>=g->building_count||!g->city_lots[building].assigned)return false;
    *anchor=g->city_lots[building].anchor;return true;
}
void city_construction_model(Mesh *m,const Game *g,Vec3 focus,float range){
    for(int i=0;i<TOWN_COUNT;i++){
        const CityProject *p=&g->city_projects[i];const Building *b=&p->building;
        if(!p->active||xzdist(b->pos,focus)>range)continue;
        float progress=p->work/(float)p->required,r=fminf(4.4f,.65f*radius(b)),height=1.2f+2*progress;
        for(int x=-1;x<=1;x+=2)for(int z=-1;z<=1;z+=2){
            Vec3 q=room_world(b,V3(r*x,height/2,r*z));mesh_box(m,q,V3(.12f,height/2,.12f),b->yaw,RGB(.43f,.25f,.14f));}
        for(int j=0;j<6;j++)mesh_beveled_box(m,room_world(b,V3(-r+j*2*r/5,.2f,-r)),V3(.38f,.20f,.4f),.04f,b->yaw,RGB(.60f,.57f,.52f));
        for(int j=0;j<4;j++)mesh_box(m,room_world(b,V3(-r+.35f,.12f+j*.16f,1+j*.1f)),V3(1,.07f,.24f),b->yaw,RGB(.43f,.25f,.14f));
        if(progress>0)mesh_box(m,room_world(b,V3(0,1.2f,-r)),V3(r,.10f,.09f),b->yaw,RGB(.43f,.25f,.14f));
    }
}
