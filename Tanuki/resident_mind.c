#include "resident_mind.h"
#include "life.h"
#include "ecology.h"
#include "community.h"
#include "room_plan.h"
#include <string.h>
static ResidentMind *mind(Game *g,const Creature *c){
    const ResidentLife *l=life_record(g,c);if(!l)return NULL;
    ResidentMind *m=&g->resident_minds[c-g->creatures];
    if(m->id!=l->id){memset(m,0,sizeof *m);m->id=l->id;m->last_alarm=-100;}
    return m;
}
static const ResidentMind *read_mind(const Game *g,const Creature *c){
    const ResidentLife *l=life_record(g,c);if(!l)return NULL;
    const ResidentMind *m=&g->resident_minds[c-g->creatures];return m->id==l->id?m:NULL;
}
void resident_mind_observe_activity(Game *g,Creature *c){
    if(!g->terrain->reference_grid)return;
    ResidentMind *m=mind(g,c);if(!m)return;
    const ResidentLife *l=life_record(g,c);const CitizenInjury *r=ecology_citizen_injury(g,l->id);
    m->activity=(uint8_t)(r&&r->until>g->time&&!l->room?4:resident_reference_activity(g,c,l));m->activity_valid=1;
}
int resident_mind_activity(const Game *g,const Creature *c,const ResidentLife *l){
    const ResidentMind *m=read_mind(g,c);
    return m&&m->activity_valid==1&&m->activity<=4?m->activity:resident_reference_activity(g,c,l);
}
static const Creature *by_id(const Game *g,uint32_t id,int town){
    if(!id)return NULL;
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
        if(l&&l->id==id&&c->town==town)return c;
    }
    return NULL;
}
static const ColdCitizen *cold_by_id(const Game *g,uint32_t id,int town){
    if(!id)return NULL;
    for(int i=0;i<g->cold_count;i++){const ColdCitizen *p=&g->cold_people[i];
        if(p->life.live&&!p->journey&&p->town==town&&p->life.id==id)return p;}
    return NULL;
}
static bool same_space(const Game *g,const Creature *a,const Creature *b){
    const ResidentLife *la=life_record(g,a),*lb=life_record(g,b);
    return la&&lb&&la->room==lb->room;
}
static void meet(Game *g,Creature *c,const Creature *other){
    ResidentMind *m=mind(g,c);const ResidentLife *l=life_record(g,other);if(!m||!l)return;
    int index=-1;float oldest=1e20f;
    for(int k=0;k<5;k++){
        if(m->contacts[k].id==l->id){index=k;break;}
        if(!m->contacts[k].id){index=k;oldest=-1;}
        else if(oldest>0&&m->contacts[k].seen<oldest){index=k;oldest=m->contacts[k].seen;}
    }
    if(index<0)return;
    ResidentContact *q=&m->contacts[index];unsigned strength=q->id==l->id?q->strength:0;
    *q=(ResidentContact){l->id,g->time,(uint8_t)fminf(10,strength+1)};
}
const Creature *resident_friend(const Game *g,const Creature *c){
    const ResidentMind *m=read_mind(g,c);const Creature *best=NULL;int value=1;
    if(!m)return NULL;
    for(int k=0;k<5;k++){
        const ResidentContact *q=&m->contacts[k];
        if(g->terrain->reference_grid?q->strength<2:q->strength<=value)continue;
        const Creature *p=by_id(g,q->id,c->town);
        if(p){best=p;value=q->strength;if(g->terrain->reference_grid)return best;}
        if(g->terrain->reference_grid&&cold_by_id(g,q->id,c->town))return NULL;
    }
    return best;
}
unsigned resident_friend_count(const Game *g,const Creature *c){
    const ResidentMind *m=read_mind(g,c);unsigned count=0;if(!m)return 0;
    for(int k=0;k<5;k++)if(m->contacts[k].strength>=2&&(by_id(g,m->contacts[k].id,c->town)||(g->terrain->reference_grid&&cold_by_id(g,m->contacts[k].id,c->town))))count++;
    return count;
}
unsigned resident_danger_count(const Game *g,const Creature *c){
    const ResidentMind *m=read_mind(g,c);unsigned count=0;if(!m)return 0;
    for(int k=0;k<3;k++)count+=m->dangers[k].until>g->time;
    return count;
}
bool resident_mind_fear(const Game *g,const Creature *c){
    const ResidentMind *m=read_mind(g,c);return m&&m->panic_until>g->time;
}
static void remember(Game *g,Creature *c,Vec3 point,bool direct){
    ResidentMind *m=mind(g,c);if(!m)return;
    int slot=0;float oldest=1e20f;
    for(int i=0;i<3;i++){
        ResidentDanger *d=&m->dangers[i];
        if(d->until>g->time&&xzdist(d->point,point)<5){slot=i;break;}
        if(d->until<oldest){oldest=d->until;slot=i;}
    }
    ResidentDanger *d=&m->dangers[slot];float prior=d->until>g->time&&xzdist(d->point,point)<5?d->confidence:0;
    *d=(ResidentDanger){.point=point,.confidence=fminf(4,1+.65f*prior),.until=g->time+(direct?120:85)};
    Vec3 away=vsub(c->body.pos,point);away.y=0;if(vlen(away)<.01f)away=V3(c->seed%2?1:-1,0,0);
    Vec3 safe=vadd(c->body.pos,vmul(vunit(away),direct?9:6));
    safe.y=terrain_height(g->terrain,safe.x,safe.z);
    if(safe.y<WATER_LEVEL+.3f)safe=vadd(c->body.pos,vmul(vunit(away),3));
    m->panic_goal=safe;m->panic_until=g->time+(direct?8:5);m->derived=!direct;m->detour=false;
    if(direct){m->direct_until=g->time+4;m->last_alarm=g->time;}
}
void resident_mind_threat(Game *g,Creature *c,Vec3 point){
    ResidentMind *m=mind(g,c);const ResidentLife *l=life_record(g,c);
    if(!m||!l||g->time-m->last_alarm<1.0f)return;
    remember(g,c,point,true);
    if(l->room)return; /* closed rooms contain their own local response */
    for(int j=0;j<g->creature_count;j++){
        Creature *q=&g->creatures[j];const ResidentLife *v=life_record(g,q);
        if(q==c||!v||v->room||q->town!=c->town||xzdist(q->body.pos,c->body.pos)>=9||resident_mind_fear(g,q))continue;
        remember(g,q,point,false); /* no relay */
    }
}
/* In the source, a meeting moves that contact to the head of a bounded list.
   Reciprocal meetings are processed in stable entity order, once per civic turn. */
