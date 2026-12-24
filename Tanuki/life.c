#include "chronicle.h"
#include "life.h"
#include "city.h"
#include "community.h"
#include "economy.h"
#include "roads.h"
#include "resident_mind.h"
#include "village_plan.h"
#include "../Leaf/path.h"
#include "room_doors.h"
#include "ecology.h"
#include "reference_scenery.h"
#include "kinetics.h"
#include <stdio.h>
#include <string.h>
static bool citizen(const Creature *c){return c->alive&&c->citizen&&!c->soldier&&c->town>=0&&c->town<TOWN_COUNT;}
static ResidentLife *record(Game *g,Creature *c){return &g->life[c-g->creatures];}
const ResidentLife *life_record(const Game *g,const Creature *c){
    if(!citizen(c))return NULL;
    uintptr_t addr=(uintptr_t)c,base=(uintptr_t)g->creatures;
    if(addr<base||addr>=base+(size_t)g->creature_count*sizeof *c||(addr-base)%sizeof *c)return NULL;
    int i=(int)((addr-base)/sizeof *c);
    const ResidentLife *l=&g->life[i];return l->live&&l->seed==c->seed?l:NULL;
}
static uint32_t day(const Game *g){return (uint32_t)fmaxf(0,floorf(g->time/120));}
static bool valid_room(const Game *g,int slot){return slot>0&&slot<=g->building_count&&room_door_valid(&g->buildings[slot-1]);}
static bool valid_work(const Game *g,int slot,const Creature *c){return slot>0&&slot<=g->building_count&&g->buildings[slot-1].built&&g->buildings[slot-1].hp>0&&g->buildings[slot-1].town==c->town;}
enum { CP_HANDBORN=1,CP_MET=2,CP_FAVOR=4,CP_HEARD=8,CP_WITNESS=16 };
static bool cold_resident(const ColdCitizen *p,int t){return p->life.live&&!p->journey&&p->town==t;}
int life_cold_count(const Game *g,int town){
    int n=0;for(int i=0;i<g->cold_count;i++)n+=cold_resident(&g->cold_people[i],town);return n;
}
static ColdCitizen *cold_slot(Game *g){
    for(int i=0;i<g->cold_count;i++)if(!g->cold_people[i].life.live)return &g->cold_people[i];
    if(g->cold_count>=COLD_CITIZEN_LIMIT)return NULL;
    return &g->cold_people[g->cold_count++];
}
static ColdCitizen cold_pack(const Creature *c,ResidentLife life,ResidentMind mind,uint16_t home,uint32_t journey){
    return (ColdCitizen){.life=life,.mind=mind,.pos=c->body.pos,.yaw=c->yaw,.hp=c->hp,
        .journey=journey,.favor_baseline=c->favor_baseline,.last_chat_day=c->last_chat_day,.last_gift_day=c->last_gift_day,
        .name_key=c->name_key,.home=home,.relation=c->relation,.town=(uint8_t)c->town,.role=(uint8_t)c->role,
        .species=(uint8_t)c->species,.job=c->job,.temperament=c->temperament,.appearance=c->appearance,
        .social_stance=c->social_stance,.flags=(c->handborn?CP_HANDBORN:0)|(c->met?CP_MET:0)|
            (c->favor?CP_FAVOR:0)|(c->heard_news?CP_HEARD:0)|(c->magic_witness?CP_WITNESS:0)|((c->merit&7)<<5)};
}
static void cold_apply(const ColdCitizen *p,Creature *c){
    c->citizen=c->sapient=c->alive=true;c->species=(Species)p->species;c->town=p->town;c->role=p->role;
    c->seed=p->life.seed;c->name_key=p->name_key;c->job=p->job;c->temperament=p->temperament;
    c->appearance=p->appearance;c->relation=p->relation;c->last_chat_day=p->last_chat_day;c->last_gift_day=p->last_gift_day;
    c->handborn=(p->flags&CP_HANDBORN)!=0;c->met=(p->flags&CP_MET)!=0;c->favor=(p->flags&CP_FAVOR)!=0;
    c->heard_news=(p->flags&CP_HEARD)!=0;c->magic_witness=(p->flags&CP_WITNESS)!=0;c->merit=p->flags>>5;
    c->favor_baseline=p->favor_baseline;c->social_stance=p->social_stance;c->yaw=p->yaw;c->body.pos=p->pos;
    if(p->hp>0)c->hp=fminf(c->max_hp,p->hp);
}
/* A cold record is a resident just like an actor, not a second person. */
bool life_cold_snapshot(const ColdCitizen *p,Creature *out){
    if(!p||!p->life.live||p->journey||p->town>=TOWN_COUNT||!p->life.id)return false;
    *out=(Creature){0};cold_apply(p,out);return true;
}
/* Merge the census in original entity order, independent of slot reuse or
   whether a citizen is currently represented by a rendered actor. */
