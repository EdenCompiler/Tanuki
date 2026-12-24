#include "kinetics.h"
#include "foe_ai.h"
#include "tactics.h"
#include "resources.h"
#include "models.h"
#include "../Leaf/fxgeo.h"
#include "combat.h"
#include "bestiary.h"
#include "rivals.h"
#include "sculpts.h"
#include "../Leaf/mesh_bank.h"
#include "../Leaf/surface.h"
#include "../Leaf/geometry.h"
#include "../Leaf/shapes.h"
#include "gear.h"
#include "magic.h"
#include "encounters.h"
#include "room_plan.h"
#include "dungeons.h"
#include "landmarks.h"
#include "projectile_trace.h"
#include <stdio.h>
#include <string.h>
static const BeastSpec specs[] = {
    {"Lantern Moth",
     18,
     3.2f,
     .60f,
     6,
     {{ATTACK_FAN, ATTACK_CURSE}, {ATTACK_FAN, ATTACK_CURSE}, {ATTACK_FAN, ATTACK_CURSE}},
     {2, 2, 2},
     false},
    {"Briar Maw",
     24,
     1.65f,
     .78f,
     7,
     {{ATTACK_CURSE, ATTACK_SLAM}, {ATTACK_CURSE, ATTACK_SLAM}, {ATTACK_CURSE, ATTACK_SLAM}},
     {2, 2, 2},
     false},
    {"Paper Mantis",
     21,
     4.4f,
     .72f,
     7,
     {{ATTACK_SLASH, ATTACK_CHARGE}, {ATTACK_SLASH, ATTACK_CHARGE}, {ATTACK_SLASH, ATTACK_CHARGE}},
     {2, 2, 2},
     false},
    {"Glass Wisp",
     21,
     3.0f,
     .68f,
     7,
     {{ATTACK_CURSE, ATTACK_FAN}, {ATTACK_CURSE, ATTACK_FAN}, {ATTACK_CURSE, ATTACK_FAN}},
     {2, 2, 2},
     false},
    {"Archive Warden",
     78,
     2.6f,
     1.05f,
     12,
     {{ATTACK_SLASH, ATTACK_SLAM},
      {ATTACK_SLAM, ATTACK_CURSE, ATTACK_SLASH},
      {ATTACK_CHARGE, ATTACK_SLAM, ATTACK_SLASH}},
     {2, 3, 3},
     true},
    {"Red Sentinel",
     90,
     3.5f,
     1.25f,
     12,
     {{ATTACK_CHARGE, ATTACK_SLASH},
      {ATTACK_CHARGE, ATTACK_FAN, ATTACK_SLASH},
      {ATTACK_CHARGE, ATTACK_SLAM, ATTACK_CHARGE, ATTACK_FAN}},
     {2, 3, 4},
     true},
    {"Hollow Astronomer",
     105,
     2.3f,
     1.35f,
     12,
     {{ATTACK_SUMMON, ATTACK_CURSE},
      {ATTACK_FAN, ATTACK_CURSE, ATTACK_SUMMON},
      {ATTACK_CURSE, ATTACK_FAN, ATTACK_SLAM, ATTACK_SUMMON}},
     {2, 3, 4},
     true},
    {"The Redactor",
     135,
     2.15f,
     1.55f,
     15,
     {{ATTACK_SLASH, ATTACK_EDICT, ATTACK_SLAM},
      {ATTACK_ANNULUS, ATTACK_EDICT, ATTACK_FAN},
      {ATTACK_CHARGE, ATTACK_ANNULUS, ATTACK_EDICT, ATTACK_SLASH}},
     {3, 3, 4},
     true}};
static const BeastSpec guardian = {"The Guardian",
                                   95,
                                   2.2f,
                                   1.1f,
                                   13,
                                   {{ATTACK_SLAM, ATTACK_SLASH},
                                    {ATTACK_CURSE, ATTACK_SLAM},
                                    {ATTACK_CHARGE, ATTACK_SLAM, ATTACK_ANNULUS}},
                                   {2, 2, 3},
                                   true};
/* R9 original opponents, expressed at native C health/damage scale.
 * Keep the authored speed, role reach and body radius. */
static const BeastSpec arena_specs[] = {
    {"Ink Imp", 16, 4.8f, .55f, 7, {{ATTACK_SLASH}}, {1, 1, 1}, false},
    {"Shellback", 32, 2.3f, .95f, 10, {{ATTACK_SLAM}}, {1, 1, 1}, false},
    {"Spitter", 16, 2.6f, .60f, 7, {{ATTACK_FAN}}, {1, 1, 1}, false},
    {"Dash", 24, 3.2f, .95f, 10, {{ATTACK_CHARGE}}, {1, 1, 1}, false},
    {"Open Parenthesis",
     28,
     0,
     1.60f,
     14,
     {{ATTACK_BITE, ATTACK_FAN}, {ATTACK_BITE, ATTACK_FAN}, {ATTACK_BITE, ATTACK_FAN}},
     {2, 2, 2},
     true},
    {"Gama the Toad Scribe",
     72,
     3.0f,
     .90f,
     10,
     {{ATTACK_CHARGE, ATTACK_LEAP, ATTACK_SWEEP},
      {ATTACK_LEAP, ATTACK_SWEEP, ATTACK_CHARGE},
      {ATTACK_CHARGE, ATTACK_SWEEP, ATTACK_LEAP}},
     {3, 3, 3},
     true},
    {"Kon the Fox Merchant",
     64,
     4.6f,
     .60f,
     10,
     {{ATTACK_CHARGE, ATTACK_FAN, ATTACK_BLINK},
      {ATTACK_FAN, ATTACK_BLINK, ATTACK_CHARGE},
      {ATTACK_BLINK, ATTACK_CHARGE, ATTACK_FAN}},
     {3, 3, 3},
     true},
    {"Fukuro the Owl Professor",
     80,
     3.0f,
     .70f,
     10,
     {{ATTACK_RAIN, ATTACK_FAN, ATTACK_BLINK, ATTACK_NOVA},
      {ATTACK_FAN, ATTACK_BLINK, ATTACK_NOVA, ATTACK_RAIN},
      {ATTACK_RAIN, ATTACK_FAN, ATTACK_BLINK, ATTACK_NOVA}},
     {4, 4, 4},
     true},
    {"Daruma the Wishing Doll",
     120,
     2.6f,
     1.0f,
     16,
     {{ATTACK_SWEEP, ATTACK_NOVA, ATTACK_LEAP, ATTACK_RAIN},
      {ATTACK_NOVA, ATTACK_LEAP, ATTACK_RAIN, ATTACK_CHARGE},
      {ATTACK_RAIN, ATTACK_CHARGE, ATTACK_LEAP, ATTACK_SWEEP}},
     {4, 4, 4},
     true}};
static const BeastSpec margins[] = {
    {"Great Asterisk",
     112,
     2.4f,
     1.4f,
     14,
     {{ATTACK_SUMMON}, {ATTACK_SUMMON}, {ATTACK_SUMMON}},
     {1, 1, 1},
     true},
    {"Yamata-no-Kakko", 1, 0, 4.4f, 0, {{0}}, {0}, false},
    {"Comma", 12, 5.4f, .50f, 7, {{ATTACK_SLASH}}, {1, 1, 1}, false},
    {"Tilde", 20, 3.6f, .70f, 7, {{ATTACK_SLASH}}, {1, 1, 1}, false},
    {"Dagger", 16, 3.6f, .55f, 14, {{ATTACK_CHARGE}}, {1, 1, 1}, false},
    {"Ampersand", 20, 2.4f, .75f, 7, {{ATTACK_SUMMON}}, {1, 1, 1}, false},
};
/* Source heights are the actual reference's combat presentation metrics,
 * independent of collision radius. They position status marks above heads. */
float beast_visual_height(Species species){
    switch(species){
    case REDACTOR:return 5.8f; case OPEN_PARENTHESIS: case KAKKO_BODY:return 5.4f;
    case GREAT_ASTERISK:return 4; case AMPERSAND:return 3.1f;
    case ASTRONOMER:return 3.5f; case ARCHIVE_WARDEN:return 2.8f;
    case RIVAL_FUKURO:return 2.5f; case SPITTER:return 2.4f;
    case RIVAL_DARUMA:case DAGGER:return 2.2f;
    case DASH: case PAPER_MANTIS:case GLASS_WISP:return 2.1f;
    case LANTERN_MOTH:case RED_SENTINEL:case TILDE:case RIVAL_KON:return 2;
    case SHELL:return 1.9f;case BRIAR_MAW:return 1.8f;
    case RIVAL_GAMA:return 1.7f;case COMMA:return 1.4f;default:return 1.6f;
    }
}
const BeastSpec *beast_spec(Species s) {
    if (s == GUARDIAN)
        return &guardian;
    if (s >= LANTERN_MOTH && s <= REDACTOR)
        return &specs[s - LANTERN_MOTH];
    if (s >= IMP && s <= RIVAL_DARUMA)
        return &arena_specs[s - IMP];
    if (s >= GREAT_ASTERISK && s <= AMPERSAND)
        return &margins[s - GREAT_ASTERISK];
    return NULL;
}
bool beast_is_boss(Species s) {
    const BeastSpec *b = beast_spec(s);
    return b && b->boss;
}
void beast_anchor_head(Creature *head, Vec3 center) {
    if (!head || head->species != OPEN_PARENTHESIS)
        return;
    head->boss_anchor = center;
    head->boss_anchored = true;
    head->body.mass = 200;
    head->body.friction = 25;
    head->recover = 1.0f + .15f * (head->role & 7);
}
bool beast_begin_gape(Game *g, Creature *head) {
    if (head->species != OPEN_PARENTHESIS || head->gape < 0)
        return false;
    if (head->gape == 0) {
        head->gape = 9;
        if(source_foe_hit_hearts(g,head->species)>0)g->source_foe_life[head-g->creatures].gape_until=g->time+9.f;
        head->attack = head->recover = 0;
        if(beast_source_encounter(g,head))g->combat.hitstop=fmaxf(g->combat.hitstop,.09f);
        head->shield = false;
        game_burst(g, head->body.pos, RGB(1, .84f, .38f), 24);
        game_notice(g, "A head gapes! Close it with SEAL before it wakes.");
    }
    return true;
}
bool beast_close_gaping(Game *g, float reach) {
    Creature *found = NULL;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        float dist = xzdist(g->hero.body.pos, c->body.pos);
        if (c->alive && c->species == OPEN_PARENTHESIS && c->gape > 0 && dist <= reach) {
            reach = dist;
            found = c;
        }
    }
    if (!found)
        return false;
    found->gape = -1;
    game_damage(g, found, 1);
    game_burst(g, found->body.pos, RGB(1, .84f, .38f), 26);
    game_notice(g, "An Open Parenthesis closes.");
    return true;
}
void beast_release_brood(Game *g, const Creature *summoner) {
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->minion && c->owner_seed == summoner->seed && c != summoner) {
            c->alive = false;
            source_foe_die(g,c);
            game_burst(g, c->body.pos, RGB(.53f, .64f, .84f), 5);
        }
    }
}
static unsigned brood_size(const Game *g, const Creature *master) {
    unsigned count = 0;
    for (int i = 0; i < g->creature_count; ++i) {
        const Creature *c = &g->creatures[i];
        if (c->alive && c->minion && c->owner_seed == master->seed)
            ++count;
    }
    return count;
}
static float radius(AttackKind k, int stage) {
    switch (k) {
    case ATTACK_SLASH:
        return 2.7f + stage * .4f;
    case ATTACK_SLAM:
        return 3.2f + stage * .65f;
    case ATTACK_CURSE:
        return 2.0f + stage * .35f;
    case ATTACK_CHARGE:
        return 1.1f + stage * .15f;
    case ATTACK_ANNULUS:
        return 5.0f + stage * .5f;
    case ATTACK_EDICT:
        return 2.05f;
    case ATTACK_BITE:
        return 5.2f;
    case ATTACK_LEAP:
        return 2.7f;
    case ATTACK_SWEEP:
    case ATTACK_RAIN:
        return 3.4f;
    case ATTACK_NOVA:
        return 6.5f;
    case ATTACK_BLINK:
        return 1.3f;
    default:
        return 2.8f;
    }
}
static float warning_time(AttackKind k, int stage) {
    float t = k == ATTACK_BLINK    ? .52f
              : k == ATTACK_EDICT  ? 1.05f
              : k == ATTACK_SUMMON ? 1.2f
              : k == ATTACK_SLAM   ? .90f
              : k == ATTACK_CHARGE ? .75f
                                   : .65f;
    return fmaxf(.36f, t - stage * .08f);
}
static void enemy_shot(Game *g, Creature *owner,uint32_t token,Vec3 p, Vec3 dir, float power, Element e) {
    for (int k = 0; k < MAX_PROJECTILES; k++)
        if (!g->shots[k].active) {
            foe_ai_shot_done(g,k,FOE_IGNORED);g->source_ground_shot[k]=0;
            bool ink_blob=owner&&(owner->species==SPITTER||owner->species==OPEN_PARENTHESIS);
            Vec3 origin=ink_blob?vadd(p,vmul(dir,.9f)):p;
            g->shots[k] = (Projectile){.pos = vadd(origin, V3(0, ink_blob?1.f:.7f, 0)),
                                       .vel = vmul(dir, ink_blob?9.5f:10.5f),
                                       .life = ink_blob?3.5f:1.7f,
                                       .power = power,
                                       .element = ink_blob?NONE:e,
                                       .active = true,
                                       .enemy = true};
            g->source_shot_ids[k]=source_entity_create(g);
            if(owner)foe_ai_tag_shot(g,k,owner,token);
            return;
        }
}
void beast_enemy_shot(Game *g,Vec3 p,Vec3 dir,float power,Element e){enemy_shot(g,NULL,0,p,dir,power,e);}
static bool hit_hero(Game *g, Creature *attacker, float power) {
    return combat_receive(g,attacker,attacker?attacker->body.pos:g->hero.body.pos,power);
}
static bool ranged(Species s);
int beast_tactical_role(const Creature *c){
    const BeastSpec *s=beast_spec(c->species);
    if(!s||!c->alive||!c->hostile||s->boss||c->species==OPEN_PARENTHESIS||c->species==KAKKO_BODY||c->species==GREAT_ASTERISK||c->species==AMPERSAND)return TACTIC_NONE;
    return ranged(c->species)?TACTIC_RANGED:TACTIC_MELEE;
}
/* Values from the original combat.lisp and margins.lisp foe records.
   Keep native HP/damage scaling, but move, aim and hit on source beats. */