static void source_meet(ResidentMind *m,uint32_t id,float now){
    ResidentContact next[5]={0};unsigned count=1,strength=0;
    for(int k=0;k<5;k++){
        ResidentContact q=m->contacts[k];if(q.id==id){strength=q.strength;continue;}
        if(q.id&&count<5)next[count++]=q;
    }
    next[0]=(ResidentContact){id,now,(uint8_t)fminf(10,strength+1)};
    memcpy(m->contacts,next,sizeof next);
}
typedef struct {uint32_t id,order;Vec3 pos;uint16_t home;uint8_t activity;ResidentMind *mind;} SocialPerson;
static void social_insert(SocialPerson *list,unsigned *n,SocialPerson p){
    unsigned i=(*n)++;while(i&&list[i-1].order>p.order){list[i]=list[i-1];i--;}list[i]=p;
}
void resident_reference_minds_tick(Game *g){
    for(int town=0;town<TOWN_COUNT;town++){
        SocialPerson people[MAX_CREATURES+COLD_CITIZEN_LIMIT];unsigned n=0;
        for(int i=0;i<g->creature_count;i++){
            Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
            if(!l||c->town!=town)continue;
            ResidentMind *m=mind(g,c);
            social_insert(people,&n,(SocialPerson){l->id,resident_reference_identity(g,c,l),c->body.pos,g->households[i].home,
                (uint8_t)resident_mind_activity(g,c,l),m});
        }
        for(int i=0;i<g->cold_count;i++){
            ColdCitizen *p=&g->cold_people[i];if(!p->life.live||p->journey||p->town!=town)continue;
            ResidentMind *m=&p->mind;if(m->id!=p->life.id){*m=(ResidentMind){0};m->id=p->life.id;m->last_alarm=-100;}
            Creature c={.citizen=true,.seed=p->life.seed,.name_key=p->name_key,.town=p->town,.role=p->role,.temperament=p->temperament};
            uint8_t activity=m->activity_valid==1&&m->activity<=4?m->activity:resident_reference_activity(g,&c,&p->life);
            social_insert(people,&n,(SocialPerson){p->life.id,resident_reference_identity(g,&c,&p->life),p->pos,p->home,activity,m});
        }
        for(unsigned i=0;i<n;i++){
            SocialPerson *a=&people[i];
            if(a->activity!=2&&!a->home)continue;
            for(unsigned j=0;j<n;j++){
                SocialPerson *b=&people[j];if(i==j||(a->activity!=2&&a->home!=b->home))continue;
                float dx=a->pos.x-b->pos.x,dz=a->pos.z-b->pos.z;
                if(dx*dx+dz*dz>=3.2f*3.2f)continue;
                source_meet(a->mind,b->id,g->time);source_meet(b->mind,a->id,g->time);break;
            }
        }
    }
}
void resident_minds_tick(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    if(g->terrain->reference_grid)return; /* civic phase drives source contacts */
    if(g->time<g->resident_social_next)return;
    g->resident_social_next=g->time+2;
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];if(!life_record(g,c))continue;
        ResidentMind *m=mind(g,c);if(!m)continue;
        for(int k=0;k<5;k++)if(m->contacts[k].id&&!by_id(g,m->contacts[k].id,c->town))m->contacts[k]=(ResidentContact){0};
        if(resident_mind_fear(g,c))continue;
        for(int j=i+1;j<g->creature_count;j++){
            Creature *q=&g->creatures[j];
            if(q->town!=c->town||!life_record(g,q)||!same_space(g,c,q)||resident_mind_fear(g,q)||
               xzdist(c->body.pos,q->body.pos)>3.2f)continue;
            bool home=g->households[i].home&&g->households[i].home==g->households[j].home;
            if(!home&&resident_schedule_kind(g,c)!=2&&resident_schedule_kind(g,q)!=2)continue;
            meet(g,c,q);meet(g,q,c);
        }
    }
}
bool resident_mind_social(const Game *g,const Creature *c,float *yaw){
    const Creature *q=resident_friend(g,c);
    if(!q||resident_mind_fear(g,c)||resident_schedule_kind(g,c)!=2||!same_space(g,c,q)||xzdist(c->body.pos,q->body.pos)>3.2f)return false;
    const Vec3 d=vsub(q->body.pos,c->body.pos);if(yaw)*yaw=atan2f(d.x,d.z);return true;
}
/* Segment against an expanded, oriented building footprint. The current
   doorway transition uses its precise room polygon instead of this local
   exterior avoidance. */
