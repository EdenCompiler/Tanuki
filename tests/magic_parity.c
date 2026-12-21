/* Focused R9 behavior fixtures. Uses the same compiler and world as desktop. */
#include "../Tanuki/magic.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/objects.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static bool cast(Game *g, School school, const char *source) {
    Spell s;
    SpellError e;
    assert(spell_compile(school, source, &s, &e));
    return spell_cast(g, &s, &e);
}
static void enter_court(Game *g, int i) {
    float x = shrine_defs[i].x, z = shrine_defs[i].z;
    g->hero.body.pos = V3(x, terrain_height(g->terrain, x, z), z);
}
static void test_shrines(Game *g, Terrain *t) {
    game_init(g, t, 123, TANUKI, STORY);
    enter_court(g, 0);
    float ink = g->hero.ink;
    assert(cast(g, MANDALA, "seal Lanterns { repeat 3 { rewrite nearest-lantern.radiance = 1; } }"));
    landmarks_tick(g);
    assert(g->shrine_solved & 1);
    assert(g->hero.rank>=2&&g->hero.ink==g->hero.max_ink&&g->hero.ink==ink+1);
    enter_court(g, 1);
    assert(cast(g, MANDALA, "seal StoneGarden { repeat 3 { shove all east; } }"));
    landmarks_tick(g);
    assert(g->shrine_solved & 2);

    g->hero.rank = 5;
    enter_court(g, 2);
    Vec3 previous = g->hero.body.pos;
    assert(cast(g, MANDALA, "seal MoonPool { echo { rewrite all-lanterns.radiance = 1; "
                            "rewrite all-sprouts.growth = 1; } }"));
    assert(xzdist(previous, g->hero.body.pos) == 0);
    landmarks_tick(g);
    assert(g->shrine_solved & 4);

    enter_court(g, 3);
    assert(cast(g, MANDALA, "seal Parenthesis { word restore { rewrite all-lanterns.radiance = 1; "
                            "rewrite all-sprouts.growth = 1; calm all-wisps; } "
                            "use restore; echo { use restore; } }"));
    landmarks_tick(g);
    assert(g->shrine_solved & 8);
}
static void test_body_physics(Game *g, Terrain *t) {
    Body heavy = {.pos = V3(0, 0, 0), .velocity = V3(0, 0, 8), .mass = 4, .radius = .5f};
    Body light = {.pos = V3(0, 0, .95f), .mass = 1, .radius = .5f};
    assert(fabsf(body_contact(&heavy, &light, false, 0) - 8) < .001f);
    assert(fabsf(4 * heavy.velocity.z + light.velocity.z - 32) < .001f);
    assert(light.velocity.z > 6);
    assert(xzdist(heavy.pos, light.pos) > .999f);
    assert(fabsf(sweep_circle(V3(0, 8, 0), V3(0, -8, 6), 1, V3(0, 0, 3)) - 1.0f / 3) < .001f);
    assert(sweep_circle(V3(0, 0, 0), V3(0, 0, -6), 1, V3(0, 0, 3)) < 0);

    game_init(g, t, 123, TANUKI, STORY);
    g->object_count = 0;
    g->creature_count = 0;
    g->building_count = 0;
    g->hero.body.pos = V3(0, 10, 0);
    g->hero.yaw = 0;
    g->hero.ink = 20;
    g->hero.rank = 4;
    assert(!cast(g, MANDALA, "seal Boulder { conjure boulder; }"));
    assert(g->hero.ink == 20 && g->object_count == 0);
    g->hero.rank = 5;
    assert(cast(g, MANDALA, "seal Boulder { conjure boulder; }"));
    assert(g->hero.ink == 14 && g->object_count == 1);
    WorldObject *rock = &g->objects[0];
    assert(rock->kind == OBJECT_ARCANE_STONE && rock->body.velocity.z > 8);
    assert(!cast(g, MANDALA, "seal Boulder { conjure boulder; }"));
    assert(g->hero.ink == 14);
    g->creature_count = 1;
    Creature *c = &g->creatures[0];
    *c = (Creature){.body = {.pos = vadd(rock->body.pos, V3(0, 0, .8f)), .radius = .33f},
                    .hp = 30, .alive = true, .hostile = true};
    rock->kind = OBJECT_STONE;
    objects_step(g, .04f);
    float natural_hp = c->hp;
    assert(natural_hp < 30);
    rock->kind = OBJECT_ARCANE_STONE;
    rock->body.pos = V3(0, 10.6f, 1.1f);
    rock->body.velocity = V3(0, 1.5f, 12);
    rock->impact_ready = 0;
    c->hp = 30;
    objects_step(g, .04f);
    assert(c->hp < natural_hp);
    rock->lifetime = .01f;
    objects_step(g, .02f);
    assert(!rock->active);
    assert(cast(g, MANDALA, "seal Boulder { conjure boulder; }"));
    assert(g->object_count == 1 && rock->active);
}

