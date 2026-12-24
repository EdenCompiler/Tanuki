#include "source_vfx.h"
#include "soundscape.h"
#include "../Leaf/fxgeo.h"
#include "../Leaf/volume_fx.h"
#include "../Leaf/particles.h"
#include "elemental.h"
#include "bestiary.h"
#include "encounters.h"
#include "objects.h"
#include "gear.h"
#include "magic.h"
#include "landmarks.h"
#include <stdio.h>

static ElementalMemory *record(Game *g,Creature *c){
    if(!c||c<g->creatures||c>=g->creatures+g->creature_count)return NULL;
    ElementalMemory *m=&g->elemental[c-g->creatures];
    if(!m->initialized||m->seed!=c->seed){
        *m=(ElementalMemory){.seed=c->seed,.initialized=true,
            .wet_until=c->wetness>0?g->time+fmaxf(c->status_time,.1f):0,
            .burn_until=c->heat>0?g->time+fmaxf(c->element_time,.1f):0,
            .frozen_until=c->element==ICE?g->time+fmaxf(c->element_time,.1f):0};
    }
    return m;
}
static const ElementalMemory *known(const Game *g,const Creature *c){
    if(!c||c<g->creatures||c>=g->creatures+g->creature_count)return NULL;
    const ElementalMemory *m=&g->elemental[c-g->creatures];return m->initialized&&m->seed==c->seed?m:NULL;
}
/* v27 saves can reconstruct missing clocks from existing fields. New
 * creature seeds invalidate clocks for reused array slots. */
