#include "../Tanuki/world.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/mod_api.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/community.h"
#include "../Tanuki/objects.h"
#include "../Tanuki/railway.h"
#include "../Tanuki/bestiary.h"
#include "../Tanuki/encounters.h"
#include "../Tanuki/hero_models.h"
#include "../Leaf/geometry.h"
#include "../Leaf/architecture.h"
#include "../Leaf/animation.h"
#include "../Leaf/audio.h"
#include "../Leaf/texture.h"
#include "../Leaf-mobile/touch.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__ANDROID__) && defined(__aarch64__)
// Static Bionic test executable requires a 64-byte-aligned TLS section.
_Alignas(64) _Thread_local volatile unsigned char tls_padding;
#endif
static int checks;
#define CHECK(X)                                                                                   \
    do {                                                                                           \
        if (!(X)) {                                                                                \
            fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #X);                            \
            exit(1);                                                                               \
        }                                                                                          \
        checks++;                                                                                  \
    } while (0)
static void test_terrain(Terrain *t) {
    uint32_t seed;
    CHECK(leaf_parse_seed("12345678", &seed) && seed == 12345678);
    CHECK(!leaf_parse_seed("123456789", &seed));
    CHECK(!leaf_parse_seed("-1", &seed));
    CHECK(terrain_generate(t, 12345678));
    float a = terrain_height(t, 441.12f, 291.2f), spawn = terrain_height(t, 0, 0);
    CHECK(terrain_generate(t, 12345678));
    CHECK(a == terrain_height(t, 441.12f, 291.2f));
    CHECK(terrain_generate(t, 87654321));
    CHECK(a != terrain_height(t, 441.12f, 291.2f));
    CHECK(spawn == terrain_height(t, 0, 0));
    CHECK(terrain_height(t, 1010, 1010) < WATER_LEVEL);
    Mesh m = {0};
    terrain_tile(t, &m, 180, 180, 1);
    /* Opening paint subdivision is visual only: the collision surface is
       the same pair of planes, sampled at every generated paint vertex. */
    CHECK(m.count == 150);
    for (size_t i=0;i<m.count;i++) {
        Vec3 p=m.v[i].position;
        CHECK(fabsf(terrain_height(t,p.x,p.z)-p.y)<1e-4f);
    }
    mesh_clear(&m);
    terrain_tile(t,&m,200,200,1);
    CHECK(m.count==6);
    mesh_free(&m);
}
static void test_magic(Game *g, Terrain *t) {
    Spell s;
    SpellError e;
    game_init(g, t, 0, TANUKI, STORY);
    g->hero.rank = 5;
    g->hero.ink = g->hero.max_ink = 100;
    CHECK(spell_compile(LOOM, "warp 2 2 2 thread wind form disc flow orbit 2 hold 2 bind", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    float natural = 100 - g->hero.ink;
    CHECK(g->fields[0].active && g->fields[0].power <= 2);
    g->fields[0].active = false;
    g->hero.ink = 100;
    CHECK(spell_compile(LOOM, "warp 2 2 2 thread ink form disc flow orbit 2 hold 2 bind", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(100 - g->hero.ink > natural);
    CHECK(g->fields[0].power == 2);
    CHECK(!spell_compile(LOOM, "warp 2 2 2 flow orbit 9 bind", &s, &e));
    CHECK(!spell_compile(LOOM, "warp 2 2 2", &s, &e));
    CHECK(!spell_compile(LOOM, "(warp 2 2 2)", &s, &e));
    CHECK(!spell_compile(MANDALA, "(rewrite self.health 5)", &s, &e));
    CHECK(spell_compile(MANDALA, "seal FireLance { emit fire 2 14; }", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(g->shots[0].active && g->shots[0].element == FIRE);
    g->hero.ink = 1;
    float ink = g->hero.ink;
    CHECK(!spell_cast(g, &s, &e));
    CHECK(g->hero.ink == ink);
    g->hero.ink = 100;
    float wind = g->wind;
    CHECK(spell_compile(MANDALA, "seal Weather { when air.wind < 20 { rewrite air.wind += 4; } }",
                        &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(g->wind == wind + 4);
    wind = g->wind;
    CHECK(spell_compile(MANDALA,
                        "seal Arithmetic { let power = 1 + 2 * 2; let current = read air.wind; "
                        "when air.wind < 18 { rewrite air.wind = current + power; } }",
                        &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(g->wind == fminf(wind + 5, g->ambient_wind + 8));
    CHECK(spell_compile(MANDALA, "seal Error { let n = 5 / 0; rewrite air.wind += n; }", &s, &e));
    CHECK(!spell_cast(g, &s, &e));
    CHECK(!spell_compile(MANDALA, "seal Error { rewrite air.wind += unknown; }", &s, &e));

    CHECK(spell_compile(MANDALA, "seal Bad { rewrite air.wind += 2; rewrite self.ink = 60; }", &s,
                        &e));
    wind = g->wind;
    ink = g->hero.ink;
    CHECK(!spell_cast(g, &s, &e));
    CHECK(g->wind == wind && g->hero.ink == ink);
    g->hero.rank = 1;
    CHECK(spell_compile(LOOM, "warp 5 6 6 thread ink form ring flow orbit 8 hold 5 bind", &s, &e));
    CHECK(!spell_cast(g, &s, &e));
    g->hero.rank = 5;
    g->hero.ink = 100;
    g->fields[0].active = false;
    CHECK(
        spell_compile(LOOM, "warp 2 2 2 thread ink flow orbit 2 hold 3 bind dye ink fire", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(g->fields[0].element == FIRE);
    Vec3 point = vadd(g->fields[0].pos, V3(1, 0, 0));
    CHECK(field_contains(&g->fields[0], point));
    CHECK(vlen(field_vector(&g->fields[0], point)) > 0);
    CHECK(spell_compile(LOOM, "cut", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(!g->fields[0].active);
    for (int i = 0; i < 6; i++) {
        CHECK(spell_compile(MANDALA, spell_recipe(MANDALA, i), &s, &e));
        CHECK(spell_compile(LOOM, spell_recipe(LOOM, i), &s, &e));
    }
}
static void test_economy(Game *g, Terrain *t) {
    game_init(g, t, 123, TANUKI, STORY);
    CHECK(g->towns[0].road_level == 0);
    int original = g->towns[0].population;
    for (int i = 0; i < 8; i++)
        game_economy(g);
    CHECK(g->towns[0].population >= original);
    CHECK(g->towns[4].food > 0);
    for (int i = 0; i < g->building_count; i++)
        if (g->buildings[i].town == 4 && g->buildings[i].role == HALL)
            g->buildings[i].hp = 0;
    game_economy(g);
    CHECK(g->towns[4].destroyed);
    CHECK(g->towns[4].population == 0);
    g->towns[1].food = 0;
    g->towns[1].cargo_food = 0;
    g->towns[1].population = 25;
    for (int i = 0; i < 5; i++)
        game_economy(g);
    CHECK(g->towns[1].hunger > 0);
    CHECK(g->towns[1].population < 25);
    Vec3 start = g->hero.body.pos;
    for (int i = 0; i < 60; i++)
        game_step(g, (MoveInput){.forward = 1}, 1.f / 60);
    CHECK(xzdist(start, g->hero.body.pos) > 2);
    CHECK(g->hero.body.pos.y >= terrain_height(t, g->hero.body.pos.x, g->hero.body.pos.z) - .001f);
    CHECK(game_save(g, "build/test-save.tmp"));
    uint32_t seed = g->seed;
    g->hero.coins = 999;
    CHECK(game_load(g, t, "build/test-save.tmp"));
    CHECK(g->seed == seed && g->hero.coins != 999);
    remove("build/test-save.tmp");
}
static void test_mods(void) {
    ModRegistry *r = calloc(1, sizeof *r);
    char e[160];
    CHECK(r);
    CHECK(mod_load_file(r, "mods/paper-crane/mod.mc", e));
    CHECK(mod_load_file(r, "mods/salt-flats/mod.mc", e));
    CHECK(mod_load_file(r, "mods/lantern-moth/mod.mc", e));
    CHECK(mod_load_file(r, "mods/tea-house/mod.mc", e));
    CHECK(r->count == 4 && r->spell_count == 3 && r->model_count == 2 && r->spawn_count == 4);
    CHECK(r->dialogue_count == 3 && r->region_count == 2 && r->lore_count == 3 &&
          r->encounter_count == 1 && r->quest_count == 4 && r->offer_count == 1);
    CHECK(!strcmp(r->encounters[0].name, "The Wisp Ring") && r->encounters[0].wave_count == 2 && r->encounters[0].waves[1].total == 5);
    const ModRegion *salt_flats = mod_region_at(r, V3(0, 0, -168));
    CHECK(salt_flats && !strcmp(salt_flats->name, "The Salt Flats"));
    CHECK(!strcmp(r->mods[0].author, "Dev") && !strcmp(r->mods[0].license, "MIT"));
    CHECK(!mod_compile(r, "mod tea-house { author = \"copy\"; }", e));
    CHECK(r->count == 4);
    CHECK(!mod_compile(r, "mod bad { requires = \"not-found\"; }", e));
    CHECK(!mod_compile(r, "mod nope { system(\"rm\"); }", e));
    CHECK(r->count == 4);
    free(r);
}
static void test_engine(void) {
    Mesh m = {0};
    mesh_box(&m, V3(0, 0, 0), V3(1, 1, 1), 0, RGB(1, 1, 1));
    CHECK(m.count == 36);
    mesh_clear(&m);
    mesh_ellipsoid(&m, V3(0, 1, 0), V3(1, 2, 1), 0, 16, 8, RGB(1, 1, 1));
    CHECK(m.count == 16 * 8 * 6);
    mesh_free(&m);
    Vec3 knee = leaf_ik(V3(0, 0, 0), V3(0, -.8f, 0), .5f, .5f, V3(0, 0, 1));
    CHECK(fabsf(vlen(knee) - .5f) < .001f);
    CHECK(fabsf(vlen(vsub(knee, V3(0, -.8f, 0))) - .5f) < .001f);
    Skeleton s = {0};
    Transform t = {V3(0, 0, 0), V3(1, 1, 1), {0, 0, 0, 1}};
    CHECK(skeleton_add(&s, "root", -1, t));
    t.translation.y = 1;
    CHECK(skeleton_add(&s, "elbow", 0, t));
    Clip clip = {.duration = 1, .loop = false};
    CHECK(clip_key(&clip, 1, 0, t));
    t.translation.y = 3;
    CHECK(clip_key(&clip, 1, 1, t));
    Pose p;
    pose_sample(&s, &clip, .5f, &p);
    CHECK(fabsf(p.world[1].m[13] - 2) < .001f);
    uint8_t rgba[16 * 16 * 4];
    TextureRecipe tex =
        LEAF_TEXTURE(leaf_field_grain, RGB(.2f, .1f, .05f), RGB(.6f, .4f, .2f), 21, 2, .7f);
    CHECK(leaf_texture_bake(tex, rgba, 16, 16));
    CHECK(rgba[0] != rgba[4]);
    LeafAudio *a = calloc(1, sizeof *a);
    float samples[1024];
    leaf_score_valley(&a->score, 0, false);
    CHECK(a->score.count > 40);
    leaf_audio_render(a, samples, 512, 44100);
    float sum = 0;
    for (int i = 0; i < 1024; i++) {
        CHECK(isfinite(samples[i]));
        sum += fabsf(samples[i]);
    }
    CHECK(sum > 0);
    free(a);
    Touch touch;
    touch_init(&touch);
    touch_press(&touch, 2, 90, 500, 1280, 720, true);
    touch_motion(&touch, 2, 90, 430, 1280, 720);
    Input in = touch_frame(&touch);
    CHECK(in.touch_y > .2f);
    touch_release(&touch, 2);
    CHECK(touch_frame(&touch).touch_y == 0);
}
static float test_sdf(Vec3 p, void *unused) {
    (void)unused;
    return sdf_smooth_union(sdf_ellipsoid(p, V3(-.2f, 0, 0), V3(.7f, .6f, .5f)),
                            sdf_ellipsoid(p, V3(.2f, 0, 0), V3(.7f, .6f, .5f)), .1f);
}
static void test_v2(Game *g, Terrain *t) {
    game_init(g, t, 123, TANUKI, STORY);
    g->hero.rank = 5;
    g->hero.ink = g->hero.max_ink = 200;
    Spell s;
    SpellError e;
    CHECK(spell_compile(MANDALA, "seal Light { rewrite all-lanterns.radiance = 1; }", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    WorldObject *o = objects_nearest(g, OBJECT_LANTERN, 15);
    CHECK(o && o->radiance == 1);
    CHECK(spell_compile(MANDALA, "seal Bloom { rewrite nearest-sprout.growth = 1; }", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(objects_nearest(g, OBJECT_SPROUT, 15)->growth == 1);
    CHECK(spell_compile(MANDALA, "seal Wind { repeat 2 { rewrite air.wind += 2; } }", &s, &e));
    float wind = g->wind;
    CHECK(spell_cast(g, &s, &e));
    CHECK(g->wind == wind + 4);
    CHECK(spell_compile(MANDALA, "seal Lift { rewrite nearest-object.lift = 4; }", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    o = objects_nearest(g, -2, 15);
    CHECK(fabsf(o->body.velocity.y - 4/fmaxf(.2f,o->body.mass)) < .001f);
    float y = o->body.pos.y;
    objects_step(g, .05f);
    CHECK(o->body.pos.y > y);
    CHECK(spell_compile(MANDALA, "seal Gravity { rewrite self.gravity = 0.65; }", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(fabsf(g->hero.body.gravity_scale - .65f) < .001f);
    CHECK(g->hero.body.gravity_time > 0);
    CHECK(spell_compile(MANDALA, "seal Barometer { rewrite air.pressure = 998; }", &s, &e));
    CHECK(spell_cast(g, &s, &e));
    CHECK(g->pressure == 998);
    Hero *h = &g->hero;
    h->coins = 100;
    h->materials[INK_SHARD] = 4;
    h->materials[BRIAR_FIBER] = 3;
    CHECK(gear_craft(g, REED_BRUSH));
    CHECK(gear_stats(h).spell == 1 && h->materials[INK_SHARD] == 1);
    int coins = h->coins;
    CHECK(gear_craft(g, REED_BRUSH));
    CHECK(h->coins == coins);
    h->hp = 45;
    h->rice = 1;
    CHECK(gear_use(g, false) && h->hp == 70 && h->rice == 0);
    int npc = -1;
    for (int i = 0; i < g->creature_count; i++)
        if (g->creatures[i].citizen && g->creatures[i].town == 0) {
            npc = i;
            break;
        }
    CHECK(npc >= 0);
    char dialog[256];
    Creature *c = &g->creatures[npc];
    int relation = c->relation;
    CHECK(resident_action(g, npc, SOCIAL_TALK, dialog));
    CHECK(c->relation > relation);
    CHECK(!resident_action(g, npc, SOCIAL_TALK, dialog));
    h->rice = 3;
    h->pots = 3;
    h->coins = 70;
    CHECK(resident_action(g, npc, SOCIAL_ACCEPT, dialog));
    CHECK(resident_action(g, npc, SOCIAL_FULFILL, dialog));
    CHECK(!c->favor);
    g->towns[0].trust = 20;
    g->towns[0].suspicion = 0;
    g->towns[0].food = 30;
    int rice = h->rice;
    CHECK(market_trade(g, 0, TRADE_RICE, true));
    CHECK(h->rice == rice + 1);
    g->towns[0].suspicion = 30;
    CHECK(!market_trade(g, 0, TRADE_RICE, true));
    g->towns[0].suspicion = 0;
    CHECK(faith_offer(g, 0));
    CHECK(g->towns[0].devotion == 1);
    CHECK(!faith_offer(g, 0));
    for (int j = 0; j < MAX_CARAVANS; j++)
        g->caravans[j].active = false;
    int food = g->towns[1].food;
    CHECK(community_caravan_ship(g, 4, 1, 8, 0, 0, 0));
    community_damage_caravan(g, &g->caravans[0], 99);
    community_deliver_cargo(g);
    CHECK(g->towns[1].food == food);
    CHECK(community_caravan_ship(g, 4, 1, 8, 0, 0, 0));
    community_deliver_cargo(g);
    CHECK(g->towns[1].food == food + 8);
    Railway *r = calloc(1, sizeof *r);
    CHECK(r);
    railway_generate(r, t);
    CHECK(r->routes[0].rail.length > 300);
    CHECK(!railway_available(g, 0));
    Vec3 rail_sample=path_at(&r->routes[0].rail,20,NULL);
    CHECK(!railway_clearance(r,g,rail_sample.x,rail_sample.z,.5f));
    g->towns[1].road_level = g->towns[2].road_level = 2;
    CHECK(railway_available(g, 0));
    CHECK(railway_clearance(r,g,rail_sample.x,rail_sample.z,.5f));
    CHECK(!railway_clearance(r,g,rail_sample.x,rail_sample.z+50,.5f));
    g->towns[1].trust=g->towns[2].trust=10;g->towns[1].suspicion=g->towns[2].suspicion=0;
    CHECK(railway_ride(g, 0, 1));
    CHECK(xzdist(h->body.pos, rail_stations[1].pos) < 5);
    free(r);
    game_init(g, t, 0, SERPENT, ARENA);
    g->trial.phase = TRIAL_FIGHT;
    Vec3 near = vadd(h->body.pos, V3(0, 0, 2));
    c = game_spawn(g, ARCHIVE_WARDEN, near, true, false, -1);
    CHECK(c && beast_spec(c->species)->boss);
    Vec3 desired;
    float speed;
    /* Place the fixture within melee reach. A direct beast_step doesn't
       integrate chase force and is intentionally not a locomotion test. */
    float health = h->hp;
    bool telegraph = false;
    for (int j = 0; j < 240; ++j) {
        CHECK(beast_step(g, c, 1.f / 60, &desired, &speed));
        telegraph |= c->attack > 0;
        if (telegraph && h->hp < health)
            break;
    }
    CHECK(telegraph && h->hp < health);
    c->hp = c->max_hp * .2f;
    c->attack = 0;
    beast_step(g, c, .01f, &desired, &speed);
    CHECK(c->combat_stage == 2);
    Mesh mesh = {0};
    CHECK(mesh_isosurface(&mesh, test_sdf, NULL, NULL, (Bounds){V3(-1, -1, -1), V3(1, 1, 1)}, 16));
    CHECK(mesh.count > 200);
    mesh_free(&mesh);
    CHECK(hero_models_init());
    model_poko(&mesh, (ModelRoot){V3(0, 0, 0), 0, 1}, 1, .5f, .2f, 0, 0, false);
    CHECK(mesh.count > 2000 && !mesh.failed);
    for (size_t i = 0; i < mesh.count; i++)
        CHECK(isfinite(mesh.v[i].position.x) && fabsf(mesh.v[i].position.x) < 3 &&
              fabsf(mesh.v[i].position.y) < 3 && fabsf(mesh.v[i].position.z) < 3);
    mesh_free(&mesh);
    hero_models_destroy();
    ModRegistry *mods = calloc(1, sizeof *mods);
    CHECK(mods);
    char er[160];
    CHECK(mod_load_file(mods, "mods/tea-house/mod.mc", er));
    CHECK(mods->quest_count == 1);
    game_init(g, t, 0, TANUKI, STORY);
    h = &g->hero;
    h->body.pos = V3(7, 0, 5);
    coins = h->coins;
    mod_step(mods, g);
    CHECK(mod_quest_complete(g, &mods->quests[0]));
    CHECK(h->coins == coins + 3);
    mod_step(mods, g);
    CHECK(h->coins == coins + 3);
    free(mods);
}
int main(void) {
#if defined(__ANDROID__) && defined(__aarch64__)
    tls_padding = 1;
#endif
    Terrain *t = malloc(sizeof *t);
    Game *g = malloc(sizeof *g);
    CHECK(t && g);
    test_terrain(t);
    test_magic(g, t);
    test_economy(g, t);
    test_mods();
    test_engine();
    test_v2(g, t);
    char share[SPELL_MAX_SOURCE+32], decoded[SPELL_MAX_SOURCE];
    School school=MANDALA;
    const char *program="warp 2 2 2 thread wind bind";
    CHECK(spell_share_encode(LOOM, program, share));
    CHECK(spell_share_decode(share, &school, decoded));
    CHECK(school==LOOM && strcmp(program,decoded)==0);
    share[strlen(share)-1]='X';
    CHECK(!spell_share_decode(share, &school, decoded));
    free(t);
    free(g);
    printf("PASS: %d assertions; terrain, both spell languages, transactional costs, economy, "
           "saves, ModC, mesh, IK, clips, textures, audio, touch.\n",
           checks);
    return 0;
}