static void test_matter(Game *g, Terrain *t) {
    game_init(g, t, 123, TANUKI, STORY);
    Vec3 p = V3(0, 10, 0);
    assert(world_deposit_matter(g, p, WATER, true));
    assert(world_deposit_matter(g, p, COLD, true));
    assert(g->doses[0].element == ICE && g->doses[1].life == 0);
    assert(fabsf(world_ground_traction(g, p) - .3f) < .001f);
    assert(world_ground_traction(g, vadd(p, V3(10, 0, 0))) == 1);
    assert(world_deposit_matter(g, p, FIRE, true));
    assert(g->doses[0].element == STEAM && world_ground_traction(g, p) == 1);
    assert(object_mix_element(FIRE, WATER) == object_mix_element(WATER, FIRE));
    assert(object_mix_element(WATER, CHARGE) == object_mix_element(CHARGE, WATER));

    g->object_count = 2;
    g->creature_count = 0;
    g->hero.body.pos = vadd(p, V3(0, 0, -3));
    g->objects[0] = (WorldObject){.body = {.pos = p, .velocity = V3(0, 0, 8),
                                        .mass = 1, .radius = .3f, .gravity_scale = 1},
                                 .kind = OBJECT_STONE, .active = true, .movable = true,
                                 .element = FIRE, .element_time = .20f};
    g->objects[1] = (WorldObject){.body = {.pos = vadd(p, V3(0, 0, .65f)),
                                        .mass = 1, .radius = .3f, .gravity_scale = 1},
                                 .kind = OBJECT_STONE, .active = true, .movable = true};
    objects_step(g, .02f);
    assert(g->objects[0].element == NONE && g->objects[1].element == FIRE);
    assert(g->objects[1].element_time < .20f && g->objects[1].body.velocity.z > 0);

    /* At 48 m/s the projectile traverses 2.4 m in a tick. The nearer object
       must intercept even though its collision radius misses both endpoints. */
    g->object_count = 1;
    g->objects[0] = (WorldObject){.body = {.pos = vadd(p, V3(0, 0, .8f)),
                                        .mass = 1, .radius = .25f},
                                 .kind = OBJECT_STONE, .active = true, .movable = true};
    g->fields[0] = (Field){.pos = vadd(p, V3(0, 0, 2.2f)), .radius = .3f,
                         .height = 20, .life = 3, .shape = DISC, .active = true};
    g->shots[0] = (Projectile){.pos = p, .vel = V3(0, 0, 48), .life = 1, .power = 2,
                               .element = FIRE, .active = true};
    game_step(g, (MoveInput){0}, .05f);
    assert(!g->shots[0].active && g->fields[0].element == NONE && g->objects[0].element == FIRE);
}

static void test_loom_contact(Game *g, Terrain *t) {
    game_init(g, t, 123, TANUKI, STORY);
    g->object_count = 0;
    g->creature_count = 1;
    g->hero.body.pos = V3(0, 0, -3);
    Vec3 p = V3(0, terrain_height(t, 0, 0), 0);
    Creature *c = &g->creatures[0];
    *c = (Creature){.body = {.pos = p, .mass = 1, .radius = .4f},
                    .hp = 30, .alive = true, .hostile = true, .recover = 8};
    g->fields[0] = (Field){.pos = p, .radius = 3, .height = 2, .power = 2, .life = 4,
                         .source = NATURAL, .flow = JET, .shape = DISC, .active = true};
    game_step(g, (MoveInput){0}, .03f);
    assert(c->hp == 30);
    g->fields[0].speed = 1;
    game_step(g, (MoveInput){0}, .03f);
    assert(c->hp == 26);
    game_step(g, (MoveInput){0}, .03f);
    assert(c->hp == 26);
    g->fields[0].source = ARCANE;
    memset(g->fields[0].contacted, 0, sizeof g->fields[0].contacted);
    c->body.pos = p;
    game_step(g, (MoveInput){0}, .03f);
    assert(c->hp == 22);
    game_step(g, (MoveInput){0}, .03f);
    assert(c->hp == 22);
}

