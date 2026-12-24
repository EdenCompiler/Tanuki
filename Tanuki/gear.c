#include "magic.h"
#include "gear.h"
#include "encounters.h"
#include "climate.h"
#include "bestiary.h"
#include "landmarks.h"
typedef struct {Species species;Material material;uint8_t amount,xp;} SourceLootDef;
#include "r39_gear.h"
#include <stdio.h>
const char *const material_names[MATERIAL_COUNT] = {"Ink shard",    "Briar fiber", "Lantern dust",
                                                    "Folded paper", "Moon glass",  "Iron scale",
                                                    "Rune stone",   "Rice grain"};
/* R9 recipe data and bonuses. Default slot value zero means unadorned;
   equipment IDs are stored as id+1 to keep a zero-initialized hero valid. */
const Recipe gear_recipes[RECIPE_COUNT] = {
    {"Reed brush",
     "Flexible reed braided with ink. +1 spell damage.",
     BRUSH,
     1,
     12,
     {[INK_SHARD] = 3, [BRIAR_FIBER] = 2},
     1,
     0,
     0,
     0},
    {"Jade charm",
     "Less damage from incoming hits.",
     CHARM,
     1,
     15,
     {[IRON_SCALE] = 2, [BRIAR_FIBER] = 2},
     0,
     0,
     1,
     0},
    {"Wanderer sash",
     "Fitted sash with spare paper. +1 claw.",
     WRAP,
     1,
     12,
     {[BRIAR_FIBER] = 3, [FOLDED_PAPER] = 2},
     0,
     1,
     0,
     0},
    {"Ember quill",
     "A paper flame quenched into a quill.",
     BRUSH,
     2,
     25,
     {[FOLDED_PAPER] = 3, [INK_SHARD] = 2},
     1,
     1,
     0,
     0},
    {"Moon bell",
     "Restores additional Ink over time.",
     CHARM,
     2,
     22,
     {[INK_SHARD] = 3, [MOTH_DUST] = 2},
     0,
     0,
     0,
     .25f},
    {"Storm brush",
     "Moon glass focuses Ink; +2 spell damage.",
     BRUSH,
     3,
     45,
     {[MOON_GLASS] = 4, [MOTH_DUST] = 3, [INK_SHARD] = 3},
     2,
     0,
     0,
     .12f},
    {"Glass talisman",
     "Increases spell damage and Ink regeneration.",
     CHARM,
     3,
     30,
     {[MOON_GLASS] = 3, [FOLDED_PAPER] = 2},
     1,
     0,
     0,
     .18f},
    {"Warden wrap",
     "Protective wrap and claw bonus.",
     WRAP,
     3,
     30,
     {[RUNE_STONE] = 3, [IRON_SCALE] = 2},
     0,
     1,
     1,
     0},
    {"Inkweaver mantle",
     "Strong Ink regeneration and spell damage.",
     WRAP,
     4,
     50,
     {[RUNE_STONE] = 3, [MOON_GLASS] = 3, [BRIAR_FIBER] = 3},
     1,
     0,
     0,
     .35f},
    {"Rice ball", "Restores health.", -1, 1, 2, {[RICE_GRAIN] = 2}, 0, 0, 0, 0},
    {"Ink pot", "Refills Ink.", -1, 1, 4, {[INK_SHARD] = 2, [BRIAR_FIBER] = 1}, 0, 0, 0, 0}};
const ForageDef forage_defs[12] = {
    {{6.5f, 0, 5}, INK_SHARD},    {{-6.5f, 0, 3}, BRIAR_FIBER},  {{12, 0, 12}, FOLDED_PAPER},
    {{-10, 0, -14}, RICE_GRAIN},  {{-14, 0, 18}, MOTH_DUST},     {{14, 0, -7}, IRON_SCALE},
    {{-310, 0, -78}, MOTH_DUST},  {{330, 0, 109}, FOLDED_PAPER}, {{-70, 0, 340}, MOON_GLASS},
    {{175, 0, -300}, RICE_GRAIN}, {{-525, 0, 270}, RICE_GRAIN},  {{550, 0, -250}, IRON_SCALE}};
