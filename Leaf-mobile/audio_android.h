#ifndef LEAF_ANDROID_AUDIO_H
#define LEAF_ANDROID_AUDIO_H
#include "../Leaf/audio.h"
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
typedef struct {
    SLObjectItf engine_object, mix_object, player_object;
    SLEngineItf engine;
    SLPlayItf player;
    SLAndroidSimpleBufferQueueItf queue;
    LeafAudio synth;
    int16_t samples[2][2048];
    float scratch[2048];
    int index;
} MobileAudio;
bool mobile_audio_start(MobileAudio *a);
void mobile_audio_pause(MobileAudio *a, bool pause);
void mobile_audio_stop(MobileAudio *a);
#endif