static void test_guided_programs(Game *g, Terrain *t) {
    game_init(g, t, 321, TANUKI, STORY);
    Vec3 center = g->hero.body.pos;
    g->creature_count = 3;
    for (int i = 0; i < 3; ++i)
        g->creatures[i] = (Creature){.body = {.pos = vadd(center, V3(0, 0, (float)(i + 1))),
                                               .mass = 1},
                                    .alive = true, .hostile = true,
                                    .hp = (float)(20 + i * 5), .max_hp = 40};
    assert(cast(g, MANDALA, "seal Queries { report count all-foes; }"));
    assert(strstr(g->notice, "Computed: 3"));
    assert(cast(g, MANDALA, "seal queries { report total all-foes.health + "
                            "read strongest-foe.health - read weakest-foe.health; }"));
    assert(strstr(g->notice, "Computed: 85"));
    assert(cast(g, MANDALA, "seal Queries { report highest all-foes.health - lowest all-foes.health; }"));
    assert(strstr(g->notice, "Computed: 10"));
    assert(cast(g, MANDALA, "seal Fold { let sum = 0; each all-foes { "
                            "when (read current.health >= 25) { set sum = sum + read current.health; } "
                            "else { set sum = sum + 1; } } report sum; }"));
    assert(strstr(g->notice, "Computed: 56"));
    assert(cast(g, MANDALA, "seal Range { let i = 0; let sum = 0; while (i < 5) { "
                            "set sum = sum + i; set i = i + 1; } report sum; }"));
    assert(strstr(g->notice, "Computed: 10"));
    assert(cast(g, MANDALA, "seal Maths { report max(3, 1) + min(3, 1) + abs(-4) + sqrt(16)"
                            " + round(2.7) + floor(2.7) + 7 % 3; }"));
    assert(strstr(g->notice, "Computed: 18"));
    assert(cast(g, MANDALA, "seal Lazy { report false && read current.health || 7 * 2 > 12 && 5; }"));
    assert(strstr(g->notice, "Computed: 5"));
    assert(cast(g, MANDALA, "seal Words { let total-value = 0; word add-pair (a, b) { "
                            "set total-value = total-value + a * b; } word square (x) { "
                            "use add-pair (x, x); } use square (3); use add-pair (2, 4); "
                            "report total-value; }"));
    assert(strstr(g->notice, "Computed: 17"));
    assert(!cast(g, MANDALA, "seal Unbound { report read current.health; }"));
    assert(!cast(g, MANDALA, "seal BadRoot { report sqrt(-1); }"));
    float ink = g->hero.ink;
    assert(!cast(g, MANDALA, "seal Runaway { emit ink 1 14; while (true) { report 1; } }"));
    assert(g->hero.ink == ink && !g->shots[0].active);
    g->hero.rank = 4;
    g->hero.ink = 100;
    assert(cast(g, MANDALA, "seal Pick { each all-foes { when (read current.health > 27) { "
                            "rewrite current.health -= 2; } } }"));
    assert(g->creatures[2].hp == 28 && g->creatures[1].hp == 25);
}