BeastMove beast_source_move(Species species){
    switch(species){
    case IMP:return (BeastMove){16,2.5f,.50f,.32f,.90f,12,1.20f,.70f,0,false};
    case SHELL:return (BeastMove){16,2.5f,.95f,.25f,1.30f,0,2.85f,.70f,.46f,false};
    case SPITTER:return (BeastMove){16,11,.90f,0,1.20f,0,.95f,.65f,0,false};
    case DASH:return (BeastMove){22,12,1,1.10f,1.10f,17,1.75f,.70f,0,true};
    case COMMA:return (BeastMove){16,2.2f,.35f,.28f,.80f,12,1.15f,.70f,0,false};
    case TILDE:return (BeastMove){18,2.4f,.50f,.30f,.90f,10,1.35f,.70f,0,false};
    case DAGGER:return (BeastMove){24,13,.80f,1,1.50f,21,1.35f,.70f,0,true};
    case OPEN_PARENTHESIS:return (BeastMove){40,8.5f,1,.30f,1,0,5.2f,.70f,.40f,false};
    default:return (BeastMove){0};
    }
}
#include "r39_beast_phases.h"
static bool source_bestiary(const Game *g,const Creature *c){
    return g->terrain&&g->terrain->reference_grid&&g->mode==STORY&&c->species>=LANTERN_MOTH&&c->species<=REDACTOR;
}
const SourceBeastAttack *beast_source_profile(Species species,int stage,AttackKind attack){
    for(unsigned i=0;i<sizeof source_beast_attacks/sizeof *source_beast_attacks;i++){
        const SourceBeastAttack *a=source_beast_attacks+i;
        if(a->species==species&&a->stage==stage&&a->attack==attack)return a;
    }
    return NULL;
}
bool beast_source_impact_hits(const SourceBeastAttack *a,Vec3 origin,Vec3 tele,Vec3 aim,Vec3 target){
    if(!a)return false;
    float r=a->radius,dist=xzdist(origin,target);
    switch(a->attack){
    case ATTACK_EDICT:
        for(int i=-1;i<=1;i++)if(xzdist(target,vadd(tele,vmul(V3(aim.z,0,-aim.x),i*3.25f)))<=r)return true;
        return false;
    case ATTACK_ANNULUS:return dist>=.43f*r&&dist<=r;
    case ATTACK_SLASH:{Vec3 d=vsub(target,origin);d.y=0;return dist<=r+.5f&&(dist<.15f||vdot(vunit(d),aim)>=cosf(1.05f));}
    case ATTACK_SLAM:case ATTACK_CURSE:return xzdist(tele,target)<=r+.5f;
    default:return false;
    }
}
static float charge_distance(Species species, int stage);
static void release(Game *g, Creature *c, const BeastSpec *s) {
    AttackKind k = (AttackKind)c->attack_kind;
    int stage = c->combat_stage;
    Vec3 p = g->hero.body.pos, delta = vsub(p, c->tele_origin);
    delta.y = 0;

    float len = vlen(delta), r = radius(k, stage),
          dmg = (s->damage + stage * 2) * trial_enemy_damage(g);
    bool hit = false;
    if (k == ATTACK_SLASH)
        hit = len <= r && vdot(c->aim, vunit(delta)) > .25f;
    if (k == ATTACK_SLAM || k == ATTACK_CURSE || k == ATTACK_SWEEP || k == ATTACK_RAIN ||
        k == ATTACK_LEAP || k == ATTACK_BITE)
        hit = len <= r;
    if (k == ATTACK_LEAP) {
        c->body.pos = c->tele_origin;
        c->body.velocity = V3(0, 0, 0);
    }
    if (k == ATTACK_NOVA)
        hit = len >= .52f * r && len <= r;
    if (k == ATTACK_ANNULUS)
        hit = len >= .43f * r && len <= r;
    if (k == ATTACK_EDICT) {
        for (int j = -1; j <= 1; j++) {
            Vec3 center = vadd(c->tele_origin, vmul(V3(c->aim.z, 0, -c->aim.x), j * 3.25f));
            if (xzdist(p, center) <= r)
                hit = true;
        }
    }
    if (k == ATTACK_CHARGE) {
        float forward = vdot(delta, c->aim), side = vlen(vsub(delta, vmul(c->aim, forward)));
        hit = forward >= 0 && forward < charge_distance(c->species, stage) && side < r;
        c->body.velocity =
            vadd(c->body.velocity, vmul(c->aim, c->species == DAGGER ? 21
                                                : c->species == DASH ? 17
                                                                     : 16 + stage * 3));
    }
    if (k == ATTACK_BLINK) {
        Vec3 offset = vsub(c->tele_origin, c->body.pos);
        float distance = xzdist(c->tele_origin, c->body.pos);
        if (distance > .001f)
            c->body.pos = vadd(c->body.pos, vmul(offset, fminf(1, 7 / distance)));
        c->body.pos.y = terrain_height(g->terrain, c->body.pos.x, c->body.pos.z);
        c->body.velocity = V3(0, 0, 0);
    }
    if (k == ATTACK_FAN) {
        int n = c->species == SPITTER || c->species == OPEN_PARENTHESIS ? 1 : stage ? 5 : 3;
        uint32_t volley=foe_ai_volley_begin(g,c,k);
        for(int j=0;j<n;j++)
            enemy_shot(g,c,volley,c->body.pos,rotate_y(c->aim,(j-(n-1)*.5f)*.25f),
                (c->species==SPITTER||c->species==OPEN_PARENTHESIS)?dmg:dmg*.72f,c->species==GLASS_WISP?COLD:CHARGE);
        foe_ai_volley_end(g,c,volley);
    }
    if (k == ATTACK_SUMMON) {
        unsigned count = brood_size(g, c);
        unsigned cap = c->species == GREAT_ASTERISK ? 4 : 3;
        Species kind = c->species == GREAT_ASTERISK || (g->terrain->reference_grid&&c->species==ASTRONOMER) ? COMMA : c->species == AMPERSAND ? IMP : WISP;
        for (unsigned j = 0; j < 2 && count + j < cap; ++j) {
            float angle = LEAF_PI * j + (float)(c->seed % 89) * .3f;
            Vec3 spawn = vadd(c->body.pos, V3(2.2f * cosf(angle), 0, 2.2f * sinf(angle)));
            Creature *n = game_spawn(g, kind, spawn, true, false, -1);
            if (n) {
                n->minion = true;
                n->owner_seed = c->seed;
                n->recover = .42f;
                game_burst(g, n->body.pos, RGB(.55f, .69f, .84f), 8);
            }
        }
    }
    if(k!=ATTACK_FAN&&k!=ATTACK_SUMMON&&k!=ATTACK_BLINK){
        bool actual=hit&&hit_hero(g,c,dmg);
        c->last_attack_hit=actual;
        foe_ai_feedback(g,c,k,hit?foe_ai_outcome(g,actual):FOE_MISS);
    }
    game_burst(g, c->tele_origin, s->boss ? RGB(.91f, .49f, .28f) : RGB(.72f, .56f, .85f),
               s->boss ? 24 : 9);
}
static bool ranged(Species s) {
    return s == LANTERN_MOTH || s == GLASS_WISP || s == BRIAR_MAW || s == SPITTER ||
           s == ASTRONOMER || s == RIVAL_FUKURO;
}
static float charge_distance(Species species, int stage) {
    if (species == DASH)
        return 12;
    if (species == DAGGER)
        return 13;
    if (species >= RIVAL_GAMA && species <= RIVAL_DARUMA)
        return 7.4f;
    return 7 + stage * 2;
}
static float reach(AttackKind k, int stage, Species species) {
    BeastMove source=beast_source_move(species);
    if(source.reach>0)return source.reach;
    switch (k) {
    case ATTACK_CHARGE:
        return charge_distance(species, stage);
    case ATTACK_FAN:
        return 10.5f;
    case ATTACK_CURSE:
    case ATTACK_SUMMON:
    case ATTACK_EDICT:
        return 9;
    case ATTACK_BLINK:
        return 22.0f;
    case ATTACK_LEAP:
        return 10.0f;
    case ATTACK_RAIN:
        return 18.0f;
    case ATTACK_NOVA:
        return 7.0f;
    case ATTACK_SWEEP:
        return 4.2f;
    default:
        return radius(k, stage);
    }
}
/* Segment/rectangle test against above-ground settlement footprints; for C
 * no circle-collider registry is needed. Start/end exceptions let actors
 * move outside a footprint or target a foe standing beside a doorway. */
