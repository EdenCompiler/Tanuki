#include "chronicle.h"
#include "life.h"
#include "city.h"
#include "community.h"
#include "economy.h"
#include "room_doors.h"
#include <stdio.h>
#include <string.h>
static bool citizen(const Creature *c){return c->alive&&c->citizen&&!c->soldier&&c->town>=0&&c->town<TOWN_COUNT;}
static ResidentLife *record(Game *g,Creature *c){return &g->life[c-g->creatures];}
const ResidentLife *life_record(const Game *g,const Creature *c){
    if(!citizen(c))return NULL;
    int i=(int)(c-g->creatures);if(i<0||i>=g->creature_count)return NULL;
    const ResidentLife *l=&g->life[i];return l->live&&l->seed==c->seed?l:NULL;
}
static uint32_t day(const Game *g){return (uint32_t)fmaxf(0,floorf(g->time/120));}
static bool valid_room(const Game *g,int slot){return slot>0&&slot<=g->building_count&&room_door_valid(&g->buildings[slot-1]);}
static bool valid_work(const Game *g,int slot,const Creature *c){return slot>0&&slot<=g->building_count&&g->buildings[slot-1].built&&g->buildings[slot-1].hp>0&&g->buildings[slot-1].town==c->town;}
void life_register_kind(Game *g,Creature *c,int role,bool newborn){
    if(!citizen(c))return;ResidentLife *l=record(g,c);
    uint32_t date=day(g),id=++g->life_serial;bool later=g->towns[c->town].turns>0;
    if(later)c->seed=leaf_hash(c->seed^(id*0x9e3779b9u));
    unsigned label=later?24+id%8150:(unsigned)role;
    c->name_key=(uint16_t)(((c->town+1)<<13)|(1+label));
    g->life_journey[c-g->creatures]=0;
    *l=(ResidentLife){.seed=c->seed,.id=id,.born_day=date,.retire_day=date+(later?70+id%24:65+(role*13)%45),.stage=LIFE_ADULT,.savings=later?0:2,.live=true};
    if(!later)return;
    int parent=-1,adults[MAX_CREATURES],count=0;
    if(newborn)for(int i=0;i<g->creature_count;i++){
        const Creature *p=&g->creatures[i];const ResidentLife *q=life_record(g,p);
        if(q&&q->stage!=LIFE_CHILD&&p!=c&&p->town==c->town&&g->households[i].home)adults[count++]=i;
    }
    if(count)parent=adults[id%(unsigned)count];
    if(parent>=0){
        l->stage=LIFE_CHILD;l->retire_day=date+90;l->parent[0]=g->creatures[parent].seed;
        uint16_t home=g->households[parent].home;int load=0;
        for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&g->households[i].home==home){
            load++;if(i!=parent&&g->life[i].stage==LIFE_ADULT&&!l->parent[1])l->parent[1]=g->creatures[i].seed;
        }
        if(load<4)g->households[c-g->creatures]=(Household){c->seed,home};
        c->body.radius*=.68f;c->body.mass*=.65f;
        if(valid_room(g,home)){const Building *b=&g->buildings[home-1];
            c->body.pos=room_world(b,V3(.25f,0,room_front(room_plan(b),false)+1.3f));
            c->body.pos.y=terrain_height(g->terrain,c->body.pos.x,c->body.pos.z);}
        g->life_census[c->town].births++;
    }else g->life_census[c->town].settlers++;
}
void life_register(Game *g,Creature *c,int role){
    life_register_kind(g,c,role,role>=6&&((g->life_serial+1)%2==0));
}
int life_citizen_count(const Game *g,int town){
    int n=0;for(int i=0;i<g->creature_count;i++)n+=citizen(&g->creatures[i])&&g->creatures[i].town==town;return n;
}
int life_next_role(const Game *g,int town){
    bool roles[96]={0};
    for(int i=0;i<g->creature_count;i++){const Creature *c=&g->creatures[i];
        if(citizen(c)&&c->town==town&&c->role>=0&&c->role<96)roles[c->role]=true;}
    for(int r=0;r<96;r++)if(!roles[r])return r;
    return -1;
}
void life_depart(Game *g,Creature *c,bool dead){
    ResidentLife *l=record(g,c);
    if(!l->live||l->seed!=c->seed||c->town<0||c->town>=TOWN_COUNT)return;
    chronicle_person_depart(g,c,l->id,dead);
    if(dead){
        g->life_census[c->town].deaths++;
        LifeMemorial *m=&g->life_memorial[g->life_memorial_cursor];
        *m=(LifeMemorial){.id=l->id,.seed=c->seed,.parent={l->parent[0],l->parent[1]},.day=day(g),.name_key=c->name_key,.town=(uint8_t)c->town,.stage=l->stage};
        g->life_memorial_cursor=(g->life_memorial_cursor+1)%LIFE_MEMORIAL_LIMIT;
        if(g->life_memorial_count<LIFE_MEMORIAL_LIMIT)g->life_memorial_count++;
    }else g->life_census[c->town].departures++;
    l->live=false;l->room=l->door=l->work=0;
    g->life_journey[c-g->creatures]=0;
    g->households[c-g->creatures]=(Household){0};
}
/* Offstage refugees occupy their existing actor slot, so a moving
 * family cannot be overwritten by a wildlife or enemy spawn. */