static StatusClock *status_clock(Game *g,Creature *c){
    if(!c||c<g->creatures||c>=g->creatures+g->creature_count)return NULL;
    StatusClock *s=&g->status_clocks[c-g->creatures];
    if(!s->initialized||s->seed!=c->seed){
        *s=(StatusClock){.seed=c->seed,.initialized=true,
            .mark_until=c->signature>0?g->time+fmaxf(trial_active(g)?c->signature:c->status_time,.1f):0,
            .burn_next=elemental_burning(g,c)?g->time+1:0};
    }
    return s;
}
bool elemental_marked(const Game *g,const Creature *c){
    if(!c||c<g->creatures||c>=g->creatures+g->creature_count)return false;
    const StatusClock *s=&g->status_clocks[c-g->creatures];
    return s->initialized&&s->seed==c->seed?s->mark_until>g->time:c->signature>0;
}
void elemental_mark(Game *g,Creature *c){
    StatusClock *s=status_clock(g,c);if(!s||!c->alive)return;
    float duration=g->mode==STORY?(g->hero.rank<4?3.5f:5):8;
    s->mark_until=g->time+duration;c->signature=trial_active(g)?duration:1;
}
bool elemental_wet(const Game *g,const Creature *c){
    const ElementalMemory *m=known(g,c);return m?m->wet_until>g->time:c->wetness>0;
}
bool elemental_frozen(const Game *g,const Creature *c){
    const ElementalMemory *m=known(g,c);return m?m->frozen_until>g->time:c->element==ICE&&c->element_time>0;
}
int elemental_mastery(const Game *g){unsigned bits=g->reactions;int n=0;while(bits){n+=bits&1;bits>>=1;}return n;}
bool elemental_tempest_available(const Game *g){return g->mode!=STORY||elemental_mastery(g)>=3;}
static void discover(Game *g,unsigned reaction,const char *name){
    if(g->reactions&reaction)return;
    g->reactions|=reaction;
    char note[96];snprintf(note,sizeof note,"Reaction discovered: %s!",name);game_notice(g,note);
    if(g->mode==STORY&&elemental_mastery(g)>=3&&!g->elemental_reward){
        g->elemental_reward=true;g->hero.max_ink+=1;g->hero.ink=fminf(g->hero.max_ink,g->hero.ink+1);
        game_notice(g,"Elemental mastery! Tempest learned. Maximum Ink +1.");
    }
}
static void clear_wet(ElementalMemory *m,Creature *c){m->wet_until=0;c->wetness=0;}
static void clear_burn(ElementalMemory *m,Creature *c){m->burn_until=0;c->heat=0;}
static void clear_frozen(ElementalMemory *m,Creature *c){
    m->frozen_until=0;c->frost_state=0;c->rooting=0;
    if(c->element==ICE){c->element=NONE;c->element_time=0;}
}
float elemental_extract_wind(Game *g,Creature *c,Element *e){
    *e=NONE;ElementalMemory *m=record(g,c);
    if(!m||!c->alive)return 0;
    float remaining=0;
    if(m->burn_until>g->time){
        *e=FIRE;remaining=m->burn_until-g->time;clear_burn(m,c);
        StatusClock *s=status_clock(g,c);if(s)s->burn_next=0;
    }else if(m->wet_until>g->time){
        *e=WATER;remaining=m->wet_until-g->time;clear_wet(m,c);
    }
    if(c->element==*e&&*e!=NONE){c->element=NONE;c->element_time=0;}
    return remaining;
}
static bool source_element(const Game *g){return g->terrain&&g->terrain->reference_grid&&g->mode==STORY;}
static float source_spell_power(const Game *g,float hearts,bool might){
    int storm=g->hero.school==MANDALA&&g->hero.specialization[MANDALA]==1?
        (int)clampf(g->hero.skill_tier[MANDALA][0],0,fmaxf(0,g->hero.rank-2)):0;
    return 4*fminf(magic_rank_data(g->hero.rank)->damage_cap,hearts+storm+(might?gear_stats(&g->hero).spell+source_might_bonus(g)*.25f:0));
}
static void hit_flags(Game *g,Creature *c,float damage,float stun,unsigned flags){
    if(!c->alive)return;
    /* Source elemental damage pierces ordinary guard; boss-specific actions
       remain intact and the normal damage/loot pathway still runs. */
    if(source_element(g)){
        if(damage>0)game_damage_status(g,c,damage,DAMAGE_PIERCE|flags);
        if(c->alive&&stun>0&&!(c->species==REDACTOR&&c->attack!=0)){
            float limit=(float[]){.45f,.70f,1,1.35f,1.7f}[(int)clampf(g->hero.rank,1,5)-1];
            stun=fminf(stun,source_foe_poise(g,c)?.45f:limit);
            if(beast_source_encounter(g,c))beast_source_stun(g,c,stun);else {c->shield=false;c->attack=0;c->recover=fmaxf(c->recover,stun);c->rooting=1;c->status_time=fmaxf(c->status_time,stun);}
        }
    }else{
        bool shield=c->shield;c->shield=false;
        if(damage>0)game_damage(g,c,damage);
        if(c->alive){c->shield=shield;c->attack=0;c->recover=fmaxf(c->recover,stun);}
    }
}
static void hit(Game *g,Creature *c,float damage,float stun){hit_flags(g,c,damage,stun,0);}
void elemental_refresh_wet(Game *g,Creature *c){
    ElementalMemory *m=record(g,c);if(!m||!c->alive||elemental_frozen(g,c))return;
    m->wet_until=g->time+7;c->wetness=1;
    if(c->element==WATER)c->element_time=fmaxf(c->element_time,7);
}
static void arc(Game *g,Vec3 a,Vec3 b,bool master){
    g->elemental_arcs[g->elemental_arc_next++%24]=(ElementalArc){a,b,g->time,true,master};
}
void elemental_surge(Game *g,Creature *start,bool master,bool glyph,float power){
    ElementalMemory *m=record(g,start);if(!m||!start->alive||start->gape>0)return;
    bool wet=elemental_wet(g,start);Creature *path[5]={start};int count=1,max=master?5:4;
    if(wet)while(count<max){
        Creature *best=NULL;float distance=5.5f;
        for(int i=0;i<g->creature_count;i++){
            Creature *q=&g->creatures[i];if(!q->alive||!q->hostile||q->gape>0||!elemental_wet(g,q))continue;
            bool used=false;for(int k=0;k<count;k++)used|=path[k]==q;
            float d=xzdist(q->body.pos,path[count-1]->body.pos);
            if(!used&&d<distance){distance=d;best=q;}
        }
        if(!best)break;path[count++]=best;
    }
    for(int i=0;i<count;i++){
        Creature *c=path[i];ElementalMemory *r=record(g,c);if(!r)continue;
        Vec3 a=i?vadd(path[i-1]->body.pos,V3(0,.72f,0)):vadd(g->hero.body.pos,V3(0,1.02f,0));
        Vec3 b=vadd(c->body.pos,V3(0,.72f,0));arc(g,a,b,master);
        if(source_element(g)&&glyph){source_vfx_emit(g,SV_BOLT,SV_STORM,a,b,wet?1.15f:.75f,.65f,0);if(wet)source_vfx_emit(g,SV_SHOCK,SV_STORM,b,b,1.2f,.55f,0);if(master&&i==0)source_vfx_emit(g,SV_TEMPEST,SV_STORM,b,b,3.2f,.95f,0);}
        if(wet)clear_wet(r,c);
        c->element=wet?CONDUCTIVE:CHARGE;c->element_time=wet?2:1.2f;
        float base=master?4:2;
        float amount=wet?base+(i==0?1:0):(glyph?base:0);
        if(!glyph&&wet)amount*=clampf(power*.5f,.5f,2);
        hit_flags(g,c,source_element(g)&&glyph?source_spell_power(g,amount,i==0):amount,wet?.65f:.15f,DAMAGE_STORM);
        game_burst(g,b,RGB(.72f,.54f,1),master?14:8);
    }
    sound_emit(g,LEAF_CUE_LIGHTNING,start->body.pos,master?.85f:.68f,true);
    if(wet)discover(g,REACTION_CONDUCTION,"Conduction");
}
/* Source dry lightning and fire flare. Unlike SURGE, CHAIN does
   not require wet targets. A deterministic path cannot revisit a foe. */