static bool tactical_lane(const Game *g, Vec3 a, Vec3 b, float padding) {
    RectXZ bounds={fminf(a.x,b.x)-padding,fminf(a.z,b.z)-padding,
        fmaxf(a.x,b.x)+padding,fmaxf(a.z,b.z)+padding};
    uint32_t near[MAX_BUILDINGS];size_t count=game_building_candidates(g,bounds,near,MAX_BUILDINGS);
    for(size_t i=0;i<count;i++){
        const Building *p=&g->buildings[near[i]];
        if(!p->built||p->hp<=0||p->role==FARM)continue;
        float hw=p->width*.5f+padding,hl=p->length*.5f+padding;
        Vec3 start=rotate_y(vsub(a,p->pos),-p->yaw),end=rotate_y(vsub(b,p->pos),-p->yaw);
        Vec3 d=vsub(end,start);float lo=.04f,hi=.97f;
        if(fabsf(start.x)<hw&&fabsf(start.z)<hl)continue;
        if(fabsf(d.x)<.0001f){if(fabsf(start.x)>hw)continue;}
        else{float x0=(-hw-start.x)/d.x,x1=(hw-start.x)/d.x;lo=fmaxf(lo,fminf(x0,x1));hi=fminf(hi,fmaxf(x0,x1));}
        if(fabsf(d.z)<.0001f){if(fabsf(start.z)>hl)continue;}
        else{float z0=(-hl-start.z)/d.z,z1=(hl-start.z)/d.z;lo=fmaxf(lo,fminf(z0,z1));hi=fminf(hi,fmaxf(z0,z1));}
        if(lo<=hi)return false;
    }
    return true;
}
static Vec3 tactical_prediction(const Hero *h, float seconds) {
    Vec3 offset = vmul(h->body.velocity, seconds);
    offset.y = 0;
    float length = vlen(offset);
    if (length > 2.2f)
        offset = vmul(offset, 2.2f / length);
    return vadd(h->body.pos, offset);
}
static bool attack_turn(const Game *g, const Creature *c, const BeastSpec *s) {
    if (s->boss)
        return true;
    if(g->tactics_ready&&g->tactics_at==g->time&&beast_tactical_role(c)!=TACTIC_NONE)
        return tactics_permitted(g,c);
    /* Limit simultaneous commitments close to the player. A charging rival
     * also consumes a turn, with the remaining foes still flanking. */
    unsigned busy = 0;
    for (int i = 0; i < g->creature_count; ++i) {
        const Creature *ally = &g->creatures[i];
        if (ally!=c&&ally->alive&&ally->hostile&&ally->attack!=0&&!beast_is_boss(ally->species)&&
            ranged(ally->species)==ranged(c->species)&&xzdist(ally->body.pos,g->hero.body.pos)<22)
            ++busy;
    }
    return busy<(ranged(c->species)?1u:2u);
}
static Vec3 steer(const Game *g, const Creature *c, Vec3 goal, float speed) {
    Vec3 direction = vsub(goal, c->body.pos);
    direction.y = 0;
    if (vlen(direction) < .18f)
        return V3(0, 0, 0);
    direction = vunit(direction);
    const float offsets[] = {0, .4f, -.4f, .85f, -.85f, 1.35f, -1.35f};
    float best_score = -1000;
    Vec3 best = V3(0, 0, 0);
    float look = clampf(speed * .38f, .85f, 2.0f);
    for (unsigned i = 0; i < sizeof offsets / sizeof offsets[0]; ++i) {
        Vec3 heading = rotate_y(direction, offsets[i] * ((c->seed & 1) ? 1 : -1));
        Vec3 probe = vadd(c->body.pos, vmul(heading, look));
        float floor = terrain_height(g->terrain, probe.x, probe.z);
        if (floor < WATER_LEVEL || fabsf(floor - c->body.pos.y) > 1.5f ||
            (!tactical_lane(g, c->body.pos, probe, c->body.radius * .8f)||
             ((g->mode==STORY||g->mode==SANDBOX)&&(opening_prop_blocks(g->terrain,probe,c->body.radius*.8f)||resources_blocks(g,probe,c->body.radius*.8f)))))
            continue;
        float score =
            1.9f * (xzdist(c->body.pos, goal) - xzdist(probe, goal)) - .14f * fabsf(offsets[i]);
        for (int j = 0; j < g->creature_count; ++j) {
            const Creature *ally = &g->creatures[j];
            if (ally == c || !ally->alive || !ally->hostile)
                continue;
            float margin = c->body.radius + ally->body.radius + .4f,
                  x = fabsf(ally->body.pos.x - probe.x), z = fabsf(ally->body.pos.z - probe.z);
            if (x < margin && z < margin)
                score -= 1.9f * fmaxf(0, margin - hypotf(x, z));
        }
        if (score > best_score) {
            best_score = score;
            best = heading;
        }
    }
    return best;
}
static float attack_score(const Game *g, const Creature *c, AttackKind k, int stage, float dist,
                          unsigned index) {
    const Hero *h = &g->hero;
    if (rival_species(c->species)){
        RivalMove move=rival_move(k);if(dist<move.near||dist>move.far)return -1000;
    }else if (dist > (source_bestiary(g,c)&&beast_source_profile(c->species,stage,k)?beast_source_profile(c->species,stage,k)->range:reach(k, stage, c->species)) || ((k == ATTACK_CHARGE || k == ATTACK_FAN) &&
                                               !tactical_lane(g, c->body.pos, h->body.pos, .2f)))
        return -1000;
    if(k==ATTACK_FAN&&!beast_is_boss(c->species)&&!tactics_fire_lane(g,c))return -1000;
    bool moving = hypotf(h->body.velocity.x, h->body.velocity.z) > 2.7f;
    float score = 0;
    switch (k) {
    case ATTACK_SLASH:
        score = dist < 3.8f ? 4.4f : 2.8f;
        break;
    case ATTACK_SLAM:
        score = dist < 2.9f ? 4.8f : 2.6f;
        break;
    case ATTACK_CHARGE:
        score = dist > 5 ? 4.9f : 1.1f;
        break;
    case ATTACK_FAN:
        score = dist > 4.5f ? 4.5f : 2.2f;
        break;
    case ATTACK_CURSE:
        score = moving ? 4.5f : 3.3f;
        break;
    case ATTACK_EDICT:
        score = moving ? 5.3f : 3.6f;
        break;
    case ATTACK_ANNULUS:
        score = dist > 2.8f ? 6.2f : 1.0f;
        break;
    case ATTACK_BLINK:
        if (dist < 5)
            return -1000;
        score = dist > 8 ? 5.6f : 2.5f;
        break;
    case ATTACK_LEAP:
        score = dist > 3 && dist < 6 ? 5.2f : 3.0f;
        break;
    case ATTACK_SWEEP:
        score = dist < 3.4f ? 5.3f : 0.0f;
        break;
    case ATTACK_RAIN:
        if (dist < 2)
            return -1000;
        score = moving ? 4.7f : 3.0f;
        break;
    case ATTACK_BITE:
        score = 4.5f;
        break;
    case ATTACK_NOVA:
        score = dist > 3.4f ? 5.0f : 1.0f;
        break;
    case ATTACK_SUMMON: {
        unsigned minions = brood_size(g, c);
        if (minions >= (c->species == GREAT_ASTERISK ? 4u : 3u))
            return -1000;
        score = minions ? 3.1f : 5.2f;
        break;
    }
    }
    if (h->dodge > 0)
        score += k == ATTACK_EDICT || k == ATTACK_CURSE || k == ATTACK_ANNULUS ? .9f : -.35f;
    if (c->attack_index && k == c->attack_kind)
        score -= c->last_attack_hit ? 2.3f : 3.0f;
    score+=foe_ai_bias(g,c,k);
    return score + .12f * sinf((float)(c->seed % 103) + 2.4f * c->attack_index + index);
}
float beast_ready_utility(const Game *g,const Creature *c){
    const BeastSpec *s=beast_spec(c->species);if(!s||c->attack!=0||c->recover>0)return -1000;
    float d=xzdist(c->body.pos,g->hero.body.pos);float best=-1000;
    unsigned stage=c->combat_stage<3?c->combat_stage:0;
    for(unsigned i=0;i<s->length[stage];i++)best=fmaxf(best,attack_score(g,c,(AttackKind)s->pattern[stage][i],stage,d,i));
    return best;
}
static void commit_target(Game *g, Creature *c, AttackKind k) {
    const Hero *h = &g->hero;
    bool rival=rival_species(c->species);
    BeastMove source=beast_source_move(c->species);
    Vec3 predicted = rival||source.strike>0?h->body.pos:tactical_prediction(h,c->species==SPITTER?.22f:.30f);
    Vec3 aim = vsub(predicted, c->body.pos);
    aim.y = 0;
    c->aim = vlen(aim) > .001f ? vunit(aim) : V3(sinf(c->yaw), 0, cosf(c->yaw));
    c->yaw = atan2f(c->aim.x, c->aim.z);
    c->tele_origin = c->body.pos;
    if (k == ATTACK_CURSE || k == ATTACK_EDICT || k == ATTACK_RAIN)
        c->tele_origin = predicted;
    if (k == ATTACK_LEAP && tactical_lane(g, c->body.pos, predicted, c->body.radius))
        c->tele_origin = predicted;
    if (k == ATTACK_BLINK) {
        if(rival){
            c->tele_origin=vadd(predicted,vmul(c->aim,4.2f));
            if(trial_active(g))c->tele_origin=rival_ring_clamp(c->tele_origin,2);
            c->aim=vmul(c->aim,-1);
            c->tele_origin.y=terrain_height(g->terrain,c->tele_origin.x,c->tele_origin.z);
            return;
        }
        float side = (c->seed & 1) ? 1 : -1;
        c->tele_origin = vadd(h->body.pos, vmul(rotate_y(c->aim, side * 1.7f), 4.2f));
        if (terrain_height(g->terrain, c->tele_origin.x, c->tele_origin.z) < WATER_LEVEL ||
            !tactical_lane(g, c->body.pos, c->tele_origin, c->body.radius))
            c->tele_origin = c->body.pos;
        Vec3 offset = vsub(c->tele_origin, c->body.pos);
        float distance = xzdist(c->tele_origin, c->body.pos);
        if (distance > 7)
            c->tele_origin = vadd(c->body.pos, vmul(offset, 7 / distance));
    }
    if(rival&&k==ATTACK_LEAP&&trial_active(g))c->tele_origin=rival_ring_clamp(c->tele_origin,1.35f);
    c->tele_origin.y = terrain_height(g->terrain, c->tele_origin.x, c->tele_origin.z);
}
/* The source duelist has a real STRIKE phase, not an instantaneous
   contact at the end of the colored warning. Negative attack is the
   remaining strike clock, so existing stuns can cancel it by writing zero. */
static void rival_contact(Game *g,Creature *c,RivalStrike *state,const BeastSpec *s,Vec3 p,float radius){
    if(xzdist(g->hero.body.pos,p)>radius)return;
    state->attempted=true;
    if(!state->hit)state->hit=combat_receive(g,c,p,s->damage*trial_enemy_damage(g));
    if(state->hit)c->last_attack_hit=true;
}
static void rival_strike_begin(Game *g,Creature *c,const BeastSpec *s){
    RivalStrike *r=&g->rival_strikes[c-g->creatures];
    AttackKind k=(AttackKind)c->attack_kind;
    *r=(RivalStrike){.seed=c->seed,.from=c->body.pos,.active=true};
    c->attack=-rival_move(k).strike;c->recover=0;c->last_attack_hit=false;
    c->body.velocity=V3(0,0,0);
    Color hue=rival_hue(c->species);
    game_burst(g,c->body.pos,hue,12);
    if(k==ATTACK_FAN){
        uint32_t token=foe_ai_volley_begin(g,c,k);
        for(int j=-1;j<=1;j++)enemy_shot(g,c,token,c->body.pos,rotate_y(c->aim,j*.32f),s->damage*trial_enemy_damage(g),CHARGE);
        foe_ai_volley_end(g,c,token);
    }else if(k==ATTACK_NOVA){
        rival_contact(g,c,r,s,c->tele_origin,6);
        game_burst(g,c->tele_origin,hue,28);
    }else if(k==ATTACK_BLINK){
        c->body.pos=c->tele_origin;c->yaw=atan2f(c->aim.x,c->aim.z);
        game_burst(g,c->body.pos,hue,22);
    }
}
static void rival_strike_step(Game *g,Creature *c,const BeastSpec *s,float dt){
    RivalStrike *r=&g->rival_strikes[c-g->creatures];
    AttackKind k=(AttackKind)c->attack_kind;RivalMove move=rival_move(k);
    if(!r->active||r->seed!=c->seed){c->attack=0;return;}
    r->elapsed=fminf(move.strike,r->elapsed+fmaxf(0,dt));
    float t=r->elapsed/move.strike;Color hue=rival_hue(c->species);
    if(k==ATTACK_LEAP||k==ATTACK_CHARGE){
        Vec3 prev=c->body.pos;
        Vec3 pos=k==ATTACK_LEAP?vlerp(r->from,c->tele_origin,t):vadd(r->from,vmul(c->aim,rival_lunge(c->species)*r->elapsed));
        if(trial_active(g))pos=rival_ring_clamp(pos,1.35f);
        if(!tactical_lane(g,prev,pos,c->body.radius))pos=prev;
        pos.y=terrain_height(g->terrain,pos.x,pos.z)+(k==ATTACK_LEAP?12*t*(1-t):0);
        c->body.pos=pos;c->body.velocity=V3(0,0,0);c->body.grounded=k!=ATTACK_LEAP||t>=1;
        if(k==ATTACK_CHARGE){
            /* Swept samples avoid tunneling through a player at low rates. */
            int n=(int)ceilf(xzdist(prev,pos)/.35f);if(n<1)n=1;
            for(int j=0;j<=n;j++)rival_contact(g,c,r,s,vlerp(prev,pos,(float)j/n),.7f);
            c->phase+=xzdist(prev,pos)*4;
        }else if(t>=1){
            rival_contact(g,c,r,s,pos,2.2f);game_burst(g,pos,hue,30);
        }
    }else if(k==ATTACK_SWEEP)rival_contact(g,c,r,s,c->tele_origin,2.9f);
    else if(k==ATTACK_RAIN){
        unsigned due=(unsigned)floorf((r->elapsed+.0001f)/.14f);if(due>3)due=3;
        while(r->pulses<due){
            Vec3 p=rival_rain_spot(c,r->pulses++);p.y=terrain_height(g->terrain,p.x,p.z);
            rival_contact(g,c,r,s,p,1.7f);game_burst(g,vadd(p,V3(0,.45f,0)),hue,18);
        }
    }
    if(t>=1){
        if(k!=ATTACK_FAN&&k!=ATTACK_BLINK){
            c->last_attack_hit=r->hit;foe_ai_feedback(g,c,k,r->attempted?foe_ai_outcome(g,r->hit):FOE_MISS);
        }
        r->active=false;c->attack=0;c->recover=move.recover+.60f/trial_enemy_damage(g);c->shield=false;
    }else c->attack=-(move.strike-r->elapsed);
}
/* The committed timeline shares the compact existing per-slot strike
   record with the duelists. Its negative timer is the actual strike, not
   a visual estimate of a damage event that already happened. */
