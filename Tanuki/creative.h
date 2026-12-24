#ifndef TANUKI_CREATIVE_H
#define TANUKI_CREATIVE_H
#include "world.h"
#include "climate.h"

enum {
    CREATIVE_REGIONAL,
    CREATIVE_CLEAR,
    CREATIVE_STORM,
    CREATIVE_DRY,
    CREATIVE_COLD,
    CREATIVE_CLIMATES,
    CREATIVE_SPAWN_LIMIT = 40
};
void creative_init(Game *g);
void creative_tick(Game *g);
void creative_set_ink(Game *g, bool infinite);
void creative_apply_climate(Game *g);
void creative_cycle_climate(Game *g, int dir);
Weather creative_weather(const Game *g, Weather fallback);
const char *creative_climate_name(const Game *g);
bool creative_safe_position(const Game *g, Vec3 near, float radius, Vec3 *out);
bool creative_teleport(Game *g, Vec3 near);
bool creative_place_creature(Game *g, Species species, bool hostile);
bool creative_place_object(Game *g, ObjectKind kind);
void creative_clear_placements(Game *g);
void creative_reset_effects(Game *g);
bool creative_demolish(Game *g);
#endif
