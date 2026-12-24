#include "economy.h"
#include "chronicle.h"
#include "life.h"
#include "community.h"
#include "city.h"
#include "roads.h"
#include "village_plan.h"
#include "room_plan.h"
#include "../Leaf/surface.h"
#include "../Leaf/geometry.h"
#include <stdio.h>
#include <string.h>
static bool enabled(const Game *g){return g->mode==STORY||g->mode==SANDBOX;}
static bool town_ok(int t){return t>=0&&t<TOWN_COUNT;}
static const char *town_name(int t){return town_ok(t)?town_defs[t].name:"The valley";}
static uint32_t write_event(Game *g,int kind,int town,uint32_t actor,uint32_t subject,const char *text,bool landmark){
    if(!enabled(g))return 0;ChronicleArchive *a=&g->chronicle;
    if(landmark&&a->landmark_count>=CHRONICLE_LANDMARKS)landmark=false;
    ChronicleEvent *e;
    uint32_t stamp=(uint32_t)fmaxf(0,floorf(g->time));
    if(landmark){g->chronicle_landmark_clock[a->landmark_count]=stamp;e=&a->landmarks[a->landmark_count++];}
    else{g->chronicle_recent_clock[a->recent_cursor]=stamp;e=&a->recent[a->recent_cursor];a->recent_cursor=(a->recent_cursor+1)%CHRONICLE_RECENT;
        if(a->recent_count<CHRONICLE_RECENT)a->recent_count++;}
    *e=(ChronicleEvent){.serial=++a->serial,.day=1+(uint32_t)fmaxf(0,floorf(g->time/120)),.actor=actor,
        .subject=subject,.town=(int8_t)(town_ok(town)?town:-1),.kind=kind,.landmark=landmark};
    snprintf(e->text,sizeof e->text,"%s",text);return e->serial;
}
static void legend(Game *g,uint32_t actor,int town,int title,const char *name,const char *text){
    ChronicleArchive *a=&g->chronicle;
    for(int i=0;i<a->legend_count;i++)if(a->legends[i].actor==actor&&a->legends[i].title==title&&
        (a->legends[i].town==town||(g->terrain->reference_grid&&title!=2)))return;
    if(a->legend_count>=CHRONICLE_LEGENDS)return;
    uint32_t serial=write_event(g,CH_LEGEND,town,actor,title,text,true);
    ChronicleLegend *l=&a->legends[a->legend_count++];*l=(ChronicleLegend){actor,serial,town,title,false};
    snprintf(l->name,sizeof l->name,"%s",name);
}
static unsigned status_of(const Game *g,int town){
    const Town *v=&g->towns[town];
    return g->terrain->reference_grid?g->civic_status[town]:v->destroyed?3:v->hunger>=CIVIC_FAMINE?2:v->hunger>0?1:0;
}
void chronicle_initialize(Game *g,bool fresh){
    if(!enabled(g)||g->chronicle.initialized)return;
    ChronicleArchive *a=&g->chronicle;a->initialized=true;
    for(int t=0;t<TOWN_COUNT;t++){
        ChronicleProfile *p=&a->town[t];const LifeCensus *life=&g->life_census[t];
        p->status=status_of(g,t);p->births=life->births;
        p->settlers=g->terrain->reference_grid?g->economy[t].resettled:life->settlers;
        p->deaths=g->terrain->reference_grid?g->economy[t].deaths:life->deaths;
        p->departures=g->terrain->reference_grid?g->economy[t].displaced:life->departures;p->casualties=g->towns[t].casualties;
        char text[144];int used=snprintf(text,sizeof text,fresh?(g->terrain->reference_grid?"%s was founded by ":"%s founded by "):"First surviving census of %s: ",town_name(t));int count=0;
        if(fresh)for(int i=0;i<g->creature_count;i++){
            const Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
            if(!l||c->town!=t)continue;
            if(!p->founder){p->founder=l->id;snprintf(p->founder_name,sizeof p->founder_name,"%s",resident_name(c));}
            if(used>0&&used<(int)sizeof text-20){used+=snprintf(text+used,sizeof text-used,"%s%s",count?", ":"",resident_name(c));}
            count++;
        }
        if(!fresh||!count)snprintf(text,sizeof text,"%s: %d residents recorded.",town_name(t),g->towns[t].population);
        else if(used>0&&used<(int)sizeof text-1)snprintf(text+used,sizeof text-used,".");
        write_event(g,fresh?CH_FOUNDING:CH_GROWTH,t,p->founder,g->towns[t].population,text,true);
    }
}
void chronicle_note(Game *g,const char *text){
    if(!enabled(g)||g->terrain->reference_grid)return;
    /* Typed civic events already have a structured entry. */
    const PolityState *p=&g->polity;
    if(p->event_count){const CivicEvent *e=&p->events[(p->event_cursor+CIVIC_EVENT_LIMIT-1)%CIVIC_EVENT_LIMIT];
        if(fabsf(e->time-g->time)<.0001f&&!strncmp(e->text,text,sizeof e->text-1))return;}
    const ChronicleEvent *latest=chronicle_event(g,0,0);
    if(latest&&latest->day==1+(uint32_t)fmaxf(0,floorf(g->time/120))&&!strcmp(latest->text,text))return;
    write_event(g,CH_REPORT,-1,0,0,text,false);
}
void chronicle_destruction(Game *g,int town,uint32_t subject,const char *name,bool landmark){
    char text[144];snprintf(text,sizeof text,"%s in %s was destroyed by the Wanderer.",name,town_name(town));
    write_event(g,CH_DISASTER,town,UINT32_MAX,subject,text,landmark);
}
void chronicle_player(Game *g,int town,uint32_t subject,const char *text){
    write_event(g,CH_PLAYER,town,UINT32_MAX,subject,text,true);
}
/* A typed compact subject preserves the source front, counterpart and phase.
   Phase four is a skirmish report, not a phase-transition landmark. */
