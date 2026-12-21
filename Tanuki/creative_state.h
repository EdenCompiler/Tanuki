#ifndef TANUKI_CREATIVE_STATE_H
#define TANUKI_CREATIVE_STATE_H
#include <stdbool.h>
#include <stdint.h>

/* The selected creative laboratory settings are part of a native save. */
typedef struct {
    bool initialized, infinite_ink, invulnerable, ai_paused, colour;
    uint8_t climate;
    uint16_t spawn_count;
} CreativeState;

#endif