typedef struct {uint32_t order,seed;ResidentLife *life;uint16_t *home;Creature *active;ColdCitizen *cold;} CensusPerson;
static unsigned reference_census(Game *g,int town,CensusPerson *out,uint32_t exclude){
    unsigned n=0;
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];ResidentLife *l=&g->life[i];
        if(!life_record(g,c)||c->town!=town||c->seed==exclude)continue;
        out[n++]=(CensusPerson){resident_reference_identity(g,c,l),c->seed,l,&g->households[i].home,c,NULL};
    }
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen *p=&g->cold_people[i];if(!cold_resident(p,town)||p->life.seed==exclude)continue;
        Creature c={0};cold_apply(p,&c);
        out[n++]=(CensusPerson){resident_reference_identity(g,&c,&p->life),p->life.seed,&p->life,&p->home,NULL,p};
    }
    for(unsigned i=1;i<n;i++){CensusPerson p=out[i];unsigned j=i;
        while(j&&out[j-1].order>p.order){out[j]=out[j-1];j--;}out[j]=p;}
    return n;
}
static bool ref_home(const Game *g,int town,unsigned slot){
    return slot>0&&slot<=g->building_count&&g->buildings[slot-1].town==town&&
           g->buildings[slot-1].role==HOME&&room_door_valid(&g->buildings[slot-1]);
}
typedef struct {uint16_t id;float x,z;} SourceHomeDoor;
#include "r39_home_doors.h"
static Vec3 reference_birth_door(const Game *g,unsigned slot){
    uint32_t id=civic_source_building_id(g,(int)slot-1);
    for(unsigned i=0;i<sizeof source_home_doors/sizeof *source_home_doors;i++)
        if(source_home_doors[i].id==id)return V3(source_home_doors[i].x,0,source_home_doors[i].z);
    const Building *b=&g->buildings[slot-1];
    return room_world(b,V3(0,0,room_front(room_plan(b),false)+1.3f));
}
static void reference_family(Game *g,Creature *c,ResidentLife *l,uint32_t serial,bool child,uint16_t *home){
    uint32_t date=day(g);l->stage=child?LIFE_CHILD:LIFE_ADULT;
    l->born_day=child?date:UINT32_MAX;l->retire_day=date+70+serial%24;
    l->savings=0;*home=0;
    if(child){
        CensusPerson all[MAX_CREATURES+COLD_CITIZEN_LIMIT];
        unsigned n=reference_census(g,c->town,all,c->seed),count=0;
        for(unsigned i=0;i<n;i++)if(all[i].life->stage!=LIFE_CHILD)all[count++]=all[i];
        if(count){
            unsigned parent=serial%count;l->parent[0]=all[parent].seed;
            uint16_t h=*all[parent].home;
            for(unsigned i=0;i<count;i++)if(i!=parent&&*all[i].home==h){l->parent[1]=all[i].seed;break;}
            if(ref_home(g,c->town,h)){
                *home=h;c->body.pos=reference_birth_door(g,h);
            }
        }
        c->body.radius*=.68f;c->body.mass*=.65f;g->life_census[c->town].births++;
    }else g->life_census[c->town].settlers++;
    c->body.pos.y=terrain_height(g->terrain,c->body.pos.x,c->body.pos.z);
}
void life_reference_households(Game *g){
    uint8_t load[MAX_BUILDINGS]={0};
    for(int town=0;town<TOWN_COUNT;town++){
        CensusPerson people[MAX_CREATURES+COLD_CITIZEN_LIMIT];unsigned n=reference_census(g,town,people,0);
        unsigned slots[MAX_BUILDINGS],count=0;
        for(int k=0;k<g->building_count;k++)if(ref_home(g,town,k+1)){
            uint32_t id=civic_source_building_id(g,k);unsigned i=count++;
            while(i&&civic_source_building_id(g,slots[i-1]-1)>id){slots[i]=slots[i-1];i--;}
            slots[i]=k+1;
        }
        for(unsigned i=0;i<n;i++){
            CensusPerson *p=&people[i];unsigned h=*p->home;
            if(!ref_home(g,town,h)||load[h-1]>=4)*p->home=0;
            else load[h-1]++;
            if(p->active)g->households[p->active-g->creatures].seed=p->seed;
        }
        for(unsigned i=0;i<n;i++){
            CensusPerson *p=&people[i];if(*p->home)continue;
            unsigned h=0;
            if(p->life->parent[0])for(unsigned j=0;j<n;j++)if(people[j].seed==p->life->parent[0]){
                unsigned q=*people[j].home;if(ref_home(g,town,q)&&load[q-1]<4)h=q;break;
            }
            if(!h)for(unsigned j=0;j<count;j++)if(load[slots[j]-1]<4){h=slots[j];break;}
            if(h){*p->home=(uint16_t)h;load[h-1]++;}
        }
    }
}
static bool cold_new(Game *g,int town,int role,bool child){
    ColdCitizen *p=cold_slot(g);if(!p)return false;
    if(g->terrain->reference_grid){
        uint32_t serial=++g->source_life_serial;resident_reference_register(g,serial);
        Creature c=community_source_citizen_profile(g,town,role,serial);
        ResidentLife l={.seed=c.seed,.id=++g->life_serial,.live=true};uint16_t home=0;
        reference_family(g,&c,&l,serial,child,&home);
        *p=cold_pack(&c,l,(ResidentMind){0},home,0);return true;
    }
    Creature c=community_resident_profile(g,town,role);
    uint32_t id=++g->life_serial,date=day(g);
    c.seed=leaf_hash(c.seed^(id*0x9e3779b9u));c.name_key=(uint16_t)(((town+1)<<13)|(25+id%8150));
    ResidentLife l={.seed=c.seed,.id=id,.born_day=g->terrain->reference_grid&&!child?UINT32_MAX:date,.retire_day=date+(child?90:70+id%24),
        .stage=child?LIFE_CHILD:LIFE_ADULT,.live=true};
    uint16_t home=0;
    if(child){
        /* Select a stable adult across both the active and dormant census. */
        uint32_t parents[96];uint16_t homes[96];int n=0;
        for(int i=0;i<g->creature_count&&n<96;i++){
            const Creature *a=&g->creatures[i];const ResidentLife *q=life_record(g,a);
            if(q&&a->town==town&&q->stage!=LIFE_CHILD){parents[n]=a->seed;homes[n++]=g->households[i].home;}
        }
        for(int i=0;i<g->cold_count&&n<96;i++){
            const ColdCitizen *a=&g->cold_people[i];if(cold_resident(a,town)&&a->life.stage!=LIFE_CHILD){
                parents[n]=a->life.seed;homes[n++]=a->home;
            }
        }
        if(n){int parent=id%(unsigned)n;l.parent[0]=parents[parent];home=homes[parent];
            for(int k=0;k<n;k++)if(k!=parent&&home&&homes[k]==home){l.parent[1]=parents[k];break;}}
        g->life_census[town].births++;
    }else g->life_census[town].settlers++;
    *p=cold_pack(&c,l,(ResidentMind){0},home,0);return true;
}
void life_register_kind(Game *g,Creature *c,int role,bool newborn){
    if(!citizen(c))return;ResidentLife *l=record(g,c);
    uint32_t date=day(g),id=++g->life_serial;bool later=g->towns[c->town].turns>0;
    if(later&&g->terrain->reference_grid){
        uint32_t serial=++g->source_life_serial;resident_reference_register(g,serial);
        Creature profile=community_source_citizen_profile(g,c->town,role,serial);
        c->seed=profile.seed;c->name_key=profile.name_key;c->body.pos=profile.body.pos;
        c->job=profile.job;c->temperament=profile.temperament;c->appearance=profile.appearance;
        *l=(ResidentLife){.seed=c->seed,.id=id,.live=true};
        unsigned k=(unsigned)(c-g->creatures);g->life_journey[k]=0;
        uint16_t home=0;reference_family(g,c,l,serial,newborn,&home);
        g->households[k]=(Household){c->seed,home};
        return;
    }
    if(later)c->seed=leaf_hash(c->seed^(id*0x9e3779b9u));
    unsigned label=later?24+id%8150:(unsigned)role;
    c->name_key=(uint16_t)(((c->town+1)<<13)|(1+label));
    g->life_journey[c-g->creatures]=0;
    *l=(ResidentLife){.seed=c->seed,.id=id,.born_day=g->terrain->reference_grid&&later&&!newborn?UINT32_MAX:date,.retire_day=date+(later?70+id%24:65+(role*13)%45),.stage=LIFE_ADULT,.savings=later?0:2,.live=true};
    if(!later)return;
    int parent=-1,adults[MAX_CREATURES],count=0;
    if(newborn)for(int i=0;i<g->creature_count;i++){
        const Creature *p=&g->creatures[i];const ResidentLife *q=life_record(g,p);
        if(q&&q->stage!=LIFE_CHILD&&p!=c&&p->town==c->town&&g->households[i].home)adults[count++]=i;
    }
    if(count)parent=adults[id%(unsigned)count];
    if(newborn&&parent<0&&g->terrain->reference_grid){
        l->stage=LIFE_CHILD;l->retire_day=date+90;c->body.radius*=.68f;c->body.mass*=.65f;g->life_census[c->town].births++;return;
    }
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
    int n=0;for(int i=0;i<g->creature_count;i++)n+=citizen(&g->creatures[i])&&g->creatures[i].town==town;return n+life_cold_count(g,town);
}
int life_next_role(const Game *g,int town){
    bool roles[96]={0};
    for(int i=0;i<g->creature_count;i++){const Creature *c=&g->creatures[i];
        if(citizen(c)&&c->town==town&&c->role>=0&&c->role<96)roles[c->role]=true;}
    for(int i=0;i<g->cold_count;i++){const ColdCitizen *p=&g->cold_people[i];if(cold_resident(p,town)&&p->role<96)roles[p->role]=true;}
    for(int r=0;r<96;r++)if(!roles[r])return r;
    return -1;
}
static void memorial(Game *g,const Creature *c,const ResidentLife *l){
    chronicle_person_depart(g,c,l->id,true);g->life_census[c->town].deaths++;
    LifeMemorial *m=&g->life_memorial[g->life_memorial_cursor];
    *m=(LifeMemorial){.id=l->id,.seed=c->seed,.parent={l->parent[0],l->parent[1]},.day=day(g),.name_key=c->name_key,.town=(uint8_t)c->town,.stage=l->stage};
    g->life_memorial_cursor=(g->life_memorial_cursor+1)%LIFE_MEMORIAL_LIMIT;
    if(g->life_memorial_count<LIFE_MEMORIAL_LIMIT)g->life_memorial_count++;
}
void life_depart(Game *g,Creature *c,bool dead){
    ResidentLife *l=record(g,c);
    if(!l->live||l->seed!=c->seed||c->town<0||c->town>=TOWN_COUNT)return;
    if(dead)memorial(g,c,l);
    else g->life_census[c->town].departures++;
    l->live=false;l->room=l->door=l->work=0;
    g->life_journey[c-g->creatures]=0;
    g->households[c-g->creatures]=(Household){0};
}
void life_cold_depart(Game *g,ColdCitizen *p,bool dead){
    Creature c;if(!life_cold_snapshot(p,&c))return;
    if(dead)memorial(g,&c,&p->life);
    else g->life_census[p->town].departures++;
    p->life.live=false;p->life.room=p->life.door=p->life.work=0;p->home=0;p->journey=0;
    g->cold_routes[p-g->cold_people]=(ResidentRoute){0};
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
            uint32_t id=l?(g->terrain->reference_grid?resident_reference_identity(g,c,l):l->id):0;
            if(l&&c->town==town&&id>=last){at=i;last=id;}
        }
        int cold=-1;
        for(int i=0;i<g->cold_count;i++){
            ColdCitizen *p=&g->cold_people[i];if(!cold_resident(p,town))continue;
            Creature c={0};cold_apply(p,&c);uint32_t id=g->terrain->reference_grid?resident_reference_identity(g,&c,&p->life):p->life.id;
            if(id>last){last=id;cold=i;}
        }
        if(cold>=0){
            ColdCitizen *p=&g->cold_people[cold];
            if(k<deaths)life_cold_depart(g,p,true);
            else {p->journey=UINT32_MAX;p->home=0;p->life.room=p->life.door=p->life.work=0;g->life_census[town].departures++;}
            continue;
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
        int cold=-1;
        for(int i=0;i<g->cold_count;i++){ColdCitizen *p=&g->cold_people[i];if(p->life.live&&p->journey==UINT32_MAX&&p->town==origin&&p->life.id<id){cold=i;id=p->life.id;}}
        if(cold>=0)g->cold_people[cold].journey=journey;
        else if(at>=0)g->life_journey[at]=journey;else break;
    }
}
const Creature *life_journey_person(const Game *g,uint32_t journey,int index){
    if(!journey||journey==UINT32_MAX)return NULL;
    for(int i=0;i<g->creature_count;i++)if(g->life_journey[i]==journey&&index--==0)return &g->creatures[i];
    return NULL;
}
bool life_journey_snapshot(const Game *g,uint32_t journey,int index,Creature *out,float *stature){
    if(!journey||journey==UINT32_MAX||index<0)return false;
    for(int i=0;i<g->creature_count;i++)if(g->life_journey[i]==journey&&index--==0){
        *out=g->creatures[i];out->alive=true;const ResidentLife *l=&g->life[i];
        if(stature)*stature=l->stage==LIFE_CHILD?(g->terrain->reference_grid?.63f:.65f):l->stage==LIFE_ELDER&&!g->terrain->reference_grid?.94f:1;return true;
    }
    for(int i=0;i<g->cold_count;i++){const ColdCitizen *p=&g->cold_people[i];if(p->life.live&&p->journey==journey&&index--==0){
        *out=(Creature){0};cold_apply(p,out);
        if(stature)*stature=p->life.stage==LIFE_CHILD?.65f:p->life.stage==LIFE_ELDER?.94f:1;return true;
    }}
    return false;
}
void life_arrive_refugees(Game *g,uint32_t journey,int dest,Vec3 p){
    for(int i=0;i<g->creature_count;i++)if(g->life_journey[i]==journey){
        Creature *c=&g->creatures[i];ResidentLife *l=&g->life[i];
        int role=life_next_role(g,dest);if(role>=0)c->role=role;
        c->town=dest;c->alive=true;c->hostile=false;c->body.pos=p;c->body.velocity=V3(0,0,0);
        if(!g->terrain->reference_grid)c->body.pos.x+=.6f*(i%3);c->body.pos.y=terrain_height(g->terrain,c->body.pos.x,c->body.pos.z);
        l->room=l->door=l->work=0;g->households[i]=(Household){0};g->life_journey[i]=0;
    }
    for(int i=0;i<g->cold_count;i++){ColdCitizen *c=&g->cold_people[i];if(c->life.live&&c->journey==journey){
        int role=life_next_role(g,dest);if(role>=0)c->role=(uint8_t)role;
        c->town=(uint8_t)dest;c->journey=0;c->pos=p;c->home=0;c->life.room=c->life.door=c->life.work=0;
    }}
}
const LifeMemorial *life_remembered(const Game *g,uint32_t id){
    if(!id)return NULL;for(int i=0;i<g->life_memorial_count;i++)if(g->life_memorial[i].id==id)return &g->life_memorial[i];return NULL;
}
/* First refugee in the source entity ordering, not the aggregate donor town. */
static bool reference_receive(Game *g,int town){
    int active=-1,cold=-1;uint32_t lowest=UINT32_MAX;
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];ResidentLife *l=&g->life[i];
        if(g->life_journey[i]!=UINT32_MAX||!l->live||c->town<0||c->town==town||
           town_defs[c->town].human!=town_defs[town].human)continue;
        uint32_t id=resident_reference_identity(g,c,l);
        if(id<lowest){lowest=id;active=i;}
    }
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey!=UINT32_MAX||p->town==town||
           town_defs[p->town].human!=town_defs[town].human)continue;
        Creature c={0};cold_apply(p,&c);uint32_t id=resident_reference_identity(g,&c,&p->life);
        if(id<lowest){lowest=id;cold=i;}
    }
    if(cold<0&&active<0)return false;
    uint32_t journey=++g->refugee_serial;
    if(!journey||journey==UINT32_MAX)journey=g->refugee_serial=1;
    if(cold>=0){g->cold_people[cold].journey=journey;g->cold_routes[cold]=(ResidentRoute){0};}
    else {g->life_journey[active]=journey;g->resident_routes[active]=(ResidentRoute){0};}
    Vec3 p=village_world(town,0,-51);p.y=terrain_height(g->terrain,p.x,p.z);
    life_arrive_refugees(g,journey,town,p);return true;
}
void life_reference_outgoing(Game *g,int town){
    int n=life_citizen_count(g,town);
    /* Production already removes its exact losses; allow vacancies for incoming residents. */
    if(n>g->towns[town].population){int excess=n-g->towns[town].population;
        life_remove_people(g,town,excess,0);g->economy[town].displaced+=excess;g->economy[town].refugees+=excess;}
}
void life_reconcile_town(Game *g,int town){
    Town *v=&g->towns[town];int n=life_citizen_count(g,town),target=v->destroyed&&!g->terrain->reference_grid?0:v->population;
    if(n>target){
        int excess=n-target;
        life_remove_people(g,town,excess,0);
        g->economy[town].displaced+=excess;g->economy[town].refugees+=excess;
        n=target;
    }
    int occupied=0;
    for(int i=0;i<g->creature_count;i++)occupied+=g->creatures[i].alive||g->life_journey[i]!=0;
    while(n<target){
        int role=life_next_role(g,town);if(role<0)break;
        bool immigrant=g->terrain->reference_grid&&g->source_immigrants[town]>0;
        if(immigrant&&reference_receive(g,town)){g->source_immigrants[town]--;n++;continue;}
        bool born=!immigrant&&g->civic_birth_due[town]>0;
        if(occupied<MAX_CREATURES-24){
            if(!community_spawn_resident_kind(g,town,role,born))break;occupied++;
        }else if(!cold_new(g,town,role,born))break;
        if(immigrant)g->source_immigrants[town]--;
        if(born)g->civic_birth_due[town]--;
        n++;
    }
    if(n>=target)g->source_immigrants[town]=0;
}
static bool stream_protected(const Game *g,int i){
    const Creature *c=&g->creatures[i];
    if(!life_record(g,c)||c->role<6||c->met||c->favor||c->hostile||c->magic_witness)return true;
    if(c->town<0)return true;
    /* Source builders are tied to living IDs and work in either census;
       only the legacy simulation requires pinning their actor slots. */
    if(!g->terrain->reference_grid){
        if(g->city_projects[c->town].active&&g->city_projects[c->town].builder==i+1)return true;
        if(g->civic_roads[c->town].active&&g->civic_roads[c->town].builder==i+1)return true;
    }
    for(int j=0;j<2;j++)if(g->polity.research[c->town].tech[j].researcher==c->seed)return true;
    return false;
}
void life_stream(Game *g){
    if((g->mode!=STORY&&g->mode!=SANDBOX)||g->time<g->cold_stream_at)return;
    g->cold_stream_at=g->time+.5f;
    int candidate=-1;float near=85;
    for(int i=0;i<g->cold_count;i++){ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey)continue;
        float dist=xzdist(p->pos,g->hero.body.pos);if(dist<near){near=dist;candidate=i;}}
    if(candidate<0)return;
    int occupied=0;for(int i=0;i<g->creature_count;i++)occupied+=g->creatures[i].alive||g->life_journey[i]!=0;
    ColdCitizen *p=&g->cold_people[candidate];
    if(occupied>=MAX_CREATURES-24){
        int far=-1;float far_distance=160;
        for(int i=0;i<g->creature_count;i++)if(!stream_protected(g,i)){
            float d=xzdist(g->hero.body.pos,g->creatures[i].body.pos);if(d>far_distance){far=i;far_distance=d;}
        }
        if(far<0)return;
        /* Swap in place: no extra storage or actor count. The two
         * identities retain their own life, home and social memory. */
        ColdCitizen incoming=*p;ResidentRoute incoming_route=g->cold_routes[candidate];Creature *c=&g->creatures[far];
        g->cold_routes[candidate]=g->resident_routes[far];
        *p=cold_pack(c,g->life[far],g->resident_minds[far],g->households[far].home,0);
        c->alive=false;g->life[far]=(ResidentLife){0};g->households[far]=(Household){0};
        Creature *active=game_spawn_existing(g,(Species)incoming.species,incoming.pos,false,true,incoming.town);
        if(!active){*p=incoming;return;} /* slot was just released */
        int i=(int)(active-g->creatures);cold_apply(&incoming,active);
        g->life[i]=incoming.life;g->resident_routes[i]=incoming_route;g->resident_minds[i]=incoming.mind;g->households[i]=(Household){active->seed,incoming.home};
        if(incoming.life.stage==LIFE_CHILD){active->body.radius*=.68f;active->body.mass*=.65f;}
    }else{
        Creature *active=game_spawn_existing(g,(Species)p->species,p->pos,false,true,p->town);if(!active)return;
        int i=(int)(active-g->creatures);cold_apply(p,active);
        g->life[i]=p->life;g->resident_routes[i]=g->cold_routes[candidate];g->resident_minds[i]=p->mind;g->households[i]=(Household){active->seed,p->home};
        if(p->life.stage==LIFE_CHILD){active->body.radius*=.68f;active->body.mass*=.65f;}
        p->life.live=false;g->cold_routes[candidate]=(ResidentRoute){0};
    }
    city_households(g);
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
    const ResidentLife *l=life_record(g,c);return !l?1:l->stage==LIFE_CHILD?(g->terrain->reference_grid?.63f:.65f):l->stage==LIFE_ELDER&&!g->terrain->reference_grid?.94f:1;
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
/* Source age stage is a classification, not a death timer.  The native
   birth marker (retire=born+90) survives streaming and old saves. */
