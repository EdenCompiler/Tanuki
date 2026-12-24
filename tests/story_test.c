#include "../Tanuki/magic.h"
#include "../Tanuki/story.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr,"pilgrimage line %d (stage %u): %s\n",__LINE__,g->pilgrimage.stage,#c); exit(1); \
} } while (0)

typedef struct {
    int visited, waves, magic, dialogues, final_boss;
} RunTotals;

static RunTotals finish_route(Game *g, Terrain *t, Species race) {
    RunTotals totals = {0};
    Pilgrimage *p = &g->pilgrimage;
    game_init(g, t, 17031986, race, STORY);
    CHECK(!p->enabled && !pilgrimage_current(p));
    pilgrimage_start(g,p);
    CHECK(p->serpent == (race == SERPENT));
    CHECK(pilgrimage_saturation(p,V3(0,0,5)) < .10f);
    Vec3 arrival=g->hero.body.pos;
    g->hero.body.pos=vadd(pilgrimage_target(g,p),V3(-30,0,-30));
    CHECK(!pilgrimage_interact(g,p)); /* Explicit out-of-range fixture. */
    g->hero.body.pos=arrival;

    Spell lantern, sprout;
    SpellError error;
    CHECK(spell_compile(MANDALA,"seal Flame { rewrite nearest-lantern.radiance = 1; }",&lantern,&error));
    CHECK(spell_compile(MANDALA,"seal Bloom { rewrite nearest-sprout.growth = 1; }",&sprout,&error));

    for (const PilgrimageStage *s; (s = pilgrimage_current(p));) {
        ++totals.visited;
        CHECK(totals.visited <= 29);
        Vec3 goal = pilgrimage_target(g,p);
        CHECK(goal.y > WATER_LEVEL);
        g->hero.body.pos = goal;
        if (p->stage == 3)
            CHECK(s->action == (race == SERPENT ? PILGRIM_LIGHT : PILGRIM_TALK));
        if (s->action == PILGRIM_LIGHT || s->action == PILGRIM_BLOOM) {
            ++totals.magic;
            CHECK(pilgrimage_interact(g,p) && !p->page);
            for (int i = 0; i < PILGRIMAGE_PROP_COUNT; ++i) {
                WorldObject *o = &g->objects[p->props[i]-1];
                g->hero.body.pos = o->body.pos;
                g->hero.ink = g->hero.max_ink;
                CHECK(spell_cast(g,s->action == PILGRIM_LIGHT ? &lantern : &sprout,&error));
                pilgrimage_tick(g,p);
                CHECK(p->accomplished == (i == PILGRIMAGE_PROP_COUNT-1));
            }
            g->hero.body.pos = goal;
        }
        if (s->action == PILGRIM_BATTLE) {
            CHECK(pilgrimage_interact(g,p) && p->count > 0 && !p->accomplished);
            while (!p->accomplished) {
                CHECK(p->count != 0);
                ++totals.waves;
                CHECK(totals.waves < 40);
                /* An unrelated world kill must not progress this encounter. */
                uint8_t old = p->wave;
                Creature *extra = game_spawn(g,IMP,goal,true,false,-1);
                CHECK(extra != NULL);
                game_damage(g,extra,10000);
                pilgrimage_tick(g,p);
                CHECK(old == p->wave && !p->accomplished);
                for (int i = 0; i < g->creature_count; ++i)
                    for (unsigned k = 0; k < p->count; ++k) {
                        Creature *c = &g->creatures[i];
                        if (c->alive && c->seed == p->enemies[k]) {
                            if (c->species == REDACTOR) ++totals.final_boss;
                            game_damage(g,c,10000);
                        }
                    }
                pilgrimage_tick(g,p);
            }
        }
        CHECK(pilgrimage_interact(g,p));
        CHECK(pilgrimage_dialogue(p));
        if (p->stage == 6) {
            const char *savepath = race == TANUKI ? "build/pilgrimage-tanuki.tmp" : "build/pilgrimage-serpent.tmp";
            CHECK(game_save(g,savepath));
            CHECK(game_load(g,t,savepath) && p->page == 1 && p->stage == 6);
            CHECK(pilgrimage_dialogue(p));
            remove(savepath);
        }
        for (int pages = 0; pilgrimage_dialogue(p) && pages < 8; ++pages) {
            ++totals.dialogues;
            CHECK(pilgrimage_interact(g,p));
        }
        CHECK(!p->page);
        if (p->stage == 1) {
            CHECK(pilgrimage_saturation(p,goal) > .98f);
            CHECK(pilgrimage_saturation(p,V3(-50,0,5)) < .10f);
        }
    }
    CHECK(p->finished && g->colours == 4);
    CHECK(pilgrimage_saturation(p,V3(-50,0,5)) > .98f);
    CHECK(totals.visited == 29 && totals.final_boss == 1 && totals.waves > 20);
    return totals;
}