void elemental_chain(Game *g,Creature *start){
    Creature *path[4]={start};unsigned n=1;
    if(!start||!start->alive||start->gape>0)return;
    while(n<4){
        Creature *best=NULL;float d=6.0001f;
        for(int i=0;i<g->creature_count;i++){
            Creature *q=&g->creatures[i];if(!q->alive||!q->hostile||q->gape>0)continue;
            bool used=false;for(unsigned j=0;j<n;j++)used|=q==path[j];
            float dist=xzdist(q->body.pos,path[n-1]->body.pos);
            if(!used&&dist<d){d=dist;best=q;}
        }if(!best)break;path[n++]=best;
    }
    const float damage[]={12,8,8,4};
    for(unsigned i=0;i<n;i++){
        Creature *c=path[i];
        Vec3 a=i?vadd(path[i-1]->body.pos,V3(0,.72f,0)):vadd(g->hero.body.pos,V3(0,1,0));
        Vec3 b=vadd(c->body.pos,V3(0,.72f,0));arc(g,a,b,false);
        if(source_element(g))source_vfx_emit(g,SV_BOLT,SV_BOLT_HUE,a,b,1,.65f,0);
        hit_flags(g,c,source_element(g)?source_spell_power(g,damage[i]*.25f,i==0):damage[i],.15f,DAMAGE_STORM);game_burst(g,b,RGB(.72f,.54f,1),10);
    }sound_emit(g,LEAF_CUE_LIGHTNING,start->body.pos,.8f,true);
}
void elemental_flare(Game *g,Creature *start){
    if(!start||!start->alive||start->gape>0)return;
    Vec3 centre=start->body.pos;
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];if(!c->alive||!c->hostile||c->gape>0||xzdist(c->body.pos,centre)>3.2f)continue;
        hit(g,c,source_element(g)?source_spell_power(g,c==start?2:1,c==start):c==start?8:4,.18f);if(c->alive)elemental_contact(g,c,FIRE,3);
    }game_burst(g,centre,RGB(1,.48f,.16f),28);sound_emit(g,LEAF_CUE_FIRE,centre,.8f,true);
}
void elemental_shatter(Game *g,Creature *c){
    ElementalMemory *m=record(g,c);if(!m||!c->alive)return;
    bool ice=elemental_frozen(g,c),brittle=ice||c->rooting>0;
    if(source_element(g))hit_flags(g,c,source_spell_power(g,brittle?6:1,true),0,DAMAGE_SHATTER);
    clear_frozen(m,c);
    if(!source_element(g))hit(g,c,ice?9:4,.25f);
    if(source_element(g)){Vec3 p=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,ice?SV_FRACTURE:SV_BURST,SV_FROST,p,p,ice?1.8f:.9f,.65f,0);}
    game_burst(g,vadd(c->body.pos,V3(0,.5f,0)),RGB(.72f,.89f,1),ice?18:6);
    sound_emit(g,LEAF_CUE_SHATTER,c->body.pos,.68f,true);
    if(ice)discover(g,REACTION_FRACTURE,"Ice fracture");
}
static void contact_excluding(Game *g,Creature *c,Element e,float power,Creature *const *exclude,int excluded){
    ElementalMemory *m=record(g,c);if(!m||!c->alive||e==NONE||c->gape>0)return;
    bool wet=elemental_wet(g,c),burn=m->burn_until>g->time,ice=elemental_frozen(g,c);
    Element mixed=object_mix_element(c->element,e);
    if((e==WATER&&burn)||(e==FIRE&&wet)){
        clear_wet(m,c);clear_burn(m,c);clear_frozen(m,c);
        c->element=STEAM;c->element_time=1.8f;
        if(source_element(g)){Vec3 p=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_STEAM,SV_STEAM_HUE,p,p,2.4f,1.15f,0);}
        hit(g,c,source_element(g)?source_spell_power(g,2,false):2,.55f);int splash=0;
        for(int i=0;i<g->creature_count&&splash<4;i++){
            Creature *q=&g->creatures[i];if(q==c||!q->alive||!q->hostile||q->gape>0||xzdist(q->body.pos,c->body.pos)>3.5f)continue;
            bool skip=false;for(int k=0;k<excluded;k++)skip|=exclude[k]==q;
            if(skip)continue;hit(g,q,source_element(g)?source_spell_power(g,1,false):1,.25f);splash++;
        }
        sound_emit(g,LEAF_CUE_FIRE,c->body.pos,.68f,true);
        discover(g,REACTION_STEAM,"Steam burst");return;
    }
    if(e==COLD&&wet){
        clear_wet(m,c);m->frozen_until=g->time+2.8f;c->frost_state=c->rooting=1;c->element=ICE;c->element_time=2.8f;
        if(source_element(g)){Vec3 p=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_ICE,SV_FROST,p,p,1.45f,.9f,0);}
        hit(g,c,0,2.8f);sound_emit(g,LEAF_CUE_ICE,c->body.pos,.68f,true);discover(g,REACTION_FREEZE,"Deep freeze");return;
    }
    if(e==CHARGE){elemental_surge(g,c,false,false,power);return;}
    if(e==WATER&&!ice){if(source_element(g)){Vec3 p=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_WATER,SV_TIDE,p,p,1.3f,.65f,0);}if(!wet)sound_emit(g,LEAF_CUE_WATER,c->body.pos,.68f,true);elemental_refresh_wet(g,c);c->element=WATER;c->element_time=7;return;}
    if(e==FIRE){
        StatusClock *s=status_clock(g,c);
        if(!burn){sound_emit(g,LEAF_CUE_FIRE,c->body.pos,.68f,true);if(s)s->burn_next=g->time+1;}
        float seconds=g->mode==STORY&&g->hero.rank<4?2.8f:4;
        clear_frozen(m,c);m->burn_until=g->time+seconds;c->heat=1;
    }
    if(e==COLD&&!ice){if(source_element(g)){Vec3 p=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_RING,SV_FROST,p,p,.85f,.5f,0);}if(!c->frost_state)sound_emit(g,LEAF_CUE_ICE,c->body.pos,.5f,true);c->frost_state=1;m->frozen_until=0;hit(g,c,0,.65f);}
    if(e==ICE){m->frozen_until=g->time+2.8f;c->frost_state=c->rooting=1;clear_wet(m,c);hit(g,c,0,2.8f);}
    if(e==STEAM){clear_wet(m,c);clear_burn(m,c);clear_frozen(m,c);}
    c->element=mixed;c->element_time=mixed==FIRE?m->burn_until-g->time:matter_duration(mixed,3.2f);
}
void elemental_contact(Game *g,Creature *c,Element e,float power){
    contact_excluding(g,c,e,power,NULL,0);
}
/* Independent carrier contact: source effects cannot continually
 * refresh a four-second burn or grant mark damage for each field pulse. */
