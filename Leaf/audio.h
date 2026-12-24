#ifndef LEAF_AUDIO_H
#define LEAF_AUDIO_H
#include "math.h"
#define LEAF_SCORE_NOTES 256
#define LEAF_AUDIO_VOICES 14
#define LEAF_AUDIO_DELAY 16384
typedef enum {
    LEAF_FLUTE,
    LEAF_STRINGS,
    LEAF_HARP,
    LEAF_BELL,
    LEAF_DRUM,
    LEAF_OBOE,
    LEAF_MARIMBA,
    LEAF_BASS,
    LEAF_PIANO,
    LEAF_INSTRUMENT_COUNT
} LeafInstrument;
typedef enum { LEAF_NORMAL, LEAF_LEGATO, LEAF_TENUTO, LEAF_STACCATO } LeafArticulation;
typedef struct {
    float beat, duration, pitch, velocity, pan;
    LeafInstrument instrument;
    LeafArticulation articulation;
    float frequency, left, right;
} LeafNote;
typedef struct {
    float bpm;
    LeafNote notes[LEAF_SCORE_NOTES];
    int count;
    float length;
    bool one_shot;
} LeafScore;
typedef enum {
    LEAF_MUSIC_WORLD,
    LEAF_MUSIC_TITLE,
    LEAF_MUSIC_BATTLE,
    LEAF_MUSIC_ARENA,
    LEAF_MUSIC_RUINS,
    LEAF_MUSIC_INTRO
} LeafMusicMode;
typedef enum {
    LEAF_REGION_MEADOW,
    LEAF_REGION_ORCHARD,
    LEAF_REGION_STEPPE,
    LEAF_REGION_TUNDRA,
    LEAF_REGION_FEN,
    LEAF_REGION_PEAKS,
    LEAF_REGION_WOOD,
    LEAF_REGION_DUNES,
    LEAF_REGION_BARRENS,
    LEAF_REGION_WATER,
    LEAF_REGION_MARSH,
    LEAF_REGION_WILDS
} LeafMusicRegion;
typedef enum {
    LEAF_AMBIENCE_AUTO,
    LEAF_AMBIENCE_QUIET,
    LEAF_AMBIENCE_FOREST,
    LEAF_AMBIENCE_WATER,
    LEAF_AMBIENCE_SNOW,
    LEAF_AMBIENCE_SAND,
    LEAF_AMBIENCE_BARREN,
    LEAF_AMBIENCE_WIND,
    LEAF_AMBIENCE_RAIN
} LeafAmbience;
typedef enum {
    LEAF_CUE_CAST,
    LEAF_CUE_WATER,
    LEAF_CUE_ICE,
    LEAF_CUE_SHATTER,
    LEAF_CUE_FIRE,
    LEAF_CUE_LIGHTNING,
    LEAF_CUE_WIND,
    LEAF_CUE_HEAL,
    LEAF_CUE_WARD,
    LEAF_CUE_STRIKE,
    LEAF_CUE_IMPACT,
    LEAF_CUE_STEP_GRASS,
    LEAF_CUE_STEP_STONE,
    LEAF_CUE_STEP_SAND,
    LEAF_CUE_STEP_SNOW,
    LEAF_CUE_STEP_WATER,
    LEAF_CUE_JUMP,
    LEAF_CUE_LAND,
    LEAF_CUE_DODGE,
    LEAF_CUE_HURT,
    LEAF_CUE_REWARD,
    LEAF_CUE_UI,
    LEAF_CUE_SPEECH,
    LEAF_CUE_BLOT,
    LEAF_CUE_SEAL,
    LEAF_CUE_DRUM,
    LEAF_CUE_COUNT
} LeafCue;
typedef struct {
    LeafCue kind;
    uint32_t age, random;
    float left, right, filter;
    bool live;
} LeafAudioVoice;
typedef struct {
    LeafScore score;
    double sample;
    float delay_l[LEAF_AUDIO_DELAY], delay_r[LEAF_AUDIO_DELAY];
    int delay_at;
    LeafScore fading_score;
    double fading_sample, ambience_sample;
    LeafAudioVoice voices[LEAF_AUDIO_VOICES];
    float crossfade, ambient_fade, master, music, ambience, effects;
    float music_gain, ambience_gain, ambience_lp[3], compressor_level;
    LeafAmbience style, fading_style;
    int theme;
    uint32_t random;
    bool scene_set;
} LeafAudio;
void leaf_score_init(LeafScore *s, float bpm, float length);
bool leaf_score_note(LeafScore *s, LeafInstrument instrument, float beat, float duration,
                     float midi, float velocity, float pan);
bool leaf_score_phrase_note(LeafScore *s, LeafInstrument instrument, LeafArticulation articulation,
                            float beat, float duration, float midi, float velocity, float pan);
void leaf_audio_render(LeafAudio *a, float *stereo, int frames, int rate);
void leaf_score_valley(LeafScore *s, int biome, bool combat);
const char *leaf_audio_theme_name(int biome, LeafMusicMode mode);
/* Choose the biome/theme and bus gains (0..1). Repeated calls leave playback
   time intact; actual scene changes crossfade. Zero-initialize LeafAudio. */
void leaf_audio_scene(LeafAudio *a, int biome, LeafMusicMode mode, LeafAmbience style, float master,
                      float music, float ambience, float effects);
void leaf_audio_cue(LeafAudio *a, LeafCue kind, float gain, float pan);
void leaf_audio_seek(LeafAudio *a, float seconds, int rate);
/* Typed C score DSL: reusable compositions with timed notes and articulation. */
#define LEAF_SCORE(NAME) void NAME(LeafScore *score)
#define NOTE(I, B, D, P, V, PAN) leaf_score_note(score, (I), (B), (D), (P), (V), (PAN))
#define PHRASE_NOTE(I, A, B, D, P, V, PAN)                                                         \
    leaf_score_phrase_note(score, (I), (A), (B), (D), (P), (V), (PAN))
#endif
