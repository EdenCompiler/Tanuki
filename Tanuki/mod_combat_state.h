#ifndef TANUKI_MOD_COMBAT_STATE_H
#define TANUKI_MOD_COMBAT_STATE_H
#include "../Leaf/math.h"
#define MOD_COMBAT_ACTORS 48
#define MOD_COMBAT_REGS 8
typedef enum { MC_EMERGE=1,MC_CHASE,MC_WINDUP,MC_STRIKE,MC_RECOVER,MC_STUN } ModCombatPhase;
typedef struct {
    uint32_t actor, seed, attack, last, count;
    uint8_t phase;
    bool did_hit;
    float at, ready, stun;
    Vec3 aim, warning, from;
    float reg[MOD_COMBAT_REGS];
} ModCombatActorState;
typedef struct {ModCombatActorState actors[MOD_COMBAT_ACTORS];uint32_t shot_ids[24];} ModCombatState;
bool mod_combat_state_valid(const ModCombatState *state);
#endif