void elemental_field_contact(Game *g,Creature *c,Element e,float damage){
    ElementalMemory *m=record(g,c);if(!m||!c->alive||c->gape>0)return;
    bool wet=elemental_wet(g,c);
    if(e==FIRE){
        if(wet){clear_wet(m,c);clear_burn(m,c);game_burst(g,c->body.pos,RGB(.85f,.86f,.80f),8);}
        game_damage_status_limit(g,c,damage,DAMAGE_DOT|DAMAGE_GUARD|DAMAGE_WEAVE,source_element(g)?damage:INFINITY);
    }else if(e==WATER||e==STEAM){
        clear_burn(m,c);m->wet_until=g->time+(e==STEAM?2:5);c->wetness=1;c->element=WATER;c->element_time=m->wet_until-g->time;
        if(e==STEAM)game_damage_status_limit(g,c,damage,DAMAGE_DOT|DAMAGE_GUARD|DAMAGE_WEAVE,source_element(g)?damage:INFINITY);
    }else if(e==COLD||e==ICE){
        float stun=wet?.8f:.35f;
        if(wet){clear_wet(m,c);m->frozen_until=g->time+stun;c->frost_state=c->rooting=1;c->element=ICE;c->element_time=stun;}
        if(beast_source_encounter(g,c))beast_source_stun(g,c,stun);else {c->attack=0;c->recover=fmaxf(c->recover,stun);}
    }else if(e==CHARGE||e==CONDUCTIVE){
        float cap=wet?fminf(8,damage+4):damage;game_damage_status_limit(g,c,cap,DAMAGE_WEAVE|DAMAGE_GUARD|(source_element(g)?DAMAGE_STORM:0),source_element(g)?cap:INFINITY);
        clear_wet(m,c);c->element=CHARGE;c->element_time=.7f;
    }
}
void elemental_monsoon(Game *g,Creature *start){
    if(!start||!start->alive||start->gape>0)return;
    if(source_element(g)){Vec3 p=vadd(start->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_WATER,SV_TIDE,p,p,4.5f,1.1f,0);}
    Creature *group[5]={start};int count=1;
    while(count<5){
        Creature *best=NULL;float nearest=4.5001f;
        for(int i=0;i<g->creature_count;i++){
            Creature *q=&g->creatures[i];
            if(!q->alive||!q->hostile||q->gape>0)continue;
            bool used=false;for(int k=0;k<count;k++)used|=group[k]==q;
            float d=xzdist(start->body.pos,q->body.pos);
            if(!used&&d<nearest){nearest=d;best=q;}
        }
        if(!best)break;group[count++]=best;
    }
    for(int i=0;i<count;i++){
        contact_excluding(g,group[i],WATER,2,group,count);
        game_burst(g,vadd(group[i]->body.pos,V3(0,.8f,0)),RGB(.38f,.74f,.98f),12);
    }
    game_notice(g,"Monsoon: a ring of soaking rain.");
}
void elemental_tick(Game *g,Creature *c,float dt){
    ElementalMemory *m=record(g,c);StatusClock *s=status_clock(g,c);if(!m||!s)return;
    if(m->wet_until&&g->time>=m->wet_until){clear_wet(m,c);if(c->element==WATER){c->element=NONE;c->element_time=0;}}
    if(m->burn_until&&g->time>=m->burn_until){clear_burn(m,c);s->burn_next=0;if(c->element==FIRE){c->element=NONE;c->element_time=0;}}
    else if(m->burn_until>g->time&&s->burn_next>0&&g->time>=s->burn_next){
        /* One discrete source beat, never a per-frame bonus or stagger.
         * Native creature health uses four units per source heart. */
        s->burn_next=g->time+1;game_damage_status(g,c,4,DAMAGE_DOT|DAMAGE_PIERCE);
        if(!c->alive)return;
    }
    if(m->frozen_until&&g->time>=m->frozen_until)clear_frozen(m,c);
    if(c->status_time>0){c->status_time=fmaxf(0,c->status_time-dt);if(c->status_time<=0){if(!elemental_frozen(g,c))c->rooting=0;}}
    c->signature=s->mark_until>g->time?(trial_active(g)?s->mark_until-g->time:1):0;
    if(c->element_time<=0&&!elemental_frozen(g,c))c->frost_state=0;
}
bool elemental_burning(const Game *g,const Creature *c){
    const ElementalMemory *r=known(g,c);
    return r?r->burn_until>g->time:c->element==FIRE&&c->element_time>0;
}
static void aura_volume(Mesh *m,Mesh *volume,LeafVolumeKind k,Vec3 p,Vec3 scale,Color hue,float t,float seed,bool low,bool down){
    LeafVolumeFrame f=leaf_volume_upright(p,seed);
    if(down){f.up=vmul(f.up,-1);f.forward=vmul(f.forward,-1);}
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){k,f,scale,hue,t,seed,low});
}
static void hero_charm(Mesh *m,const Game *g,bool mirror,bool low,float strength){
    Vec3 p=g->hero.body.pos;float r=mirror?1.5f:1.25f,h=mirror?1.5f:.9f;
    const int n=mirror?4:5;float speed=mirror?-2.6f:2;
    Color bright=mirror?RGB(.88f,1,1):RGB(1,.73f,.28f),dark=mirror?RGB(.55f,.88f,1):RGB(.89f,.41f,.12f);
    for(int i=0;i<n;i++){
        float a=g->time*speed+i*LEAF_TAU/n;
        Vec3 q=vadd(p,V3(r*cosf(a),h,r*sinf(a)));
        leaf_shell_gem(m,q,V3(.1f,.13f,.1f),3*a,bright,(LeafShellStyle){3*strength,0,i*.16f,.6f});
    }
    float radius=mirror?1.6f:1.35f,offset=mirror?.20f:.15f;
    leaf_shell_sector(m,vadd(p,V3(0,offset,0)),0,LEAF_PI,radius*.84f,radius,NULL,NULL,dark,(LeafShellStyle){1.6f*strength,0,mirror?.2f:.1f,0},low);
}
static AuraPaint paint_auras(Mesh *pigment,Mesh *volume,Mesh *shell,const Game *g,Vec3 focus,Vec3 right,Vec3 up,bool low,bool reduced){
    AuraPaint stats={0};float strength=reduced?.45f:1,time=g->time;
    if(g->hero.ward_until>time){hero_charm(shell,g,false,low,strength);stats.ward=1;}
    if(g->hero.mirror_until>time){hero_charm(shell,g,true,low,strength);stats.mirror=1;}
    LeafParticlePass pass={right,up,low?32:96,low};
    /* Deterministic budget avoids whole-world particle and volume costs. */
    unsigned limit=low?12:24;
    for(int i=0;i<g->creature_count&&stats.actors<limit;i++){
        const Creature *c=&g->creatures[i];
        if(!c->alive||xzdist(c->body.pos,focus)>32)continue;
        bool ice=elemental_frozen(g,c),wet=elemental_wet(g,c)&&!ice;
        bool burn=elemental_burning(g,c),marked=elemental_marked(g,c);
        if(!ice&&!wet&&!burn&&!marked)continue;
        stats.actors++;
        const ElementalMemory *r=known(g,c);
        float seed=leaf_unit(c->seed),height=beast_visual_height(c->species);
        Vec3 p=c->body.pos,base=vadd(p,V3(0,.08f,0));
        if(marked){
            stats.marked++;
            Vec3 top=vadd(p,V3(0,height+.7f,0));
            Color gold=RGB(1,.73f,.28f);
            leaf_shell_sector(shell,top,0,LEAF_PI,.52f,.55f,NULL,NULL,gold,(LeafShellStyle){2.2f*strength,0,seed,0},low);
            for(int k=0;k<3;k++){
                float a=2.6f*time+k*LEAF_TAU/3;
                leaf_shell_gem(shell,vadd(top,V3(.55f*cosf(a),.15f,.55f*sinf(a))),V3(.1f,.1f,.1f),a,gold,(LeafShellStyle){3*strength,0,k*.2f,.5f});
            }
        }
        if(burn){
            stats.burning++;float h=fminf(1.2f,.7f*height),fade=r?clampf((r->burn_until-time)/.2f,0,1):1;
            for(int k=0;k<3;k++){
                float a=k*2.39996f,d=k?.30f*(.64f+.32f*leaf_unit(leaf_hash2(k,17))):0;
                float pulse=.68f+.25f*sinf(time*8+k*2.1f);
                Vec3 q=vadd(base,V3(d*cosf(a),-.03f,d*sinf(a)));
                aura_volume(pigment,volume,k%2?FX_FLAME_B:FX_FLAME_A,q,V3(.62f*h,h*(k?.32f+pulse:1.16f),.51f*h),RGBA(1,.38f,.13f,.94f*fade),time,k,low,false);
            }
            aura_volume(pigment,volume,FX_FLAME_B,vadd(base,V3(.015f,-.01f,0)),V3(.35f*h,.74f*h,.30f*h),RGBA(1,.98f,.35f,.94f*fade),time,8,low,false);
            if(!reduced){
                LeafEmitter e={.kind=LEAF_FLAME,.origin=vadd(p,V3(0,.25f*height,0)),.start=0,.duration=0,.radius=.48f,.size=.23f,.speed=1.1f,.gravity=5,.seed=seed,.from=RGBA(1,.49f,.13f,1),.to=RGBA(1,.16f,.047f,0),.count=low?6:12};
                size_t first=shell->count;leaf_emitter_paint(shell,&pass,&e,time);
                leaf_shell_style_range(shell,first,(LeafShellStyle){1.1f*strength,0,seed,.1f});
            }
        }
        if(ice){
            stats.frozen++;float fade=r?clampf((r->frozen_until-time)/.45f,0,1):1;
            leaf_shell_snow(shell,vadd(p,V3(0,.14f,0)),.9f,NULL,NULL,RGB(.83f,1,1),(LeafShellStyle){1.1f*strength*fade,.03f,seed,0});
            for(int k=0;k<4;k++){
                float a=k*LEAF_TAU/4+seed*LEAF_TAU;
                aura_volume(pigment,volume,FX_ICE,vadd(base,V3(.6f*cosf(a),0,.6f*sinf(a))),V3(.42f,.55f+.16f*sinf(k+time),.42f),RGBA(.28f,.68f,.86f,fade),time,a,low,false);
            }
        }else if(wet){
            stats.wet++;float fade=r?clampf((r->wet_until-time)/.7f,0,1):1;
            aura_volume(pigment,volume,FX_POOL,base,V3(.72f,.30f,.72f),RGBA(.07f,.30f,.56f,.50f*fade),time,.4f,low,false);
            for(int k=0;k<4;k++){
                float a=k*1.57f+seed*LEAF_TAU,u=fmodf(.90f*time+k*.23f,1);
                Vec3 q=vadd(base,V3(.40f*cosf(a),height*(1-u),.40f*sinf(a)));
                aura_volume(pigment,volume,FX_DROPLET,q,V3(.15f,.24f,.15f),RGBA(.20f,.54f,.86f,.76f*fade),time,k,low,true);
            }
        }
    }
    return stats;
}
AuraPaint elemental_auras(Mesh *pigment,Mesh *shell,const Game *g,Vec3 focus,Vec3 right,Vec3 up,bool low,bool reduced){
    return paint_auras(pigment,NULL,shell,g,focus,right,up,low,reduced);
}
/* The aura catalogue contains only mapped elemental volumes. No other
   geometry is sent through this stream. */
