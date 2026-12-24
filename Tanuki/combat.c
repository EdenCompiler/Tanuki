#include "source_vfx.h"
#include "projectile_trace.h"
#include "soundscape.h"
#include "foe_ai.h"
#include "combat.h"
#include "community.h"
#include "kinetics.h"
#include "gear.h"
#include "magic.h"
#include "bestiary.h"
#include "encounters.h"
#include "deeds.h"
#include "landmarks.h"
#include "../Leaf/fxgeo.h"
#include "../Leaf/shapes.h"
#include "../Leaf/geometry.h"
#include <string.h>
static const LeafActionProfile claw={CLAW_DURATION,CLAW_CONTACT,CLAW_CANCEL};
static const LeafActionProfile roll={ROLL_DURATION,0,1};
float combat_slash_progress(const Game *g){
    return g->combat.slashing?leaf_action_progress(claw,g->combat.slash_started,g->time):1;
}
float combat_roll_progress(const Game *g){
    return g->combat.rolling?leaf_action_progress(roll,g->combat.roll_started,g->time):1;
}
float combat_action_yaw(const Game *g,float fallback){
    if(g->combat.slashing)return g->combat.slash_yaw;
    if(g->combat.rolling)return atan2f(g->combat.roll_direction.x,g->combat.roll_direction.z);
    return fallback;
}
void combat_reset(Game *g){
    g->hero_drive.ready=false;g->hero_jump_until=0;
    g->hero_wish=WISH_NONE;g->hero_facing_ready=false;
    g->combat=(CombatRuntime){0};g->hero.attack_cd=0;g->hero.dodge=0;g->hero.combo=0;g->hero.combo_until=0;
}
bool combat_vulnerable(const Game *g){
    return g->hero.dodge<=0&&g->time>=g->combat.invulnerable_until&&
        (g->mode!=SANDBOX||!g->creative.invulnerable);
}
static void impact(Game *g,Vec3 p,float yaw,float amount,float size,uint8_t kind){
    CombatRuntime *c=&g->combat;
    c->impacts[c->next_impact++%COMBAT_IMPACT_LIMIT]=(CombatImpact){p,g->time,size,yaw,amount,kind};
}
void combat_status_event(Game *g,const Creature *foe,float amount,unsigned kind){
    impact(g,vadd(foe->body.pos,V3(0,.72f,0)),0,amount,.65f,(uint8_t)kind);
}
void combat_block_event(Game *g,const Creature *foe){
    combat_status_event(g,foe,0,COMBAT_LABEL_BLOCK);
    Vec3 source=vadd(foe->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_BURST,SV_GOLD,source,source,.7f,.35f,0);
    game_burst(g,vadd(foe->body.pos,V3(0,.72f,0)),RGB(1,.73f,.28f),6);
    sound_emit(g,LEAF_CUE_IMPACT,foe->body.pos,.44f,true);
}
void combat_defence_event(Game *g,bool mirror){
    impact(g,g->hero.body.pos,0,0,mirror?3.2f:1.35f,mirror?COMBAT_LABEL_MIRROR:COMBAT_LABEL_WARD);
    sound_emit(g,LEAF_CUE_WARD,g->hero.body.pos,.68f,false);
}
void combat_damage_event(Game *g,const Creature *foe,float amount){
    if(g->terrain&&g->terrain->reference_grid&&foe->hostile&&amount>0){float scale=source_foe_scale(g,foe),dealt=scale>0?amount/scale:amount*.25f;Vec3 p=vadd(foe->body.pos,V3(0,.72f,0));
        source_vfx_emit(g,SV_BURST,SV_SPARK,p,p,fminf(1.7f,.55f+.15f*dealt),.45f,0);source_vfx_emit(g,SV_SLASH,SV_SPARK,p,p,fminf(1.6f,.7f+.1f*dealt),.28f,0);}
    if(!g->combat.in_claw_contact&&foe->hostile&&amount>=.9f)
        impact(g,vadd(foe->body.pos,V3(0,.72f,0)),0,amount,.65f,4);
}
float combat_hit_flash(const Game *g,const Creature *foe){
    float t=0;
    for(int i=0;i<COMBAT_IMPACT_LIMIT;i++){
        const CombatImpact *e=&g->combat.impacts[i];float age=g->time-e->born;
        if(e->kind&&e->kind!=3&&e->kind<32&&age>=0&&age<.11f&&xzdist(e->position,foe->body.pos)<foe->body.radius+.70f)
            t=fmaxf(t,1-age/.11f);
    }
    return t;
}
static bool receive(Game *g,Creature *attacker,Vec3 source,float power,bool hearts){
    if(!combat_vulnerable(g)||magic_protect_at(g,attacker,source,attacker?1.7f:.95f))return false;
    Hero *h=&g->hero;CombatRuntime *c=&g->combat;
    float hurt=fmaxf(1,power-gear_stats(h).guard);
    bool source_mode=g->terrain&&g->terrain->reference_grid&&g->mode==STORY;
    bool source_hit=source_mode&&(hearts||(attacker&&source_foe_hit_hearts(g,attacker->species)>0));
    if(source_hit)
        hurt=100.f*fmaxf(1,source_difficulty_count(g,roundf(power*.1f),ADVENTURE_DAMAGE)-gear_stats(h).guard)/source_hero_hearts(g);
    /* Purchased hearts increase actual survival, not just the displayed cap. */
    if(!source_hit&&g->terrain&&g->terrain->reference_grid&&g->source_shop_bought[0])
        hurt*=((8.f+clampf(h->rank-1,0,4))/source_hero_hearts(g));
    h->hp=fmaxf(0,h->hp-hurt);
    c->slashing=false;c->rolling=false;c->buffered=false;h->attack_cd=0;
    g->deeds.drum_end=0;g->deeds.drum_strike=0;
    c->hurt_until=g->time+.38f;c->invulnerable_until=g->time+1.1f;c->shake=.80f;
    Vec3 away=vsub(h->body.pos,source);away.y=0;
    if(vlen(away)<.05f)away=V3(-sinf(h->yaw),0,-cosf(h->yaw));
    g->hero_drive.ready=false;
    if(source_physics_active(g))g->source_hero_drift=V3(0,0,0);
    Vec3 push=vmul(vunit(away),9.f);h->body.velocity.x=push.x;h->body.velocity.z=push.z;
    game_burst(g,vadd(h->body.pos,V3(0,.4f,0)),RGB(.91f,.22f,.17f),12);
    return true;
}
bool combat_receive(Game *g,Creature *attacker,Vec3 source,float power){return receive(g,attacker,source,power,false);}
bool combat_receive_source_projectile(Game *g,Vec3 source,float hearts){return receive(g,NULL,source,hearts*10,true);}
bool combat_freeze(Game *g,float dt){
    CombatRuntime *c=&g->combat;
    c->shake=fmaxf(0,c->shake-dt*3);
    if(c->hitstop<=0)return false;
    c->hitstop=fmaxf(0,c->hitstop-dt);return true;
}
static float assist_yaw(const Game *g,float desired,bool directional){
    float distance=directional?5.f:7.f,best=desired;Vec3 p=g->hero.body.pos;
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];
        if(!c->alive||!c->hostile||c->gape>0||c->species==KAKKO_BODY)continue;
        Vec3 d=vsub(c->body.pos,p);float len=hypotf(d.x,d.z);
        if(len<.05f||len>=distance||fabsf(d.y)>2.4f)continue;
        float a=atan2f(d.x,d.z);
        if(directional&&fabsf(remainderf(a-desired,LEAF_TAU))>.85f)continue;
        best=a;distance=len;
    }
    return best;
}
static void begin_claw_aim(Game *g,float yaw){
    Hero *h=&g->hero;CombatRuntime *c=&g->combat;
    bool chain=c->slashing||g->time<h->combo_until;
    h->combo=chain?(uint8_t)(1+h->combo%3):1;
    c->slash_index=h->combo;c->slash_started=g->time;c->slash_yaw=yaw;g->hero_facing=yaw;g->hero_facing_ready=true;
    c->slashing=true;c->contact_done=false;c->buffered=false;
    h->attack_cd=CLAW_DURATION;
    g->hero_drive.ready=false;
    if(source_physics_active(g))g->source_hero_drift=V3(0,0,0);
    h->body.velocity.x=5.5f*sinf(c->slash_yaw);
    h->body.velocity.z=5.5f*cosf(c->slash_yaw);
}
static void begin_claw(Game *g){begin_claw_aim(g,assist_yaw(g,g->hero.yaw,true));}
void game_attack(Game *g){
    CombatRuntime *c=&g->combat;
    if(!trial_can_act(g)||drum_busy(g))return;
    bool ready=!c->rolling&&g->time>=c->hurt_until&&(!c->slashing||
                    (c->contact_done&&combat_slash_progress(g)>=CLAW_CANCEL));
    if(ready&&(!g->hero.attack_cd||c->slashing))begin_claw(g);
    else{c->buffered=true;c->buffered_until=g->time+COMBAT_BUFFER;}
}
bool combat_start_roll(Game *g,Vec3 direction){
    Hero *h=&g->hero;CombatRuntime *c=&g->combat;
    if(!h->body.grounded||h->stamina<20||c->rolling||drum_busy(g)||
       g->time<c->hurt_until||(!c->slashing&&h->attack_cd>.01f)||
       (c->slashing&&(!c->contact_done||combat_slash_progress(g)<CLAW_CANCEL)))return false;
    c->slashing=false;c->buffered=false;c->rolling=true;c->roll_started=g->time;
    c->roll_direction=vunit(direction);g->hero_facing=atan2f(direction.x,direction.z);g->hero_facing_ready=true;h->dodge=ROLL_IFRAMES;h->stamina-=20;h->attack_cd=0;
    return true;
}
/* One intent slot shared by all four action buttons, as in the original.
 * Fresh requests replace old ones; the simulation clock freezes in hit-stop. */
