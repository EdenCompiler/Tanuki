#ifndef TANUKI_SOUNDSCAPE_H
#define TANUKI_SOUNDSCAPE_H
#include "world.h"
#include "settings.h"
typedef enum { SOUND_TITLE, SOUND_INTRO, SOUND_PLAY, SOUND_DRAW, SOUND_TALK,
               SOUND_JOURNAL, SOUND_SHOP, SOUND_MENU } SoundScreen;
typedef struct {
    SoundScreen screen;
    int selection;
    float reveal, intro, camera_yaw;
    bool casting, instant_dialogue;
} SoundView;
typedef struct {
    SoundView view;
    Vec3 pos;
    float time, hp, stride, vy, drum;
    uint32_t sound_sequence, visited, seed;
    int defeats, colours;
    unsigned strikes;
    bool grounded, rolling;
} SoundObservation;
typedef struct {LeafCue kind;float gain,pan;} SoundCue;
typedef struct {SoundCue cues[8];int count;} SoundCues;
typedef struct {LeafMusicMode music;LeafMusicRegion region;LeafAmbience ambience;float music_gain,ambient_gain;} SoundDirection;
void sound_emit(Game *g,LeafCue cue,Vec3 position,float strength,bool spatial);
LeafCue sound_element(Element e);
void sound_spatial(Vec3 listener,float yaw,Vec3 source,float *gain,float *pan);
SoundDirection sound_direction(const Game *g,SoundView view);
SoundObservation sound_observe(const Game *g,SoundView view);
SoundCues sound_cues(const SoundObservation *before,const Game *g,SoundView view);
SoundCues sound_mix(LeafAudio *audio,const Game *g,SoundView view,const SoundObservation *before,const Settings *settings);
#endif