static bool source_gear(const Game *g){return g->terrain&&g->terrain->reference_grid&&g->mode==STORY;}
int gear_forage_count(const Game *g){return source_gear(g)?SOURCE_FORAGE_COUNT:12;}
const ForageDef *gear_forage_def(const Game *g,int i){
    if(i<0||i>=gear_forage_count(g))return NULL;
    return (source_gear(g)?source_forage_defs:forage_defs)+i;
}
float gear_forage_ready(const Game *g,int i){
    return source_gear(g)?g->source_forage_ready[i]:g->forage_ready[i];
}
int gear_near_forage(const Game *g){
    for(int i=0;i<gear_forage_count(g);i++){
        const ForageDef *p=gear_forage_def(g,i);
        if(xzdist(g->hero.body.pos,p->pos)>=(source_gear(g)?2.f:2.7f))continue;
        if(source_gear(g)&&(gear_forage_ready(g,i)>g->time||
            fabsf(g->hero.body.pos.y-terrain_height(g->terrain,p->pos.x,p->pos.z))>=1.f))continue;
        return i;
    }
    return -1;
}
bool gear_equip_default(Game *g,GearSlot slot){
    if(slot<BRUSH||slot>WRAP)return false;
    g->hero.equipped[slot]=0;game_notice(g,"Default equipment restored.");return true;
}
int gear_rank(const Hero *h) {
    return h->gear_xp >= 80   ? 5
           : h->gear_xp >= 46 ? 4
           : h->gear_xp >= 22 ? 3
           : h->gear_xp >= 8  ? 2
                              : 1;
}
GearStats gear_stats(const Hero *h) {
    GearStats out = {0};
    for (int i = 0; i < GEAR_SLOTS; i++) {
        int id = (int)h->equipped[i] - 1;
        if (id < 0 || id >= RICE_BALL || gear_recipes[id].slot != i ||
            !(h->owned_gear & (1u << id)))
            continue;
        const Recipe *r = &gear_recipes[id];
        out.spell += r->spell;
        out.claw += r->claw;
        out.guard += r->guard;
        out.regen += r->regen;
    }
    return out;
}
bool gear_equip(Game *g, GearId id) {
    if (id >= RICE_BALL || id < 0 || !(g->hero.owned_gear & (1u << id))) {
        game_notice(g, "That equipment has not been crafted.");
        return false;
    }
    g->hero.equipped[gear_recipes[id].slot] = (uint8_t)(id + 1);
    char msg[80];
    snprintf(msg, sizeof msg, "Equipped %s.", gear_recipes[id].name);
    game_notice(g, msg);
    return true;
}
bool gear_craft(Game *g, GearId id) {
    if (id < 0 || id >= RECIPE_COUNT)
        return false;
    Hero *h = &g->hero;
    const Recipe *r = &gear_recipes[id];
    if (id < RICE_BALL && (h->owned_gear & (1u << id))){
        if(source_gear(g)){game_notice(g,"Already crafted.");return false;}
        return gear_equip(g,id);
    }
    if (g->mode != SANDBOX) {
        if (gear_rank(h) < r->rank) {
            game_notice(g, "Crafting mastery is too low.");
            return false;
        }
        if (h->coins < r->price) {
            game_notice(g, "Not enough mon.");
            return false;
        }
        for (int i = 0; i < MATERIAL_COUNT; i++)
            if (h->materials[i] < r->materials[i]) {
                game_notice(g, "Missing materials.");
                return false;
            }
    }
    if ((id == RICE_BALL && h->rice >= 99) || (id == INK_POT && h->pots >= 99)) {
        game_notice(g, "Supply stack full.");
        return false;
    }
    if (g->mode != SANDBOX) {
        h->coins -= r->price;
        for (int i = 0; i < MATERIAL_COUNT; i++)
            h->materials[i] -= r->materials[i];
    }
    if (id == RICE_BALL)
        h->rice++;
    else if (id == INK_POT)
        h->pots++;
    else {
        h->owned_gear |= (uint16_t)(1u << id);
        h->gear_xp += 3;
        if(source_gear(g)){if(h->gear_xp>10000)h->gear_xp=10000;}
        else gear_equip(g,id);
    }
    char msg[80];
    snprintf(msg, sizeof msg, source_gear(g)&&id<RICE_BALL?"Crafted %s. Equip it from Loadout.":"Crafted %s.", r->name);
    game_notice(g, msg);
    return true;
}
bool gear_use(Game *g, bool ink) {
    Hero *h = &g->hero;
    int *stock = ink ? &h->pots : &h->rice;
    if(trial_active(g)){
        if(!trial_can_act(g)||trial_is_duel(g)||!*stock)return false;
        if(ink?h->ink>=h->max_ink:h->hp>=g->trial.health_limit){
            game_notice(g,ink?"The brush is already full.":"Your hearts are already full.");return false;
        }
        --*stock;
        if(ink)h->ink=h->max_ink;else h->hp=g->trial.health_limit;
        game_notice(g,ink?"Ink replenished.":"Every heart is restored.");return true;
    }
    if(!magic_supply_ready(g)){game_notice(g,"Wait before using another supply.");return false;}
    if(g->mode==STORY&&(ink?h->ink>=h->max_ink:h->hp>=100)){game_notice(g,ink?"The brush is already full.":"Your hearts are already full.");return false;}
    if (!*stock && g->mode != SANDBOX) {
        game_notice(g, "Out of supplies.");
        return false;
    }
    if (g->mode != SANDBOX)
        (*stock)--;
    magic_supply_used(g);
    if (ink)
        h->ink = fminf(h->max_ink,h->ink+(g->mode==STORY?fmaxf(2,.65f*h->max_ink):12));
    else
        h->hp = fminf(100, h->hp + (source_gear(g)?300.f/source_hero_hearts(g):25.f));
    game_notice(g, ink ? "Ink replenished." : "Ate a rice ball.");
    return true;
}
void gear_loot(Game *g,const Creature *c){
    if(g->mode==ARENA||g->mode==WAVES||g->mode==TRAINING||c->citizen)return;
    bool src=source_gear(g);Material mat=INK_SHARD;int amount=2,xp=2;
    if(src){
        if(c->minion||c->species==RIVAL_GAMA||c->species==RIVAL_KON||c->species==RIVAL_FUKURO||c->species==RIVAL_DARUMA||trial_active(g))return;
        for(size_t j=0;j<sizeof source_loot_defs/sizeof *source_loot_defs;j++)if(source_loot_defs[j].species==c->species){
            mat=source_loot_defs[j].material;amount=source_loot_defs[j].amount;xp=source_loot_defs[j].xp;break;
        }
    }else{
        mat=beast_is_boss(c->species)?RUNE_STONE:(c->species==WOLF||c->species==BRIAR_MAW)?BRIAR_FIBER:
            (c->species==CRANE||c->species==PAPER_MANTIS)?FOLDED_PAPER:c->species==GLASS_WISP?MOON_GLASS:c->species==WISP?INK_SHARD:MOTH_DUST;
        amount=beast_is_boss(c->species)?3:2;xp=beast_is_boss(c->species)?8:2;
    }
    for(int i=0;i<MAX_LOOT;i++)if(!g->loot[i].active){
        Vec3 p=c->body.pos;if(src){
            p.x+=.75f;p.z-=.70f;p.y=terrain_height(g->terrain,p.x,p.z);g->source_loot_born[i]=g->time;
        }
        g->source_loot_ids[i]=source_entity_create(g);
        g->loot[i]=(Loot){.pos=p,.material=mat,.amount=amount,.active=true};break;
    }
    g->hero.gear_xp+=xp;if(src&&g->hero.gear_xp>10000)g->hero.gear_xp=10000;
}
typedef struct{uint8_t mon;float ink_chance,heart_chance;} SourceRewardDef;
#include "r39_rewards.h"
static void source_reward_add(Game *g,const Creature *c,int kind,int amount){
    if(amount<=0)return;
    unsigned slot=MAX_SOURCE_REWARDS;
    for(unsigned i=0;i<MAX_SOURCE_REWARDS;i++){
        if(!g->source_rewards[i].active||g->time-g->source_rewards[i].born>40.f){slot=i;break;}
    }
    if(slot==MAX_SOURCE_REWARDS)return;
    uint32_t id=source_actor_identity(g,c);if(!id)id=c->seed;
    float a=6.28f*leaf_unit(leaf_hash2((int32_t)id,70+kind));
    Vec3 p=vadd(c->body.pos,V3(1.3f*cosf(a),0,1.3f*sinf(a)));
    p.y=terrain_height(g->terrain,p.x,p.z);
    g->source_reward_ids[slot]=source_entity_create(g);
    g->source_rewards[slot]=(SourceReward){.pos=p,.born=g->time,.kind=kind,.amount=amount,.active=true};
}
void gear_source_rewards(Game *g,const Creature *c){
    if(!source_gear(g)||!c||(unsigned)c->species>FROG||source_foe_hit_hearts(g,c->species)<=0)return;
    const SourceRewardDef *d=source_reward_defs+c->species;
    source_reward_add(g,c,REWARD_MON,source_foe_reward_mon(g,c,d->mon));
    uint32_t id=source_actor_identity(g,c);if(!id)id=c->seed;
    if(leaf_unit(leaf_hash2((int32_t)id,81))<d->ink_chance)source_reward_add(g,c,REWARD_INK,2);
    if(leaf_unit(leaf_hash2((int32_t)id,82))<d->heart_chance)source_reward_add(g,c,REWARD_HEART,2);
}
void gear_source_collect(Game *g,float dt){
    if(!source_gear(g))return;
    Hero *h=&g->hero;
    for(unsigned i=0;i<MAX_SOURCE_REWARDS;i++){
        SourceReward *p=g->source_rewards+i;
        if(!p->active)continue;
        float age=g->time-p->born;
        if(age>40.f){p->active=false;continue;}
        float dx=h->body.pos.x-p->pos.x,dz=h->body.pos.z-p->pos.z,dist2=dx*dx+dz*dz;
        if(dist2<1.6f*1.6f&&age>.4f){
            p->active=false;
            char note[40];
            if(p->kind==REWARD_MON){h->coins+=p->amount;snprintf(note,sizeof note,"+%d mon",p->amount);}
            else if(p->kind==REWARD_INK){h->ink=fminf(h->max_ink,h->ink+p->amount);snprintf(note,sizeof note,"+%d ink",p->amount);}
            else{h->hp=fminf(100,h->hp+100.f*p->amount/source_hero_hearts(g));snprintf(note,sizeof note,"+%d hearts",p->amount);}
            game_notice(g,note);
        }else if(dist2<5.5f*5.5f&&age>.6f){
            float k=9.f*dt/fmaxf(.01f,sqrtf(dist2));
            p->pos.x+=dx*k;p->pos.z+=dz*k;p->pos.y=terrain_height(g->terrain,p->pos.x,p->pos.z);
        }
    }
}
void gear_collect(Game *g,float dt){
    gear_source_collect(g,dt);
    bool src=source_gear(g);
    for(int i=0;i<MAX_LOOT;i++){
        Loot *l=g->loot+i;if(!l->active)continue;
        float dist=xzdist(g->hero.body.pos,l->pos);
        if(src){
            float age=g->time-g->source_loot_born[i];
            if(age>40.f){l->active=false;continue;}
            if(!(dist<1.6f&&age>.4f)){
                if(dist<5.5f&&age>.6f&&dist>.00001f){
                    float k=9.f*dt/dist;l->pos.x+=(g->hero.body.pos.x-l->pos.x)*k;l->pos.z+=(g->hero.body.pos.z-l->pos.z)*k;
                    l->pos.y=terrain_height(g->terrain,l->pos.x,l->pos.z);
                }
                continue;
            }
        }else if(dist>1.8f)continue;
        l->active=false;int *m=&g->hero.materials[l->material];*m+=l->amount;if(*m>99)*m=99;
        char msg[80];snprintf(msg,sizeof msg,"+%d %s",l->amount,material_names[l->material]);game_notice(g,msg);
    }
}
bool gear_forage(Game *g){
    int k=gear_near_forage(g);if(k<0)return false;
    bool src=source_gear(g);
    if(gear_forage_ready(g,k)>g->time){
        game_notice(g,"This gathering spot needs time to regrow.");return true;
    }
    const ForageDef *p=gear_forage_def(g,k);
    int amount=season_yield(g->time,p->material);
    float ready=g->time+season_regrowth(g->time);
    if(src)g->source_forage_ready[k]=ready;else g->forage_ready[k]=ready;
    int *m=&g->hero.materials[p->material];*m+=amount;if(*m>99)*m=99;
    g->hero.gear_xp++;if(src&&g->hero.gear_xp>10000)g->hero.gear_xp=10000;
    char msg[80];snprintf(msg,sizeof msg,"Gathered %d %s.",amount,material_names[p->material]);game_notice_for(g,msg,src?3:5);
    return true;
}