/* Source arena actors use absolute phase clocks, not sub-frame carry.
   Untracked adventure/mod actors retain their continuous collision timeline. */
static bool source_trial_imp(const Game *g,const Creature *c){
    return c->species==IMP&&trial_spawn_age(g,c)>=0;
}
static void source_strike_begin(Game *g,Creature *c,BeastMove move){
    RivalStrike *r=&g->rival_strikes[c-g->creatures];
    *r=(RivalStrike){.seed=c->seed,.from=c->body.pos,.active=true};
    c->attack=-move.strike;c->recover=0;c->shield=false;c->last_attack_hit=false;
    if(source_trial_imp(g,c)){g->trial_phase_at[c-g->creatures]=g->time;g->trial_natural_recover[c-g->creatures]=false;}
    c->body.velocity=V3(0,0,0);
}
static Vec3 nearest_on_path(Vec3 p,Vec3 q,Vec3 target){
    Vec3 d=vsub(q,p),v=vsub(target,p);d.y=v.y=0;
    float u=vdot(v,d)/fmaxf(.000001f,vdot(d,d));
    return vlerp(p,q,clampf(u,0,1));
}
static void source_hit(Game *g,Creature *c,RivalStrike *r,const BeastSpec *spec,Vec3 at,float radius){
    if(r->attempted||xzdist(at,g->hero.body.pos)>radius)return;
    r->attempted=true;
    bool discrete=source_trial_imp(g,c);
    float authored=source_foe_hit_hearts(g,c->species);
    float power=authored>0?10*authored:discrete?10*fmaxf(1,ceilf(trial_enemy_damage(g)-.001f)):spec->damage*trial_enemy_damage(g);
    r->hit=combat_receive(g,c,at,power);
    if(r->hit&&discrete){
        /* The source's centered hit is a flinch, not an invented shove. */
        Vec3 away=vsub(g->hero.body.pos,at);away.y=0;
        Vec3 knock=vmul(away,9.f/fmaxf(.05f,vlen(away)));
        g->hero.body.velocity.x=knock.x;g->hero.body.velocity.z=knock.z;
        g->trial_hurt_motion=true;g->trial_hurt_pending=true;
        g->combat.shake=.60f;
    }
    c->last_attack_hit=r->hit;
}
static bool source_path_blocked(Game *g,const Creature *c,Vec3 from,Vec3 to){
    if(source_physics_active(g)){
        DiscSweep sweep=source_world_sweep(g,from,vsub(to,from),c->body.radius);
        return terrain_height(g->terrain,to.x,to.z)<-1.2f||xzdist(sweep.pos,to)>.02f;
    }
    if(!tactical_lane(g,from,to,c->body.radius))return true;
    if(terrain_height(g->terrain,to.x,to.z)<WATER_LEVEL)return true;
    if((g->mode==STORY||g->mode==SANDBOX)&&
       (opening_prop_blocks(g->terrain,to,c->body.radius)||resources_blocks(g,to,c->body.radius)))return true;
    Body next=c->body;next.pos=to;
    game_room_resolve(g,&next,from);dungeon_resolve_move(g,&next,from);
    return xzdist(next.pos,to)>.02f;
}
static void source_strike_finish(Game *g,Creature *c,RivalStrike *r,BeastMove move,bool crashed){
    AttackKind kind=(AttackKind)c->attack_kind;
    if(kind!=ATTACK_FAN)foe_ai_feedback(g,c,kind,r->attempted?foe_ai_outcome(g,r->hit):FOE_MISS);
    r->active=false;c->attack=0;c->body.velocity=V3(0,0,0);c->last_attack_hit=r->hit;
    c->recover=move.recover;
    if(source_trial_imp(g,c)){g->trial_phase_at[c-g->creatures]=g->time;g->trial_natural_recover[c-g->creatures]=true;}
    if(c->species==OPEN_PARENTHESIS)c->recover+=2.6f+.4f*(c->role%4);
    if(crashed){
        c->rooting=1;c->status_time=2.4f;c->recover=2.4f;
        game_burst(g,c->body.pos,RGB(.90f,.75f,.42f),18);
        game_notice(g,"The charging enemy struck an obstacle!");
    }
}
static void source_strike_step(Game *g,Creature *c,const BeastSpec *spec,BeastMove move,float dt){
    RivalStrike *r=&g->rival_strikes[c-g->creatures];
    AttackKind kind=(AttackKind)c->attack_kind;
    if(!r->active||r->seed!=c->seed){c->attack=0;return;}
    bool discrete=source_trial_imp(g,c);
    float previous=r->elapsed,advance=fminf(fmaxf(dt,0),move.strike-previous);
    if(discrete){
        float age=g->time-g->trial_phase_at[c-g->creatures];
        if(age>move.strike+.00001f){source_strike_finish(g,c,r,move,false);return;}
        advance=fmaxf(dt,0);r->elapsed=age;
    }else r->elapsed=previous+advance;
    Vec3 start=c->body.pos;
    if(move.lunge>0&&advance>0){
        /* Substeps check real scenery and terrain; the contact is swept
           along only the distance the enemy actually moved. */
        int n=(int)ceilf(move.lunge*advance/.22f);if(n<1)n=1;
        for(int i=0;i<n;i++){
            Vec3 p=c->body.pos,q=vadd(p,vmul(c->aim,move.lunge*advance/n));
            float arena=15-c->body.radius;
            bool edge=trial_active(g)&&hypotf(q.x,q.z)>arena;
            if(edge&&!move.charger)q=rival_ring_clamp(q,c->body.radius);
            q.y=terrain_height(g->terrain,q.x,q.z);
            bool blocked=(edge&&move.charger)||source_path_blocked(g,c,p,q);
            if(blocked){
                if(move.charger){source_strike_finish(g,c,r,move,true);return;}
                break;
            }
            c->body.pos=q;c->body.velocity=V3(0,0,0);c->body.grounded=true;
            c->phase+=xzdist(p,q)*4;
            Vec3 contact=nearest_on_path(p,q,g->hero.body.pos);
            if(!discrete)source_hit(g,c,r,spec,contact,move.radius+.50f);
        }
        if(discrete)source_hit(g,c,r,spec,nearest_on_path(start,c->body.pos,g->hero.body.pos),move.radius+.50f);
    }else if(move.lunge<=0&&!r->attempted&&r->elapsed+.00001f>=move.beat*move.strike){
        if(kind==ATTACK_FAN){
            uint32_t token=foe_ai_volley_begin(g,c,kind);
            enemy_shot(g,c,token,c->body.pos,c->aim,spec->damage*trial_enemy_damage(g),CHARGE);
            foe_ai_volley_end(g,c,token);r->attempted=true;
        }else{
            source_hit(g,c,r,spec,c->tele_origin,move.radius+.50f);
            r->attempted=true; /* an impact occurs once even if the hero dodges */
            combat_ground_impact(g,c->tele_origin,move.radius+.50f);
            game_burst(g,c->tele_origin,RGB(.88f,.58f,.28f),20);
        }
    }
    if(!discrete&&r->elapsed>=move.strike-.00001f)source_strike_finish(g,c,r,move,false);
    else c->attack=-fmaxf(.00001f,move.strike-r->elapsed);
}
static void source_beast_finish(Game *g,Creature *c,RivalStrike *r,const SourceBeastAttack *a,bool crash){
    r->active=false;c->attack=0;c->body.velocity=V3(0,0,0);c->shield=false;
    c->last_attack_hit=r->hit;
    if(crash){c->rooting=1;c->status_time=1.85f;c->recover=1.85f;game_burst(g,c->body.pos,RGB(.90f,.75f,.42f),18);}
    else c->recover=a->recover+(beast_is_boss(c->species)&&c->species!=REDACTOR?.65f:0);
    if(a->attack!=ATTACK_FAN&&a->attack!=ATTACK_SUMMON)foe_ai_feedback(g,c,a->attack,r->attempted?foe_ai_outcome(g,r->hit):FOE_MISS);
}
static void source_beast_impact(Game *g,Creature *c,RivalStrike *r,const SourceBeastAttack *a){
    Vec3 p=c->body.pos;float hearts=source_foe_hit_hearts(g,c->species)+(a->stage==2?1:0);
    if(a->attack==ATTACK_FAN){
        int n=a->stage?5:3;uint32_t token=foe_ai_volley_begin(g,c,a->attack);
        for(int j=0;j<n;j++){
            float offset=a->stage?(j-2)*.25f:(j-1)*.34f;
            Vec3 d=rotate_y(c->aim,offset);
            enemy_shot(g,c,token,vadd(p,vmul(d,.9f)),d,10*hearts,NONE);
        }
        foe_ai_volley_end(g,c,token);
    }else if(a->attack==ATTACK_SUMMON){
        unsigned brood=brood_size(g,c),n=brood>=3?0:3-brood;
        for(unsigned j=0;j<n&&j<2;j++){
            float angle=c->yaw+(j+1)*2.40f;
            Vec3 q=vadd(p,V3(2.4f*sinf(angle),0,2.4f*cosf(angle)));
            Creature *m=game_spawn(g,COMMA,q,true,false,-1);
            if(m){m->minion=true;m->owner_seed=c->seed;m->shrine=c->shrine;m->town=c->town;}
        }
    }else{
        bool hit=beast_source_impact_hits(a,p,c->tele_origin,c->aim,g->hero.body.pos);
        if(hit)r->hit=combat_receive(g,c,a->attack==ATTACK_CURSE||a->attack==ATTACK_SLAM?c->tele_origin:p,10*hearts);
        if(a->attack==ATTACK_EDICT){
            for(int j=-1;j<=1;j++)combat_ground_impact(g,vadd(c->tele_origin,vmul(V3(c->aim.z,0,-c->aim.x),j*3.25f)),a->radius);
        }else combat_ground_impact(g,c->tele_origin,a->radius);
        game_burst(g,c->tele_origin,RGB(.88f,.58f,.28f),20);
    }
    r->attempted=true;
}
static bool source_beast_step(Game *g,Creature *c,float dt,Vec3 *desired,float *speed){
    const BeastSpec *spec=beast_spec(c->species);
    int idx=(int)(c-g->creatures);RivalStrike *r=g->rival_strikes+idx;
    *desired=V3(0,0,0);*speed=0;
    if(c->rooting>0){r->active=false;c->attack=0;c->shield=false;c->body.velocity=V3(0,0,0);c->recover=fmaxf(0,c->recover-dt);return true;}
    const SourceBeastAttack *a=beast_source_profile(c->species,c->combat_stage,(AttackKind)c->attack_kind);
    if(c->attack>0&&a){
        float age=g->time-g->trial_phase_at[idx];c->body.velocity=V3(0,0,0);
        if(age>=a->windup){*r=(RivalStrike){.seed=c->seed,.from=c->body.pos,.active=true};g->trial_phase_at[idx]=g->time;c->attack=-a->strike;c->shield=false;}
        else c->attack=fmaxf(.00001f,a->windup-age);
        return true;
    }
    if(c->attack<0&&a&&r->active&&r->seed==c->seed){
        float age=g->time-g->trial_phase_at[idx];
        if(age>a->strike){source_beast_finish(g,c,r,a,false);return true;}
        if(a->attack==ATTACK_CHARGE){
            float pace=spec->boss?14.f+2*(a->stage+1):14.f;
            Vec3 p=c->body.pos,q=vadd(p,vmul(c->aim,pace*dt));q.y=terrain_height(g->terrain,q.x,q.z);
            if(source_path_blocked(g,c,p,q)){source_beast_finish(g,c,r,a,true);return true;}
            c->body.pos=q;c->body.velocity=V3(0,0,0);c->body.grounded=true;
            c->phase+=xzdist(p,q)*4;
            Vec3 hit=nearest_on_path(p,q,g->hero.body.pos);
            if(!r->attempted&&xzdist(hit,g->hero.body.pos)<=a->radius+.5f){
                r->attempted=true;r->hit=combat_receive(g,c,hit,10*(source_foe_hit_hearts(g,c->species)+(a->stage==2?1:0)));
            }
        }else if(!r->attempted&&age>=.46f*a->strike)source_beast_impact(g,c,r,a);
        r->elapsed=age;c->attack=-fmaxf(.00001f,a->strike-age);return true;
    }
    if(c->attack!=0){c->attack=0;r->active=false;}
    if(c->recover>0){c->recover=fmaxf(0,c->recover-dt);c->shield=false;return true;}
    float fraction=c->hp/fmaxf(1,c->max_hp);
    int stage=spec->boss?(fraction<=.25f?2:fraction<=.60f?1:0):0;
    if(stage>c->combat_stage){
        c->combat_stage=stage;c->attack_index=0;c->shield=false;
        c->recover=c->species==REDACTOR?1.8f:.70f;
        game_burst(g,c->body.pos,RGB(.94f,.71f,.36f),18);
        char msg[96];snprintf(msg,sizeof msg,"%s entered phase %d.",spec->name,stage+1);game_notice(g,msg);return true;
    }
    Vec3 delta=vsub(g->hero.body.pos,c->body.pos);delta.y=0;float dist=vlen(delta);
    c->shield=c->species==ARCHIVE_WARDEN&&stage<2;
    if(dist>(spec->boss?26.f:18.f))return true;
    foe_ai_observe(g,c,tactical_lane(g,c->body.pos,g->hero.body.pos,.1f));
    const SourceBeastAttack *best=NULL;float score=-900;
    if(attack_turn(g,c,spec))for(unsigned i=0;i<sizeof source_beast_attacks/sizeof *source_beast_attacks;i++){
        const SourceBeastAttack *q=source_beast_attacks+i;
        if(q->species!=c->species||q->stage!=stage||dist>q->range)continue;
        float val=attack_score(g,c,q->attack,stage,dist,i);
        if(val>score){score=val;best=q;}
    }
    if(best){
        c->attack_kind=best->attack;c->attack_index=(uint8_t)(1+c->attack_index%251);
        Vec3 target=best->attack==ATTACK_FAN?tactical_prediction(&g->hero,.25f):g->hero.body.pos;
        Vec3 d=vsub(target,c->body.pos);d.y=0;c->aim=vlen(d)>.001f?vunit(d):V3(0,0,1);
        c->yaw=atan2f(c->aim.x,c->aim.z);c->tele_origin=c->body.pos;
        if(best->attack==ATTACK_CURSE||best->attack==ATTACK_EDICT)c->tele_origin=tactical_prediction(&g->hero,best->attack==ATTACK_EDICT?.38f:.25f);
        c->attack_duration=c->attack=best->windup;g->trial_phase_at[idx]=g->time;c->body.velocity=V3(0,0,0);
        tactics_committed(g,c);return true;
    }
    Vec3 goal=g->hero.body.pos;
    if(ranged(c->species)&&dist<6.2f&&vlen(delta)>.001f)goal=vadd(goal,vmul(rotate_y(vunit(delta),LEAF_PI+(c->seed&1?.66f:-.66f)),6.2f));
    *speed=spec->speed*(1+.12f*stage);*desired=steer(g,c,goal,*speed);c->yaw=atan2f(delta.x,delta.z);
    return true;
}