static void reference_needs(ResidentLife *l,float now,int civic_status,int activity,bool born){
    uint32_t date=(uint32_t)fmaxf(0,floorf(now/120.f));
    l->stage=born?(date<l->born_day+6?LIFE_CHILD:date>=l->born_day+90?LIFE_ELDER:LIFE_ADULT):
        date>=l->retire_day?LIFE_ELDER:LIFE_ADULT;
    bool shortage=civic_status==CIVIC_SHORTAGE||civic_status==CIVIC_STATE_FAMINE||civic_status==CIVIC_RUINED;
    float phase=fmodf(now,120.f)/120.f;
    bool rest=phase>.83f||phase<.19f||activity==0;
    l->hunger=(uint8_t)clampf(l->hunger+(shortage?2:-2),0,12);
    l->fatigue=(uint8_t)clampf(l->fatigue+(rest?-3:1),0,12);
    if(!shortage&&activity==1&&l->stage!=LIFE_CHILD&&l->savings<500)l->savings++;
}
static bool reference_born(const ResidentLife *l,const Creature *c){
    return l->born_day!=UINT32_MAX&&(l->stage==LIFE_CHILD||
        (c&&resident_source_serial(c)>0)||l->retire_day==l->born_day+90);
}
void life_reference_needs(ResidentLife *l,float now,int civic_status,int activity){
    reference_needs(l,now,civic_status,activity,reference_born(l,NULL));
}
typedef struct {uint32_t id;uint16_t slot;} LifeWorkSite;
typedef struct {LifeWorkSite sites[MAX_BUILDINGS];unsigned count;} LifeWorkList;
static int site_kind(int job){
    switch(job){case JOB_GARDEN:return FARM;case JOB_MARKET:return SHOP;case JOB_HALL:return HALL;case JOB_WORKSHOP:return WORKSHOP;default:return -1;}
}
static void reference_work_index(const Game *g,LifeWorkList list[TOWN_COUNT][4]){
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];
        int kind=b->role==FARM?0:b->role==SHOP?1:b->role==HALL?2:b->role==WORKSHOP?3:-1;
        if(kind<0||!b->built||b->hp<=0||b->town<0||b->town>=TOWN_COUNT)continue;
        LifeWorkList *l=&list[b->town][kind];LifeWorkSite s={civic_source_building_id(g,i),(uint16_t)(i+1)};
        unsigned k=l->count++;while(k&&l->sites[k-1].id>s.id){l->sites[k]=l->sites[k-1];k--;}l->sites[k]=s;
    }
}
static uint16_t reference_work(const Game *g,const LifeWorkList list[TOWN_COUNT][4],const Creature *c,const ResidentLife *l){
    int role=site_kind(c->job),kind=role==FARM?0:role==SHOP?1:role==HALL?2:role==WORKSHOP?3:-1;
    if(kind<0)return 0;
    const LifeWorkList *a=&list[c->town][kind];return a->count?a->sites[resident_reference_identity(g,c,l)%a->count].slot:0;
}
static void reference_needs_tick(Game *g){
    LifeWorkList list[TOWN_COUNT][4]={0};reference_work_index(g,list);
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];if(!life_record(g,c))continue;
        ResidentLife *l=&g->life[i];int prev=l->stage;
        reference_needs(l,g->time,g->civic_status[c->town],resident_mind_activity(g,c,l),reference_born(l,c));
        if(prev==LIFE_CHILD&&l->stage!=LIFE_CHILD){c->body.radius/=.68f;c->body.mass/=.65f;}
        if(prev!=LIFE_ELDER&&l->stage==LIFE_ELDER)g->life_census[c->town].elders++;
        l->work=reference_work(g,list,c,l);
    }
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey)continue;
        Creature c={0};cold_apply(p,&c);ResidentLife *l=&p->life;int prev=l->stage;
        if(p->mind.id!=l->id){p->mind=(ResidentMind){0};p->mind.id=l->id;p->mind.last_alarm=-100;}
        int activity=p->mind.activity_valid?p->mind.activity:resident_reference_activity(g,&c,l);
        reference_needs(l,g->time,g->civic_status[p->town],activity,reference_born(l,&c));
        if(prev!=LIFE_ELDER&&l->stage==LIFE_ELDER)g->life_census[p->town].elders++;
        l->work=reference_work(g,list,&c,l);
    }
}
void life_needs_tick(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;life_restore(g);if(g->terrain->reference_grid){reference_needs_tick(g);return;}uint32_t date=day(g);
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
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey)continue;
        ResidentLife *l=&p->life;Town *v=&g->towns[p->town];
        if(l->stage==LIFE_CHILD&&date>=l->born_day+6)l->stage=LIFE_ADULT;
        if(l->stage==LIFE_ADULT&&date>=l->retire_day){l->stage=LIFE_ELDER;g->life_census[p->town].elders++;}
        if(l->stage==LIFE_ELDER&&date>=l->retire_day+25){
            Creature c={0};cold_apply(p,&c);memorial(g,&c,l);l->live=false;if(v->population>0)v->population--;continue;
        }
        bool shortfall=g->economy[p->town].deficit>0||v->hunger>=CIVIC_FAMINE||v->destroyed;
        float phase=fmodf(g->time+.8f*(l->id%7),120.f)/120.f;
        bool rest=phase>.82f||phase<.22f||l->fatigue>=9;
        bool work=!rest&&l->hunger<6&&l->stage!=LIFE_CHILD&&phase<.72f&&!(phase>.48f&&phase<.56f);
        l->hunger=(uint8_t)clampf(l->hunger+(shortfall?2:-2),0,12);
        l->fatigue=(uint8_t)clampf(l->fatigue+(rest?-3:1),0,12);
        if(work&&!shortfall&&l->savings<500)l->savings++;
        Creature c={0};cold_apply(p,&c);
        if(!valid_work(g,l->work,&c))l->work=find_work(g,&c);
    }

}
static Vec3 source_village_local(int town,Vec3 p){
    Vec3 center=town_defs[town].pos;float yaw=village_yaw(town),cs=cosf(yaw),sn=sinf(yaw);
    float x=p.x-center.x,z=p.z-center.z;
    return V3((x*cs-z*sn)/1.5f,0,(x*sn+z*cs)/1.5f);
}
static Vec3 source_village_world(int town,Vec3 p){
    Vec3 center=town_defs[town].pos;float yaw=village_yaw(town),cs=cosf(yaw),sn=sinf(yaw);
    return V3(center.x+1.5f*p.x*cs+1.5f*p.z*sn,0,center.z-1.5f*p.x*sn+1.5f*p.z*cs);
}
int life_reference_route_local(int town,Vec3 start,Vec3 local_goal,Vec3 points[5]){
    static const float lanes[]={-37,-18.5f,0,18.5f,37};
    static const float crosses[]={-49,-37,-22,0,22,37,49};
    int count=leaf_orthogonal_route(source_village_local(town,start),local_goal,lanes,5,crosses,7,points);
    for(int i=0;i<count;i++)points[i]=source_village_world(town,points[i]);
    return count;
}
int life_reference_route(int town,Vec3 start,Vec3 goal,Vec3 points[5]){
    return life_reference_route_local(town,start,source_village_local(town,goal),points);
}
ResidentRoute *life_reference_route_state(Game *g,const Creature *c){
    const ResidentLife *l=life_record(g,c);if(!l)return NULL;
    ResidentRoute *r=&g->resident_routes[c-g->creatures];
    if(r->life_id!=l->id||r->count>5||r->next>r->count){*r=(ResidentRoute){.life_id=l->id,.last_update=g->time-1};}
    return r;
}
static Vec3 reference_waypoint(Game *g,const Creature *c,ResidentRoute *r,Vec3 goal,int activity){
    if(!r)return goal;
    if(!r->ready||r->activity!=activity||xzdist(r->target,goal)>.15f||r->stuck>1.5f||
        (r->next==r->count&&xzdist(goal,c->body.pos)>.35f)){
        Vec3 local=resident_reference_local_target(c,activity);
        if(xzdist(source_village_world(c->town,local),goal)<.025f)
            r->count=(uint8_t)life_reference_route_local(c->town,c->body.pos,local,r->points);
        else r->count=(uint8_t)life_reference_route(c->town,c->body.pos,goal,r->points);
        r->next=0;r->stuck=0;r->activity=(uint8_t)activity;r->target=goal;r->ready=true;
    }
    while(r->next<r->count&&xzdist(c->body.pos,r->points[r->next])<.30f)r->next++;
    r->target=goal;Vec3 q=r->next<r->count?r->points[r->next]:goal;
    q.y=terrain_height(g->terrain,q.x,q.z);return q;
}
Vec3 life_reference_waypoint(Game *g,const Creature *c,Vec3 goal,int activity){
    return reference_waypoint(g,c,life_reference_route_state(g,c),goal,activity);
}
float life_reference_delta(float distance,bool critical,float elapsed,float dt,unsigned id,bool mobile){
    bool near=distance<82;
    if(!near)return elapsed>=.75f+.12f*(id%4)?fminf(elapsed,1.2f):0;
    if(critical)return dt;
    float cadence=distance<=(mobile?14.f:40.f)?dt:distance<(mobile?35.f:60.f)?
        (mobile?.12f:.08f):(mobile?.25f:.12f);
    if(cadence==dt)return dt;
    return elapsed>=cadence||elapsed>=.75f+.12f*(id%4)?fminf(elapsed,1.2f):0;
}
static Vec3 door_point(const Game *g,int slot,float offset){
    const Building *b=&g->buildings[slot-1];RoomPlan p=room_plan(b);Vec3 q=room_world(b,V3(0,0,room_front(p,false)+offset*(p.source?p.sz:1)));
    q.y=terrain_height(g->terrain,q.x,q.z);return q;
}
static bool inside(const Game *g,int slot,Vec3 p){
    if(!valid_room(g,slot))return false;const Building *b=&g->buildings[slot-1];
    return room_contains(room_plan(b),false,room_local(b,p),.05f);
}
static Vec3 route_room(Game *g,Creature *c,ResidentLife *l,uint16_t home,Vec3 goal,int activity){
    int target=0;
    if(activity==0){if(valid_room(g,home))target=home;}
    else if(activity==1&&valid_room(g,l->work)&&xzdist(goal,door_point(g,l->work,1.5f))<4)
        target=l->work;
    if(!valid_room(g,l->room))l->room=0;
    if(l->room&&l->room!=target){
        int old=l->room;l->door=old;
        return door_point(g,old,room_is_source(&g->buildings[old-1])?1.05f:1.2f);
    }
    if(!target){l->door=0;return goal;}
    bool source=room_is_source(&g->buildings[target-1]);Vec3 outside=door_point(g,target,source?1.05f:1.12f);
    if(l->room==target||l->door==target||xzdist(outside,c->body.pos)<.7f||inside(g,target,c->body.pos)){
        l->door=target;
        if(room_door_angle(g,&g->buildings[target-1])<1.20f&&
            room_door_angle(g,&g->buildings[target-1])> -1.20f&&!inside(g,target,c->body.pos))return outside;
        const Building *b=&g->buildings[target-1];RoomPlan p=room_plan(b);
        float ix=source?.32f*((int)(resident_reference_identity(g,c,l)%5)-2)*p.sx:(int)(l->id%3)-1;
        float iz=room_front(p,false)-2.0f*(source?p.sz:1);
        Vec3 q=room_world(b,V3(ix,0,iz));
        if(!source&&!inside(g,target,c->body.pos))q=room_world(b,V3(0,0,iz));
        q.y=b->pos.y+p.deck+(p.source?.035f*p.sy:0);
        if(xzdist(c->body.pos,q)<.45f&&inside(g,target,c->body.pos))l->door=0;
        return q;
    }
    return outside;
}
Vec3 life_route(Game *g,Creature *c,Vec3 goal,int activity){
    if(!life_record(g,c))return goal;
    return route_room(g,c,record(g,c),g->households[c-g->creatures].home,goal,activity);
}
static void room_update(Game *g,Creature *c,ResidentLife *l){
    if(l->room&&!inside(g,l->room,c->body.pos)&&xzdist(c->body.pos,door_point(g,l->room,1.2f))<.7f){
        l->room=0;l->door=0;
    }else if(l->door&&inside(g,l->door,c->body.pos))l->room=l->door;
}
void life_room_update(Game *g,Creature *c){
    if(life_record(g,c))room_update(g,c,record(g,c));
}
/* The archived source uses authored local margins, not scaled metres.
   Halls have different X/Z scales; test in their true local coordinates. */