void combat_queue_input(Game *g,MoveInput input){
    CombatWish fresh=input.dodge?WISH_DODGE:input.drum?WISH_DRUM:input.attack?WISH_CLAW:input.jump?WISH_JUMP:WISH_NONE;
    if(fresh!=WISH_NONE){
        g->hero_wish=(uint8_t)fresh;
        g->hero_wish_until=g->time+(fresh==WISH_JUMP?.14f:COMBAT_BUFFER);
        g->combat.buffered=false;
    }
}
CombatWish combat_current_wish(Game *g){
    if(g->time>=g->hero_wish_until)g->hero_wish=WISH_NONE;
    return (CombatWish)g->hero_wish;
}
bool combat_begin_wish(Game *g,CombatWish wish,Vec3 direction){
    CombatRuntime *c=&g->combat;
    if(!g->hero_facing_ready){g->hero_facing=g->hero.yaw;g->hero_facing_ready=true;}
    if(g->time<c->hurt_until||c->rolling||drum_busy(g))return false;
    bool cancelable=c->slashing&&c->contact_done&&combat_slash_progress(g)>CLAW_CANCEL;
    if(c->slashing&&!cancelable)return false;
    float len2=vdot(direction,direction);
    if(wish==WISH_DODGE)
        return combat_start_roll(g,len2>.04f?direction:V3(sinf(g->hero_facing),0,cosf(g->hero_facing)));
    if(wish==WISH_DRUM)return !c->slashing&&drum_start(g);
    if(wish==WISH_CLAW){
        bool directional=len2>.1f;
        float yaw=directional?atan2f(direction.x,direction.z):g->hero_facing;
        begin_claw_aim(g,assist_yaw(g,yaw,directional));
        return true;
    }
    return false;
}
static void strike(Game *g){
    Hero *h=&g->hero;CombatRuntime *c=&g->combat;bool spin=c->slash_index==3;
    Vec3 forward=V3(sinf(c->slash_yaw),0,cosf(c->slash_yaw));
    float reach=h->species==SERPENT?(spin?4:2.85f):(spin?3.7f:3);
    /* Scaled to this port's 100HP progression; same source reach, cone,
       timing, finisher bonus, propulsion and shield behavior. */
    float power=g->terrain->reference_grid&&g->mode==STORY?4*(2+gear_stats(h).claw+(spin?1:0))+source_might_bonus(g):4+h->rank*1.2f+gear_stats(h).claw+source_might_bonus(g)+(spin?2:0);
    bool hit=false;unsigned n=(unsigned)g->creature_count;
    c->strikes++;deeds_note(g,DEED_EVENT_CLAW,0);
    if(source_civic_rules(g))community_source_civilian_claw(g,c->slash_yaw,spin);
    for(unsigned i=0;i<n;i++){
        Creature *foe=&g->creatures[i];
        if(!foe->alive||!foe->hostile||(source_civic_rules(g)&&foe->soldier)||foe->species==KAKKO_BODY||foe->gape>0)continue;
        Vec3 offset=vsub(foe->body.pos,h->body.pos);if(fabsf(offset.y)>2.4f)continue;
        offset.y=0;float d=vlen(offset);
        if(d>reach+foe->body.radius||(!spin&&d>.15f&&vdot(offset,forward)<d*.2674988f))continue;
        float before=foe->hp;c->in_claw_contact=true;float dealt=game_damage_status(g,foe,power,DAMAGE_GUARD);c->in_claw_contact=false;
        if(dealt<=0){hit=true;continue;}
        if(foe->alive&&!foe->boss_anchored&&foe->gape<=0&&!source_foe_poise(g,foe)){
            Vec3 impulse=vmul(d<.15f?forward:vunit(offset),spin?7:3);
            if(source_physics_active(g))source_foe_add_momentum(g,foe,impulse);
            else foe->body.velocity=vadd(foe->body.velocity,impulse);
        }
        impact(g,vadd(foe->body.pos,V3(0,.72f,0)),c->slash_yaw,before-foe->hp,spin?1.15f:.85f,spin?2:1);
        sound_emit(g,LEAF_CUE_IMPACT,foe->body.pos,.68f,true);
        hit=true;c->connections++;
    }
    for(int i=0;i<MAX_PROJECTILES;i++){
        Projectile *p=&g->shots[i];
        if(!p->active||!p->enemy||xzdist(p->pos,h->body.pos)>reach||fabsf(p->pos.y-h->body.pos.y)>2)continue;
        foe_ai_shot_done(g,i,FOE_MISS);p->active=false;game_burst(g,p->pos,RGB(.78f,.82f,1),5);
        impact(g,p->pos,c->slash_yaw,0,.55f,3);hit=true;c->swats++;
    }
    if(source_civic_rules(g))hit|=source_civic_area(g,h->body.pos,spin?3.7f:3.f,2+gear_stats(h).claw,!spin,c->slash_yaw);
    hit|=kinetic_player_blow(g,forward,spin,reach,spin?7:4);
    c->shake=hit?.45f:.04f;
    if(hit)c->hitstop=fmaxf(c->hitstop,spin?.075f:.045f);
    Vec3 p=vadd(h->body.pos,V3(0,.75f,0));source_vfx_emit(g,SV_CLAW,SV_MOON,p,vadd(p,forward),spin?2.2f:1.7f,.24f,spin?2:c->slash_index==2?1:0);
    game_burst(g,vadd(h->body.pos,vadd(vmul(forward,spin?.4f:1),V3(0,.76f,0))),RGB(.92f,.76f,.45f),spin?8:4);
}
void combat_tick(Game *g){
    CombatRuntime *c=&g->combat;
    if(c->rolling&&combat_roll_progress(g)>=1)c->rolling=false;
    if(c->slashing){
        float p=combat_slash_progress(g);
        if(!c->contact_done&&p>=CLAW_CONTACT){c->contact_done=true;strike(g);}
        g->hero.attack_cd=CLAW_DURATION*(1-p);
        if(p>=1){c->slashing=false;g->hero.combo_until=g->time+.5f;}
    }
    if(c->buffered&&g->time>c->buffered_until)c->buffered=false;
    if(c->buffered&&!c->rolling&&g->time>=c->hurt_until&&!drum_busy(g)&&
       (!c->slashing||(c->contact_done&&combat_slash_progress(g)>=CLAW_CANCEL)))
        begin_claw(g);
}
static Color spell_impact_color(Element e){
    switch(e){
    case FIRE:return RGB(1,.42f,.12f);case WATER:return RGB(.27f,.76f,1);
    case COLD:case ICE:return RGB(.69f,.91f,1);
    case CHARGE:case CONDUCTIVE:return RGB(.87f,.69f,1);
    case STEAM:return RGB(.78f,.85f,.88f);default:return RGB(.78f,.66f,1);
    }
}
void combat_spell_impact(Game *g,Vec3 point,Vec3 velocity,Element element,float power,bool surface){
    float size=clampf(.35f+.09f*power,.45f,1.35f);
    impact(g,point,atan2f(velocity.x,velocity.z),power,size,(uint8_t)(5+element));
    SourceVfxHue hue=element==FIRE?SV_FIRE_HUE:element==WATER?SV_TIDE:element==ICE||element==COLD?SV_FROST:element==STEAM?SV_STEAM_HUE:element==CHARGE||element==CONDUCTIVE?SV_STORM:SV_MOON;
    source_vfx_emit(g,SV_BURST,surface?SV_DUST:hue,point,point,surface?.8f:.85f,surface?.4f:.45f,0);
    game_burst(g,point,spell_impact_color(element),surface?8:12);
    sound_emit(g,sound_element(element),point,.68f,true);
    if(!surface)g->combat.shake=fmaxf(g->combat.shake,.20f*size);
}
/* Non-damaging visual events use spare impact kinds; the combat HUD
 * ignores their zero damage and the existing runtime/save layout stays. */