static bool segment_box(const Building *b,Vec3 p,Vec3 q,float padding,float *entry){
    Vec3 a=room_local(b,p),v=vsub(room_local(b,q),a);
    float hw=b->width*.5f+padding,hd=b->length*.5f+padding;
    float mn=0,mx=1,origin[2]={a.x,a.z},direction[2]={v.x,v.z},limit[2]={hw,hd};
    for(int i=0;i<2;i++){
        if(fabsf(direction[i])<.00001f){if(fabsf(origin[i])>limit[i])return false;continue;}
        float t0=(-limit[i]-origin[i])/direction[i],t1=(limit[i]-origin[i])/direction[i];
        if(t0>t1){float s=t0;t0=t1;t1=s;}
        mn=fmaxf(mn,t0);mx=fminf(mx,t1);if(mn>mx)return false;
    }
    if(entry)*entry=mn;return true;
}
static const Building *blocker(const Game *g,Vec3 p,Vec3 q,float padding,const Building *skip){
    RectXZ bounds={fminf(p.x,q.x)-padding,fminf(p.z,q.z)-padding,fmaxf(p.x,q.x)+padding,fmaxf(p.z,q.z)+padding};
    uint32_t items[MAX_BUILDINGS];size_t n=game_building_candidates(g,bounds,items,MAX_BUILDINGS);
    const Building *best=NULL;float first=1;
    for(size_t i=0;i<n;i++){
        const Building *b=&g->buildings[items[i]];
        if(b==skip||!b->built||b->hp<=0||b->role==FARM)continue;
        Vec3 local=room_local(b,p);
        /* An already-overlapping spawn or doorway must be free to leave. */
        if(fabsf(local.x)<b->width*.5f+padding&&fabsf(local.z)<b->length*.5f+padding)continue;
        float f;if(segment_box(b,p,q,padding,&f)&&f<first){first=f;best=b;}
    }
    return best;
}
static Vec3 nav(Game *g,Creature *c,ResidentMind *m,Vec3 goal){
    Vec3 p=c->body.pos;
    if(life_room_collision(g,c)||xzdist(p,goal)<1.2f){m->detour=false;return goal;}
    if(m->detour&&xzdist(p,m->nav_waypoint)>.65f&&xzdist(goal,m->nav_goal)<3&&g->time<m->nav_until)return m->nav_waypoint;
    m->detour=false;
    if(g->time<m->nav_until&&xzdist(goal,m->nav_goal)<2.0f)return goal;
    m->nav_goal=goal;m->nav_until=g->time+.65f;
    float reach=xzdist(p,goal);Vec3 q=vlerp(p,goal,fminf(1,16/fmaxf(.01f,reach)));
    const Building *b=blocker(g,p,q,c->body.radius+.35f,NULL);if(!b)return goal;
    float x=b->width*.5f+c->body.radius+1.1f,z=b->length*.5f+c->body.radius+1.1f,best=1e9f;
    for(int sx=-1;sx<=1;sx+=2)for(int sz=-1;sz<=1;sz+=2){
        Vec3 corner=room_world(b,V3(sx*x,0,sz*z));
        corner.y=terrain_height(g->terrain,corner.x,corner.z);
        if(corner.y<WATER_LEVEL+.25f||blocker(g,p,corner,c->body.radius+.28f,NULL))continue;
        float score=xzdist(p,corner)+xzdist(corner,goal);
        if(blocker(g,corner,goal,c->body.radius+.28f,b))score+=10;
        if(score<best){best=score;m->nav_waypoint=corner;m->detour=true;}
    }
    if(m->detour){m->nav_until=g->time+12;return m->nav_waypoint;}
    return goal;
}
bool resident_navigation_active(const Game *g,const Creature *c){
    const ResidentMind *m=read_mind(g,c);return m&&m->detour;
}
Vec3 resident_mind_goal(Game *g,Creature *c,Vec3 target,int activity){
    ResidentMind *m=mind(g,c);if(!m)return target;if(life_room_collision(g,c)){if(g->terrain->reference_grid){ResidentRoute *r=life_reference_route_state(g,c);if(r)r->ready=false;}return target;}Vec3 p=c->body.pos;
    if(m->panic_until>g->time){
        const CitizenInjury *r=g->terrain->reference_grid?ecology_citizen_injury(g,m->id):NULL;
        if(r&&r->until>g->time){
            Vec3 d=vsub(p,r->threat);d.y=0;target=vadd(p,vmul(vunit(d),8));
        }else target=m->panic_goal;
    }
    else if(activity==2){
        const Creature *f=resident_friend(g,c);const ResidentLife *a=life_record(g,c),*b=f?life_record(g,f):NULL;
        if(b&&!b->room&&xzdist(p,f->body.pos)<30){
            Vec3 d=vsub(p,f->body.pos);d.y=0;
            if(g->terrain->reference_grid)target=vadd(f->body.pos,vmul(vunit(d),.9f));
            else if(xzdist(p,f->body.pos)<2.2f)target=p;
            else if(a->id>b->id||resident_schedule_kind(g,f)!=2)
                target=vadd(f->body.pos,vmul(vunit(d),1.55f));
        }else if(!f&&g->terrain->reference_grid){
            for(int k=0;k<5;k++){
                const ResidentContact *q=&m->contacts[k];if(q->strength<2)continue;
                const ColdCitizen *cold=cold_by_id(g,q->id,c->town);if(!cold)continue;
                Vec3 d=vsub(p,cold->pos);d.y=0;float dist=xzdist(p,cold->pos);
                if(!cold->life.room&&dist<30)target=vadd(cold->pos,vmul(vunit(d),.9f));
                break;
            }
        }
    }
    if(m->panic_until<=g->time)for(int k=0;k<3;k++){
        const ResidentDanger *d=&m->dangers[k];if(d->until<=g->time||xzdist(p,d->point)>12)continue;
        if(xzdist(target,d->point)<5&&xzdist(p,d->point)<9){
            Vec3 away=vsub(p,d->point);away.y=0;if(vlen(away)<.01f)away=V3(1,0,0);
            target=vadd(d->point,vmul(vunit(away),9));break;
        }
    }
    target.y=terrain_height(g->terrain,target.x,target.z);
    if(g->terrain->reference_grid){
        if(m->panic_until>g->time){ResidentRoute *r=life_reference_route_state(g,c);if(r)r->ready=false;return target;}
        return life_reference_waypoint(g,c,target,activity);
    }
    return nav(g,c,m,target);
}