static bool source_room_contains(const Building *b,Vec3 world,float margin){
    RoomPlan p=room_plan(b);
    Vec3 q=room_local(b,world);
    if(!p.source)return room_contains(p,false,q,margin);
    float w=2*p.w/p.sx,d=2*p.d/p.sz;
    q.x/=p.sx;q.z/=p.sz;
    if(!p.round)return fabsf(q.x)<=.5f*w+margin&&fabsf(q.z)<=.5f*d+margin;
    float limit=.5f*cosf(LEAF_PI/p.sides)+margin/fminf(w,d);
    for(unsigned i=0;i<p.sides;i++){
        float a=LEAF_TAU*i/p.sides;
        if(q.x/w*sinf(a)+q.z/d*cosf(a)>limit)return false;
    }
    return true;
}
static Vec3 source_room_destination(const Game *g,int slot,uint32_t id){
    const Building *b=&g->buildings[slot-1];RoomPlan p=room_plan(b);
    Vec3 q=room_world(b,V3(.32f*((int)(id%5)-2)*(p.source?p.sx:1),0,room_front(p,false)-2*(p.source?p.sz:1)));
    q.y=terrain_height(g->terrain,q.x,q.z);return q;
}
static void source_lift(const Game *g,Creature *c,int slot){
    float ground=terrain_height(g->terrain,c->body.pos.x,c->body.pos.z);
    c->body.pos.y=ground;
    if(!valid_room(g,slot))return;
    const Building *b=&g->buildings[slot-1];RoomPlan p=room_plan(b);
    if(source_room_contains(b,c->body.pos,.05f))
        c->body.pos.y=fmaxf(ground,b->pos.y+p.deck+(p.source?.035f*p.sy:0));
}
/* Original frontier-move uses an endpoint circle resolver at radius .24.
   Never steer a civilian via the hero's wider swept wall/animated leaf. */
