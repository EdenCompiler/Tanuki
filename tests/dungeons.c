#include "../Tanuki/dungeons.h"
#include "../Tanuki/gear.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(X)                                                                                   \
    do {                                                                                           \
        if (!(X)) {                                                                                \
            fprintf(stderr, "Dungeon check %d: %s\n", __LINE__, #X);                               \
            abort();                                                                               \
        }                                                                                          \
    } while (0)

static Vec3 ruin_at(int id, float x, float z) {
    return vadd(ruin_defs[id].pos, V3(x, 0, z));
}

static void hero_at(Game *g, int id, float x, float z) {
    g->hero.body.pos = ruin_at(id, x, z);
    g->hero.body.velocity = V3(0, 0, 0);
}

static unsigned defeat(Game *g, int id, Species *species) {
    unsigned n = 0;
    for (int i = 0; i < g->creature_count; ++i)
        if (g->creatures[i].alive && g->creatures[i].town == -20 - id) {
            if (species)
                *species = g->creatures[i].species;
            game_damage(g, &g->creatures[i], 10000);
            if (g->creatures[i].alive)
                game_damage(g, &g->creatures[i], 10000);
            CHECK(!g->creatures[i].alive);
            ++n;
        }
    return n;
}

void test_dungeons(void) {
    Terrain *t = malloc(sizeof *t);
    Game *g = malloc(sizeof *g);
    CHECK(t && g);
    game_init(g, t, 12345678, TANUKI, STORY);
    const float gates[] = {-5, 5, 0}, keys[] = {8, -8, 9}, caches[] = {-9, 9, -9};
    const Species bosses[] = {ARCHIVE_WARDEN, RED_SENTINEL, ASTRONOMER};
    const int rewards[] = {45, 65, 85};
    for (int id = 0; id < 3; ++id) {
        Vec3 base = ruin_defs[id].pos;
        float floor = 0;
        CHECK(dungeon_floor_at(base.x + 14.1f, base.z + 22.1f, &floor) && floor == base.y);
        CHECK(!dungeon_floor_at(base.x + 14.3f, base.z, NULL));
        CHECK(terrain_height(t, base.x, base.z) == floor);
        CHECK(dungeon_foundation_height(15, base.x, base.z) < floor);

        Body body = {.radius = .42f, .pos = ruin_at(id, gates[id], -10)};
        dungeon_resolve_move(g, &body, ruin_at(id, gates[id], -3));
        CHECK(body.pos.z > base.z - 6); /* A 7 m dash may not tunnel through the gate. */
        body.pos = ruin_at(id, 0, 21);
        dungeon_resolve_move(g, &body, ruin_at(id, 0, 24));
        CHECK(body.pos.z < base.z + 22); /* Actual entrance gap. */

        hero_at(g, id, caches[id], 19.5f);
        dungeon_tick(g);
        CHECK(dungeon_phase(g, id) == RUIN_GUARDS);
        int coins = g->hero.coins;
        CHECK(dungeon_prompt(g) && dungeon_interact(g) && g->hero.coins == coins + 15);
        CHECK(dungeon_secret_found(g, id) && !dungeon_interact(g));
        CHECK(defeat(g, id, NULL) == (id == 0 ? 2u : 3u));
        dungeon_tick(g);
        CHECK(dungeon_phase(g, id) == RUIN_KEY);
        hero_at(g, id, keys[id], 0);
        CHECK(dungeon_prompt(g) && dungeon_interact(g) && dungeon_phase(g, id) == RUIN_READY);
        body.pos = ruin_at(id, gates[id], -10);
        dungeon_resolve_move(g, &body, ruin_at(id, gates[id], -3));
        CHECK(body.pos.z == base.z - 10);

        hero_at(g, id, 0, -12);
        dungeon_tick(g);
        CHECK(dungeon_phase(g, id) == RUIN_BOSS);
        Species species = TANUKI;
        CHECK(defeat(g, id, &species) == 1 && species == bosses[id]);
        dungeon_tick(g);
        CHECK(dungeon_phase(g, id) == RUIN_TREASURE);
        coins = g->hero.coins;
        float max = g->hero.max_ink;
        hero_at(g, id, 0, -20);
        CHECK(dungeon_prompt(g) && dungeon_interact(g) && dungeon_done(g, id));
        CHECK(g->hero.coins == coins + rewards[id] && g->hero.max_ink == max + 1);
        CHECK(!dungeon_interact(g));

        Mesh shape = {0};
        dungeon_static_mesh(&shape, id);
        CHECK(!shape.failed && shape.count > 1000);
        mesh_clear(&shape);
        cavern_static_mesh(&shape, id, t);
        CHECK(!shape.failed && shape.count > 1000);
        mesh_free(&shape);
    }
    g->hero.body.pos = cave_defs[0].pos;
    int glass = g->hero.materials[MOON_GLASS], stone = g->hero.materials[RUNE_STONE];
    CHECK(dungeon_prompt(g) && dungeon_interact(g) && !dungeon_prompt(g));
    CHECK(g->hero.materials[MOON_GLASS] == glass + 3 && g->hero.materials[RUNE_STONE] == stone + 2);
    CHECK(dungeon_interact(g) && g->hero.materials[MOON_GLASS] == glass + 3);
    hero_at(g, 1, 0, -20);
    g->hero.body.pos.y -= 2;
    const char *save = "build/test-dungeon-state.tmp";
    CHECK(game_save(g, save) && game_load(g, t, save));
    remove(save);
    CHECK(g->hero.body.pos.y == ruin_defs[1].pos.y && dungeon_done(g, 1));
    CHECK(dungeon_secret_found(g, 1) && g->cave_state[0]);
    free(g);
    free(t);
}
#ifdef R9_DUNGEONS_STANDALONE
int main(void) {
    test_dungeons();
    puts("R9 dungeons: three authored guard/key/boss/relic routes, floor support, gates, caves and "
         "save passed.");
    return 0;
}
#endif
