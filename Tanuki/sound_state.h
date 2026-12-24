#ifndef TANUKI_SOUND_STATE_H
#define TANUKI_SOUND_STATE_H
#include "../Leaf/audio.h"
#define SOUND_EVENT_LIMIT 32
typedef struct {
    LeafCue kind;
    Vec3 position;
    float gain, born;
    uint32_t sequence;
    bool spatial;
} SoundEvent;
typedef struct {
    SoundEvent events[SOUND_EVENT_LIMIT];
    uint32_t sequence;
} SoundState;
#endif