static void source_frontier_walk(Game *g,Creature *c,Vec3 goal,float dt,float speed){
    Vec3 start=c->body.pos,d=vsub(goal,start);d.y=0;
    float distance=vlen(d);if(distance<.15f)return;
    Vec3 q=vadd(start,vmul(d,fminf(distance,speed*dt)/distance));
    q=source_world_sweep(g,q,V3(0,0,0),.24f).pos;
    float ground=terrain_height(g->terrain,q.x,q.z);
    if(ground< -1.2f)return;
    c->yaw=atan2f(d.x,d.z);q.y=ground;c->body.pos=q;
}
static void source_street_walk(Game *g,Creature *c,ResidentRoute *r,Vec3 goal,int activity,float dt,float speed){
    Vec3 before=c->body.pos,q=reference_waypoint(g,c,r,goal,activity);
    source_frontier_walk(g,c,q,dt,speed);
    if(xzdist(before,q)>.35f&&xzdist(before,c->body.pos)<.002f)r->stuck+=dt;else r->stuck=0;
}
static bool first_friend_position(const Game *g,const Creature *c,const ResidentMind *m,Vec3 *out){
    /* Source picks the first qualifying live contact, including an indoor
       friend. An indoor/far first friend does not fall through to another. */
    for(int k=0;k<5;k++){
        const ResidentContact *q=&m->contacts[k];if(q->strength<2||!q->id)continue;
        for(int i=0;i<g->creature_count;i++){
            const Creature *f=&g->creatures[i];const ResidentLife *v=life_record(g,f);
            if(v&&v->id==q->id&&f->town==c->town){if(v->room)return false;*out=f->body.pos;return xzdist(c->body.pos,*out)<30;}
        }
        for(int i=0;i<g->cold_count;i++){
            const ColdCitizen *p=&g->cold_people[i];
            if(cold_resident(p,c->town)&&p->life.id==q->id){if(p->life.room)return false;*out=p->pos;return xzdist(c->body.pos,*out)<30;}
        }
    }
    return false;
}
static void source_resident_walk(Game *g,Creature *c,ResidentLife *l,ResidentRoute *r,ResidentMind *m,
                                 const ColdCitizen *cold,uint16_t home,float span,float speed){
    if(m->id!=l->id)*m=(ResidentMind){.id=l->id,.last_alarm=-100};
    uint32_t id=resident_reference_identity(g,c,l);
    Vec3 start=c->body.pos;
    int steps=(int)fmaxf(1,ceilf(span/.24f));
    float dt=span/steps;
    for(int i=0;i<steps;i++){
        if(!valid_room(g,l->room))l->room=0;
        if(!valid_room(g,l->door))l->door=0;
        int activity=resident_reference_activity(g,c,l);
        const CitizenInjury *inj=ecology_citizen_injury(g,l->id);
        bool fleeing=inj&&inj->until>g->time&&!l->room;
        m->activity=(uint8_t)(fleeing?4:activity);m->activity_valid=1;
        if(fleeing||(m->panic_until>g->time&&!l->room&&!l->door)){
            Vec3 goal=m->panic_goal;
            if(fleeing){Vec3 d=vsub(c->body.pos,inj->threat);d.y=0;goal=vadd(c->body.pos,vmul(vunit(d),8));}
            r->ready=false;l->door=0;
            source_frontier_walk(g,c,goal,dt,speed);continue;
        }
        /* Frontier villagers react to the separate short civilian alarm;
           military aggression has its own 50-second clock. Friends instead
           greet the player without rerouting their scheduled destination. */
        float pd=xzdist(c->body.pos,g->hero.body.pos);
        bool near=pd<2.4f,alarm=g->source_claw_alarm[c->town]>0&&g->time<g->source_claw_alarm[c->town]+6.8f&&pd<12.f;
        float courage=resident_source_courage(c);
        bool brave=courage>.75f&&!strcmp(resident_job(c),"Watch");
        if(!l->room&&((alarm&&!brave)||(near&&c->relation<=-12))){
            Vec3 d=vsub(c->body.pos,g->hero.body.pos);d.y=0;
            m->activity=4;r->ready=false;l->door=0;
            source_frontier_walk(g,c,vadd(c->body.pos,vmul(vunit(d),6)),dt,2.4f+.8f*(1.f-courage));
            continue;
        }
        if(near&&!alarm&&(c->relation>=25||(g->towns[c->town].trust>=10&&resident_culture_sociability(c)>.76f))){
            Vec3 d=vsub(g->hero.body.pos,c->body.pos);c->yaw=atan2f(d.x,d.z);m->activity=2;r->ready=false;
            continue;
        }
        if(alarm&&brave){activity=4;m->activity=4;}
        int target=0;Vec3 work_goal={0};
        bool project=false;
        if(activity==1){
            project=cold?(city_cold_worker_goal(g,cold,&work_goal)||civic_road_cold_worker_goal(g,cold,&work_goal)):
                         (city_worker_goal(g,c,&work_goal)||civic_road_worker_goal(g,c,&work_goal));
            if(!project&&valid_work(g,l->work,c))target=l->work;
        }else if(activity==0&&valid_room(g,home))target=home;
        int building=valid_room(g,target)?target:0;
        if(l->room&&l->room!=building){
            int old=l->room;
            Vec3 door=door_point(g,old,1.05f);
            r->ready=false;l->door=(uint16_t)old;
            source_frontier_walk(g,c,door,dt,speed);
            if(xzdist(c->body.pos,door)<.45f){l->room=l->door=0;source_lift(g,c,0);}
            else source_lift(g,c,old);
            continue;
        }
        if(building){
            const Building *b=&g->buildings[building-1];
            Vec3 door=door_point(g,building,1.05f);
            bool approach=source_room_contains(b,c->body.pos,.04f)||l->door==building||xzdist(c->body.pos,door)<.65f;
            if(approach){
                Vec3 inside_goal=source_room_destination(g,building,id);
                r->ready=false;
                source_frontier_walk(g,c,inside_goal,dt,speed);
                bool entered=source_room_contains(b,c->body.pos,-.08f);
                l->room=entered?(uint16_t)building:0;
                l->door=xzdist(c->body.pos,inside_goal)<.45f?0:(uint16_t)building;
                if(entered)source_lift(g,c,building);
            }else source_street_walk(g,c,r,door,activity,dt,speed);
            continue;
        }
        l->room=l->door=0;
        Vec3 local=resident_reference_local_target(c,activity),goal=village_world(c->town,local.x,local.z);
        if(activity==2){
            Vec3 peer;
            if(first_friend_position(g,c,m,&peer)){Vec3 d=vsub(c->body.pos,peer);d.y=0;goal=vadd(peer,vmul(vunit(d),.9f));}
        }
        if(project)goal=work_goal;
        else if(target&&activity==1){
            const Building *b=&g->buildings[target-1];Vec3 d=vsub(town_defs[c->town].pos,b->pos);d.y=0;goal=vadd(b->pos,vmul(vunit(d),4.5f));
        }
        source_street_walk(g,c,r,goal,activity,dt,speed);
    }
    r->last_update=g->time;
    r->motor=span>0?vmul(vsub(c->body.pos,start),1/span):V3(0,0,0);
    c->body.velocity=r->motor;c->body.grounded=true;
}
void life_reference_move(Game *g,Creature *c,float span,float speed){
    if(!g->terrain->reference_grid||!life_record(g,c)||span<=0)return;
    int i=c-g->creatures;ResidentRoute *r=life_reference_route_state(g,c);
    source_resident_walk(g,c,&g->life[i],r,&g->resident_minds[i],NULL,g->households[i].home,span,speed);
}
/* The same source walk and door state is used by dormant residents even
   while outside the render actor budget. */
