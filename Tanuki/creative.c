#include "matter_props.h"
#include "creative.h"
#include "models.h"
#include "bestiary.h"
#include "magic.h"
#include "dungeons.h"
#include <string.h>
#include <stdio.h>

static const struct {
    const char *name;
    float pressure, humidity, temperature, shear;
    Weather weather;
} climates[CREATIVE_CLIMATES] = {{"Regional", 1012, 60, 18, 6, {WEATHER_CLEAR, 0}},
                                 {"Clear", 1012, 60, 18, 6, {WEATHER_CLEAR, 0}},
                                 {"Storm", 1004, 82, 24, 14, {WEATHER_RAIN, .91f}},
                                 {"Dry", 1015, 28, 34, 8, {WEATHER_DUST, .72f}},
                                 {"Cold", 1010, 70, 0, 10, {WEATHER_SNOW, .86f}}};

void creative_set_ink(Game *g, bool infinite) {
    if (g->mode != SANDBOX)
        return;
    g->creative.infinite_ink = infinite;
    g->hero.max_ink = infinite ? 100000.f : 30.f;
    g->hero.ink = g->hero.max_ink;
}

void creative_init(Game *g) {
    if (g->mode != SANDBOX || g->creative.initialized)
        return;
    g->creative = (CreativeState){
        .initialized = true, .infinite_ink = true, .invulnerable = true, .colour = true};
    g->hero.rank = 5;
    g->hero.hp = 100;
    g->hero.coins = 9999;
    g->hero.rice = g->hero.pots = 99;
    g->deeds.praise = 999;
    creative_set_ink(g, true);
    for (int i = 0; i < MATERIAL_COUNT; ++i)
        g->hero.materials[i] = 99;
    for (int i = 0; i < g->creature_count; ++i)
        if (g->creatures[i].hostile)
            g->creatures[i].alive = false;
    g->ring_started = 0;
    g->ring_cleared = 0;
    static const char *programs[] = {
        "warp 3 1 1 thread wind form disc flow jet 1 hold 3 slide 8 bind",
        "warp 3 3 3 thread wind form disc flow orbit 3 hold 4 bind",
        "warp 4 4 6 thread ink form beam flow jet 4 hold 3 bind",
        "warp 3 3 3 thread wind form disc flow updraft 3 hold 3 bind",
        "warp 2 5 3 thread ink form disc flow repel 5 hold 3 slide 10 bind"};
    for (int i = 0; i < 5; ++i) {
        SpellError error = {0};
        spell_slot_put(&g->hero, i, LOOM, programs[i], &error);
    }
}
void creative_tick(Game *g) {
    if (g->mode != SANDBOX)
        return;
    if (!g->creative.initialized)
        creative_init(g);
    if (g->creative.infinite_ink)
        g->hero.ink = g->hero.max_ink;
    if (g->creative.invulnerable)
        g->hero.hp = 100;
    g->hero.stamina = 100;
}
const char *creative_climate_name(const Game *g) {
    unsigned k = g->creative.climate;
    return climates[k < CREATIVE_CLIMATES ? k : 0].name;
}
void creative_apply_climate(Game *g) {
    int k = g->creative.climate;
    if (g->mode != SANDBOX || k <= 0 || k >= CREATIVE_CLIMATES)
        return;
    g->ambient_pressure = climates[k].pressure;
    g->ambient_humidity = climates[k].humidity;
    g->ambient_temperature = climates[k].temperature;
    g->ambient_wind = climates[k].shear;
}
void creative_cycle_climate(Game *g, int direction) {
    if (g->mode != SANDBOX)
        return;
    g->creative.climate =
        (uint8_t)((g->creative.climate + CREATIVE_CLIMATES + (direction < 0 ? -1 : 1)) %
                  CREATIVE_CLIMATES);
    memset(g->air_cells, 0, sizeof g->air_cells);
    g->air_edit_time = 0;
    creative_apply_climate(g);
    magic_atmosphere_refresh(g);
}
Weather creative_weather(const Game *g, Weather fallback) {
    int k = g->creative.climate;
    return g->mode == SANDBOX && k > 0 && k < CREATIVE_CLIMATES ? climates[k].weather : fallback;
}