enum {IMPACT_SHOCK=32,IMPACT_INK=33};
void combat_ground_impact(Game *g,Vec3 point,float radius){
    impact(g,point,0,0,radius,IMPACT_SHOCK);source_vfx_emit(g,SV_SHOCK,SV_EARTH,point,point,radius,.42f,0);
    g->combat.shake=fmaxf(g->combat.shake,.45f);
}
void combat_ink_impact(Game *g,Vec3 point,Vec3 velocity){
    impact(g,point,atan2f(velocity.x,velocity.z),0,.95f,IMPACT_INK);
    source_vfx_emit(g,SV_BURST,SV_MOON,point,point,.45f,.25f,0);game_burst(g,point,RGB(.72f,.42f,1),10);
    sound_emit(g,LEAF_CUE_STRIKE,point,.38f,true);
}
void combat_shell_effects(const Game *g,Mesh *m,bool low,bool reduced){
    float brightness=reduced?.45f:1;
    for(int i=0;i<COMBAT_IMPACT_LIMIT;i++){
        const CombatImpact *e=&g->combat.impacts[i];
        if(g->terrain->reference_grid&&e->kind==IMPACT_SHOCK)continue; /* typed source shell above */
        if(e->kind!=IMPACT_SHOCK&&e->kind!=IMPACT_INK&&e->kind!=COMBAT_LABEL_WARD&&e->kind!=COMBAT_LABEL_MIRROR)continue;
        float p=(g->time-e->born)/.42f;if(p<0||p>=1)continue;
        float reach=e->size*fmaxf(.02f,1-(1-p)*(1-p)),fade=1-p;
        Color hue=e->kind==IMPACT_SHOCK?RGB(.95f,.62f,.33f):e->kind==COMBAT_LABEL_WARD?RGB(1,.73f,.28f):e->kind==COMBAT_LABEL_MIRROR?RGB(.55f,.88f,1):RGB(.72f,.42f,1);
        Vec3 o=e->position;o.y=terrain_height(g->terrain,o.x,o.z)+.15f;
        float seed=leaf_unit((unsigned)i+109);
        leaf_shell_sector(m,o,0,LEAF_PI,.94f*reach,reach,terrain_height,g->terrain,hue,(LeafShellStyle){3.2f*fade*brightness,.7f*p,seed,0},low);
        leaf_shell_sector(m,o,0,LEAF_PI,.385f*reach,.70f*reach,terrain_height,g->terrain,hue,(LeafShellStyle){2*fade*fade*brightness,.9f*p,seed+.2f,0},low);
        if(!reduced&&reach>.1f){
            size_t first=m->count;
            /* Upper section of the expanding shell, like source paint-shock. */
            const Mesh *shape=leaf_unit_mesh_cached("dome");
            if(shape)mesh_append_pose(m,shape,(Transform){o,V3(.85f*reach,.35f*reach,.85f*reach),quat_axis(V3(0,1,0),0)},hue);
            leaf_shell_style_range(m,first,(LeafShellStyle){1.6f*fade*fade,.8f*p,seed+.4f,1});
        }
    }
}
void combat_drum_impact(Game *g,bool hit){
    g->combat.shake=hit?.70f:.50f;
    if(hit)g->combat.hitstop=fmaxf(g->combat.hitstop,.085f);
}
void combat_effects(const Game *g,Mesh *m,Vec3 hand,bool hand_valid,bool reduced){
    const CombatRuntime *c=&g->combat;float strength=reduced?.45f:1;
    Color core=RGBA(1,.95f,.70f,.85f*strength),ghost=RGBA(1,.70f,.35f,.39f*strength);
    if(c->slashing){
        float p=combat_slash_progress(g),sweep=clampf((p-.20f)/.50f,0,1),side=c->slash_index==2?-1:1;
        if(sweep>0&&sweep<1){bool spin=c->slash_index==3;
            float radius=spin?2.5f:1.9f,fade=1-.5f*smoothstep(.7f,1,sweep);
            Vec3 origin=vadd(g->hero.body.pos,V3(0,.80f,0));
            float angle=c->slash_yaw+(spin?LEAF_TAU*sweep:side*(1.1f-2.2f*sweep));
            Color a=core,b=ghost;a.a*=fade;b.a*=fade;
            leaf_fx_crescent(m,origin,angle,radius,spin?LEAF_TAU:LEAF_PI,.50f,.12f,side*.14f,sweep*.46f,a);
            leaf_fx_crescent(m,origin,angle-side*.20f,radius*1.12f,spin?LEAF_TAU:LEAF_PI*1.4f,.70f,.2f,side*.17f,sweep*.62f,b);
        }
        if(hand_valid&&c->slash_index<3&&p>.20f&&p<.76f){
            Color a=RGBA(1,.88f,.48f,strength*leaf_action_window(p,.20f,.32f,.58f,.76f));
            leaf_fx_crescent(m,hand,c->slash_yaw+side*.55f,.55f,LEAF_PI,.50f,.12f,0,p*.45f,a);
        }
    }
    for(int i=0;i<COMBAT_IMPACT_LIMIT;i++){
        const CombatImpact *e=&c->impacts[i];float p=(g->time-e->born)/.27f;
        if(!e->kind||e->kind==4||e->kind>=IMPACT_SHOCK||p<0||p>1)continue;
        if(e->kind>=5){
            Color spark=spell_impact_color((Element)(e->kind-5));spark.a=(1-p)*strength*.88f;
            float radius=e->size*(.25f+1.3f*p);
            leaf_fx_crescent(m,e->position,e->yaw+LEAF_PI*.5f,radius,LEAF_PI,.36f,.09f,1.20f,p,spark);
            leaf_fx_crescent(m,e->position,e->yaw-LEAF_PI*.5f,radius*.74f,LEAF_PI,.32f,.07f,-1.20f,p,spark);
            continue;
        }
        Color a=e->kind==3?RGBA(.56f,.80f,1,.80f*strength*(1-p)):RGBA(1,.82f,.42f,.85f*strength*(1-p));
        float r=e->size*(.65f+.75f*p);
        leaf_fx_crescent(m,e->position,e->yaw+2.4f*p,r,LEAF_PI,.50f,.12f,.65f,p,a);
        leaf_fx_crescent(m,e->position,e->yaw+LEAF_PI*.5f-2.4f*p,r*.86f,LEAF_PI,.42f,.12f,-.55f,p,a);
    }
}