static void exile(Game *g,int i){
    Creature *c=&g->creatures[i];ResidentLife *l=&g->life[i];
    g->life_journey[i]=UINT32_MAX;
    g->life_census[c->town].departures++;
    l->room=l->door=l->work=0;g->households[i]=(Household){0};
    c->alive=false;c->body.velocity=V3(0,0,0);
}
void life_remove_people(Game *g,int town,int fleeing,int deaths){
    int count=fleeing+deaths;
    for(int k=0;k<count;k++){
        int at=-1;uint32_t last=0;
        for(int i=0;i<g->creature_count;i++){
            Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
            if(l&&c->town==town&&l->id>=last){at=i;last=l->id;}
        }
        if(at<0)break;
        if(k<deaths){life_depart(g,&g->creatures[at],true);g->creatures[at].alive=false;}
        else exile(g,at);
    }
}
void life_claim_refugees(Game *g,int origin,uint32_t journey,int count){
    for(int k=0;k<count;k++){
        int at=-1;uint32_t id=UINT32_MAX;
        for(int i=0;i<g->creature_count;i++)if(g->life_journey[i]==UINT32_MAX&&g->creatures[i].town==origin&&g->life[i].id<id){id=g->life[i].id;at=i;}
        if(at<0)break;g->life_journey[at]=journey;
    }
}
const Creature *life_journey_person(const Game *g,uint32_t journey,int index){
    if(!journey||journey==UINT32_MAX)return NULL;
    for(int i=0;i<g->creature_count;i++)if(g->life_journey[i]==journey&&index--==0)return &g->creatures[i];
    return NULL;
}
void life_arrive_refugees(Game *g,uint32_t journey,int dest,Vec3 p){
    for(int i=0;i<g->creature_count;i++)if(g->life_journey[i]==journey){
        Creature *c=&g->creatures[i];ResidentLife *l=&g->life[i];
        int role=life_next_role(g,dest);if(role>=0)c->role=role;
        c->town=dest;c->alive=true;c->hostile=false;c->body.pos=p;c->body.velocity=V3(0,0,0);
        c->body.pos.x+=.6f*(i%3);c->body.pos.y=terrain_height(g->terrain,c->body.pos.x,c->body.pos.z);
        l->room=l->door=l->work=0;g->households[i]=(Household){0};g->life_journey[i]=0;
    }
}
const LifeMemorial *life_remembered(const Game *g,uint32_t id){
    if(!id)return NULL;for(int i=0;i<g->life_memorial_count;i++)if(g->life_memorial[i].id==id)return &g->life_memorial[i];return NULL;
}
void life_reconcile_town(Game *g,int town){
    Town *v=&g->towns[town];int n=life_citizen_count(g,town),target=v->destroyed?0:v->population;
    if(n>target){
        int excess=n-target;
        life_remove_people(g,town,excess,0);
        g->economy[town].displaced+=excess;g->economy[town].refugees+=excess;
        n=target;
    }
    int occupied=0;
    for(int i=0;i<g->creature_count;i++)occupied+=g->creatures[i].alive||g->life_journey[i]!=0;
    while(n<target&&occupied<MAX_CREATURES-24){
        int role=life_next_role(g,town);if(role<0)break;
        bool born=g->civic_birth_due[town]>0;
        if(!community_spawn_resident_kind(g,town,role,born))break;
        if(born)g->civic_birth_due[town]--;
        n++;occupied++;
    }
}
void life_restore(Game *g){
    for(int i=0;i<g->creature_count;i++)if(citizen(&g->creatures[i])&&!g->creatures[i].name_key){
        Creature *c=&g->creatures[i];c->name_key=(uint16_t)(((c->town+1)<<13)|(1+(unsigned)c->role%24));
    }
    for(int i=0;i<g->creature_count;i++)if(citizen(&g->creatures[i])&&!life_record(g,&g->creatures[i])){
        Creature *c=&g->creatures[i];uint32_t id=++g->life_serial;
        g->life[i]=(ResidentLife){.id=id,.seed=c->seed,.born_day=day(g),.stage=LIFE_ADULT,
            .retire_day=day(g)+65+(id*13)%45,.savings=2,.live=true};
    }
}
float life_stature(const Game *g,const Creature *c){
    const ResidentLife *l=life_record(g,c);return !l?1:l->stage==LIFE_CHILD?.65f:l->stage==LIFE_ELDER?.94f:1;
}
const char *life_stage_name(const Game *g,const Creature *c){
    const ResidentLife *l=life_record(g,c);return !l?"Adult":l->stage==LIFE_CHILD?"Child":l->stage==LIFE_ELDER?"Elder":"Adult";
}
bool life_can_work(const Game *g,const Creature *c){
    const ResidentLife *l=life_record(g,c);return !l||l->stage!=LIFE_CHILD;
}
int life_activity(const Game *g,const Creature *c,int normal){
    const ResidentLife *l=life_record(g,c);if(!l)return normal;
    if(l->fatigue>=9)return 0;
    if(normal==0)return 0;
    if(l->stage==LIFE_CHILD||l->hunger>=6)return 2;
    return normal;
}
static int find_work(const Game *g,const Creature *c){
    BuildingKind kind=c->job==JOB_GARDEN?FARM:c->job==JOB_WORKSHOP?WORKSHOP:c->job==JOB_MARKET?SHOP:HALL;
    int n=0;for(int j=0;j<g->building_count;j++)if(valid_work(g,j+1,c)&&g->buildings[j].role==kind)n++;
    if(!n)return 0;unsigned choice=c->seed%(unsigned)n;
    for(int j=0;j<g->building_count;j++)if(valid_work(g,j+1,c)&&g->buildings[j].role==kind){if(!choice--)return j+1;}
    return 0;
}
void life_needs_tick(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;life_restore(g);uint32_t date=day(g);
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];if(!life_record(g,c))continue;
        ResidentLife *l=&g->life[i];Town *v=&g->towns[c->town];
        if(l->stage==LIFE_CHILD&&date>=l->born_day+6){
            l->stage=LIFE_ADULT;c->body.radius/=.68f;c->body.mass/=.65f;
        }
        if(l->stage==LIFE_ADULT&&date>=l->retire_day){l->stage=LIFE_ELDER;g->life_census[c->town].elders++;}
        if(l->stage==LIFE_ELDER&&date>=l->retire_day+25){
            life_depart(g,c,true);c->alive=false;if(v->population>0)v->population--;continue;
        }
        int activity=resident_schedule_kind(g,c);
        bool shortage=g->economy[c->town].deficit>0||v->hunger>=CIVIC_FAMINE||v->destroyed;
        float phase=fmodf(g->time,120.f)/120.f;
        l->hunger=(uint8_t)clampf(l->hunger+(shortage?2:-2),0,12);
        l->fatigue=(uint8_t)clampf(l->fatigue+(activity==0||phase>.83f||phase<.19f?-3:1),0,12);
        if(!shortage&&activity==1&&l->stage!=LIFE_CHILD&&l->savings<500)l->savings++;
        if(!valid_work(g,l->work,c))l->work=find_work(g,c);
    }
}
static Vec3 door_point(const Game *g,int slot,float offset){
    const Building *b=&g->buildings[slot-1];Vec3 q=room_world(b,V3(0,0,room_front(room_plan(b),false)+offset));
    q.y=terrain_height(g->terrain,q.x,q.z);return q;
}
static bool inside(const Game *g,int slot,Vec3 p){
    if(!valid_room(g,slot))return false;const Building *b=&g->buildings[slot-1];
    return room_contains(room_plan(b),false,room_local(b,p),.05f);
}
Vec3 life_route(Game *g,Creature *c,Vec3 goal,int activity){
    if(!life_record(g,c))return goal;ResidentLife *l=record(g,c);int target=0;
    if(activity==0){int h=g->households[c-g->creatures].home;if(valid_room(g,h))target=h;}
    else if(activity==1&&valid_room(g,l->work)&&xzdist(goal,door_point(g,l->work,1.5f))<4)
        target=l->work;
    if(!valid_room(g,l->room))l->room=0;
    if(l->room&&l->room!=target){
        int old=l->room;l->door=old;
        return door_point(g,old,1.2f);
    }
    if(!target){l->door=0;return goal;}
    Vec3 outside=door_point(g,target,1.12f);
    if(l->room==target||l->door==target||xzdist(outside,c->body.pos)<.7f||inside(g,target,c->body.pos)){
        l->door=target;
        if(room_door_angle(g,&g->buildings[target-1])<1.20f&&
            room_door_angle(g,&g->buildings[target-1])> -1.20f&&!inside(g,target,c->body.pos))return outside;
        const Building *b=&g->buildings[target-1];RoomPlan p=room_plan(b);
        Vec3 q=room_world(b,V3((int)(l->id%3)-1,0,room_front(p,false)-2.0f));
        if(!inside(g,target,c->body.pos))q=room_world(b,V3(0,0,room_front(p,false)-2.0f));
        q.y=b->pos.y+p.deck;
        if(xzdist(c->body.pos,q)<.45f&&inside(g,target,c->body.pos))l->door=0;
        return q;
    }
    return outside;
}
void life_room_update(Game *g,Creature *c){
    if(!life_record(g,c))return;ResidentLife *l=record(g,c);
    if(l->room&&!inside(g,l->room,c->body.pos)&&xzdist(c->body.pos,door_point(g,l->room,1.2f))<.7f){
        l->room=0;l->door=0;
    }else if(l->door&&inside(g,l->door,c->body.pos))l->room=l->door;
}
bool life_room_collision(const Game *g,const Creature *c){const ResidentLife *l=life_record(g,c);return l&&(l->room||l->door);}
float life_arrival_radius(const Game *g,const Creature *c,float normal){const ResidentLife *l=life_record(g,c);int h=g->households[c-g->creatures].home;return l&&(l->room||l->door||(valid_room(g,h)&&resident_schedule_kind(g,c)==0)||(valid_room(g,l->work)&&resident_schedule_kind(g,c)==1))?.28f:normal;}
bool life_door_occupied(const Game *g,int building,float radius){
    if(!valid_room(g,building+1))return false;Vec3 p=door_point(g,building+1,0);
    for(int i=0;i<g->creature_count;i++)if(citizen(&g->creatures[i])&&xzdist(g->creatures[i].body.pos,p)<radius)return true;
    return false;
}
void life_doors_step(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    bool requests[MAX_BUILDINGS]={0};
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
        if(!l||!valid_room(g,l->door))continue;
        if(xzdist(c->body.pos,door_point(g,l->door,0))<2.5f)requests[l->door-1]=true;
    }
    for(int j=0;j<g->building_count;j++){
        Building *b=&g->buildings[j];RoomDoorState *s=&g->room_doors[j];
        if(!room_door_valid(b)){g->life_auto_doors[j]=false;continue;}
        if(requests[j]){
            if(!s->initialized||s->seed!=b->seed)*s=(RoomDoorState){.initialized=true,.seed=b->seed,.side=1};
            if(!s->target_open){s->target_open=true;g->life_auto_doors[j]=true;}
        }else if(g->life_auto_doors[j]&&xzdist(g->hero.body.pos,door_point(g,j+1,0))>2&&
            !life_door_occupied(g,j,1.65f)){
            s->target_open=false;g->life_auto_doors[j]=false;
        }
    }
}