int main(void) {
    Terrain *t = malloc(sizeof *t);
    Game *g = malloc(sizeof *g);
    assert(t && g);
    game_init(g, t, 123, TANUKI, STORY);
    Hero *h = &g->hero;
    float ink = h->ink;
    assert(!cast(g, MANDALA, "seal Two { emit ink 1 14; emit ink 1 14; }"));
    assert(h->ink == ink && !g->shots[0].active);
    assert(!cast(g, LOOM, "warp 1 1 2 thread ink bind"));
    assert(cast(g, MANDALA, "seal One { emit ink 1 14; }"));
    assert(h->ink == ink - 1 && g->shots[0].active);
    assert(cast(g, MANDALA, "seal Search { travel seekpath; }"));
    assert((h->travel_known & 7u) == 7u);
    assert(!cast(g, MANDALA, "seal Jump { travel windstep; }"));
    assert(magic_skill_state(g, MANDALA, 3, 1) == SKILL_RANK_LOCKED);

    h->rank = 3;h->ink=30; /* fixture exercises repeated paid casts, not starting capacity */
    assert(magic_skill_points(g, MANDALA) == 1 && magic_skill_points(g, LOOM) == 1);
    assert(magic_skill_unlock(g, MANDALA, 3, 1));
    assert(!magic_skill_unlock(g, MANDALA, 3, 1));
    assert(magic_skill_points(g, MANDALA) == 0 && magic_skill_points(g, LOOM) == 1);
    assert(magic_skill_unlock(g, LOOM, 1, 1));
    assert(cast(g, LOOM, "warp 1 1 2 thread wind bind"));
    assert(fabsf(g->fields[0].life - 1.1f) < 0.00001f);
    game_spawn(g, WISP, vadd(h->body.pos, V3(1, 0, 0)), true, true, -1);
    ink = h->ink;
    for (int k = 0; k < 4; ++k)
        assert(cast(g, MANDALA, "seal Test { emit ink 1 14; }"));
    assert(fabsf(h->ink - (ink - 3.4f)) < .0001f);
    assert(h->skill_practice[MANDALA][2] == 4);
    assert(magic_skill_points(g, MANDALA) == 1);
    assert(magic_skill_state(g, MANDALA, 3, 2) == SKILL_RANK_LOCKED);
    h->rank = 4;
    assert(magic_skill_unlock(g, MANDALA, 3, 2));
    h->ink = 60;
    assert(cast(g, MANDALA, "seal Wind { travel windstep; }"));
    assert(cast(g, MANDALA,
                "seal Draft { draft step for air.wind = 6; commit step; }"));
    assert(g->wind == 6);
    assert(!cast(g, MANDALA,
                 "seal Stale { draft step for air.wind = 3; rewrite air.wind = 8; commit step; }"));
    assert(g->wind == 6);
    Vec3 air_start = h->body.pos;
    h->body.pos.x += 30;
    magic_atmosphere_refresh(g);
    assert(g->wind == g->ambient_wind);
    h->body.pos = air_start;
    magic_atmosphere_refresh(g);
    assert(g->wind == 6);
    assert(cast(g, MANDALA, "seal Guard { ward 1; }"));
    assert(magic_protect(g, NULL));
    assert(!magic_protect(g, NULL));
    bool dry = terrain_height(t, h->body.pos.x, h->body.pos.z) > WATER_LEVEL;
    assert(dry);
    g->ambient_wind = 8;
    g->ambient_humidity = .60f;
    magic_atmosphere_refresh(g);
    g->fields[0].active = false;
    assert(cast(g, MANDALA,
                "seal Storm { rewrite air.pressure -= 20; rewrite air.wind = 14; "
                "rewrite air.temperature += 4; }"));
    assert(g->fields[0].active && g->fields[0].atmospheric && g->fields[0].source == NATURAL);
    h->rank = 5;
    g->fields[0].active = false;
    assert(!cast(g, MANDALA, "seal Forbid { conjure vortex; }"));
    g->time = g->air_vortex_ready;
    assert(cast(g, MANDALA, "seal Manifest { conjure vortex; }"));
    assert(g->fields[0].active && g->fields[0].atmospheric && g->fields[0].source == ARCANE);
    h->windstep_until = g->time + 14;
    assert(magic_travel_jump(g) == 19);
    assert(cast(g, MANDALA, "seal Tide { travel tidewalk; }"));
    Vec3 bank = h->body.pos;
    h->travel_bank = bank;
    h->travel_has_bank = true;
    h->body.pos = V3(1010, WATER_LEVEL - 2, 1010);
    assert(magic_travel_land(g, bank));
    assert(h->body.pos.y == WATER_LEVEL);
    g->time = h->tidewalk_until + .1f;
    assert(!magic_travel_land(g, bank));
    assert(xzdist(h->body.pos, bank) < .001f);
    assert(magic_travel_jump(g) == 8.5f);

    Spell s;
    SpellError e;
    const char *bolt = "seal Bolt { emit ink 1 14; }";
    const char *loom = "warp 0 1 2 bind";
    SpellPreview preview;
    ink = h->ink;
    assert(spell_compile(MANDALA, bolt, &s, &e));
    assert(spell_preview(g, &s, &preview, &e));
    assert(preview.paid_words == 1 && fabsf(preview.ink_cost - .78f) < .0001f);
    assert(h->ink == ink);
    for (int i = 0; i < 6; ++i)
        assert(spell_compile(MANDALA, spell_pattern(i)->source, &s, &e));
    int slot = spell_page_put(h, "My Page", MANDALA, bolt, false, &e);
    assert(slot == 0);
    assert(spell_page_put(h, "my page", LOOM, loom, false, &e) == -1);
    assert(strcmp(h->spell_pages[slot], bolt) == 0);
    assert(spell_page_put(h, "my page", LOOM, loom, true, &e) == slot);
    assert(spell_slot_put(h, 4, MANDALA, bolt, &e));
    assert(game_save(g, "build/test-magic-parity.tmp"));
    memset(h->spell_slots, 0, sizeof h->spell_slots);
    assert(game_load(g, t, "build/test-magic-parity.tmp"));
    assert(strcmp(h->spell_slots[4], bolt) == 0);
    assert(strcmp(h->spell_pages[slot], loom) == 0);
    assert(h->skill_tier[MANDALA][2] == 2);
    assert(spell_page_remove(h, slot));
    assert(!spell_page_remove(h, slot));
    remove("build/test-magic-parity.tmp");
    test_shrines(g, t);
    test_body_physics(g, t);
    test_matter(g, t);
    test_loom_contact(g, t);
    test_guided_programs(g, t);
    free(g);
    free(t);
    puts("R9 native glyphcraft fixtures passed");
}
