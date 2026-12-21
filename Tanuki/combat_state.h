#ifndef TANUKI_COMBAT_STATE_H
#define TANUKI_COMBAT_STATE_H
#include "../Leaf/math.h"
#define COMBAT_IMPACT_LIMIT 16
typedef struct {
    Vec3 position;
    float born, size, yaw, damage;
    uint8_t kind; /* 1 claw, 2 finisher, 3 intercepted projectile, 4 other damage */
} CombatImpact;
typedef struct {
    float slash_started,slash_yaw,roll_started,buffered_until;
    float hurt_until,invulnerable_until,hitstop,shake,stride;
    Vec3 roll_direction;
    CombatImpact impacts[COMBAT_IMPACT_LIMIT];
    uint8_t slash_index,next_impact;
    bool slashing,contact_done,rolling,buffered,in_claw_contact;
    unsigned strikes,connections,swats;
} CombatRuntime;
#endif