void life_cold_step(Game *g,float dt){
    if(!g->terrain->reference_grid||(g->mode!=STORY&&g->mode!=SANDBOX))return;
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey||p->town>=TOWN_COUNT)continue;
        ResidentLife *l=&p->life;ResidentRoute *r=&g->cold_routes[i];
        if(r->life_id!=l->id||r->count>5||r->next>r->count)*r=(ResidentRoute){.life_id=l->id,.last_update=g->time-1};
        Creature c={0};cold_apply(p,&c);c.body.radius=.24f;c.body.grounded=true;
        uint32_t id=resident_reference_identity(g,&c,l);
        const CitizenInjury *inj=ecology_citizen_injury(g,l->id);
        bool fleeing=inj&&inj->until>g->time&&!l->room;
#ifdef __ANDROID__
        bool mobile=true;
#else
        bool mobile=false;
#endif
        float span=life_reference_delta(xzdist(p->pos,g->hero.body.pos),fleeing,g->time-r->last_update,dt,id,mobile);
        if(span<=0)continue;
        float speed=fleeing?3.8f:resident_walk_speed(g,&c)*(l->stage==LIFE_CHILD?.82f:1);
        source_resident_walk(g,&c,l,r,&p->mind,p,p->home,span,speed);
        p->pos=c.body.pos;p->yaw=c.yaw;
    }
}
bool life_room_collision(const Game *g,const Creature *c){const ResidentLife *l=life_record(g,c);return l&&(l->room||l->door);}
float life_arrival_radius(const Game *g,const Creature *c,float normal){const ResidentLife *l=life_record(g,c);int h=g->households[c-g->creatures].home;return l&&(l->room||l->door||(valid_room(g,h)&&resident_schedule_kind(g,c)==0)||(valid_room(g,l->work)&&resident_schedule_kind(g,c)==1))?.28f:normal;}
bool life_door_occupied(const Game *g,int building,float radius){
    if(!valid_room(g,building+1))return false;Vec3 p=door_point(g,building+1,0);
    float radius2=radius*radius;
    for(int i=0;i<g->creature_count;i++)if(life_record(g,&g->creatures[i])){
        Vec3 q=g->creatures[i].body.pos;float dx=q.x-p.x,dz=q.z-p.z;if(dx*dx+dz*dz<radius2)return true;
    }
    for(int i=0;i<g->cold_count;i++){
        const ColdCitizen *c=&g->cold_people[i];if(!c->life.live||c->journey)continue;
        float dx=c->pos.x-p.x,dz=c->pos.z-p.z;if(dx*dx+dz*dz<radius2)return true;
    }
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
    for(int i=0;i<g->cold_count;i++){
        const ColdCitizen *p=&g->cold_people[i];
        if(p->life.live&&!p->journey&&valid_room(g,p->life.door)&&xzdist(p->pos,door_point(g,p->life.door,0))<2.5f)
            requests[p->life.door-1]=true;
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
