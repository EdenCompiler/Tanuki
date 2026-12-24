#ifndef TANUKI_MOD_WORLD_STATE_H
#define TANUKI_MOD_WORLD_STATE_H
#include <stdbool.h>
#include <stdint.h>
#include "../Leaf/math.h"
enum { MOD_WORLD_FLAGS=64, MOD_WORLD_STORIES=32,MOD_WORLD_BATCH_LIMIT=24 };
typedef struct {char op[24],target[64],arg[160];float value;Vec3 position;bool has_position;} ModWorldAction;
typedef struct {char name[98];float value;} ModWorldFlag;
typedef struct {char name[98];uint32_t serial;} ModWorldStory;
typedef struct {
    ModWorldFlag flags[MOD_WORLD_FLAGS];
    ModWorldStory stories[MOD_WORLD_STORIES];
    uint32_t serial;
    uint8_t flag_count,story_count,story_cursor;
} ModWorldState;
#endif