void chronicle_border_war(Game *g,int town,int counterpart,int front,int phase,const char *text,bool landmark){
    uint32_t subject=UINT32_C(0x80000000)|((uint32_t)(front+1)<<16)|((uint32_t)(counterpart+1)<<8)|(uint32_t)phase;
    write_event(g,CH_WAR,town,0,subject,text,landmark);
}
void chronicle_border_player(Game *g,int town,int front,bool truce,const char *text){
    uint32_t subject=UINT32_C(0x90000000)|((uint32_t)(front+1)<<16)|(truce?1u:0u);
    write_event(g,CH_PLAYER,town,UINT32_MAX,subject,text,truce);
}
void chronicle_civic(Game *g,int kind,int town,const char *text){
    if(!enabled(g))return;
    /* Research completion is recorded by the actual inventor and census
       milestones by the snapshot reconciliation. */
    if(kind==CIVIC_DISCOVERY||kind==CIVIC_CENSUS||
       (g->terrain->reference_grid&&(kind==CIVIC_RESEARCH||(kind==CIVIC_REPAIR&&strstr(text,"road section")))))return;
    int type=kind==CIVIC_CONFLICT?CH_WAR:kind==CIVIC_SHIPMENT?CH_TRADE:kind==CIVIC_REPAIR?CH_CONSTRUCTION:
        kind==CIVIC_RESEARCH?CH_RESEARCH:kind==CIVIC_PLAYER?CH_PLAYER:CH_REPORT;
    bool landmark=kind==CIVIC_PLAYER&&(strstr(text,"armistice")||strstr(text,"witness")||strstr(text,"called a wanderer"));
    write_event(g,type,town,kind==CIVIC_PLAYER?UINT32_MAX:0,0,text,landmark);
}
void chronicle_road_milestone(Game *g,int town,int stage){
    char text[144];const char *name=stage==1?"Straw":stage==2?"Stone":"Cultural paving";
    snprintf(text,sizeof text,"%s completed its first %s road.",town_name(town),name);
    write_event(g,CH_CONSTRUCTION,town,0,stage,text,true);
}
void chronicle_research_person(Game *g,int town,int tech,const Creature *worker,const ResidentLife *life,const char *text){
    write_event(g,CH_RESEARCH,town,life?life->id:worker->seed,(town+1)*10+tech,text,false);
}
void chronicle_research(Game *g,int town,int tech,const Creature *worker,const char *text){
    chronicle_research_person(g,town,tech,worker,life_record(g,worker),text);
}
void chronicle_invention_person(Game *g,int town,int tech,const Creature *worker,const ResidentLife *life,const char *text,bool first){
    if(!enabled(g))return;
    uint32_t id=life?life->id:worker->seed;
    write_event(g,first?CH_INVENTION:CH_REBUILD,town,id,(town+1)*10+tech,text,first);
    if(first){char line[144];snprintf(line,sizeof line,"%s is remembered as an inventor of %s.",resident_name(worker),town_name(town));
        legend(g,id,town,1,resident_name(worker),line);}
}
void chronicle_invention(Game *g,int town,int tech,const Creature *worker,const char *text,bool first){
    chronicle_invention_person(g,town,tech,worker,life_record(g,worker),text,first);
}
void chronicle_person_depart(Game *g,const Creature *c,uint32_t id,bool dead){
    if(!dead||!enabled(g))return;ChronicleArchive *a=&g->chronicle;
    for(int i=0;i<a->legend_count;i++){
        ChronicleLegend *l=&a->legends[i];if(l->actor!=id||l->deceased)continue;l->deceased=true;
        char s[144];snprintf(s,sizeof s,"%s died; their deeds remain in the archive of %s.",l->name,town_name(c->town));
        write_event(g,CH_PEOPLE,c->town,id,0,s,true);break;
    }
}
bool chronicle_occupied(const Game *g,Vec3 p,float r){
    for(int i=0;i<TOWN_COUNT;i++){const HistoryMonument *m=&g->chronicle.monuments[i];
        if(m->placed&&m->hp>0&&xzdist(p,m->pos)<r+.72f)return true;}
    return false;
}
static bool site_clear(Game *g,Vec3 p){
    if(p.y<WATER_LEVEL+.6f||chronicle_occupied(g,p,1.3f))return false;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];Vec3 q=room_local(b,p);
        if(fabsf(q.x)<b->width*.5f+1.5f&&fabsf(q.z)<b->length*.5f+1.5f)return false;
    }
    for(int i=0;i<g->object_count;i++)if(g->objects[i].active&&xzdist(p,g->objects[i].body.pos)<1.5f+g->objects[i].body.radius)return false;
    for(int t=0;t<TOWN_COUNT;t++)for(int j=0;j<g->civic_roads[t].count;j++){
        const CivicRoad *r=&g->civic_roads[t].built[j];
        if(village_segment_distance(p,V3(r->ax,0,r->az),V3(r->bx,0,r->bz))<r->half+1.5f)return false;
    }
    return fabsf(p.y-terrain_height(g->terrain,p.x+.9f,p.z))<.55f&&fabsf(p.y-terrain_height(g->terrain,p.x,p.z+.9f))<.55f;
}
/* Source history-site-point uses the same city obstacles as generated
   lots, then checks the exact intended road width and the visual terrain. */
