#include "tactics.h"
#include "bestiary.h"
#include "projectile_trace.h"
#include "resources.h"
#include "models.h"
#include <string.h>
#include <stdlib.h>

enum { RING_SLOTS=12 };
static TacticMind *memory(Game *g,int i){
    Creature *c=&g->creatures[i];TacticMind *m=&g->tactics[i];
    if(!m->initialized||m->seed!=c->seed){
        memset(m,0,sizeof *m);m->seed=c->seed;m->initialized=true;m->ring_slot=-1;
    }
    return m;
}
static float angle(Vec3 p,Vec3 hero){return atan2f(p.x-hero.x,p.z-hero.z);}
static int slot_at(Vec3 p,Vec3 hero){
    float a=angle(p,hero);int i=(int)floorf(a*RING_SLOTS/LEAF_TAU+.5f);
    return (i+RING_SLOTS)%RING_SLOTS;
}
static Vec3 ring_point(const Game *g,int slot,float radius){
    float a=slot*LEAF_TAU/RING_SLOTS;
    Vec3 p=vadd(g->hero.body.pos,V3(radius*sinf(a),0,radius*cosf(a)));
    p.y=terrain_height(g->terrain,p.x,p.z);return p;
}
bool tactics_fire_lane(const Game *g,const Creature *c){
    Vec3 a=vadd(c->body.pos,V3(0,1.15f,0)),b=vadd(g->hero.body.pos,V3(0,.66f,0));
    Projectile probe={.pos=a,.enemy=true,.active=true,.element=NONE,.power=1};
    ShotHit hit=shot_trace(g,&probe,b);
    if(hit.kind!=SHOT_NONE&&hit.kind!=SHOT_HERO)return false;
    /* A real nearby ally in the firing cone is a reason to strafe rather than
       consume the ranged commitment; there is no omniscient player prediction. */
    for(int i=0;i<g->creature_count;i++){
        const Creature *q=&g->creatures[i];if(q==c||!q->alive||!q->hostile)continue;
        if(xzdist(q->body.pos,c->body.pos)>14)continue;
        float u=shot_cylinder_entry(a,b,q->body.pos,q->body.radius+.18f,q->body.pos.y,q->body.pos.y+2.1f);
        if(u>.04f&&u<.94f)return false;
    }
    return true;
}
static bool viable(const Game *g,Vec3 p,float radius){
    if(p.y<WATER_LEVEL+.15f||fabsf(p.y-g->hero.body.pos.y)>2.5f)return false;
    if((g->mode==STORY||g->mode==SANDBOX)&&(resources_blocks(g,p,radius)||opening_prop_blocks(g->terrain,p,radius)))return false;
    RectXZ bounds={p.x-radius,p.z-radius,p.x+radius,p.z+radius};
    uint32_t ids[MAX_BUILDINGS];size_t n=game_building_candidates(g,bounds,ids,MAX_BUILDINGS);
    for(size_t k=0;k<n;k++){
        const Building *b=&g->buildings[ids[k]];if(!b->built||b->hp<=0||b->role==FARM)continue;
        Vec3 q=rotate_y(vsub(p,b->pos),-b->yaw);
        if(fabsf(q.x)<b->width*.5f+radius&&fabsf(q.z)<b->length*.5f+radius)return false;
    }
    return true;
}
void tactics_plan(Game *g){
    int active[3]={0};float priority[MAX_CREATURES];
    uint8_t reserved[3][RING_SLOTS]={{0}};
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];TacticMind *m=memory(g,i);
        int role=beast_tactical_role(c);if(g->mode==TRAINING&&c->role==254)role=TACTIC_NONE;m->role=role;m->permit=false;priority[i]=-1e9f;
        float dist=xzdist(c->body.pos,g->hero.body.pos);
        if(!role||dist>22){m->waiting=false;m->ring_slot=-1;continue;}
        if(c->attack!=0){active[role]++;reserved[role][slot_at(c->body.pos,g->hero.body.pos)]++;m->waiting=false;continue;}
        if(c->recover>0){m->waiting=false;continue;}
        float ready=beast_ready_utility(g,c);
        if(ready< -900){m->waiting=false;continue;}
        if(!m->waiting){m->waiting_since=g->time;m->waiting=true;}
        int crowd=0;
        for(int j=0;j<g->creature_count;j++)if(i!=j&&g->creatures[j].alive&&g->creatures[j].hostile&&xzdist(c->body.pos,g->creatures[j].body.pos)<2)crowd++;
        float age=fminf(8,fmaxf(0,g->time-m->waiting_since));
        priority[i]=.52f*age-.18f*dist-.20f*crowd+(role==TACTIC_RANGED?.3f:0)+.001f*leaf_unit(c->seed);
    }
    for(int role=TACTIC_MELEE;role<=TACTIC_RANGED;role++){
        int limit=role==TACTIC_MELEE?2:1;
        for(int k=active[role];k<limit;k++){
            int pick=-1;float best=-1e8f;
            for(int i=0;i<g->creature_count;i++)if(g->tactics[i].role==role&&!g->tactics[i].permit&&priority[i]>best){best=priority[i];pick=i;}
            if(pick<0)break;
            g->tactics[pick].permit=true;
            reserved[role][slot_at(g->creatures[pick].body.pos,g->hero.body.pos)]++;
        }
    }
    /* Waiting enemies get distinct positions around the target. Reuse a
       previous free slot to avoid thrashing; penalize crowded neighboring arcs. */
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];TacticMind *m=&g->tactics[i];int role=m->role;
        if(!role||c->attack!=0||c->recover>0||m->permit||xzdist(c->body.pos,g->hero.body.pos)>22)continue;
        int current=slot_at(c->body.pos,g->hero.body.pos),pick=-1;float best=-1e9f;
        float reach=role==TACTIC_RANGED?6.5f:2.3f+c->body.radius;
        for(int s=0;s<RING_SLOTS;s++){
            Vec3 p=ring_point(g,s,reach);if(!viable(g,p,c->body.radius))continue;
            int diff=abs(s-current);diff=diff>RING_SLOTS/2?RING_SLOTS-diff:diff;
            float score=-.45f*fabsf((float)diff-1)-4.f*reserved[role][s]-1.1f*(reserved[role][(s+1)%RING_SLOTS]+reserved[role][(s+RING_SLOTS-1)%RING_SLOTS]);
            score+=(s==m->ring_slot?.65f:0)+.001f*leaf_unit(leaf_hash2(c->seed,s));
            if(score>best){best=score;pick=s;}
        }
        m->ring_slot=pick;if(pick>=0)reserved[role][pick]++;
    }
    g->tactics_at=g->time;g->tactics_ready=true;
}
bool tactics_permitted(const Game *g,const Creature *c){
    if(beast_tactical_role(c)==TACTIC_NONE)return true;
    int i=(int)(c-g->creatures);if(i<0||i>=g->creature_count)return false;
    const TacticMind *m=&g->tactics[i];return m->initialized&&m->seed==c->seed&&m->permit;
}
void tactics_committed(Game *g,const Creature *c){
    int i=(int)(c-g->creatures);if(i>=0&&i<g->creature_count){TacticMind *m=&g->tactics[i];m->waiting=false;m->permit=false;}
}
bool tactics_flank_goal(const Game *g,const Creature *c,Vec3 *goal){
    int i=(int)(c-g->creatures);if(i<0||i>=g->creature_count)return false;
    const TacticMind *m=&g->tactics[i];
    if(!g->tactics_ready||m->seed!=c->seed||m->ring_slot<0||m->ring_slot>=RING_SLOTS)return false;
    float r=m->role==TACTIC_RANGED?6.5f:2.3f+c->body.radius;
    *goal=ring_point(g,m->ring_slot,r);return true;
}