AuraPaint elemental_auras_view(Mesh *volume,Mesh *shell,const Game *g,Vec3 focus,Vec3 right,Vec3 up,bool low,bool reduced){
    return paint_auras(NULL,volume,shell,g,focus,right,up,low,reduced);
}
void elemental_effects(Mesh *m,const Game *g,bool reduced){
    for(int i=0;i<24;i++){
        const ElementalArc *a=&g->elemental_arcs[i];float t=(g->time-a->born)/.65f;
        if(!a->active||t<0||t>=1)continue;
        Vec3 d=vsub(a->to,a->from),side=vunit(vcross(d,V3(0,1,0))),previous=a->from;
        int n=reduced?6:12;float f=(1-t)*(reduced?.6f:1);
        for(int k=1;k<=n;k++){
            float u=k/(float)n;Vec3 p=vlerp(a->from,a->to,u);
            float wobble=k==n?0:sinf(k*7.1f+i*1.4f+g->time*34)*(.18f+.12f*a->master);
            p=vadd(p,vadd(vmul(side,wobble),V3(0,wobble*.6f,0)));
            mesh_tube(m,previous,p,.065f*f,.065f*f,6,RGBA(.58f,.40f,1,f*.67f));
            mesh_tube(m,previous,p,.024f*f,.024f*f,6,RGBA(1,.90f,1,f));previous=p;
        }
    }
}