bool chronicle_reference_yard(const Game *g,const Building *site,Vec3 *out){
    if(!site||!out)return false;
    float r=city_reference_structure_radius(g,site)+2.7f;
    for(int i=0;i<16;i++){
        float angle=site->yaw+LEAF_TAU*(i/16.f);
        Vec3 q=vadd(site->pos,V3(r*sinf(angle),0,r*cosf(angle)));
        if(!city_reference_site_clear(g,q,.85f)||!city_reference_site_flat(g,q,.90f))continue;
        bool road=false;
        for(int t=0;t<TOWN_COUNT&&!road;t++)for(int j=0;j<g->civic_roads[t].count;j++){
            const CivicRoad *e=&g->civic_roads[t].built[j];
            if(village_segment_distance(q,V3(e->ax,0,e->az),V3(e->bx,0,e->bz))<e->half+1.f){road=true;break;}
        }
        if(road)continue;
        q.y=terrain_height(g->terrain,q.x,q.z);*out=q;return true;
    }
    return false;
}
static void place_monument(Game *g,int town){
    HistoryMonument *m=&g->chronicle.monuments[town];if(m->placed)return;
    const Building *hall=NULL;uint32_t order=UINT32_MAX;
    for(int i=0;i<g->building_count;i++)if(g->buildings[i].town==town&&g->buildings[i].role==HALL&&g->buildings[i].built&&g->buildings[i].hp>0){
        uint32_t id=civic_source_building_id(g,i);
        if(!hall||id<order){hall=&g->buildings[i];order=id;}
        if(!g->terrain->reference_grid)break;
    }
    if(!hall)return;
    if(g->terrain->reference_grid){
        Vec3 p;if(chronicle_reference_yard(g,hall,&p)){
            *m=(HistoryMonument){p,hall->yaw,20,true};g->source_monument_ids[town]=source_entity_create(g);
        }
        return;
    }
    float radius=fmaxf(hall->width,hall->length)*.5f+3.7f;
    for(int i=0;i<24;i++){
        float angle=hall->yaw+i*LEAF_TAU/24;Vec3 p=vadd(hall->pos,V3(radius*sinf(angle),0,radius*cosf(angle)));
        p.y=terrain_height(g->terrain,p.x,p.z);
        if(site_clear(g,p)){*m=(HistoryMonument){p,hall->yaw,20,true};g->source_monument_ids[town]=source_entity_create(g);char text[144];snprintf(text,sizeof text,"%s raised a memorial to its recorded history.",town_name(town));if(!g->terrain->reference_grid)write_event(g,CH_CONSTRUCTION,town,0,0,text,true);return;}
    }
}
void chronicle_tick(Game *g){
    if(!enabled(g))return;chronicle_initialize(g,false);ChronicleArchive *a=&g->chronicle;
    const unsigned thresholds[]={14,36,72};char line[144];
    for(int t=0;t<TOWN_COUNT;t++){
        if(g->terrain->reference_grid)community_reference_research_step(g,t);
        ChronicleProfile *p=&a->town[t];const Town *v=&g->towns[t];const LifeCensus *l=&g->life_census[t];
        bool ref=g->terrain->reference_grid;
        unsigned state=status_of(g,t);
        static const char *states[]={"stable","shortage","famine","ruined","low"};
        if(state!=p->status){
            if(!ref||state==CIVIC_STATE_FAMINE||state==CIVIC_RUINED||state==CIVIC_SHORTAGE||p->status==CIVIC_STATE_FAMINE){
                snprintf(line,sizeof line,"%s went from %s to %s; %d residents remain.",town_name(t),states[p->status],states[state],v->population);
                write_event(g,CH_DISASTER,t,0,state,line,state==CIVIC_STATE_FAMINE||state==CIVIC_RUINED);
            }
            p->status=state;
        }
        for(int k=0;k<3;k++)if(v->population>=(int)thresholds[k]&&!(p->growth&(1u<<k))){
            p->growth|=1u<<k;snprintf(line,sizeof line,"%s reached %u residents and became a %s.",town_name(t),thresholds[k],city_tier(thresholds[k]));
            write_event(g,CH_GROWTH,t,0,thresholds[k],line,true);
            if(k==1&&p->founder){snprintf(line,sizeof line,"%s is remembered among the founders of %s.",p->founder_name,town_name(t));legend(g,p->founder,t,0,p->founder_name,line);}
        }
        if(v->population>=36)place_monument(g,t);
        const TownEconomy *e=&g->economy[t];
        uint32_t now[]={l->births,ref?e->deaths:l->settlers,ref?e->displaced:l->deaths,
                        ref?e->resettled:l->departures,(uint32_t)v->casualties};
        uint32_t *old[]={&p->births,ref?&p->deaths:&p->settlers,ref?&p->departures:&p->deaths,
                         ref?&p->settlers:&p->departures,&p->casualties};
        const char *labels[]={"births",ref?"lost":"settlers",ref?"refugees":"deaths",
                              ref?"immigrants":"departures",ref?"casualties":"military casualties"};
        for(int j=0;j<5;j++){
            if(now[j]>*old[j]&&(!*old[j]||now[j]/5>*old[j]/5)){
                snprintf(line,sizeof line,"%s's recorded %s reached %u.",town_name(t),labels[j],now[j]);write_event(g,j==4?CH_WAR:CH_PEOPLE,t,0,now[j],line,false);
            }
            *old[j]=now[j];
        }
        if(!ref&&v->trust>=25&&!(a->player_friends&(1u<<t))){
            a->player_friends|=1u<<t;snprintf(line,sizeof line,"The Wanderer earned the trust of %s.",town_name(t));
            legend(g,UINT32_MAX,t,2,"The Wanderer",line);
        }
    }
    const unsigned kills[]={3,10,25};
    for(int k=0;k<3;k++)if(g->deeds.foes>=kills[k]&&!(a->player_milestones&(1u<<k))){
        a->player_milestones|=1u<<k;snprintf(line,sizeof line,"The Wanderer defeated %u foes.",kills[k]);write_event(g,CH_PLAYER,-1,UINT32_MAX,kills[k],line,true);
    }
    if(g->terrain->reference_grid)for(int t=0;t<TOWN_COUNT;t++)if(g->towns[t].trust>=25&&!(a->player_friends&(1u<<t))){
        a->player_friends|=1u<<t;snprintf(line,sizeof line,"The Wanderer earned the trust of %s.",town_name(t));
        legend(g,UINT32_MAX,t,2,"The Wanderer",line);
    }
}
const char *chronicle_kind_name(int kind){
    static const char *names[]={"Founding","Growth","Construction","Research","Invention","Rebuilding","People","Calamity","Conflict","Trade","Deed","Legend","Report"};
    return kind>=0&&kind<13?names[kind]:"Report";
}
const char *chronicle_filter_name(int filter){return filter==0?"World timeline":filter==1?"Legends":town_name(filter-2);}
static bool match(const ChronicleEvent *e,int filter){return filter==0||(filter==1?e->kind==CH_LEGEND:e->town==filter-2);}
int chronicle_count(const Game *g,int filter){
    const ChronicleArchive *a=&g->chronicle;int n=0;
    for(int i=0;i<a->recent_count;i++)n+=match(&a->recent[i],filter);
    for(int i=0;i<a->landmark_count;i++)n+=match(&a->landmarks[i],filter);
    return n;
}
uint32_t chronicle_event_clock(const Game *g,const ChronicleEvent *e){
    if(!e)return 0;
    if(e->landmark){for(int k=0;k<g->chronicle.landmark_count;k++)if(e==&g->chronicle.landmarks[k])return g->chronicle_landmark_clock[k];}
    else{for(int k=0;k<g->chronicle.recent_count;k++)if(e==&g->chronicle.recent[k])return g->chronicle_recent_clock[k];}
    return e->day?120*(e->day-1):0;
}
const ChronicleEvent *chronicle_event(const Game *g,int filter,int newest){
    const ChronicleArchive *a=&g->chronicle;int r=0,l=a->landmark_count-1;
    while(r<a->recent_count||l>=0){
        const ChronicleEvent *x=r<a->recent_count?&a->recent[(a->recent_cursor+CHRONICLE_RECENT-1-r)%CHRONICLE_RECENT]:NULL;
        const ChronicleEvent *y=l>=0?&a->landmarks[l]:NULL,*e;
        if(x&&(!y||x->serial>y->serial)){e=x;r++;}else{e=y;l--;}
        if(e&&match(e,filter)&&newest--==0)return e;
    }return NULL;
}
int chronicle_near(const Game *g,float reach){
    if(!enabled(g))return -1;int index=-1;
    for(int i=0;i<TOWN_COUNT;i++){
        const HistoryMonument *m=&g->chronicle.monuments[i];float d=xzdist(m->pos,g->hero.body.pos);
        if(m->placed&&m->hp>0&&d<reach){index=i;reach=d;}
    }return index;
}
void chronicle_resolve(Game *g,Body *b,Vec3 before){
    if(!enabled(g))return;
    for(int i=0;i<TOWN_COUNT;i++){
        const HistoryMonument *m=&g->chronicle.monuments[i];if(!m->placed||m->hp<=0||b->pos.y>m->pos.y+2)continue;
        float r=.72f+b->radius;
        if(xzdist(before,m->pos)<r&&xzdist(b->pos,m->pos)>xzdist(before,m->pos))continue;
        if(sweep_circle(before,b->pos,r,m->pos)>=0){b->pos.x=before.x;b->pos.z=before.z;b->velocity.x=b->velocity.z=0;break;}
    }
}
static void damage(Game *g,int i,float power){
    HistoryMonument *m=&g->chronicle.monuments[i];m->hp=fmaxf(0,m->hp-power);
    if(m->hp<=0){char text[144];snprintf(text,sizeof text,"%s's memorial was destroyed; the archive survives.",town_name(i));
        write_event(g,CH_DISASTER,i,UINT32_MAX,0,text,true);g->towns[i].trust-=5;community_alarm(g,i);game_notice(g,text);}
}
void chronicle_shot_apply(Game *g,const Projectile *shot,int index){
    if(index>=0&&index<TOWN_COUNT&&enabled(g)&&!shot->enemy)damage(g,index,shot->power);
}
bool chronicle_shot(Game *g,const Projectile *shot){
    if(!enabled(g)||shot->enemy)return false;
    for(int i=0;i<TOWN_COUNT;i++){
        const HistoryMonument *m=&g->chronicle.monuments[i];if(!m->placed||m->hp<=0)continue;
        if(xzdist(shot->pos,m->pos)<.95f&&fabsf(shot->pos.y-m->pos.y)<1.9f){damage(g,i,shot->power);return true;}
    }return false;
}
void chronicle_fields(Game *g,const Field *f,float dt){
    if(!enabled(g)||(f->element!=FIRE&&f->source!=ARCANE))return;
    for(int i=0;i<TOWN_COUNT;i++){
        const HistoryMonument *m=&g->chronicle.monuments[i];
        if(m->placed&&m->hp>0&&field_contains_world(g,f,m->pos))damage(g,i,dt*f->power);
    }
}
void chronicle_models(Mesh *mesh,const Game *g,Vec3 focus,float range){
    if(!enabled(g))return;
    for(int i=0;i<TOWN_COUNT;i++){
        const HistoryMonument *m=&g->chronicle.monuments[i];if(!m->placed||xzdist(m->pos,focus)>range)continue;
        Color stone=town_defs[i].human?RGB(.62f,.58f,.49f):RGB(.44f,.57f,.51f);
        Color gold=town_defs[i].human?RGB(.79f,.59f,.31f):RGB(.85f,.73f,.41f);
        ModelRoot root={m->pos,m->yaw,1};size_t start=mesh->count;
        mesh_beveled_box(mesh,model_point(root,V3(0,.11f,0)),V3(.70f,.13f,.60f),.07f,root.yaw,stone);
        mesh_beveled_box(mesh,model_point(root,V3(0,.34f,0)),V3(.46f,.18f,.38f),.05f,root.yaw,stone);
        if(m->hp<=0){
            for(int j=0;j<4;j++)mesh_beveled_box(mesh,model_point(root,V3(-.35f+j*.22f,.25f,.19f*cosf(j))),V3(.14f,.12f,.19f),.02f,root.yaw+.3f*j,stone);
            continue;
        }
        mesh_beveled_box(mesh,model_point(root,V3(0,1.02f,0)),V3(.39f,.61f,.15f),.06f,root.yaw,stone);
        mesh_roof(mesh,model_point(root,V3(0,1.67f,0)),.47f,.26f,.22f,root.yaw,gold);
        mesh_surface_range(mesh,start,leaf_surface_preset("stone"),false);
        for(int k=0;k<12;k++){float a=k*LEAF_TAU/12,b=(k+1)*LEAF_TAU/12;
            mesh_tube(mesh,model_point(root,V3(.17f*cosf(a),1.34f+.17f*sinf(a),.177f)),
                model_point(root,V3(.17f*cosf(b),1.34f+.17f*sinf(b),.177f)),.014f,.014f,5,gold);}
        for(int k=0;k<4;k++)mesh_box(mesh,model_point(root,V3(0,1.07f-.14f*k,.172f)),V3(.24f-.02f*k,.014f,.015f),root.yaw,gold);
    }
}