static bool place_clear(const Game *g, Vec3 p, float r) {
    if (fabsf(p.x) > 1775 || fabsf(p.z) > 1775 || p.y <= WATER_LEVEL + .12f)
        return false;
    if (opening_prop_blocks(g->terrain, p, r))
        return false;
    if (dungeon_near(p, 2) >= 0)
        return false;
    uint32_t hits[MAX_BUILDINGS];
    RectXZ area = {p.x - r, p.z - r, p.x + r, p.z + r};
    size_t n = game_building_candidates(g, area, hits, MAX_BUILDINGS);
    for (size_t i = 0; i < n; i++) {
        const Building *b = &g->buildings[hits[i]];
        if (b->built && b->hp > 0 && fabsf(p.x - b->pos.x) < b->width * .5f + r &&
            fabsf(p.z - b->pos.z) < b->length * .5f + r)
            return false;
    }
    return true;
}

bool creative_safe_position(const Game *g, Vec3 near, float r, Vec3 *out) {
    static const float distances[] = {0, 1.5f, 3, 5, 8, 12, 18};
    for (unsigned i = 0; i < sizeof distances / sizeof *distances; i++)
        for (int j = 0; j < (i ? 12 : 1); j++) {
            float a = j * LEAF_TAU / 12;
            Vec3 p = V3(near.x + distances[i] * sinf(a), 0, near.z + distances[i] * cosf(a));
            p.y = terrain_height(g->terrain, p.x, p.z);
            if (place_clear(g, p, r)) {
                *out = p;
                return true;
            }
        }
    return false;
}
bool creative_teleport(Game *g, Vec3 near) {
    if (g->mode != SANDBOX)
        return false;
    Vec3 p;
    if (!creative_safe_position(g, near, g->hero.body.radius, &p)) {
        game_notice(g, "No clear landing near that point.");
        return false;
    }
    g->creative_flight = false;
    g->hero.body.pos = p;
    g->hero.body.velocity = V3(0, 0, 0);
    g->hero.body.grounded = true;
    game_notice(g, "Teleported to clear ground.");
    return true;
}
static bool spawn_position(Game *g, Vec3 *out) {
    int count = 0;
    for (int i = 0; i < g->creature_count; i++)
        count += g->creatures[i].alive && g->creatures[i].creative_spawn;
    for (int i = 0; i < g->object_count; i++)
        count += g->objects[i].active && g->objects[i].creative_spawn;
    g->creative.spawn_count = (uint16_t)count;
    if (count >= CREATIVE_SPAWN_LIMIT)
        return false;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 7; j++) {
            float angle = g->hero.yaw + (j ? ((j + 1) / 2) * (j % 2 ? 1 : -1) * .35f : 0);
            Vec3 near = vadd(g->hero.body.pos,
                             V3(sinf(angle) * (4 + i * 1.5f), 0, cosf(angle) * (4 + i * 1.5f)));
            Vec3 p;
            if (!creative_safe_position(g, near, 1.05f, &p) || xzdist(p, g->hero.body.pos) < 2.5f)
                continue;
            bool clear = true;
            for (int k = 0; k < g->creature_count; k++)
                if (g->creatures[k].alive && xzdist(g->creatures[k].body.pos, p) < 1.65f)
                    clear = false;
            for (int k = 0; k < g->object_count; k++)
                if (g->objects[k].active && xzdist(g->objects[k].body.pos, p) < 1.65f)
                    clear = false;
            if (clear) {
                *out = p;
                return true;
            }
        }
    return false;
}
bool creative_place_creature(Game *g, Species species, bool hostile) {
    if (g->mode != SANDBOX)
        return false;
    Vec3 p;
    if (!spawn_position(g, &p)) {
        game_notice(g, "Sandbox limit or occupied ground.");
        return false;
    }
    Creature *c = game_spawn(g, species, p, hostile, false, -1);
    if (!c)
        return false;
    c->creative_spawn = 1;
    ++g->creative.spawn_count;
    return true;
}
bool creative_place_object(Game *g, ObjectKind kind) {
    if (g->mode != SANDBOX)
        return false;
    Vec3 p;
    if (!spawn_position(g, &p)) {
        game_notice(g, "Sandbox limit or occupied ground.");
        return false;
    }
    int i = 0;
    for (; i < g->object_count; i++)
        if (!g->objects[i].active)
            break;
    if (i >= MAX_OBJECTS)
        return false;
    if (i == g->object_count)
        ++g->object_count;
    WorldObject *o = &g->objects[i];
    *o = (WorldObject){.body = {.pos = p,
                                .mass = kind == OBJECT_STONE ? 4 : 1,
                                .friction = 3,
                                .radius = .4f,
                                .gravity_scale = 1},
                       .kind = kind,
                       .active = true,
                       .movable = kind == OBJECT_STONE || kind == OBJECT_LOG,
                       .integrity = 20,
                       .creative_spawn = 1};
    const MatterShape *spec=matter_shape(kind);
    if(spec){matter_configure(o,kind,p);o->creative_spawn=1;}
    g->source_object_ids[i]=source_entity_create(g);
    g->object_rotation[i]=(Quat){0,0,0,1};
    if (kind == OBJECT_EMBER || kind == OBJECT_WATER) {
        o->element = kind == OBJECT_WATER ? WATER : FIRE;
        o->element_time = 10000;
    }
    ++g->creative.spawn_count;
    return true;
}
void creative_clear_placements(Game *g) {
    if (g->mode != SANDBOX)
        return;
    for (int i = 0; i < g->creature_count; i++)
        if (g->creatures[i].creative_spawn)
            g->creatures[i].alive = false;
    for (int i = 0; i < g->object_count; i++)
        if (g->objects[i].creative_spawn)
            g->objects[i].active = false;
    g->creative.spawn_count = 0;
    game_notice(g, "Creative placements cleared.");
}
static void reset_body(Body *b) {
    if (b->mass_time > 0)
        b->mass = b->base_mass;
    if (b->friction_time > 0)
        b->friction = b->base_friction;
    b->gravity_time = b->mass_time = b->friction_time = 0;
    b->gravity_scale = 1;
    b->velocity = V3(0, 0, 0);
}
void creative_reset_effects(Game *g) {
    if (g->mode != SANDBOX)
        return;
    memset(g->fields, 0, sizeof g->fields);memset(g->weave_runtime,0,sizeof g->weave_runtime);
    memset(g->shots, 0, sizeof g->shots);
    memset(g->doses, 0, sizeof g->doses);
    memset(g->particles, 0, sizeof g->particles);
    memset(g->elemental,0,sizeof g->elemental);memset(g->status_clocks,0,sizeof g->status_clocks);
    memset(g->air_cells, 0, sizeof g->air_cells);
    g->air_vortex_ready = -1;
    g->air_edit_time = 0;
    g->gravity = 1;
    g->hero.tidewalk_until = g->hero.windstep_until = g->hero.ward_until = g->hero.mirror_until = 0;
    reset_body(&g->hero.body);
    for (int i = 0; i < g->creature_count; i++) {
        Creature *c = &g->creatures[i];
        reset_body(&c->body);
        c->element = NONE;
        c->element_time = c->wetness = c->heat = c->rooting = c->signature = c->frost_state =
            c->status_time = 0;
    }
    for (int i = 0; i < g->object_count; i++) {
        WorldObject *o = &g->objects[i];
        reset_body(&o->body);
        o->element_time = 0;
        o->element = o->kind == OBJECT_WATER ? WATER : o->kind == OBJECT_EMBER ? FIRE : NONE;
    }
    creative_apply_climate(g);
    magic_atmosphere_refresh(g);
    game_notice(g, "Active spells and physical modifiers reset.");
}
bool creative_demolish(Game *g) {
    if (g->mode != SANDBOX)
        return false;
    int best = -1;
    float distance = 18;
    for (int i = 0; i < g->building_count; i++) {
        Building *b = &g->buildings[i];
        float d = xzdist(g->hero.body.pos, b->pos);
        if (b->built && b->hp > 0 && d < distance) {
            distance = d;
            best = i;
        }
    }
    if (best < 0) {
        game_notice(g, "No occupied building within 18 paces.");
        return false;
    }
    Building *b = &g->buildings[best];
    b->hp = 0;
    game_burst(g, b->pos, RGB(.8f, .69f, .48f), 55);
    game_history(g, "A building collapsed in the creative laboratory.");
    return true;
}
