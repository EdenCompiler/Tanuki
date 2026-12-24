#include "foe_ai.h"
#include <string.h>
static FoeMind *mind(Game *g,Creature *c){
    if(!c||c<g->creatures||c>=g->creatures+g->creature_count)return NULL;
    FoeMind *m=&g->foe_minds[c-g->creatures];
    if(!m->initialized||m->seed!=c->seed){
        memset(m,0,sizeof *m);m->initialized=true;m->seed=c->seed;m->reposition_at=-100;
    }
    return m;
}
const FoeMind *foe_ai_memory(const Game *g,const Creature *c){
    if(!c||c<g->creatures||c>=g->creatures+g->creature_count)return NULL;
    const FoeMind *m=&g->foe_minds[c-g->creatures];return m->initialized&&m->seed==c->seed?m:NULL;
}
static int player_action(const Game *g){
    if(g->hero.ward_until>g->time||g->hero.mirror_until>g->time)return FOE_WARD;
    if(g->combat.rolling||g->hero.dodge>0)return FOE_ROLL;
    if(g->combat.slashing)return FOE_CLAW;
    if(g->foe_spell_seen_until>g->time)return FOE_CAST;
    if(g->combat.hurt_until>g->time)return FOE_HURT;
    if(hypotf(g->hero.body.velocity.x,g->hero.body.velocity.z)>2)return FOE_MOVE;
    return FOE_IDLE;
}
void foe_ai_observe(Game *g,Creature *c,bool visible){
    if(!visible||!c->alive||xzdist(c->body.pos,g->hero.body.pos)>18)return;
    FoeMind *m=mind(g,c);if(!m||g->time<m->observe_at)return;
    int action=player_action(g);FoeHabit *h=&m->habits[action];
    h->count=beast_source_encounter(g,c)?1+.82f*h->count:fminf(12,1+.82f*h->count*fmaxf(0,1-(g->time-h->last)/45));
    h->last=g->time;m->observe_at=g->time+.75f;
}
float foe_ai_habit(const Game *g,const Creature *c,int action){
    const FoeMind *m=foe_ai_memory(g,c);if(!m||action<0||action>=7)return 0;
    const FoeHabit *h=&m->habits[action];return h->count*fmaxf(0,1-fmaxf(0,g->time-h->last)/45);
}
float foe_ai_attack_value(const Game *g,const Creature *c,AttackKind attack){
    const FoeMind *m=foe_ai_memory(g,c);if(!m)return 0;
    for(int i=0;i<8;i++){
        const FoeAttackMemory *r=&m->attacks[i];if(!r->used||r->attack!=attack)continue;
        return 2.6f*(r->hits-r->misses)/(2+r->hits+r->misses)*fmaxf(.2f,1-fmaxf(0,g->time-r->last)/400);
    }
    return 0;
}
float foe_ai_bias(const Game *g,const Creature *c,AttackKind attack){
    float value=foe_ai_attack_value(g,c,attack);
    float roll=foe_ai_habit(g,c,FOE_ROLL),claw=foe_ai_habit(g,c,FOE_CLAW),ward=foe_ai_habit(g,c,FOE_WARD);
    if(attack==ATTACK_EDICT||attack==ATTACK_CURSE||attack==ATTACK_ANNULUS||attack==ATTACK_FAN)value+=fminf(1,.24f*roll);
    if(attack==ATTACK_SLAM||attack==ATTACK_CHARGE)value+=fminf(.75f,.18f*claw);
    if(attack==ATTACK_SUMMON)value+=fminf(.8f,.2f*ward);
    return value;
}
void foe_ai_feedback(Game *g,Creature *c,AttackKind attack,int result){
    if(result==FOE_IGNORED||attack==ATTACK_SUMMON||attack==ATTACK_BLINK)return;
    FoeMind *m=mind(g,c);if(!m)return;int slot=0;float oldest=1e20f;
    for(int i=0;i<8;i++){
        FoeAttackMemory *r=&m->attacks[i];
        if(r->used&&r->attack==attack){slot=i;break;}
        if(!r->used){slot=i;oldest=-1;}
        else if(oldest>0&&r->last<oldest){oldest=r->last;slot=i;}
    }
    FoeAttackMemory *r=&m->attacks[slot];bool same=r->used&&r->attack==attack;
    *r=(FoeAttackMemory){.hits=(same?.82f*r->hits:0)+(result==FOE_HIT),
       .misses=(same?.82f*r->misses:0)+(result==FOE_MISS),.last=g->time,.attack=attack,.used=true};
    if(m->experiences<999)m->experiences++;
    if(result==FOE_HIT&&m->hits<999)m->hits++;
    if(result==FOE_MISS&&m->misses<999)m->misses++;
    m->last_result=result;c->last_attack_hit=result==FOE_HIT;
}
int foe_ai_outcome(const Game *g,bool hit){
    if(hit)return FOE_HIT;
    if(g->mode==SANDBOX&&g->creative.invulnerable)return FOE_IGNORED;
    if(g->hero.dodge>0||g->combat.rolling||g->hero.ward_until>g->time||g->hero.mirror_until>g->time)return FOE_MISS;
    if(g->combat.invulnerable_until>g->time)return FOE_IGNORED;
    return FOE_MISS;
}
bool foe_ai_reposition(Game *g,Creature *c,AttackKind next,bool eligible){
    FoeMind *m=mind(g,c);if(!m||!eligible||c->attack!=0||c->recover>0)return false;
    if(g->time<m->reposition_until)return true;
    if(g->time-m->reposition_at<5||xzdist(c->body.pos,g->hero.body.pos)>14)return false;
    bool poor=foe_ai_attack_value(g,c,next)<-.65f||foe_ai_habit(g,c,FOE_ROLL)>2.4f||foe_ai_habit(g,c,FOE_CLAW)>3.2f;
    if(!poor&&c->hp<c->max_hp*.35f)for(int j=0;j<g->creature_count;j++){
        const Creature *q=&g->creatures[j];if(q!=c&&q->alive&&q->hostile&&xzdist(q->body.pos,c->body.pos)<8){poor=true;break;}
    }
    if(!poor)return false;
    m->reposition_at=g->time;m->reposition_until=g->time+.8f;if(m->repositions<999)m->repositions++;
    return true;
}
static FoeVolley *find_volley(Game *g,uint32_t token,int *index){
    if(!token)return NULL;
    for(int i=0;i<32;i++)if(g->foe_volleys[i].active&&g->foe_volleys[i].token==token){if(index)*index=i;return &g->foe_volleys[i];}
    return NULL;
}
uint32_t foe_ai_volley_begin(Game *g,Creature *c,AttackKind attack){
    if(!mind(g,c))return 0;
    for(int i=0;i<32;i++)if(!g->foe_volleys[i].active){
        uint32_t token=++g->foe_volley_serial;if(!token)token=++g->foe_volley_serial;
        g->foe_volleys[i]=(FoeVolley){.token=token,.seed=c->seed,.owner=(uint16_t)(c-g->creatures+1),.attack=attack,.active=true};
        return token;
    }
    return 0;
}
void foe_ai_tag_shot(Game *g,int slot,Creature *c,uint32_t token){
    if(slot<0||slot>=MAX_PROJECTILES)return;int index=0;FoeVolley *v=find_volley(g,token,&index);
    g->foe_shot_origins[slot]=(FoeShotOrigin){0};
    if(v&&v->seed==c->seed){v->remaining++;g->foe_shot_origins[slot]=(FoeShotOrigin){token,index+1};}
}
static void finish(Game *g,FoeVolley *v){
    if(v->remaining)return;
    if(v->owner&&v->owner<=g->creature_count){
        Creature *c=&g->creatures[v->owner-1];
        if(c->alive&&c->seed==v->seed&&!beast_source_encounter(g,c))foe_ai_feedback(g,c,(AttackKind)v->attack,v->hit?FOE_HIT:v->miss?FOE_MISS:FOE_IGNORED);
    }
    v->active=false;
}
void foe_ai_shot_done(Game *g,int slot,int result){
    if(slot<0||slot>=MAX_PROJECTILES)return;
    FoeShotOrigin origin=g->foe_shot_origins[slot];g->foe_shot_origins[slot]=(FoeShotOrigin){0};
    if(!origin.volley||origin.volley>32)return;FoeVolley *v=&g->foe_volleys[origin.volley-1];
    if(!v->active||v->token!=origin.token||!v->remaining)return;
    if(v->owner&&v->owner<=g->creature_count){Creature*c=g->creatures+v->owner-1;if(c->alive&&c->seed==v->seed&&beast_source_encounter(g,c))foe_ai_feedback(g,c,(AttackKind)v->attack,result);}
    v->hit|=result==FOE_HIT;v->miss|=result==FOE_MISS;v->remaining--;finish(g,v);
}
void foe_ai_volley_end(Game *g,Creature *c,uint32_t token){
    FoeVolley *v=find_volley(g,token,NULL);if(v&&v->seed==c->seed)finish(g,v);
}
