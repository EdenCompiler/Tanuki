#include "economy.h"
#include "life.h"
#include "city.h"
#include "refugees.h"
#include "caravans.h"
#include "community.h"
#include "models.h"
#include <stdio.h>
#include <string.h>

static int homes(const Game *g,int town) {
    int n=0;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];
        n+=b->town==town&&b->role==HOME&&b->built&&b->hp>0;
    }
    return n;
}
static unsigned reserved(const Game *g,int town,const RefugeeJourney *except){
    unsigned n=0;
    for(int i=0;i<MAX_REFUGEE_GROUPS;i++){
        const RefugeeJourney *j=&g->refugees[i];
        if(j!=except&&j->active&&j->to==town)n+=j->people;
    }
    return n;
}
static bool shelter(const Game *g,const RefugeeJourney *j,int to){
    const Town *v=&g->towns[to];int promised=(int)reserved(g,to,j);
    return to!=j->from&&!v->destroyed&&!v->hunger&&
        town_defs[to].human==town_defs[j->from].human&&!g->border_war[j->from][to]&&
        v->population+promised+j->people<=4*homes(g,to)&&
        v->food>=2*(economy_demand(v->population)+promised+j->people)+4;
}
int refugee_in_transit(const Game *g,int town,bool incoming){
    int n=0;
    for(int i=0;i<MAX_REFUGEE_GROUPS;i++){
        const RefugeeJourney *j=&g->refugees[i];
        if(j->active&&(incoming?j->to==town:j->from==town))n+=j->people;
    }
    return n;
}
static void route_to(Game *g,RefugeeJourney *j){
    int best=-1;float d=1e9f;
    for(int t=0;t<TOWN_COUNT;t++)if(shelter(g,j,t)){
        float x=xzdist(j->pos,town_defs[t].pos);
        if(x<d){d=x;best=t;}
    }
    j->to=best;j->progress=0;j->length=0;
    if(best<0)return;
    travel_plan(g,j->pos,town_defs[best].pos,j->route,j->distance);
    j->length=j->distance[24];
    Vec3 ahead=j->route[1];
    j->yaw=atan2f(ahead.x-j->pos.x,ahead.z-j->pos.z);
    char msg[96];snprintf(msg,sizeof msg,"%u displaced residents of %s head toward %s.",j->people,town_defs[j->from].name,town_defs[best].name);
    community_record(g,CIVIC_CENSUS,j->from,msg);
}
static void arrive(Game *g,RefugeeJourney *j){
    int dest=j->to;
    if(dest<0||!shelter(g,j,dest)){route_to(g,j);return;}
    Town *v=&g->towns[dest];
    v->population+=j->people;
    life_arrive_refugees(g,j->serial,dest,j->pos);
    city_households(g);
    v->food-=2*j->people-j->rations;
    g->economy[dest].resettled+=j->people;
    char msg[96];snprintf(msg,sizeof msg,"%u displaced residents of %s found homes in %s.",j->people,town_defs[j->from].name,town_defs[dest].name);
    community_record(g,CIVIC_CENSUS,dest,msg);
    j->active=false;
}
static void advance_one(Game *g,RefugeeJourney *j,float dt){
    if(j->to<0)return;
    if(g->towns[j->to].destroyed||g->border_war[j->from][j->to]){route_to(g,j);return;}
    float speed=3.4f+.9f*(j->rations>0);
    j->progress=clampf(j->progress+dt*speed/fmaxf(1,j->length),0,1);
    Vec3 old=j->pos;j->pos=travel_point(g,j->route,j->distance,j->progress);
    if(xzdist(old,j->pos)>.001f)j->yaw=atan2f(j->pos.x-old.x,j->pos.z-old.z);
    if(j->progress>=1)arrive(g,j);
}
void refugee_advance(Game *g,float dt){
    if(dt<=0)return;
    for(int i=0;i<MAX_REFUGEE_GROUPS;i++)if(g->refugees[i].active){
        RefugeeJourney *j=&g->refugees[i];j->stepped=true;advance_one(g,j,dt);
    }
}
void refugee_tick(Game *g){
    for(int i=0;i<MAX_REFUGEE_GROUPS;i++)if(g->refugees[i].active){
        RefugeeJourney *j=&g->refugees[i];
        if(j->to<0||!shelter(g,j,j->to))route_to(g,j);
        /* Headless civic simulations advance once per economy turn. Live
           worlds have already advanced via the ordinary frame update. */
        if(!j->stepped)advance_one(g,j,20);
        j->stepped=false;
    }
    /* In reference worlds the civic ledger resettles one person per
       origin per turn. Only old, already-departed groups above still travel. */
    if(g->terrain->reference_grid)return;
    for(int from=0;from<TOWN_COUNT;from++){
        TownEconomy *e=&g->economy[from];
        if(!e->refugees)continue;
        int slot=-1;
        for(int i=0;i<MAX_REFUGEE_GROUPS;i++)if(!g->refugees[i].active){slot=i;break;}
        if(slot<0)break;
        RefugeeJourney *j=&g->refugees[slot];memset(j,0,sizeof *j);
        j->from=from;j->to=-1;j->active=true;j->serial=++g->refugee_serial;
        j->people=(uint8_t)(e->refugees>3?3:e->refugees);e->refugees-=j->people;
        life_claim_refugees(g,from,j->serial,j->people);
        /* A small deterministic departure camp, outside the village center. */
        float a=j->serial*2.399963f;
        j->pos=vadd(town_defs[from].pos,V3(12*sinf(a),0,12*cosf(a)));
        j->pos.y=terrain_height(g->terrain,j->pos.x,j->pos.z);
        route_to(g,j);
    }
}
int refugee_near(const Game *g,float reach){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return -1;
    int best=-1;
    for(int i=0;i<MAX_REFUGEE_GROUPS;i++)if(g->refugees[i].active){
        float d=xzdist(g->hero.body.pos,g->refugees[i].pos);
        if(d<reach){reach=d;best=i;}
    }
    return best;
}
const char *refugee_hint(const Game *g,int i){
    if(i<0||i>=MAX_REFUGEE_GROUPS||!g->refugees[i].active)return NULL;
    const RefugeeJourney *j=&g->refugees[i];
    return j->rations<j->people?"Offer rice to displaced travelers":"Speak to displaced travelers";
}
bool refugee_aid(Game *g,int i){
    if(i<0||i>=MAX_REFUGEE_GROUPS||!g->refugees[i].active)return false;
    RefugeeJourney *j=&g->refugees[i];char msg[160];
    if(j->rations<j->people&&g->hero.rice>0){
        g->hero.rice--;j->rations++;g->towns[j->from].trust+=2;
        if(j->to>=0)g->towns[j->to].trust++;
        snprintf(msg,sizeof msg,"You shared a rice ball with a family from %s. Trust +2.",town_defs[j->from].name);
        community_record(g,CIVIC_PLAYER,j->from,msg);game_notice(g,msg);
    }else{
        Creature snapshot;const Creature *person=life_journey_snapshot(g,j->serial,0,&snapshot,NULL)?&snapshot:NULL;
        if(j->to>=0&&person)snprintf(msg,sizeof msg,"%s and %u fellow travelers from %s seek shelter in %s.",resident_name(person),j->people-1,town_defs[j->from].name,town_defs[j->to].name);
        else if(j->to>=0)snprintf(msg,sizeof msg,"%u travelers from %s seek shelter in %s.",j->people,town_defs[j->from].name,town_defs[j->to].name);
        else snprintf(msg,sizeof msg,"%u travelers from %s are waiting for an open, supplied home.",j->people,town_defs[j->from].name);
        game_notice(g,msg);
    }
    return true;
}
bool refugee_valid(const RefugeeJourney *j){
    if(!j->active)return true;
    if(j->from>=TOWN_COUNT||j->to< -1||j->to>=TOWN_COUNT||j->to==j->from||
       j->people<1||j->people>3||j->rations>j->people||
       !isfinite(j->progress)||j->progress<0||j->progress>1||
       !isfinite(j->length)||j->length<0||!isfinite(j->yaw)||
       !isfinite(j->pos.x)||!isfinite(j->pos.y)||!isfinite(j->pos.z))return false;
    if(j->to>=0){
        for(int k=0;k<25;k++){
            if(!isfinite(j->route[k].x)||!isfinite(j->route[k].y)||!isfinite(j->route[k].z)||
               !isfinite(j->distance[k])||j->distance[k]<0||(k&&j->distance[k]<j->distance[k-1]))return false;
        }
    }
    return true;
}
void refugee_draw(Mesh *m,const Game *g,Vec3 focus,float range,bool low){
    for(int i=0;i<MAX_REFUGEE_GROUPS;i++){
        const RefugeeJourney *j=&g->refugees[i];
        float dist=xzdist(focus,j->pos);
        if(!j->active||dist>range)continue;
        for(int k=0;k<j->people;k++){
            Vec3 p=vadd(j->pos,rotate_y(V3((k%2?1:-1)*.48f,0,-k*.92f),j->yaw));
            p.y=terrain_height(g->terrain,p.x,p.z);
            Species species=town_defs[j->from].human?HUMAN:(k%2?HARE:FOX);
            Creature resident={0};resident.species=species;resident.handborn=true;resident.sapient=true;
            resident.citizen=true;resident.town=j->from;resident.role=k;resident.seed=j->serial*131+k;resident.appearance=(j->serial+k)%5;
            float stature=k==2?.78f:1;
            if(life_journey_snapshot(g,j->serial,k,&resident,&stature))species=resident.species;
            ModelRoot root={p,j->yaw,stature};
            float gait=j->to<0?0:.85f;
            if(!model_resident_quality(m,&resident,root,g->time+k*.3f,gait,false,resident_render_detail(dist,1,low)))
                model_character(m,species,root,g->time+k*.3f,gait,0,false,true);
            mesh_ellipsoid(m,model_point(root,V3(0,.97f,-.27f)),V3(.25f,.29f,.18f),root.yaw,12,8,RGB(.53f,.35f,.19f));
            mesh_ellipsoid(m,model_point(root,V3(0,1.25f,-.30f)),V3(.20f,.09f,.15f),root.yaw,10,6,RGB(.77f,.64f,.43f));
        }
    }
}