static void finish_accord(Game *g, Terrain *t) {
    Pilgrimage *p = &g->pilgrimage;
    game_init(g,t,17031986,TANUKI,STORY);
    lantern_accord_start(g,p);
    CHECK(pilgrimage_route_length(p) == 7);
    Spell lantern, close;
    SpellError error;
    CHECK(spell_compile(MANDALA,g->hero.spell_slots[0],&lantern,&error));
    for (const PilgrimageStage *s; (s = pilgrimage_current(p));) {
        Vec3 goal = pilgrimage_target(g,p);
        if (p->stage == 2 || p->stage == 4) {
            g->hero.body.pos = V3(p->last_safe_x,0,p->last_safe_z);
            CHECK(pilgrimage_interact(g,p));
            CHECK(xzdist(g->hero.body.pos,goal) < 8);
        }
        g->hero.body.pos = goal;
        if (s->action == PILGRIM_COLLECT) {
            CHECK(!p->accomplished);
            pilgrimage_tick(g,p);
            CHECK(p->accomplished);
        }
        if (s->action == PILGRIM_LIGHT) {
            for (int i = 0; i < PILGRIMAGE_PROP_COUNT; ++i) {
                g->hero.body.pos = g->objects[p->props[i] - 1].body.pos;
                CHECK(spell_cast(g,&lantern,&error));
            }
            pilgrimage_tick(g,p);
            CHECK(p->accomplished);
            g->hero.body.pos = goal;
        }
        if (s->action == PILGRIM_BATTLE) {
            CHECK(spell_compile(MANDALA,g->hero.spell_slots[2],&close,&error));
            CHECK(pilgrimage_interact(g,p));
            for (unsigned wave = 0; wave < 2; ++wave) {
                for (int i = 0; i < g->creature_count; ++i)
                    for (unsigned k = 0; k < p->count; ++k) {
                        Creature *c = &g->creatures[i];
                        if (!c->alive || c->seed != p->enemies[k])
                            continue;
                        game_damage(g,c,10000);
                        if (c->species == OPEN_PARENTHESIS) {
                            CHECK(c->alive && c->gape > 0);
                            g->hero.body.pos = c->body.pos;
                            CHECK(spell_cast(g,&close,&error));
                            CHECK(!c->alive);
                        }
                    }
                pilgrimage_tick(g,p);
            }
            CHECK(p->accomplished);
            g->hero.body.pos = goal;
        }
        CHECK(pilgrimage_interact(g,p) && pilgrimage_dialogue(p));
        while (pilgrimage_dialogue(p))
            CHECK(pilgrimage_interact(g,p));
    }
    CHECK(p->finished && p->stage == 7 && g->towns[0].trust >= 28 && g->towns[1].trust >= 20);
}

