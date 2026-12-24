#include "../Tanuki/projectile_trace.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/kinetics.h"
#include "../Tanuki/chronicle.h"
#include "../Tanuki/community.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/village_plan.h"
#include "../Tanuki/room_plan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{int kind,creative;float amount;int before,after,trust,food,tools,closed,alarm,army,weapons,casualties,events,landmark;} CivicCase;
typedef struct{float x,z,qx,qz;int army,dead,planned,result;float u;} TargetCase;
#include "fixtures/r39_civic_damage.h"
#define COUNT(a) (sizeof(a)/sizeof*(a))
static void reset(Game *g){
    memset(g->source_plot_damage,0,sizeof g->source_plot_damage);memset(g->source_well_damage,0,sizeof g->source_well_damage);
    memset(g->source_soldier_damage,0,sizeof g->source_soldier_damage);memset(g->civic_plot_mask,0,sizeof g->civic_plot_mask);
    memset(&g->chronicle,0,sizeof g->chronicle);memset(g->fields,0,sizeof g->fields);
    memset(g->city_lots,0,sizeof g->city_lots);g->creature_count=g->object_count=g->building_count=0;
    g->towns[0]=(Town){.population=12,.food=19,.tools=7,.army=4,.weapons=8};g->time=0;g->civic_status[0]=CIVIC_STABLE;
    g->mode=STORY;
}
static int setup(Game *g,int k,ShotKind *kind){
    if(k<4){
        *kind=SHOT_BUILDING;g->building_count=1;Building *b=g->buildings;
        *b=(Building){.pos=V3(0,terrain_height(g->terrain,0,0),0),.town=0,.role=k==0?HOME:k==1?FARM:HALL,.source_room=0xA7,.built=true,.seed=1000};
        b->max_hp=b->hp=k==0?28:k==1?18:40;Vec3 raw=room_blueprint(b);b->width=raw.x;b->length=raw.z;b->height=raw.y;
        if(k==3)g->city_lots[0].assigned=true;return 0;
    }
    if(k>=4&&k<=8){
        *kind=SHOT_CIVIC_PLOT;
        static int roles[]={CIVIC_PLOT_STALL,CIVIC_PLOT_GARDEN,CIVIC_PLOT_GATE,CIVIC_PLOT_LANTERN,CIVIC_PLOT_BENCH};
        size_t n;const SourceCivicPlot *p=civic_source_plots(&n);for(size_t i=0;i<n;i++)if(p[i].bit<32&&p[i].role==roles[k-4]&&(p[i].town==0||k==8)){
            int t=p[i].town;if(t!=0)g->towns[t]=g->towns[0];g->civic_plot_mask[t]|=1u<<p[i].bit;return (int)i;}
        abort();
    }
    if(k==9){*kind=SHOT_WELL;return 0;}
    if(k==10){*kind=SHOT_MONUMENT;g->chronicle.monuments[0]=(HistoryMonument){.pos=V3(0,1,0),.hp=20,.placed=true};return 0;}
    if(k==11){*kind=SHOT_OBJECT;g->object_count=1;g->objects[0]=(WorldObject){.active=true,.kind=OBJECT_INVENTION,.role=224,.integrity=24,.body={.pos=V3(0,1,0)}};return 0;}
    *kind=SHOT_SOLDIER;g->creature_count=1;g->creatures[0]=(Creature){.alive=true,.soldier=true,.citizen=true,.town=0,.role=0,.hp=32,.max_hp=32,.body={.pos=V3(0,1,0),.radius=.48f}};
    g->towns[0].armor=k==13?4:0;return 0;
}
static int health(Game *g,ShotKind k,int idx,int max){
    switch(k){
    case SHOT_BUILDING:return (int)roundf(g->buildings[idx].hp*max/g->buildings[idx].max_hp);
    case SHOT_CIVIC_PLOT:{size_t n;const SourceCivicPlot *p=civic_source_plots(&n)+idx;return (int)civic_source_plot_health(p)-g->source_plot_damage[p->town][p->bit];}
    case SHOT_WELL:return 10-g->source_well_damage[idx];
    case SHOT_MONUMENT:return (int)roundf(g->chronicle.monuments[idx].hp*15/20);
    case SHOT_OBJECT:return (int)roundf(g->objects[idx].integrity*14/24);
    case SHOT_SOLDIER:return 8-g->source_soldier_damage[0][0];
    default:return -1;}
}
int main(){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    int bad=0;for(size_t j=0;j<COUNT(cases);j++){
        CivicCase q=cases[j];reset(g);g->mode=q.creative?SANDBOX:STORY;ShotKind kind;int idx=setup(g,q.kind,&kind),town=0;
        if(kind==SHOT_CIVIC_PLOT){size_t n;town=civic_source_plots(&n)[idx].town;}
        Town *v=g->towns+town;assert(health(g,kind,idx,q.before)==q.before);
        assert(source_civic_damage(g,kind,idx,q.amount));
        int hp=health(g,kind,idx,q.before);int events=g->chronicle.landmark_count+g->chronicle.recent_count;
        bool ok=hp==q.after&&v->trust==q.trust&&v->food==q.food&&v->tools==q.tools&&v->destroyed==q.closed&&
            (int)v->alarm_until==q.alarm&&v->army==q.army&&v->weapons==q.weapons&&v->casualties==q.casualties&&events==q.events&&g->chronicle.landmark_count==q.landmark;
        if(!ok){if(bad<8)fprintf(stderr,"case %zu kind %d hp %d/%d rep %d/%d close %d/%d archive %d/%d army %d/%d\n",j,q.kind,hp,q.after,v->trust,q.trust,v->destroyed,q.closed,events,q.events,v->army,q.army);bad++;}
        if(hp==0){assert(!source_civic_damage(g,kind,idx,100));assert(v->trust==q.trust);}
    }
    assert(!bad);
    for(size_t i=0;i<COUNT(targets);i++){
        const TargetCase *q=targets+i;reset(g);ShotKind k;setup(g,12,&k);g->towns[0].army=q->army;g->source_soldier_damage[0][0]=q->dead?8:0;
        g->creature_count=2;g->creatures[1]=g->creatures[0];g->creatures[1].role=1;
        g->creatures[0].body.pos=V3(1.3f,0,2);g->creatures[1].body.pos=V3(3,0,2.3f);
        setup(g,1,&k);g->buildings[0].pos=V3(0,0,7);g->buildings[0].built=!q->planned;
        ShotHit h=source_civic_trace(g,V3(q->x,0,q->z),V3(q->qx,0,q->qz));
        int result=h.kind==SHOT_NONE?-1:h.kind==SHOT_BUILDING?2:h.index;
        if(result!=q->result||fabsf(h.t-q->u)>.00005f){fprintf(stderr,"target %zu: %d/%d, %.6f/%.6f\n",i,result,q->result,h.t,q->u);abort();}
    }
    reset(g);ShotKind kind;setup(g,12,&kind);Creature *c=g->creatures;Vec3 at=V3(0,terrain_height(t,0,0),0);c->body.pos=vadd(at,V3(0,0,2));
    Projectile s={.pos=at,.element=FIRE,.power=4,.active=true};Vec3 end=vadd(at,V3(0,0,6));
    ShotHit hit=source_shot_trace(g,&s,end);assert(hit.kind==SHOT_SOLDIER&&hit.index==0);assert(fabsf(hit.t-(2-.65f)/6)<1e-5f);
    assert(source_civic_damage(g,hit.kind,hit.index,5));assert(c->hp==12&&source_soldier_active(g,c));
    g->towns[0].army=0;assert(source_civic_trace(g,at,end).kind==SHOT_NONE);
    g->towns[0].army=4;assert(source_civic_damage(g,SHOT_SOLDIER,0,20));assert(g->towns[0].casualties==1&&!c->alive);
    assert(source_civic_trace(g,at,end).kind==SHOT_NONE);
    // Hall closure controls food, tools and refugee evacuation on the next civic turn.
    reset(g);setup(g,2,&kind);g->buildings[0].pos=at;
    assert(source_civic_damage(g,kind,0,22));assert(g->towns[0].destroyed&&g->towns[0].food==0&&g->towns[0].tools==0);
    const int pop=g->towns[0].population;game_civic_reference_turn(g);assert(g->towns[0].population==pop-4);
    // Actual source plot collider and ruin record survive save/load.
    reset(g);int idx=setup(g,6,&kind);size_t n;const SourceCivicPlot *p=civic_source_plots(&n)+idx;
    Vec3 gate=V3(p->x+4*cosf(p->yaw),terrain_height(t,p->x,p->z),p->z-4*sinf(p->yaw));
    assert(source_world_entry(g,gate,gate,.1f)>=0);assert(source_civic_damage(g,kind,idx,12));assert(civic_source_plot_built(g,p)&&!civic_source_plot_intact(g,p));
    assert(source_world_entry(g,gate,gate,.1f)<0);
    assert(game_save(g,"build/r149-civic.dat")&&game_load(g,t,"build/r149-civic.dat"));assert(civic_source_plot_built(g,p)&&!civic_source_plot_intact(g,p));remove("build/r149-civic.dat");
    printf("%zu actual Lisp civic/military damage and %zu source target comparisons passed; neutral soldier projectile, inactive/dead roster, hall closure and evacuation, saved gate ruins verified.\n",COUNT(cases),COUNT(targets));
    free(g);free(t);reference_terrain_close();return 0;
}
