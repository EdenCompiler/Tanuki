#include "magic.h"
#include "gear.h"
#include "encounters.h"
#include "climate.h"
#include "bestiary.h"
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
    if (id < RICE_BALL && (h->owned_gear & (1u << id)))
        return gear_equip(g, id);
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
        gear_equip(g, id);
    }
    char msg[80];
    snprintf(msg, sizeof msg, "Crafted %s.", r->name);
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
        h->hp = fminf(100, h->hp + 25);
    game_notice(g, ink ? "Ink replenished." : "Ate a rice ball.");
    return true;
}
void gear_loot(Game *g, const Creature *c) {
    if (g->mode == ARENA || g->mode == WAVES || g->mode == TRAINING || c->citizen)
        return;
    Material mat = beast_is_boss(c->species) ? RUNE_STONE
                   : (c->species == WOLF || c->species == BRIAR_MAW) ? BRIAR_FIBER
                   : (c->species == CRANE || c->species == PAPER_MANTIS) ? FOLDED_PAPER
                   : c->species == GLASS_WISP ? MOON_GLASS
                   : c->species == WISP      ? INK_SHARD
                                             : MOTH_DUST;
    for (int i = 0; i < MAX_LOOT; i++)
        if (!g->loot[i].active) {
            g->loot[i] = (Loot){.pos = c->body.pos,
                                .material = mat,
                                .amount = beast_is_boss(c->species) ? 3 : 2,
                                .active = true};
            break;
        }
    g->hero.gear_xp += beast_is_boss(c->species) ? 8 : 2;
}
void gear_collect(Game *g) {
    for (int i = 0; i < MAX_LOOT; i++) {
        Loot *l = &g->loot[i];
        if (!l->active || xzdist(g->hero.body.pos, l->pos) > 1.8f)
            continue;
        l->active = false;
        int *m = &g->hero.materials[l->material];
        *m += l->amount;
        if (*m > 99)
            *m = 99;
        char msg[80];
        snprintf(msg, sizeof msg, "+%d %s", l->amount, material_names[l->material]);
        game_notice(g, msg);
    }
}
bool gear_forage(Game *g) {
    for (int k = 0; k < 12; k++)
        if (xzdist(g->hero.body.pos, forage_defs[k].pos) < 2.7f) {
            if (g->forage_ready[k] > g->time) {
                game_notice(g, "This gathering spot needs time to regrow.");
                return true;
            }
            Material material = forage_defs[k].material;
            int amount = season_yield(g->time, material);
            g->forage_ready[k] = g->time + season_regrowth(g->time);
            int *m = &g->hero.materials[material];
            *m += amount;
            if (*m > 99)
                *m = 99;
            g->hero.gear_xp++;
            char msg[80];
            snprintf(msg, sizeof msg, "Gathered %d %s.", amount, material_names[material]);
            game_notice(g, msg);
            return true;
        }
    return false;
}
