#include "military.h"
#include "village_plan.h"
#include "life.h"
#include "ecology.h"
#include "encounters.h"
#include "combat.h"
#include "kinetics.h"
#include "projectile_trace.h"
#include "bestiary.h"

/* Source military-live-step is an independent fictional civilian-defender
   state machine. It does not reuse enemy attack scheduling or AI clocks. */
static bool valid_guard(const Creature *c){
    return c&&c->soldier&&c->town>=0&&c->town<TOWN_COUNT&&c->role>=0&&c->role<10;
}
static const SourceMilitaryGuard *guard_state(const Game *g,const Creature *c){
    return g&&valid_guard(c)?&g->source_military_guards[c->town][c->role]:NULL;
}
static SourceMilitaryGuard *guard_state_write(Game *g,const Creature *c){
    return g&&valid_guard(c)?&g->source_military_guards[c->town][c->role]:NULL;
}
void military_guard_capture(Game *g,const Creature *c){
    SourceMilitaryGuard *m=guard_state_write(g,c);if(!m)return;
    if(!m->initialized)*m=(SourceMilitaryGuard){.initialized=true,.ready=-1};
    m->pos=c->body.pos;m->yaw=c->yaw;
}
void military_guard_restore(Game *g,Creature *c){
    SourceMilitaryGuard *m=guard_state_write(g,c);if(!m)return;
    if(!m->initialized)military_guard_capture(g,c);
    else {c->body.pos=m->pos;c->yaw=m->yaw;}
    c->body.grounded=true;c->body.velocity=V3(0,0,0);c->recover=0;
    c->attack=m->striking?fmaxf(.0001f,m->strike_at-g->time):0;
}
bool military_guard_striking(const Game *g,const Creature *c){
    const SourceMilitaryGuard *m=guard_state(g,c);return m&&m->initialized&&m->striking;
}
float military_guard_strike_progress(const Game *g,const Creature *c){
    const SourceMilitaryGuard *m=guard_state(g,c);
    return m&&m->initialized&&m->striking?smoothstep(0,1,(g->time-(m->strike_at-.42f))/.42f):0;
}
Vec3 military_post_goal(const Game *g,int town,int role){
    if(town<0||town>=TOWN_COUNT||role<0||role>=10)return V3(0,0,0);
    float phase=g->time*.3f+role;
    float x=(role%2?1.f:-1.f)*(role<4?3.9f:8.5f)+2*sinf(phase);
    float z=-47+3.4f*(role/2)+1.7f*cosf(phase);
    Vec3 q=village_world(town,x,z);q.y=terrain_height(g->terrain,q.x,q.z);return q;
}
static bool source_living_foe(const Game *g,const Creature *c){
    if(!c->alive||c->citizen||c->soldier||c->habitat||!c->hostile)return false;
    if(g->mode==STORY)return source_foe_hit_hearts(g,c->species)>0||c->species==KAKKO_BODY||c->mod_actor;
    /* Creative mode uses the same foe registry but disables story-specific
       damage lookups. Spawned hostile entities remain the civic threat set. */
    return true;
}
static bool wildlife_predator(const Creature *c){
    return c->alive&&c->habitat&&!c->sapient&&(c->species==WOLF||c->species==FOX||c->species==HAWK);
}
static bool wildlife_hunts_citizen(Game *g,const Creature *c){
    /* Source :hunt-player or :hunt with a living, outdoor citizen target.
       :flank and hunts for ordinary animals are intentionally excluded. */
    enum {WILD_HUNT=4,WILD_HUNT_PLAYER=5};
    if(c->eco_state==WILD_HUNT_PLAYER)return true;
    if(c->eco_state!=WILD_HUNT)return false;
    uint32_t id=g->source_wild_citizen_target[c-g->creatures];
    if(id){
        for(int i=0;i<g->creature_count;i++){
            const ResidentLife *l=life_record(g,&g->creatures[i]);if(l&&l->id==id)return !l->room;
        }
        for(int i=0;i<g->cold_count;i++){
            const ColdCitizen *p=&g->cold_people[i];
            if(p->life.live&&!p->journey&&p->life.id==id)return !p->life.room;
        }
        return false;
    }
    /* Import an old marked actor target which predates the life-ID field. */
    if(c->eco_target>=0&&c->eco_target<g->creature_count){
        const Creature *target=&g->creatures[c->eco_target];
        const ResidentLife *l=life_record(g,target);
        return l&&target->seed==c->eco_target_seed&&!l->room;
    }
    return false;
}
static uint32_t actor_identity(const Game *g,const Creature *c){
    /* Every real source actor has a registry ID. Older manually generated
       sandbox actors can lack one; use their persistent seed fallback. */
    uint32_t id=source_actor_identity(g,c);return id?id:(UINT32_C(0x80000000)|(c->seed&UINT32_C(0x7fffffff)));
}
typedef struct {uint32_t id;Vec3 pos;} FoeSnapshot;
typedef struct {uint32_t id;int slot;} GuardSnapshot;
static Creature *marked_actor(Game *g,uint32_t id){
    if(!id)return NULL;
    for(int i=0;i<g->creature_count;i++){
        Creature *q=&g->creatures[i];
        if((q->alive||source_foe_dying_age(g,q)>=0)&&actor_identity(g,q)==id)return q;
    }
    return NULL;
}
static bool marked_in_reach(Game *g,const Creature *c,const SourceMilitaryGuard *m,float range,Vec3 *victim,Creature **actor){
    *actor=NULL;
    if(m->target_player)*victim=g->hero.body.pos;
    else {*actor=marked_actor(g,m->target_id);if(!*actor)return false;*victim=(*actor)->body.pos;}
    return xzdist(c->body.pos,*victim)<range+.35f;
}
static void guard_walk(Game *g,Creature *c,Vec3 goal,float dt,float speed){
    Vec3 before=c->body.pos,d=vsub(goal,before);d.y=0;
    float distance=vlen(d);
    if(distance<=.22f){c->body.velocity=V3(0,0,0);return;}
    Vec3 q=vadd(before,vmul(d,fminf(distance,speed*dt)/distance));
    q=source_world_sweep(g,q,V3(0,0,0),.24f).pos;
    float ground=terrain_height(g->terrain,q.x,q.z);
    if(ground< -1.2f){c->body.velocity=V3(0,0,0);return;}
    q.y=ground;c->yaw=atan2f(d.x,d.z);c->body.pos=q;c->body.grounded=true;
    c->body.velocity=dt>0?vmul(vsub(q,before),1/dt):V3(0,0,0);
    c->phase+=4*xzdist(q,before);
}
void military_live_step(Game *g,float dt){
    if(!source_civic_rules(g)||dt<=0||trial_active(g)||(g->ring_started&~g->ring_cleared)||
       (g->pilgrimage.started&&!g->pilgrimage.accomplished))return;
    const Vec3 pp=g->hero.body.pos;
    /* The source computes the living-foe list once, then scans it in
       original entity order, rather than choosing the nearest foe. */
    FoeSnapshot foes[MAX_CREATURES];unsigned nf=0;
    GuardSnapshot guards[TOWN_COUNT*10];unsigned ng=0;
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];
        if(source_living_foe(g,c)){
            FoeSnapshot f={actor_identity(g,c),c->body.pos};
            unsigned j=nf++;while(j&&foes[j-1].id>f.id){foes[j]=foes[j-1];j--;}foes[j]=f;
        }
        if(!source_soldier_active(g,c)||xzdist(pp,c->body.pos)>=92||ng>=TOWN_COUNT*10)continue;
        GuardSnapshot s={actor_identity(g,c),i};
        unsigned j=ng++;while(j&&guards[j-1].id>s.id){guards[j]=guards[j-1];j--;}guards[j]=s;
    }
    for(unsigned i=0;i<ng;i++){
        Creature *c=&g->creatures[guards[i].slot];if(!source_soldier_active(g,c))continue;
        SourceMilitaryGuard *m=guard_state_write(g,c);if(!m->initialized)military_guard_capture(g,c);
        Town *town=&g->towns[c->town];bool armed=c->role<town->weapons;
        float range=armed?2.2f:1.25f;float damage=armed?2.f:1.f;
        bool player=town->alarm_until>g->time&&xzdist(pp,c->body.pos)<24;
        c->hostile=player;c->armored=c->role<town->armor;
        uint32_t target_id=0;Vec3 pos=pp;
        if(!player){
            for(unsigned k=0;k<nf;k++)if(xzdist(c->body.pos,foes[k].pos)<13){
                target_id=foes[k].id;pos=foes[k].pos;break;
            }
            if(!target_id){
                float best=10;uint32_t best_id=UINT32_MAX;
                for(int k=0;k<g->creature_count;k++){
                    const Creature *q=&g->creatures[k];if(!wildlife_predator(q))continue;
                    float dist=xzdist(c->body.pos,q->body.pos);if(dist>=10||dist>best||!wildlife_hunts_citizen(g,q))continue;
                    uint32_t id=actor_identity(g,q);
                    if(dist<best||(dist==best&&id<best_id)){best=dist;best_id=id;target_id=id;pos=q->body.pos;}
                }
            }
        }
        if(m->striking){
            c->body.velocity=V3(0,0,0);
            if(g->time>=m->strike_at){
                Vec3 victim;Creature *actor;
                if(marked_in_reach(g,c,m,range,&victim,&actor)){
                    if(m->target_player){
                        /* Source :hit event is centered at the marked
                           player's current position, with 1/2 heart damage. */
                        if(combat_receive_source_projectile(g,victim,damage))g->combat.hitstop=fmaxf(g->combat.hitstop,.06f);
                    }else if(actor&&actor->alive){
                        if(actor->habitat&&!actor->sapient)ecology_reference_hit(g,actor,damage,c->body.pos);
                        else {
                            /* Ordinary source foes flinch on a guard blow
                               even if the hero is beyond the native melee
                               stun gate. The source strike excludes poise,
                               emerge, strike/gape and dying phases. */
                            float age=source_foe_emerge_age(g,actor);
                            bool distant_stun=xzdist(actor->body.pos,pp)>=16&&
                                source_foe_hit_hearts(g,actor->species)>0&&!source_foe_poise(g,actor)&&
                                !beast_source_encounter(g,actor)&&actor->attack>=0&&
                                (age<0||age>source_foe_emerge_duration(actor));
                            float dealt=game_damage_status_limit(g,actor,damage*4.f,0,8.f);
                            if(dealt>0&&distant_stun&&actor->alive&&actor->gape<=0){
                                actor->attack=0;actor->recover=fmaxf(.3f,actor->recover);actor->shield=false;
                            }
                        }
                    }
                    game_burst(g,vadd(victim,V3(0,.9f,0)),RGB(.64f,.76f,.98f),6);
                }
                m->striking=false;m->target_id=0;m->target_player=false;m->ready=g->time+.65f;
                c->attack=0;
            }
        }else if((player||target_id)&&xzdist(c->body.pos,pos)<range&&g->time>=m->ready){
            Vec3 d=vsub(pos,c->body.pos);c->yaw=atan2f(d.x,d.z);c->body.velocity=V3(0,0,0);
            m->striking=true;m->strike_at=g->time+.42f;m->target_player=player;m->target_id=target_id;
        }else guard_walk(g,c,player||target_id?pos:military_post_goal(g,c->town,c->role),dt,player||target_id?3.5f:1.45f);
        c->attack=m->striking?fmaxf(.0001f,m->strike_at-g->time):0;
        military_guard_capture(g,c);
    }
}
