#include "economy.h"
#include "chronicle.h"
#include "life.h"
#include "city.h"
#include "resources.h"
#include "village_plan.h"
#include "room_plan.h"
#include "community.h"
#include "railway.h"
#include "roads.h"
#include "land_use.h"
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
typedef struct {float x,z,r;} CityObstacle;
typedef struct {float x,z;} CityPoint;
#include "r39_city_obstacles.h"
#define CITY_OBSTACLE_CAP (sizeof source_city_obstacles/sizeof *source_city_obstacles + MAX_BUILDINGS + TOWN_COUNT*3)
float city_reference_structure_radius(const Game *g,const Building *b){
    (void)g;
    if(b->role==FARM)return 4.7f;
    if(b->role==HALL)return .15f+.5f*hypotf(b->width,b->length);
    RoomPlan p=room_plan(b);
    return .5f*hypotf(b->width,b->length)+.1f*(p.source?p.sx:1);
}
float city_reference_lot_radius(const Building *b){
    if(b->role==FARM)return 6;
    if(b->role==HALL)return 11;
    return .5f*hypotf(b->width,b->length)+1.1f;
}
static void city_obstacle_add(CityObstacle *list,unsigned *n,Vec3 center,CityObstacle a){
    float dx=a.x-center.x,dz=a.z-center.z,r=175+a.r;
    if(dx*dx+dz*dz<r*r&&*n<CITY_OBSTACLE_CAP)list[(*n)++]=a;
}
static bool source_clear_lot(Vec3 p,float r,const CityObstacle *ob,unsigned n){
    for(unsigned i=0;i<n;i++){
        float dx=ob[i].x-p.x,dz=ob[i].z-p.z,d=r+ob[i].r+1.8f;
        if(dx*dx+dz*dz<=d*d)return false;
    }
    return true;
}
bool city_reference_site_flat(const Game *g,Vec3 p,float radius){return flat(g,p,radius);}
bool city_reference_site_clear(const Game *g,Vec3 p,float radius){
    for(unsigned i=0;i<sizeof source_city_obstacles/sizeof *source_city_obstacles;i++){
        const CityObstacle *o=&source_city_obstacles[i];float dx=o->x-p.x,dz=o->z-p.z,r=radius+o->r+1.8f;
        if(dx*dx+dz*dz<=r*r)return false;
    }
    for(int i=0;i<g->building_count;i++){
        const Building *b=g->buildings+i;if(!g->city_lots[i].assigned||!b->built)continue;
        if(xzdist(p,b->pos)<=radius+city_reference_structure_radius(g,b)+1.8f)return false;
    }
    for(int town=0;town<TOWN_COUNT;town++){
        const HistoryMonument *m=g->chronicle.monuments+town;
        if(m->placed&&xzdist(p,m->pos)<=radius+.70f+1.8f)return false;
    }
    for(int i=0;i<g->object_count;i++)if(g->objects[i].kind==OBJECT_INVENTION&&g->objects[i].active&&
        xzdist(p,g->objects[i].body.pos)<=radius+.90f+1.8f)return false;
    return true;
}
static bool source_clear_link(const Game *g,Vec3 a,Vec3 b,const CityObstacle *ob,unsigned n){
    float dx=b.x-a.x,dz=b.z-a.z,den=fmaxf(.0001f,dx*dx+dz*dz);
    for(unsigned i=0;i<n;i++){
        float t=clampf(((ob[i].x-a.x)*dx+(ob[i].z-a.z)*dz)/den,0,1);
        float x=ob[i].x-(a.x+t*dx),z=ob[i].z-(a.z+t*dz),r=ob[i].r+.5f;
        if(x*x+z*z<=r*r)return false;
    }
    for(int i=0;i<=8;i++){float f=i/8.f;
        if(terrain_visual_height(g->terrain,lerpf(a.x,b.x,f),lerpf(a.z,b.z,f))<=WATER_LEVEL+.25f)return false;}
    return true;
}
static float source_city_distance(Vec3 a,Vec3 b){float x=a.x-b.x,z=a.z-b.z;return sqrtf(x*x+z*z);}
bool city_reference_search(const Game *g,int town,int district,uint32_t seed,Building *out,Vec3 *out_anchor){
    if(town<0||town>=TOWN_COUNT||district<1||district>CITY_CIVIC||!out||!out_anchor)return false;
    BuildingKind role=role_of(town,district);
    bool cottage=role==HOME&&(seed%2)==0;
    Vec3 dims=village_blueprint(role,cottage,seed);
    if(role==HALL){Vec3 raw=village_blueprint(HALL,false,80u+(unsigned)town%4u);dims=V3(raw.x*1.22f,raw.y*1.12f,raw.z*1.12f);}
    Building base={.width=dims.x,.length=dims.z,.height=dims.y,.role=role,.town=town,.seed=seed,
        .source_room=role!=FARM?0xA7:0,.source_cottage=cottage,
        .hp=role==HALL?40:role==FARM?18:28,.max_hp=role==HALL?40:role==FARM?18:28};
    float radius=city_reference_lot_radius(&base);Vec3 center=town_defs[town].pos;
    CityObstacle obstacles[CITY_OBSTACLE_CAP];unsigned no=0;
    for(unsigned i=0;i<sizeof source_city_obstacles/sizeof *source_city_obstacles;i++)
        city_obstacle_add(obstacles,&no,center,source_city_obstacles[i]);
    int ordered[MAX_BUILDINGS],count=0;
    for(int i=0;i<g->building_count;i++)if(g->city_lots[i].assigned&&g->buildings[i].built){
        const Building *b=&g->buildings[i];
        city_obstacle_add(obstacles,&no,center,(CityObstacle){b->pos.x,b->pos.z,city_reference_structure_radius(g,b)});
        if(b->town==town&&b->hp>0){int j=count++;while(j&&g->buildings[ordered[j-1]].seed>b->seed){ordered[j]=ordered[j-1];j--;}ordered[j]=i;}
    }
    for(int t=0;t<TOWN_COUNT;t++){
        const HistoryMonument *m=&g->chronicle.monuments[t];
        if(m->placed)city_obstacle_add(obstacles,&no,center,(CityObstacle){m->pos.x,m->pos.z,.70f});
        for(int k=0;k<2;k++){unsigned id=g->polity.research[t].tech[k].prototype;
            if(id&&id<=g->object_count){const WorldObject *o=&g->objects[id-1];
                if(o->active)city_obstacle_add(obstacles,&no,center,(CityObstacle){o->body.pos.x,o->body.pos.z,.90f});}}
    }
    Vec3 anchors[16+MAX_BUILDINGS];int na=0;
    for(int i=0;i<16;i++)anchors[na++]=V3(source_city_anchors[town][i].x,0,source_city_anchors[town][i].z);
    for(int i=0;i<count;i++)anchors[na++]=g->city_lots[ordered[i]].anchor;
    int kept=0;for(int i=0;i<na;i++){bool duplicate=false;for(int j=i+1;j<na;j++)if(source_city_distance(anchors[i],anchors[j])<.5f){duplicate=true;break;}
        if(!duplicate)anchors[kept++]=anchors[i];}
    float best=1e9f;const float distances[]={16,21,28,35},turns[]={0,-.42f,.42f,-.85f,.85f,-1.25f,1.25f};
    for(int i=0;i<kept;i++){
        Vec3 a=anchors[i];float angle=atan2f(a.x-center.x,a.z-center.z);
        for(int j=0;j<4;j++)for(int k=0;k<7;k++){
            float yaw=angle+turns[k],s=sinf(yaw),c=cosf(yaw);
            Vec3 p=vadd(a,V3(distances[j]*s,0,distances[j]*c));
            float d=source_city_distance(center,p);if(d>=165)continue;
            float cluster=d;bool found=false;
            for(int l=0;l<count;l++)if(g->city_lots[ordered[l]].district==district){
                float q=source_city_distance(p,g->buildings[ordered[l]].pos);cluster=found?fminf(cluster,q):q;found=true;}
            float score=.5f*d+.6f*distances[j]+.3f*cluster-(district==CITY_INDUSTRY?.12f*d:district==CITY_AGRICULTURE?.15f*d:0);
            if(score>=best||!source_clear_lot(p,radius,obstacles,no)||!flat(g,p,radius))continue;
            Vec3 front=vadd(p,V3(-radius*s,0,-radius*c));if(!source_clear_link(g,a,front,obstacles,no))continue;
            best=score;*out=base;out->pos=p;out->pos.y=terrain_height(g->terrain,p.x,p.z);out->yaw=yaw+LEAF_PI;*out_anchor=a;
        }
    }
    return best<1e9f;
}
static bool choose_lot(Game *g,int town,int d,int slot,Building *out,Vec3 *out_anchor){
    uint32_t seed=10000+g->city_serial+1;BuildingKind role=role_of(town,d);
    if(g->terrain->reference_grid)return city_reference_search(g,town,d,seed,out,out_anchor);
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
typedef struct {int slot;uint32_t id,order;bool work;} CityCrew;
static void crew_option(CityCrew *best,int slot,uint32_t id,uint32_t order,bool work){
    if(!best->id||(work&&!best->work)||(work==best->work&&order<best->order))*best=(CityCrew){slot,id,order,work};
}
static CityCrew reference_worker(const Game *g,int town){
    CityCrew best={.slot=-1,.order=UINT32_MAX};
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
        if(!l||c->town!=town||l->stage==LIFE_CHILD||l->hunger>8||civic_road_builder_is(g,town,l->id))continue;
        crew_option(&best,i,l->id,resident_reference_identity(g,c,l),resident_reference_activity(g,c,l)==1);
    }
    for(int i=0;i<g->cold_count;i++){
        const ColdCitizen *p=g->cold_people+i;const ResidentLife *l=&p->life;
        if(!l->live||p->journey||p->town!=town||l->stage==LIFE_CHILD||l->hunger>8||civic_road_builder_is(g,town,l->id))continue;
        Creature c={.citizen=true,.seed=l->seed,.name_key=p->name_key,.town=p->town,.role=p->role,.temperament=p->temperament,.species=(Species)p->species,.job=p->job};
        crew_option(&best,-1,l->id,resident_reference_identity(g,&c,l),resident_reference_activity(g,&c,l)==1);
    }
    return best;
}
static int worker(const Game *g,int town){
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
        bool source=g->terrain->reference_grid;CityCrew crew={0};
        if(source)crew=reference_worker(g,t);else {int a=worker(g,t);if(a>=0)crew=(CityCrew){a,(uint32_t)a+1,0,resident_schedule_kind(g,&g->creatures[a])==1};}
        if(!crew.id)continue;
        if(p->active){
            p->builder=(uint16_t)(crew.slot+1);if(source)g->source_city_builder_id[t]=crew.id;
            if(!crew.work)continue;
            if(++p->work<p->required)continue;
            int slot=p->slot-1;
            if(slot<0||slot>=g->building_count||g->buildings[slot].built){p->active=false;g->source_city_builder_id[t]=0;continue;}
            g->buildings[slot]=p->building;g->buildings[slot].built=true;
            g->source_building_ids[slot]=source_entity_create(g);
            g->city_lots[slot]=(CityLot){p->anchor,p->district,true};g->room_doors[slot]=(RoomDoorState){0};
            char msg[96];snprintf(msg,sizeof msg,"%s opened a new %s district building.",town_defs[t].name,city_district_name(p->district));
            community_record(g,CIVIC_REPAIR,t,msg);p->active=false;g->source_city_builder_id[t]=0;changed=true;
        }else{
            int d=city_demand_kind(g,t);if(!d||!project_cost(g,t,role_of(t,d),false))continue;
            int slot=-1;
            if(source){if(g->building_count<MAX_BUILDINGS)slot=g->building_count;}
            else for(int i=g->building_count-1;i>=0;i--)if(g->buildings[i].town==t&&i%24>=12&&g->buildings[i].role!=FARM&&!g->buildings[i].built){slot=i;break;}
            if(slot<0)continue;
            Building proposal;Vec3 anchor;
            if(!choose_lot(g,t,d,slot,&proposal,&anchor)||!project_cost(g,t,(BuildingKind)proposal.role,true))continue;
            if(source){
                /* A source city never overwrites an authored founding plot.
                   Reserve a new physical slot only after the lot and cost succeed. */
                g->building_count++;g->buildings[slot]=proposal;g->buildings[slot].built=false;
                g->source_city_builder_id[t]=crew.id;changed=true;
            }
            g->city_serial++;*p=(CityProject){.building=proposal,.anchor=anchor,.slot=slot+1,.builder=(uint16_t)(crew.slot+1),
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
    if(!p->active)return false;
    if(g->terrain->reference_grid&&g->source_city_builder_id[c->town]){
        const ResidentLife *l=life_record(g,c);if(!l||l->id!=g->source_city_builder_id[c->town])return false;
    }else if(p->builder!=(uint16_t)(c-g->creatures+1))return false;
    *goal=g->terrain->reference_grid?p->building.pos:room_world(&p->building,V3(0,0,room_front(room_plan(&p->building),false)+1.15f));
    goal->y=terrain_height(g->terrain,goal->x,goal->z);return true;
}
bool city_cold_worker_goal(const Game *g,const ColdCitizen *c,Vec3 *goal){
    if(!c||!c->life.live||c->journey||c->town>=TOWN_COUNT||!g->terrain->reference_grid)return false;
    const CityProject *p=&g->city_projects[c->town];
    if(!p->active||g->source_city_builder_id[c->town]!=c->life.id)return false;
    *goal=p->building.pos;goal->y=terrain_height(g->terrain,goal->x,goal->z);return true;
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
