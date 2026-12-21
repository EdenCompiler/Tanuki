#include "audio_android.h"
#include <string.h>
static void fill(MobileAudio *a, int index) {
    leaf_audio_render(&a->synth, a->scratch, 1024, 44100);
    for (int i = 0; i < 2048; i++)
        a->samples[index][i] = (int16_t)(clampf(a->scratch[i], -1, 1) * 32767);
}
static void callback(SLAndroidSimpleBufferQueueItf q, void *ctx) {
    MobileAudio *a = ctx;
    fill(a, a->index);
    (*q)->Enqueue(q, a->samples[a->index], sizeof a->samples[0]);
    a->index = 1 - a->index;
}
void mobile_audio_stop(MobileAudio *a) {
    if (a->player_object) {
        (*a->player_object)->Destroy(a->player_object);
        a->player_object = NULL;
    }
    if (a->mix_object) {
        (*a->mix_object)->Destroy(a->mix_object);
        a->mix_object = NULL;
    }
    if (a->engine_object) {
        (*a->engine_object)->Destroy(a->engine_object);
        a->engine_object = NULL;
    }
    a->player = NULL;
    a->queue = NULL;
}
void mobile_audio_pause(MobileAudio *a, bool pause) {
    if (a->player)
        (*a->player)->SetPlayState(a->player, pause ? SL_PLAYSTATE_PAUSED : SL_PLAYSTATE_PLAYING);
}
bool mobile_audio_start(MobileAudio *a) {
    memset(a, 0, sizeof *a);
    leaf_score_valley(&a->synth.score, 0, false);
    SLresult result = slCreateEngine(&a->engine_object, 0, NULL, 0, NULL, NULL);
    if (result != SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->engine_object)->Realize(a->engine_object, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->engine_object)->GetInterface(a->engine_object, SL_IID_ENGINE, &a->engine) !=
        SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->engine)->CreateOutputMix(a->engine, &a->mix_object, 0, NULL, NULL) !=
        SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->mix_object)->Realize(a->mix_object, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS)
        goto fail;
    SLDataLocator_AndroidSimpleBufferQueue loc = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2};
    SLDataFormat_PCM format = {
        SL_DATAFORMAT_PCM,           2,
        SL_SAMPLINGRATE_44_1,        SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_PCMSAMPLEFORMAT_FIXED_16, SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT,
        SL_BYTEORDER_LITTLEENDIAN};
    SLDataSource source = {&loc, &format};
    SLDataLocator_OutputMix out = {SL_DATALOCATOR_OUTPUTMIX, a->mix_object};
    SLDataSink sink = {&out, NULL};
    const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
    const SLboolean needed[] = {SL_BOOLEAN_TRUE};
    if ((*a->engine)
            ->CreateAudioPlayer(a->engine, &a->player_object, &source, &sink, 1, ids, needed) !=
        SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->player_object)->Realize(a->player_object, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->player_object)->GetInterface(a->player_object, SL_IID_PLAY, &a->player) !=
        SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->player_object)
            ->GetInterface(a->player_object, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &a->queue) !=
        SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->queue)->RegisterCallback(a->queue, callback, a) != SL_RESULT_SUCCESS)
        goto fail;
    fill(a, 0);
    fill(a, 1);
    if ((*a->queue)->Enqueue(a->queue, a->samples[0], sizeof a->samples[0]) != SL_RESULT_SUCCESS)
        goto fail;
    if ((*a->queue)->Enqueue(a->queue, a->samples[1], sizeof a->samples[1]) != SL_RESULT_SUCCESS)
        goto fail;
    mobile_audio_pause(a, false);
    return true;
fail:
    mobile_audio_stop(a);
    return false;
}