static void finish_witness(Game *g, Terrain *t, bool remember) {
    Pilgrimage *p = &g->pilgrimage;
    game_init(g,t,17031986,TANUKI,STORY);
    if (remember) {
        /* The in-world start neither reloads the map nor changes equipped spells. */
        CHECK(!witness_discover(g,p));
        SpellError err;
        const char *known = "seal Known { rewrite nearest-lantern.radiance = 1; }";
        CHECK(spell_slot_put(&g->hero,0,MANDALA,known,&err));
        g->hero.coins = 127;
        g->colours = 2;
        g->hero.body.pos = V3(0,terrain_height(t,0,5.1f),5.1f);
        CHECK(witness_bell_near(g,p));
        CHECK(witness_discover(g,p) && pilgrimage_dialogue(p));
        CHECK(!witness_discover(g,p) && !strcmp(known,g->hero.spell_slots[0]));
        CHECK(g->hero.coins == 127 && g->colours == 2 && pilgrimage_saturation(p,g->hero.body.pos) == 1);
        while (pilgrimage_dialogue(p))
            CHECK(pilgrimage_interact(g,p));
    } else {
        witness_start(g,p);
    }
    CHECK(pilgrimage_route_length(p) == 6);
    CHECK(!witness_choose(g,p,remember));
    int bosses = 0;
    for (const PilgrimageStage *s; (s = pilgrimage_current(p)) && !witness_choice_pending(p);) {
        Vec3 goal = pilgrimage_target(g,p);
        g->hero.body.pos = goal;
        CHECK(pilgrimage_interact(g,p));
        if (s->action == PILGRIM_BATTLE) {
            while (!p->accomplished) {
                CHECK(p->count > 0 && p->wave < 2);
                for (int i = 0; i < g->creature_count; ++i)
                    for (unsigned k = 0; k < p->count; ++k) {
                        Creature *c = &g->creatures[i];
                        if (c->alive && c->seed == p->enemies[k]) {
                            if (c->species == REDACTOR) ++bosses;
                            game_damage(g,c,10000);
                        }
                    }
                pilgrimage_tick(g,p);
            }
            CHECK(pilgrimage_interact(g,p));
        }
        CHECK(pilgrimage_dialogue(p));
        while (pilgrimage_dialogue(p))
            CHECK(pilgrimage_interact(g,p));
    }
    CHECK(bosses == 1 && p->stage == 5 && witness_choice_pending(p) && !p->finished);
    const int old_trust = g->towns[0].trust;
    const float old_ink = g->hero.max_ink;
    CHECK(witness_choose(g,p,remember));
    CHECK((remember && g->towns[0].trust == old_trust+3 && g->hero.max_ink == old_ink) ||
          (!remember && g->towns[0].trust == old_trust && g->hero.max_ink == old_ink+1));
    CHECK(strstr(pilgrimage_current(p)->title,remember ? "Remembered" : "Rest"));
    while (pilgrimage_dialogue(p))
        CHECK(pilgrimage_interact(g,p));
    CHECK(p->finished && p->stage == 6 && p->ending == (remember ? 1 : 2));
    CHECK(!witness_choose(g,p,remember));
}

int main(void) {
    Game *g = calloc(1,sizeof *g);
    Terrain *t = calloc(1,sizeof *t);
    CHECK(g && t);
    RunTotals tanuki = finish_route(g,t,TANUKI);
    RunTotals serpent = finish_route(g,t,SERPENT);
    CHECK(tanuki.magic + 1 == serpent.magic);
    printf("Both paths cleared %d objectives, %d waves and the Redactor; %d/%d spell stations.\n",
           tanuki.visited,tanuki.waves,tanuki.magic,serpent.magic);
    finish_accord(g,t);
    puts("Lantern Accord cleared all seven objectives and sealed the Loose Parenthesis.");
    finish_witness(g,t,true);
    finish_witness(g,t,false);
    puts("The Bell That Remembers cleared both distinct endings.");
    free(t);
    free(g);
}