/* Source encounter replay: clocked phases rather than frame-decremented
   recovery, registry attack order, and per-entity persistent decisions. */
bool beast_source_encounter(const Game *g,const Creature *c){
    return source_physics_active(g)&&c&&(c->species==ARCHIVE_WARDEN||c->species==RED_SENTINEL||c->species==ASTRONOMER||c->species==REDACTOR||
        c->species==OPEN_PARENTHESIS||c->species==GREAT_ASTERISK||c->species==AMPERSAND);
}
static SourceBossRuntime *boss_state(Game *g,Creature *c){
    int i=(int)(c-g->creatures);SourceBossRuntime *b=g->source_boss+i;
    if(b->seed!=c->seed||!b->id){*b=(SourceBossRuntime){.seed=c->seed,.id=source_actor_identity(g,c)?source_actor_identity(g,c):++g->source_boss_serial,.at=g->time,.called_at=-10};}
    if(!b->phase){
        if(c->attack>0){b->phase=BOSS_WINDUP;b->at=g->trial_phase_at[i];}
        else if(c->attack<0){b->phase=BOSS_STRIKE;b->at=g->trial_phase_at[i];}
        else if(c->gape>0){b->phase=BOSS_GAPING;b->at=g->time;}
        else if(c->recover>0){b->phase=BOSS_RECOVER;b->duration=c->recover;}
        else b->phase=c->species==OPEN_PARENTHESIS?BOSS_IDLE:BOSS_CHASE;
    }
    return b;
}
static void boss_phase(Game *g,Creature *c,SourceBossRuntime *b,int phase,float duration){
    b->phase=(uint8_t)phase;b->at=g->time;b->duration=duration;
    c->attack=phase==BOSS_WINDUP?duration:phase==BOSS_STRIKE?-fmaxf(.00001f,duration):0;
    c->recover=(phase==BOSS_RECOVER||phase==BOSS_STUNNED||phase==BOSS_IDLE)?duration:0;
    c->shield=c->species==ARCHIVE_WARDEN&&c->combat_stage<2&&(phase==BOSS_CHASE||phase==BOSS_IDLE||phase==BOSS_WINDUP);
    c->body.velocity=V3(0,0,0);
}
void beast_source_emerged(Game *g,Creature *c){
    SourceBossRuntime *b=boss_state(g,c);
    boss_phase(g,c,b,c->species==OPEN_PARENTHESIS?BOSS_IDLE:BOSS_CHASE,c->species==OPEN_PARENTHESIS?2.6f+.4f*(c->role%4):0);
    if(c->species==GREAT_ASTERISK||c->species==AMPERSAND)b->called_at=g->time;
}
int beast_source_phase(const Game *g,const Creature *c){
    if(!c->alive)return BOSS_DYING;
    if(c->gape>0)return BOSS_GAPING;
    int i=(int)(c-g->creatures);const SourceBossRuntime *b=g->source_boss+i;
    if(b->seed==c->seed&&b->phase)return b->phase;
    return source_foe_emerge_age(g,c)<=source_foe_emerge_duration(c)?BOSS_EMERGE:BOSS_CHASE;
}
FoePose beast_redactor_pose(const Game*g,const Creature*c,FoePose fallback){
    if(!g||!c||c->species!=REDACTOR||!g->terrain->reference_grid||g->mode!=STORY)return fallback;
    const SourceBossRuntime*b=&g->source_boss[c-g->creatures];
    const SourceFoeLife*l=&g->source_foe_life[c-g->creatures];
    int phase=beast_source_phase(g,c);
    bool valid=b->seed==c->seed&&b->id!=0;
    float birth=l->seed==c->seed&&l->born_valid?l->born:0;
    float phase_at=valid&&b->phase?b->at:birth;
    if(phase==BOSS_DYING&&l->dying)phase_at=l->dead_at;
    float now=g->time,age=fmaxf(0,now-phase_at);
    float duration=valid&&b->duration>0?b->duration:
        phase==BOSS_WINDUP?.5f:phase==BOSS_STRIKE?.3f:.9f;
    bool stepped=valid&&b->called_at>=0;
    float step_age=stepped?fmaxf(0,now-b->called_at):0;
    FoePose p=FoePose_rest();p.clock=now;p.distance=stepped||c->phase>0?c->phase*.25f:now*1.4f;
    p.walk=phase==BOSS_CHASE?smoothstep(0,.18f,age)*(stepped?1.f-smoothstep(.05f,.21f,step_age):1.f):stepped?1.f-smoothstep(.03f,.22f,step_age):0;
    float progress=clampf(age/fmaxf(.05f,duration),0,1);
    p.crouch=phase==BOSS_WINDUP?smoothstep(0,1,progress):phase==BOSS_STRIKE?1-smoothstep(0,.50f,progress):0;
    p.lunge=phase==BOSS_STRIKE?smoothstep(.02f,.55f,progress):phase==BOSS_RECOVER?1-smoothstep(0,1,clampf(age/fmaxf(.05f,fminf(.6f,duration)),0,1)):0;
    p.recover=phase==BOSS_RECOVER?progress:0;p.stun=phase==BOSS_STUNNED?1:0;
    p.flash=l->seed==c->seed&&l->gape_until>0?clampf(1-(now-(l->gape_until-1.f))/.25f,0,1):fallback.flash;p.dying=phase==BOSS_DYING?clampf(age/.8f,0,1):0;
    p.emerge=smoothstep(0,.9f,now-birth);
    p.gape=phase==BOSS_GAPING?smoothstep(0,.6f,age):0;
    p.guard=phase==BOSS_STRIKE?1-clampf(age/.15f,0,1):(phase==BOSS_RECOVER||phase==BOSS_STUNNED||phase==BOSS_DYING)?0:phase==BOSS_CHASE?clampf(age/.25f,0,1):1;
    return p;
}
void beast_source_stun(Game *g,Creature *c,float duration){
    if(!beast_source_encounter(g,c)||!c->alive||c->gape>0)return;
    int phase=beast_source_phase(g,c);
    if(c->species==REDACTOR&&(phase==BOSS_WINDUP||phase==BOSS_STRIKE||phase==BOSS_EMERGE))return;
    SourceBossRuntime *b=boss_state(g,c);
    boss_phase(g,c,b,BOSS_STUNNED,duration);g->rival_strikes[c-g->creatures].active=false;
    c->rooting=1;c->status_time=fmaxf(c->status_time,duration);
}
static bool boss_lane(const Game *g,Vec3 p,Vec3 q,float r){
    float u=source_world_entry(g,p,q,r);return u<0||u<=.04f||u>=.97f;
}
static Vec3 boss_resolve(const Game *g,const Creature *c,Vec3 q,bool clamp){
    q=source_world_sweep(g,q,V3(0,0,0),c->body.radius).pos;
    if(clamp&&c->shrine>=32&&c->shrine<32+INK_RING_COUNT){const InkRingDef *r=ink_rings+c->shrine-32;
        Vec3 local=leaf_clamp_world_circle(vsub(q,V3(r->x,0,r->z)),fmaxf(.5f,r->radius-c->body.radius));q.x=r->x+local.x;q.z=r->z+local.z;}
    q.y=terrain_height(g->terrain,q.x,q.z);return q;
}
static bool boss_outside(const Creature *c,Vec3 q){
    if(c->shrine>=32&&c->shrine<32+INK_RING_COUNT){const InkRingDef*r=ink_rings+c->shrine-32;
        return xzdist(q,V3(r->x,0,r->z))>fmaxf(.5f,r->radius-c->body.radius);}
    return false;
}
static void boss_walk(Game *g,Creature *c,Vec3 direction,float speed,float dt){
    Vec3 p=c->body.pos,q=boss_resolve(g,c,vadd(p,vmul(vmul(direction,speed),dt)),true);
    if(q.y>=-1.2f||q.y>terrain_height(g->terrain,p.x,p.z)){
        c->body.pos=q;c->body.velocity=dt>0?vmul(vsub(q,p),1/dt):V3(0,0,0);c->body.grounded=true;
        float distance=xzdist(p,q);c->phase+=distance*4;
        /* called_at belongs to summon cooldown for summons only; Redactor
           uses this otherwise unused stable saved clock for source step-at. */
        if(c->species==REDACTOR&&distance>.0001f)g->source_boss[c-g->creatures].called_at=g->time;
    }
}
static float boss_score(Game *g,Creature *c,SourceBossRuntime*b,const SourceBeastAttack*a,unsigned pos,float dist){
    AttackKind k=a->attack;const Hero*h=&g->hero;
    if(dist>a->range||((k==ATTACK_FAN||k==ATTACK_CHARGE)&&!boss_lane(g,c->body.pos,h->body.pos,.20f))||(k==ATTACK_SUMMON&&brood_size(g,c)>=3))return -1000;
    int near=0;for(int j=0;j<g->creature_count;j++){Creature*q=g->creatures+j;if(q!=c&&q->alive&&q->hostile&&!q->soldier&&q->gape<=0&&xzdist(q->body.pos,c->body.pos)<3)near++;}
    bool moving=hypotf(h->body.velocity.x,h->body.velocity.z)>2.7f,rolling=g->combat.rolling||h->dodge>0;
    float score=0;
    switch(k){case ATTACK_SLASH:score=dist<3.8f?4.4f:2.8f;break;case ATTACK_SLAM:score=dist<2.9f?4.8f:2.6f;break;
    case ATTACK_CHARGE:score=dist>5?4.9f:1.1f;break;case ATTACK_FAN:score=dist>4.5f?4.5f:2.2f;break;
    case ATTACK_CURSE:score=moving?4.5f:3.3f;break;case ATTACK_EDICT:score=moving?5.3f:3.6f;break;
    case ATTACK_ANNULUS:score=dist>2.8f&&dist<6.45f?6.2f:1.f;break;case ATTACK_SUMMON:score=near<2?5.2f:1.4f;break;default:score=1;}
    if(rolling)score+=k==ATTACK_EDICT||k==ATTACK_CURSE||k==ATTACK_ANNULUS?.9f:-.35f;
    if(h->ward_until>g->time)score+=k==ATTACK_SUMMON?.8f:-.7f;
    if(b->attack_count&&k==c->attack_kind){score-=2.3f;if(b->last_contact==1)score-=.7f;}
    return score+foe_ai_bias(g,c,k)+.12f*sinf(b->id+2.4f*b->attack_count+pos);
}
static void boss_blob(Game*g,Creature*c,Vec3 direction,float speed,float hearts,float age,uint32_t token){
    for(int i=0;i<MAX_PROJECTILES;i++)if(!g->shots[i].active){
        foe_ai_shot_done(g,i,FOE_IGNORED);g->source_ground_shot[i]=0;
        g->shots[i]=(Projectile){.pos=vadd(c->body.pos,vadd(V3(0,1,0),vmul(direction,.9f))),.vel=vmul(direction,speed),.life=3.5f-age,.power=hearts*10,.element=NONE,.active=true,.enemy=true};
        g->source_shot_ids[i]=source_entity_create(g);foe_ai_tag_shot(g,i,c,token);return;
    }
}
static void boss_summon(Game*g,Creature*c,SourceBossRuntime*b,bool beast){
    unsigned cap=beast?3:c->species==GREAT_ASTERISK?4:3,count=brood_size(g,c);
    for(unsigned j=0;j<2&&count+j<cap;j++){
        float a=beast?c->yaw+(j+1)*2.4f:3.1416f*j+1.7f*leaf_unit(leaf_hash2((int)b->id,5+j));
        Vec3 q=beast?vadd(c->body.pos,V3(2.4f*sinf(a),0,2.4f*cosf(a))):vadd(c->body.pos,V3(2.2f*cosf(a),0,2.2f*sinf(a)));
        Creature*m=game_spawn(g,beast||c->species==GREAT_ASTERISK?COMMA:IMP,q,true,false,-1);
        if(m){m->minion=true;m->owner_seed=c->seed;m->shrine=c->shrine;m->town=c->town;}
    }
}
static int boss_feedback_outcome(const Game*g,bool hit,bool contact){
    if(hit)return FOE_HIT;
    if(contact&&(g->combat.rolling||g->hero.dodge>0||g->hero.ward_until>g->time))return FOE_NEUTRAL;
    return FOE_MISS;
}
static void boss_impact(Game*g,Creature*c,SourceBossRuntime*b,RivalStrike*r,const SourceBeastAttack*a){
    float hearts=source_foe_hit_hearts(g,c->species)+(a->stage==2);AttackKind k=a->attack;Vec3 p=c->body.pos;
    if(k==ATTACK_FAN){
        uint32_t token=foe_ai_volley_begin(g,c,k);int n=a->stage?5:3;
        for(int j=0;j<n;j++)boss_blob(g,c,rotate_y(c->aim,a->stage?(j-2)*.25f:(j-1)*.34f),10.5f,hearts,g->time-b->at,token);
        foe_ai_volley_end(g,c,token);b->last_contact=0;b->resolved=true;
    }else if(k==ATTACK_SUMMON){boss_summon(g,c,b,true);b->last_contact=0;b->resolved=true;}
    else{
        bool contact=beast_source_impact_hits(a,p,c->tele_origin,c->aim,g->hero.body.pos);
        bool event=contact||k==ATTACK_SLAM||k==ATTACK_CURSE;
        b->last_contact=(k==ATTACK_SLAM||k==ATTACK_CURSE?xzdist(c->tele_origin,g->hero.body.pos)<=a->radius:contact)?2:1;
        r->hit=contact&&combat_receive(g,c,k==ATTACK_SLAM||k==ATTACK_CURSE?c->tele_origin:g->hero.body.pos,10*hearts);
        if(event){foe_ai_feedback(g,c,k,boss_feedback_outcome(g,r->hit,contact));b->resolved=true;}
        if(k==ATTACK_EDICT)for(int j=-1;j<=1;j++)combat_ground_impact(g,vadd(c->tele_origin,vmul(V3(c->aim.z,0,-c->aim.x),j*3.25f)),a->radius);
        else combat_ground_impact(g,c->tele_origin,a->radius);
        game_burst(g,c->tele_origin,RGB(.88f,.58f,.28f),20);
    }
    r->attempted=true;c->last_attack_hit=b->last_contact==2;
}
static bool source_boss_replay(Game*g,Creature*c,float dt,Vec3*desired,float*speed){
    *desired=V3(0,0,0);*speed=0;int i=(int)(c-g->creatures);SourceBossRuntime*b=boss_state(g,c);RivalStrike*r=g->rival_strikes+i;
    bool head=c->species==OPEN_PARENTHESIS,summoner=c->species==GREAT_ASTERISK||c->species==AMPERSAND;
    const BeastSpec*spec=beast_spec(c->species);Vec3 delta=vsub(g->hero.body.pos,c->body.pos);delta.y=0;float dist=vlen(delta);Vec3 dir=vmul(delta,1/fmaxf(.01f,dist));
    float yaw=atan2f(delta.x,delta.z),idle=2.6f+.4f*(c->role%4);
    if(c->gape>0){b->phase=BOSS_GAPING;c->yaw=yaw;SourceFoeLife*l=g->source_foe_life+i;
        if(g->time>l->gape_until){c->gape=0;c->hp=3*source_foe_scale(g,c);l->gape_until=0;boss_phase(g,c,b,BOSS_IDLE,idle);}
        else c->gape=fmaxf(.00001f,l->gape_until-g->time);return true;}
    if(c->rooting>0&&b->phase!=BOSS_STUNNED){
        if(c->species==REDACTOR&&(b->phase==BOSS_WINDUP||b->phase==BOSS_STRIKE))c->rooting=0;
        else{boss_phase(g,c,b,BOSS_STUNNED,fmaxf(c->recover,c->status_time));r->active=false;}
    }
    /* Other native status paths may directly cancel an attack. */
    if((b->phase==BOSS_WINDUP||b->phase==BOSS_STRIKE)&&c->attack==0){boss_phase(g,c,b,BOSS_STUNNED,c->recover);r->active=false;}
    float age=g->time-b->at;
    const SourceBeastAttack*a=beast_source_profile(c->species,c->combat_stage,(AttackKind)c->attack_kind);
    float wind=head?1:summoner?(c->species==GREAT_ASTERISK?1.2f:1.3f):a?a->windup:0;
    float strike=head?.3f:summoner?0:a?a->strike:0;
    float recovery=head?1:summoner?(c->species==GREAT_ASTERISK?1.8f:2.2f):a?a->recover+(c->species!=REDACTOR?.65f:0):0;
    if(!summoner)foe_ai_observe(g,c,boss_lane(g,c->body.pos,g->hero.body.pos,.1f));
    if(b->phase==BOSS_WINDUP){
        if(head&&age<.7f){c->aim=dir;c->yaw=yaw;}
        if(head||summoner?age>wind:age>=wind){boss_phase(g,c,b,BOSS_STRIKE,strike);*r=(RivalStrike){.seed=c->seed,.from=c->body.pos,.active=true};g->trial_phase_at[i]=g->time;b->resolved=false;}
        else c->attack=fmaxf(.00001f,wind-age);return true;
    }
    if(b->phase==BOSS_STRIKE){
        if(summoner){boss_summon(g,c,b,false);b->called_at=g->time;boss_phase(g,c,b,BOSS_RECOVER,recovery);r->active=false;return true;}
        if(age>strike){
            if(!head&&a&&!b->resolved&&a->attack!=ATTACK_FAN&&a->attack!=ATTACK_SUMMON)foe_ai_feedback(g,c,a->attack,FOE_MISS);
            if(head)c->last_attack_hit=r->hit;boss_phase(g,c,b,BOSS_RECOVER,recovery);r->active=false;return true;
        }
        if(head){
            if(!r->attempted&&age>=.4f*strike){r->attempted=true;
                if(c->attack_kind==ATTACK_BITE){r->hit=dist<=5.7f&&combat_receive(g,c,c->body.pos,20);combat_ground_impact(g,c->body.pos,5.2f);}
                else {uint32_t token=foe_ai_volley_begin(g,c,ATTACK_FAN);boss_blob(g,c,c->aim,9.5f,2,0,token);foe_ai_volley_end(g,c,token);}
            }
        }else if(a&&a->attack==ATTACK_CHARGE){
            Vec3 p=c->body.pos,wanted=vadd(p,vmul(c->aim,(14+2*(a->stage+1))*dt)),q=boss_resolve(g,c,wanted,false);
            if(boss_outside(c,q)||fabsf(q.x-wanted.x)>.02f||fabsf(q.z-wanted.z)>.02f||q.y< -1.2f){
                if(!b->resolved)foe_ai_feedback(g,c,a->attack,FOE_MISS);
                b->last_contact=r->attempted?2:1;boss_phase(g,c,b,BOSS_STUNNED,1.85f);r->active=false;c->rooting=1;c->status_time=1.85f;
                game_burst(g,c->body.pos,RGB(.90f,.75f,.42f),18);return true;}
            c->body.pos=q;c->body.grounded=true;float distance=xzdist(p,q);c->phase+=distance*4;
            if(c->species==REDACTOR&&distance>.0001f)b->called_at=g->time;
            Vec3 at=nearest_on_path(p,q,g->hero.body.pos);
            if(!r->attempted&&xzdist(at,g->hero.body.pos)<=a->radius+.5f){r->attempted=true;r->hit=combat_receive(g,c,at,10*(source_foe_hit_hearts(g,c->species)+(a->stage==2)));
                b->last_contact=2;b->resolved=true;foe_ai_feedback(g,c,a->attack,boss_feedback_outcome(g,r->hit,true));}
            if(!r->attempted)b->last_contact=1;
        }else if(a&&!r->attempted&&age>=.46f*strike)boss_impact(g,c,b,r,a);
        c->attack=-fmaxf(.00001f,strike-age);r->elapsed=age;return true;
    }
    if(b->phase==BOSS_STUNNED){if(age>b->duration){c->rooting=0;boss_phase(g,c,b,head?BOSS_IDLE:BOSS_CHASE,head?idle:0);}else c->recover=fmaxf(.00001f,b->duration-age);return true;}
    int stage=c->combat_stage;
    if(!head&&!summoner){float frac=c->hp/fmaxf(1,c->max_hp);int next=frac<=.25f?2:frac<=.6f?1:0;
        if(next>stage&&(b->phase==BOSS_CHASE||b->phase==BOSS_IDLE||(b->phase==BOSS_RECOVER&&(age>b->duration||c->recover<=0)))){
            c->combat_stage=next;c->attack_index=0;b->attack_count=0;
            boss_phase(g,c,b,BOSS_RECOVER,c->species==REDACTOR?1.8f:.7f);game_burst(g,c->body.pos,RGB(.94f,.71f,.36f),18);return true;}
    }
    if(b->phase==BOSS_RECOVER){if(age>b->duration||c->recover<=0)boss_phase(g,c,b,head?BOSS_IDLE:BOSS_CHASE,head?idle:0);
        else c->recover=fmaxf(.00001f,b->duration-age);return true;}
    if(head){c->yaw=yaw;if(age>idle){c->aim=dir;c->tele_origin=c->body.pos;c->attack_kind=dist<8.5f?ATTACK_BITE:ATTACK_FAN;c->attack_duration=1;boss_phase(g,c,b,BOSS_WINDUP,1);}else c->recover=fmaxf(0,idle-age);return true;}
    if(summoner){float keep=c->species==GREAT_ASTERISK?11:10,aggro=c->species==GREAT_ASTERISK?30:22;
        if(dist>aggro)return true;c->yaw=yaw;
        if(g->time-b->called_at>5.5f&&brood_size(g,c)<(c->species==GREAT_ASTERISK?4u:3u)){c->attack_kind=ATTACK_SUMMON;c->attack_duration=wind;boss_phase(g,c,b,BOSS_WINDUP,wind);}
        else if(dist<keep-2)boss_walk(g,c,vmul(dir,-1),2.4f*1.1f,dt);
        else if(dist>keep+3)boss_walk(g,c,dir,2.4f,dt);return true;}
    if(dist>26)return true;
    const SourceBeastAttack *best=NULL;float value=-900;unsigned ordinal=0;
    for(unsigned j=0;j<sizeof source_beast_attacks/sizeof*source_beast_attacks;j++){const SourceBeastAttack*q=source_beast_attacks+j;
        if(q->species!=c->species||q->stage!=stage)continue;
        unsigned pos=ordinal++; /* Position of the first occurrence is the source's tie breaker. */
        for(unsigned k=0;k<j;k++)if(source_beast_attacks[k].species==c->species&&source_beast_attacks[k].stage==stage&&source_beast_attacks[k].attack==q->attack){pos-=j-k;break;}
        float score=boss_score(g,c,b,q,pos,dist);if(score>value){value=score;best=q;}
    }
    if(best){c->attack_kind=best->attack;b->attack_count++;c->attack_index=(uint8_t)b->attack_count;
        Vec3 target=best->attack==ATTACK_FAN?tactical_prediction(&g->hero,.25f):g->hero.body.pos;
        Vec3 d=vsub(target,c->body.pos);d.y=0;c->aim=vmul(d,1/fmaxf(.01f,vlen(d)));c->yaw=atan2f(d.x,d.z);
        c->tele_origin=best->attack==ATTACK_CURSE||best->attack==ATTACK_EDICT?tactical_prediction(&g->hero,best->attack==ATTACK_EDICT?.38f:.25f):c->body.pos;
        c->attack_duration=best->windup;boss_phase(g,c,b,BOSS_WINDUP,best->windup);g->trial_phase_at[i]=g->time;b->resolved=false;return true;}
    c->yaw=yaw;boss_walk(g,c,dir,spec->speed*(1+.12f*stage),dt);return true;
}
bool beast_kinematic(const Game *g,const Creature *c){
    if(beast_source_encounter(g,c))return true;
    if(source_bestiary(g,c)&&c->attack<0&&c->attack_kind==ATTACK_CHARGE){
        const RivalStrike *r=g->rival_strikes+(c-g->creatures);return r->active&&r->seed==c->seed;
    }
    if(rival_kinematic(g,c))return true;
    if(c->attack>=0||beast_source_move(c->species).lunge<=0)return false;
    const RivalStrike *r=&g->rival_strikes[c-g->creatures];
    return r->active&&r->seed==c->seed;
}
static bool head_step(Game *g, Creature *c, float dt, Vec3 *desired, float *speed) {
    const BeastSpec *s = beast_spec(OPEN_PARENTHESIS);
    Hero *h = &g->hero;
    *desired = V3(0, 0, 0);
    *speed = 0;
    c->body.velocity = V3(0, 0, 0);
    c->body.pos.y = terrain_height(g->terrain, c->body.pos.x, c->body.pos.z);
    float dist = xzdist(c->body.pos, h->body.pos);
    Vec3 direction = vsub(h->body.pos, c->body.pos);
    direction.y = 0;
    if (vlen(direction) > .001f && (c->attack == 0 || c->attack > .30f))
        c->yaw = atan2f(direction.x, direction.z);
    if (c->gape > 0) {
        bool src=source_foe_hit_hearts(g,c->species)>0;
        SourceFoeLife *life=g->source_foe_life+(c-g->creatures);
        if(src&&life->gape_until>0){
            c->gape=g->time>life->gape_until?0:fmaxf(.00001f,life->gape_until-g->time);
        }else c->gape=fmaxf(0,c->gape-dt);
        if (!c->gape) {
            c->hp = src?fmaxf(1,3.f*source_foe_scale(g,c)):fmaxf(1,c->max_hp*.5f);
            c->recover = src?2.6f+.4f*(c->role%4):1;
            life->gape_until=0;
            game_notice(g, "The unsealed head wakes again.");
        }
        return true;
    }
    if(c->attack<0){source_strike_step(g,c,s,beast_source_move(c->species),dt);return true;}
    if (dist > 40)return true;
    if (c->attack > 0) {
        BeastMove move=beast_source_move(c->species);
        if (c->attack > c->attack_duration*(1-move.track))
            commit_target(g,c,(AttackKind)c->attack_kind);
        c->attack-=dt;
        if(c->attack<=0){
            float left=-c->attack;source_strike_begin(g,c,move);
            source_strike_step(g,c,s,move,left);
        }
        return true;
    }
    c->recover -= dt;
    if (c->recover <= 0) {
        AttackKind kind = dist < 8.5f ? ATTACK_BITE : ATTACK_FAN;
        c->attack_kind = kind;
        c->attack_duration = c->attack = 1;
        commit_target(g, c, kind);
    }
    return true;
}
static bool summoner_step(Game *g, Creature *c, float dt, Vec3 *desired, float *speed) {
    const BeastSpec *s = beast_spec(c->species);
    *desired = V3(0, 0, 0);
    *speed = s->speed;
    float keep = c->species == GREAT_ASTERISK ? 11 : 10;
    Vec3 delta = vsub(g->hero.body.pos, c->body.pos);
    delta.y = 0;
    float distance = vlen(delta);
    if (distance > 30)
        return true;
    if (distance > .001f)
        c->yaw = atan2f(delta.x, delta.z);
    if (c->attack > 0) {
        c->attack -= dt;
        if (c->attack <= 0) {
            release(g, c, s);c->attack=0;
            c->recover = c->species == GREAT_ASTERISK ? 1.8f : 2.2f;
            c->timer = 5.5f;
        }
        return true;
    }
    c->timer -= dt;
    c->recover -= dt;
    unsigned cap = c->species == GREAT_ASTERISK ? 4 : 3;
    if (c->recover <= 0 && c->timer <= 0 && brood_size(g, c) < cap) {
        c->attack_kind = ATTACK_SUMMON;
        c->attack_duration = c->attack = c->species == GREAT_ASTERISK ? 1.2f : 1.3f;
        c->tele_origin = c->body.pos;
        return true;
    }
    if (c->recover > 0)
        return true;
    Vec3 goal = c->body.pos;
    if (distance < keep - 2)
        goal = vsub(c->body.pos, vmul(vunit(delta), 3));
    else if (distance > keep + 3)
        goal = g->hero.body.pos;
    *desired = steer(g, c, goal, s->speed);
    return true;
}
bool beast_step(Game *g, Creature *c, float dt, Vec3 *desired, float *speed) {
    const BeastSpec *s = beast_spec(c->species);
    if (c->species == KAKKO_BODY) {
        if(source_physics_active(g)){const SourceBossRuntime*b=g->source_boss+(c-g->creatures);
            if(b->seed==c->seed&&b->phase==BOSS_DYING&&g->time-b->at>2.5f)c->alive=false;}
        *desired = V3(0, 0, 0);
        *speed = 0;
        c->body.velocity = V3(0, 0, 0);
        return true;
    }
    if (!s || !c->hostile)
        return false;
    if(beast_source_encounter(g,c))return source_boss_replay(g,c,dt,desired,speed);
    if (c->species == OPEN_PARENTHESIS)
        return head_step(g, c, dt, desired, speed);
    if (c->species == GREAT_ASTERISK || c->species == AMPERSAND)
        return summoner_step(g, c, dt, desired, speed);
    if(source_bestiary(g,c))return source_beast_step(g,c,dt,desired,speed);
    Hero *h = &g->hero;
    float dist = xzdist(c->body.pos, h->body.pos);
    if(rival_species(c->species)&&c->attack<0){
        *desired=V3(0,0,0);*speed=0;rival_strike_step(g,c,s,dt);return true;
    }
    BeastMove source=beast_source_move(c->species);
    if(source.strike>0&&c->rooting>0){
        g->trial_natural_recover[c-g->creatures]=false;
        c->attack=0;c->recover=fmaxf(0,c->recover-dt);c->body.velocity=V3(0,0,0);
        g->rival_strikes[c-g->creatures].active=false;
        *desired=V3(0,0,0);*speed=0;return true;
    }
    if(source.strike>0&&c->attack<0){
        *desired=V3(0,0,0);*speed=0;source_strike_step(g,c,s,source,dt);return true;
    }
    if(c->attack<0&&!rival_species(c->species)&&source.strike<=0)c->attack=0;
    if (dist > (source.aggro>0?source.aggro:33)&&(source.aggro<=0||(c->attack==0&&c->recover<=0))){
        if(source.aggro>0){*desired=V3(0,0,0);*speed=0;return true;}
        return false;
    }
    foe_ai_observe(g,c,dist<=18&&tactical_lane(g,c->body.pos,h->body.pos,.10f));
    float fraction = c->hp / c->max_hp;
    uint8_t stage = s->boss ? (fraction <= .25f ? 2 : fraction <= .60f ? 1 : 0) : 0;
    if (stage != c->combat_stage && c->attack <= 0) {
        c->combat_stage = stage;
        char msg[96];
        snprintf(msg, sizeof msg, "%s entered phase %d.", s->name, stage + 1);
        game_notice(g, msg);
        if (stage == 2)
            c->shield = false;
    }
    Vec3 dir = vsub(h->body.pos, c->body.pos);
    dir.y = 0;
    dir = vunit(dir);
    *desired = V3(0, 0, 0);
    *speed = s->speed;
    if (c->attack > 0) {
        if(source_trial_imp(g,c)){
            float age=g->time-g->trial_phase_at[c-g->creatures];
            c->body.velocity=V3(0,0,0);
            if(age>source.windup+.00001f){source_strike_begin(g,c,source);return true;}
            if(age<source.track*source.windup)commit_target(g,c,(AttackKind)c->attack_kind);
            c->attack=fmaxf(.00001f,source.windup-age);
            return true;
        }
        bool rival = rival_species(c->species);
        if(rival){
            RivalMove move=rival_move((AttackKind)c->attack_kind);
            if(c->attack>c->attack_duration*(1-move.track))commit_target(g,c,(AttackKind)c->attack_kind);
        }else if(source.track>0&&c->attack>c->attack_duration*(1-source.track))
            commit_target(g,c,(AttackKind)c->attack_kind);
        c->body.velocity=V3(0,0,0);
        c->attack -= dt;
        if (c->attack <= 0) {
            if(source.strike>0){float left=-c->attack;source_strike_begin(g,c,source);source_strike_step(g,c,s,source,left);return true;}
            if(rival){float remainder=-c->attack;rival_strike_begin(g,c,s);rival_strike_step(g,c,s,remainder);return true;}
            release(g, c, s);c->attack=0;
            float recover = c->species == SHELL          ? 1.3f
                            : c->species == SPITTER      ? 1.2f
                            : c->species == IMP          ? .9f
                            : c->species == RED_SENTINEL ? .82f
                                                         : .70f;
            if (c->species == COMMA)
                recover = .8f;
            if (c->species == TILDE)
                recover = .9f;
            if (c->species == DAGGER)
                recover = 1.5f;
            if (c->species == DASH)
                recover = 1.1f;
            c->recover = recover * trial_enemy_timing(g);
            c->shield = false;
        }
        return true;
    }
    if (c->recover > 0) {
        if(source_trial_imp(g,c)){
            int slot=(int)(c-g->creatures);
            float age=g->time-g->trial_phase_at[slot];
            float expected=fmaxf(.00001f,source.recover-age+dt);
            if(g->trial_natural_recover[slot]&&c->recover<=expected+.002f){
                c->recover=age>source.recover+.00001f?0:fmaxf(.00001f,source.recover-age);
                if(c->recover==0)g->trial_natural_recover[slot]=false;
            }else{
                /* A drum, frost, snare or other explicit interruption
                   owns its duration; never shorten it to normal recovery. */
                g->trial_natural_recover[slot]=false;c->recover=fmaxf(0,c->recover-dt);
            }
            c->shield=false;return true;
        }
        c->recover -= dt;
        c->shield = false;
        if (dist < 1.35f)
            *desired = vmul(dir, -.35f);
        return true;
    }
    bool keep_away = ranged(c->species);
    bool can_attack = attack_turn(g,c,s);
    if(!s->boss&&!keep_away&&foe_ai_habit(g,c,FOE_WARD)>.5f&&
       (h->ward_until>g->time||h->mirror_until>g->time)&&tactical_lane(g,c->body.pos,h->body.pos,.1f))can_attack=false;
    AttackKind next = ATTACK_SLASH;
    float score = -900;
    if(can_attack&&rival_species(c->species)){
        static const AttackKind daruma[]={ATTACK_SWEEP,ATTACK_NOVA,ATTACK_LEAP,ATTACK_RAIN,ATTACK_CHARGE};
        unsigned n=c->species==RIVAL_DARUMA?5:s->length[0];
        for(unsigned i=0;i<n;i++){AttackKind k=c->species==RIVAL_DARUMA?daruma[i]:(AttackKind)s->pattern[0][i];
            float val=attack_score(g,c,k,0,dist,i);if(val>score){score=val;next=k;}}
    }else if (can_attack)
        for (unsigned i = 0; i < s->length[stage]; ++i) {
            AttackKind candidate = (AttackKind)s->pattern[stage][i];
            float value = attack_score(g, c, candidate, stage, dist, i);
            if (value > score) {
                score = value;
                next = candidate;
            }
        }
    c->shield = (c->species == ARCHIVE_WARDEN || c->species == REDACTOR || c->species == SHELL) &&
                stage < 2 && (c->species==SHELL||dist>2.2f);
    if(score>-900&&foe_ai_reposition(g,c,(AttackKind)c->attack_kind,c->attack_index>0)){
        float side=(c->seed&1)?1:-1;
        Vec3 goal=vadd(h->body.pos,vmul(rotate_y(dir,LEAF_PI+side*.95f),keep_away?6.5f:3.5f));
        *desired=steer(g,c,goal,s->speed);c->yaw=atan2f(dir.x,dir.z);return true;
    }
    if (score > -900) {
        c->attack_kind = next;
        c->attack_index = (uint8_t)(1 + c->attack_index % 251);
        float warning = c->species == IMP       ? .50f
                        : c->species == SHELL   ? .95f
                        : c->species == SPITTER ? .90f
                        : c->species == DASH    ? 1.0f
                                                : warning_time(next, stage);
        if (c->species == COMMA)
            warning = .35f;
        if (c->species == TILDE)
            warning = .50f;
        if (c->species == DAGGER)
            warning = .80f;
        if(source.windup>0)warning=source.windup;
        if (c->species >= RIVAL_GAMA && c->species <= RIVAL_DARUMA)
            warning = rival_move(next).windup;
        if(c->species==SHELL)c->shield=true;
        c->attack_duration = warning * trial_enemy_timing(g);
        c->attack = c->attack_duration;
        if(source_trial_imp(g,c)){g->trial_phase_at[c-g->creatures]=g->time;g->trial_natural_recover[c-g->creatures]=false;}
        tactics_committed(g,c);
        commit_target(g, c, next);
        return true;
    }
    c->yaw = atan2f(dir.x, dir.z);
    Vec3 goal = h->body.pos;
    if(rival_species(c->species)){
        float keep=rival_keep(c->species),side=sinf(.6f*g->time+(float)(c->seed%100))>0?1:-1;
        if(dist<keep-1.5f)goal=vsub(c->body.pos,vmul(dir,3));
        else if(dist<=keep+1)goal=vadd(c->body.pos,vmul(V3(-dir.z,0,dir.x),3*side));
        *desired=steer(g,c,goal,s->speed);return true;
    }
    bool threatened = dist < 3 && h->attack_cd > .25f;
    /* A reservation prevents a near attack, not the original imp's
       long-range straight-line pursuit. */
    bool wait_turn=!can_attack;
    if(c->species==IMP&&trial_spawn_age(g,c)>=0&&dist>source.reach)wait_turn=false;
    if ((keep_away && dist < 6.0f) || wait_turn || threatened || c->species == TILDE) {
        float side = (c->seed & 1) ? 1 : -1;
        float distance = keep_away ? 6.5f : 3.4f;
        if(!tactics_flank_goal(g,c,&goal))
            goal = vadd(h->body.pos, vmul(rotate_y(dir, LEAF_PI + side * .66f), distance));
    }
    if(c->species==TILDE&&can_attack&&!threatened){
        float sway=.9f*sinf(3.1f*g->time+(float)(c->seed%1000));
        Vec3 weave=vunit(vadd(dir,vmul(V3(-dir.z,0,dir.x),sway)));
        goal=vadd(c->body.pos,vmul(weave,3));
    }
    *desired = steer(g, c, goal, s->speed);
    return true;
}
static void warning_disk(Mesh *m,const Game *g,Vec3 p,float r,float progress,Color color,float glow,float seed,bool low){
    leaf_shell_sector(m,p,0,LEAF_PI,r*.84f,r,terrain_height,g->terrain,color,(LeafShellStyle){glow,0,seed,0},low);
    leaf_shell_sector(m,p,0,LEAF_PI,0,r*fmaxf(.02f,progress),terrain_height,g->terrain,color,(LeafShellStyle){.45f*glow,0,seed,0},low);
}
static void warning_lane(Mesh *m,const Game *g,Vec3 from,Vec3 aim,float length,float r,float progress,Color color,float glow,float seed,bool low){
    Vec3 end=vadd(from,vmul(aim,length));
    leaf_shell_lane(m,from,end,r,terrain_height,g->terrain,color,(LeafShellStyle){.44f*glow,0,seed,0},low);
    leaf_shell_lane(m,from,vlerp(from,end,fmaxf(.02f,progress)),r,terrain_height,g->terrain,color,(LeafShellStyle){.72f*glow,0,seed,0},low);
}
void beast_warning(Mesh *m,const Game *g,const Creature *c,bool low){
    if(c->attack<=0||!beast_spec(c->species))return;
    AttackKind k=(AttackKind)c->attack_kind;
    BeastMove source=beast_source_move(c->species);
    float progress=clampf(1-c->attack/fmaxf(.001f,c->attack_duration),0,1);
    float glow=.7f+2.4f*progress,seed=leaf_unit(c->seed);
    const SourceBeastAttack *profile=source_bestiary(g,c)?beast_source_profile(c->species,c->combat_stage,k):NULL;
    float r=profile?profile->radius:radius(k,c->combat_stage);
    Vec3 p=c->tele_origin;
    Color hot=RGB(1,.75f-.55f*progress,.30f-.20f*progress);
    bool rival=rival_species(c->species);
    if(rival)hot=rival_hue(c->species);
    float yaw=atan2f(c->aim.x,c->aim.z);
    if(k==ATTACK_CHARGE||(source.lunge>0&&k==ATTACK_SLASH)){
        float length=source.lunge>0?source.lunge*source.strike+source.radius:rival?rival_lunge(c->species)*rival_move(k).strike:charge_distance(c->species,c->combat_stage);
        if(profile){length=(beast_is_boss(c->species)?14.f+2*(c->combat_stage+1):14.f)*profile->strike;r=profile->radius;}
        else if(source.lunge>0)r=source.radius+.50f;
        else if(rival)r=.7f;
        warning_lane(m,g,p,c->aim,length,r,progress,hot,glow,seed,low);
    }else if(k==ATTACK_FAN){
        int count=rival?3:c->species==SPITTER||c->species==OPEN_PARENTHESIS?1:c->combat_stage?5:3;
        if(count==1)warning_lane(m,g,p,c->aim,10,(c->species==SPITTER||c->species==OPEN_PARENTHESIS)?.95f:.48f,progress,hot,glow,seed,low);
        else{
            float half=profile?.52f:rival?.42f:(count-1)*.125f+.10f;
            leaf_shell_sector(m,p,yaw,half,0,10,terrain_height,g->terrain,hot,(LeafShellStyle){.45f*glow,0,seed,0},low);
            leaf_shell_sector(m,p,yaw,half,0,10*fmaxf(.02f,progress),terrain_height,g->terrain,hot,(LeafShellStyle){glow,0,seed,0},low);
        }
    }else if(rival&&k==ATTACK_RAIN){
        for(unsigned j=0;j<3;j++)warning_disk(m,g,rival_rain_spot(c,j),1.7f,progress,hot,glow,seed+j*.13f,low);
    }else if(k==ATTACK_EDICT){
        for(int j=-1;j<=1;j++){
            Vec3 center=vadd(p,vmul(V3(c->aim.z,0,-c->aim.x),j*3.25f));
            warning_disk(m,g,center,r,progress,hot,glow,seed+(j+1)*.13f,low);
        }
    }else if(k==ATTACK_SLASH){
        float half=profile?1.05f:acosf(.25f);
        leaf_shell_sector(m,p,yaw,half,0,r,terrain_height,g->terrain,hot,(LeafShellStyle){.45f*glow,0,seed,0},low);
        leaf_shell_sector(m,p,yaw,half,0,r*fmaxf(.02f,progress),terrain_height,g->terrain,hot,(LeafShellStyle){glow,0,seed,0},low);
    }else{
        if(source.strike>0&&source.lunge==0)r=source.radius+.50f;
        if(rival){if(k==ATTACK_NOVA)r=6;if(k==ATTACK_SWEEP)r=2.9f;if(k==ATTACK_LEAP)r=2.2f;}
        float inner=k==ATTACK_ANNULUS?.43f*r:k==ATTACK_NOVA&&!rival?.52f*r:0;
        if(inner>0){
            leaf_shell_sector(m,p,0,LEAF_PI,inner,r,terrain_height,g->terrain,hot,(LeafShellStyle){.4f*glow,0,seed,0},low);
            leaf_shell_sector(m,p,0,LEAF_PI,r*.94f,r,terrain_height,g->terrain,hot,(LeafShellStyle){glow,0,seed,0},low);
            leaf_shell_sector(m,p,0,LEAF_PI,inner*.94f,inner,terrain_height,g->terrain,hot,(LeafShellStyle){glow,0,seed+.1f,0},low);
        }else warning_disk(m,g,p,r,progress,hot,glow,seed,low);
        if(k==ATTACK_LEAP)warning_lane(m,g,c->body.pos,vunit(vsub(p,c->body.pos)),xzdist(c->body.pos,p),.10f,progress,hot,.4f*glow,seed,low);
    }
}
#include "bestiary_rigs.inc"
#include "source_beast_parts.inc"
#include "ink_foes.inc"
#include "punctuation_foes.inc"
static void beast_model_pose_impl(Mesh *mesh,const Creature *c,ModelRoot root,FoePose pose,bool lite,bool split) {
    if(rival_species(c->species)){rival_model_pose(mesh,c,root,pose,lite);return;}
    size_t start=mesh->count;
    bool source_art=false;
    if(!source_ink_foe(mesh,c,root,pose,lite,split)){
        source_art=beast_source_art_attack(mesh,c->species,root,pose,c->combat_stage+1,(AttackKind)c->attack_kind,lite,split);
        if(!source_art&&!authored_beast(mesh,c,root,pose.clock,pose.walk,lite,pose))
            source_punctuation_foe(mesh,c,root,pose,lite);
    }
    if(c->species!=OPEN_PARENTHESIS&&c->species!=KAKKO_BODY){
        foe_root_deform(mesh,start,root,pose);
        /* R39 source foe-root shrinks death but only emergence sinks the
           rig. The legacy C model adds extra death sinking; remove that
           on the exact, source-bank Redactor model. */
        if(source_art&&c->species==REDACTOR&&pose.dying>0)
            for(size_t i=start;i<mesh->count;i++)mesh->v[i].position.y+=.3f*pose.dying*root.scale;
    }
}
void beast_model_pose(Mesh *mesh,const Creature *c,ModelRoot root,FoePose pose,bool lite){
    beast_model_pose_impl(mesh,c,root,pose,lite,false);
}
void beast_model_render_pose(Mesh *mesh,const Creature *c,ModelRoot root,FoePose pose,bool lite){
    beast_model_pose_impl(mesh,c,root,pose,lite,true);
}
void beast_imp_glow_extract(Mesh *model,size_t first,Mesh *glow){
    if(!model||!glow||first>model->count||model->failed)return;
    size_t prior=glow->count;
    for(size_t i=first;i+2<model->count;i+=3){
        if(model->v[i].art[2]!=250)continue;
        if(!mesh_append_vertices(glow,model->v+i,3)){
            glow->count=prior;
            for(size_t k=first;k<model->count;k++)if(model->v[k].art[2]==250){
                model->v[k].art[2]=0;model->v[k].surface[0]=102;
            }
            return;
        }
    }
    size_t out=first;
    for(size_t i=first;i+2<model->count;i+=3){
        if(model->v[i].art[2]==250)continue;
        for(int k=0;k<3;k++)model->v[out++]=model->v[i+k];
    }
    model->count=out;
}
void beast_model_quality(Mesh *mesh,const Creature *c,ModelRoot root,float time,float speed,bool lite) {
    beast_model_pose(mesh,c,root,foe_pose_sample(NULL,c,time,speed),lite);
}

void beast_model(Mesh *mesh,const Creature *c,ModelRoot root,float time,float speed){beast_model_quality(mesh,c,root,time,speed,true);}

void beast_models_destroy(void){
    leaf_unit_mesh_cache_destroy();redactor_source_cache_destroy();
    for(int i=0;i<2;i++)mesh_free(&source_beast_filigree[i]);
    for(int i=0;i<2;i++)mesh_free(&parenthesis_cache[i]);
    for(int i=0;i<SC_COUNT;i++)for(int q=0;q<2;q++){
        mesh_free(&painted_sculpts[i][q].mesh);painted_sculpts[i][q].material=NULL;
    }
    for(int q=0;q<2;q++)mesh_free(&sentinel_skulls[q]);
}
