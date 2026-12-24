#ifndef TANUKI_STORY_STATE_H
#define TANUKI_STORY_STATE_H
#include <stdbool.h>
#include <stdint.h>

enum { PILGRIMAGE_PROP_COUNT = 3, PILGRIMAGE_WAVE_CAPACITY = 8 };
enum { PILGRIMAGE_SOURCE = 1, PILGRIMAGE_WITNESS_DEMO = 2 };

/* Fixed-size, pointer-free state so the active pilgrimage survives a PC save. */
typedef struct {
    uint32_t enemies[PILGRIMAGE_WAVE_CAPACITY];
    float checkpoint_x, checkpoint_z;
    float last_safe_x, last_safe_z;
    uint8_t props[PILGRIMAGE_PROP_COUNT]; /* 1-based object slots */
    uint8_t stage, wave, page, count, ending;
    uint16_t speaker;                      /* 1-based creature slot */
    bool enabled, started, accomplished, finished, serpent, accord, witness, pending_choice;
    /* Original tail padding: no save-layout shift. The source world commits
       the next objective before showing the completed objective's dialogue. */
    uint8_t dialogue_tag, source_mode;
} Pilgrimage;
#endif
