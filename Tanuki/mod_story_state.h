#ifndef TANUKI_MOD_STORY_STATE_H
#define TANUKI_MOD_STORY_STATE_H
#include "mod_world_state.h"
/* Saved state contains no registry pointer or transient array indices. */
typedef struct {
    char story[48],page[40],actor[48];
    uint32_t consumed_serial,actor_identity;
    Vec3 origin;
    ModWorldAction pending[MOD_WORLD_BATCH_LIMIT];
    uint8_t npending,steps;
    bool active,conversation;
} ModStoryState;
#endif
