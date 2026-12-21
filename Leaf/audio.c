#include "audio.h"
#include <string.h>

void leaf_score_init(LeafScore *s, float bpm, float length) {
    memset(s, 0, sizeof *s);
    s->bpm = clampf(bpm, 30, 240);
    s->length = clampf(length, 1, 1024);
}
bool leaf_score_phrase_note(LeafScore *s, LeafInstrument i, LeafArticulation art, float beat,
                            float dur, float pitch, float vel, float pan) {
    if (!s || s->count < 0 || s->count >= LEAF_SCORE_NOTES ||
        (unsigned)i >= LEAF_INSTRUMENT_COUNT || (unsigned)art > LEAF_STACCATO || !isfinite(beat) ||
        !isfinite(dur) || !isfinite(pitch) || beat < 0 || dur <= 0 || pitch < 20 || pitch > 108 ||
        beat >= s->length)
        return false;
    pan = clampf(pan, -1, 1);
    vel = clampf(vel, 0, 1);
    s->notes[s->count++] = (LeafNote){beat,
                                      fminf(dur, s->length),
                                      pitch,
                                      vel,
                                      pan,
                                      i,
                                      art,
                                      440 * exp2f((pitch - 69) / 12),
                                      vel * sqrtf(.5f * (1 - pan)),
                                      vel * sqrtf(.5f * (1 + pan))};
    return true;
}
bool leaf_score_note(LeafScore *s, LeafInstrument i, float beat, float dur, float pitch, float vel,
                     float pan) {
    return leaf_score_phrase_note(s, i, LEAF_NORMAL, beat, dur, pitch, vel, pan);
}

/* R9 soundtrack melodies, modes, roots, tempi and arrangement copied as
   immutable typed data from soundtrack.lisp. -99 is a melodic rest. */
typedef enum { MAJOR, MINOR, DORIAN, YO, PENTATONIC } Mode;
typedef enum { NO_DRUM, SOFT, HAND, LOW } Rhythm;
typedef struct {
    const char *title;
    uint8_t bpm, root;
    Mode mode;
    int8_t chords[4], motif[8];
    LeafInstrument lead, counter;
    Rhythm rhythm;
} Theme;
#define REST -99
enum {
    TITLE_THEME,
    HOLLOW_THEME,
    MARSH_THEME,
    DUNES_THEME,
    PEAKS_THEME,
    WOOD_THEME,
    BARRENS_THEME,
    ORCHARD_THEME,
    STEPPE_THEME,
    TUNDRA_THEME,
    FEN_THEME,
    WILDS_THEME,
    RUINS_THEME,
    BATTLE_THEME,
    ARENA_THEME,
    INTRO_THEME
};
static const Theme themes[] = {
    {"The Quoted Moon",
     78,
     62,
     PENTATONIC,
     {0, 3, 4, 0},
     {0, REST, 2, 3, 4, REST, 3, 2},
     LEAF_BELL,
     LEAF_STRINGS,
     SOFT},
    {"Mothlight Meadow",
     84,
     60,
     MAJOR,
     {0, 3, 4, 0},
     {0, 2, REST, 4, 3, 2, REST, 1},
     LEAF_FLUTE,
     LEAF_HARP,
     SOFT},
    {"Reeds Between Words",
     68,
     57,
     DORIAN,
     {0, 3, 1, 0},
     {0, REST, 1, 3, REST, 2, 1, REST},
     LEAF_OBOE,
     LEAF_STRINGS,
     SOFT},
    {"Footprints in Amber",
     94,
     62,
     MINOR,
     {0, 5, 3, 4},
     {0, 0, 2, REST, 4, 3, 2, REST},
     LEAF_HARP,
     LEAF_OBOE,
     HAND},
    {"Bells Above the Clouds",
     65,
     65,
     PENTATONIC,
     {0, 2, 3, 0},
     {4, REST, 3, REST, 2, 1, REST, 0},
     LEAF_BELL,
     LEAF_STRINGS,
     NO_DRUM},
    {"The Speaking Trees",
     76,
     59,
     DORIAN,
     {0, 2, 3, 0},
     {0, 2, 4, REST, 5, REST, 3, 2},
     LEAF_MARIMBA,
     LEAF_FLUTE,
     SOFT},
    {"Unwritten Stars",
     72,
     53,
     MINOR,
     {0, 5, 2, 4},
     {0, REST, 2, REST, 3, 1, REST, -1},
     LEAF_BELL,
     LEAF_STRINGS,
     LOW},
    {"Petals of Home",
     90,
     64,
     PENTATONIC,
     {0, 2, 3, 0},
     {0, 1, 3, 4, REST, 3, 2, 1},
     LEAF_HARP,
     LEAF_FLUTE,
     SOFT},
    {"Caravan of the Dawn",
     102,
     57,
     DORIAN,
     {0, 3, 4, 0},
     {0, REST, 4, 3, 2, 3, 1, 0},
     LEAF_OBOE,
     LEAF_HARP,
     HAND},
    {"Hearth Beneath Snow",
     62,
     60,
     MAJOR,
     {0, 5, 3, 4},
     {4, REST, 2, REST, 1, 0, REST, 2},
     LEAF_BELL,
     LEAF_STRINGS,
     NO_DRUM},
    {"Water Remembers",
     82,
     55,
     YO,
     {0, 2, 3, 0},
     {0, 2, REST, 3, 4, 2, REST, 1},
     LEAF_FLUTE,
     LEAF_MARIMBA,
     SOFT},
    {"Between the Margins",
     72,
     57,
     PENTATONIC,
     {0, 3, 2, 0},
     {0, REST, 2, REST, 3, 2, 1, REST},
     LEAF_OBOE,
     LEAF_STRINGS,
     NO_DRUM},
    {"Names Beneath the Stone",
     62,
     50,
     DORIAN,
     {0, 3, 1, 0},
     {0, REST, 4, REST, 3, REST, 1, 2},
     LEAF_BELL,
     LEAF_STRINGS,
     NO_DRUM},
    {"The Ink Gives Chase",
     120,
     50,
     MINOR,
     {0, 5, 3, 4},
     {0, 2, 0, 4, 3, 2, 4, 5},
     LEAF_HARP,
     LEAF_OBOE,
     LOW},
    {"Ring of the Moon",
     132,
     55,
     DORIAN,
     {0, 3, 4, 5},
     {0, 2, 3, 4, 0, 3, 4, 5},
     LEAF_MARIMBA,
     LEAF_STRINGS,
     HAND},
    {"The Night the Lantern Vanished",
     66,
     57,
     MINOR,
     {0, 5, 3, 4},
     {0, REST, 2, 3, REST, 1, 0, REST},
     LEAF_BELL,
     LEAF_STRINGS,
     NO_DRUM},
};
#undef REST

static int choose_theme(int biome, LeafMusicMode mode) {
    static const uint8_t region[] = {HOLLOW_THEME,  ORCHARD_THEME, STEPPE_THEME, TUNDRA_THEME,
                                     FEN_THEME,     PEAKS_THEME,   WOOD_THEME,   DUNES_THEME,
                                     BARRENS_THEME, MARSH_THEME,   MARSH_THEME,  WILDS_THEME};
    switch (mode) {
    case LEAF_MUSIC_TITLE:
        return TITLE_THEME;
    case LEAF_MUSIC_BATTLE:
        return BATTLE_THEME;
    case LEAF_MUSIC_ARENA:
        return ARENA_THEME;
    case LEAF_MUSIC_RUINS:
        return RUINS_THEME;
    case LEAF_MUSIC_INTRO:
        return INTRO_THEME;
    default:
        return (unsigned)biome < sizeof region ? region[biome] : WILDS_THEME;
    }
}
const char *leaf_audio_theme_name(int biome, LeafMusicMode mode) {
    return themes[choose_theme(biome, mode)].title;
}
static int scale_note(int root, Mode mode, int degree) {
    static const int modes[5][7] = {{0, 2, 4, 5, 7, 9, 11},
                                    {0, 2, 3, 5, 7, 8, 10},
                                    {0, 2, 3, 5, 7, 9, 10},
                                    {0, 2, 5, 7, 9},
                                    {0, 2, 4, 7, 9}};
    int len = mode >= YO ? 5 : 7;
    int oct = (degree - (degree < 0 ? len - 1 : 0)) / len;
    return root + 12 * oct + modes[mode][degree - oct * len];
}
static float humanize(float at, float ms, int bpm, uint32_t *seed) {
    return fmaxf(0, at + (leaf_rng(seed) * 2 - 1) * ms * .001f * bpm / 60);
}
static void compose_theme(LeafScore *score, int id) {
    const Theme *t = &themes[id];
    uint32_t seed = 731 + t->root;
    leaf_score_init(score, t->bpm, 32);
    for (int bar = 0; bar < 8; ++bar) {
        int degree = t->chords[bar % 4], chord[3];
        float beat = bar * 4, lift = bar % 4 == 2 ? .08f : 0;
        for (int j = 0; j < 3; j++) {
            chord[j] = scale_note(t->root, t->mode, degree + j * 2);
            PHRASE_NOTE(LEAF_STRINGS, LEAF_LEGATO, humanize(beat + .025f * j, 8, t->bpm, &seed),
                        3.94f, chord[j], (.48f + lift) * .355f, -.10f + .24f * (j - 1));
        }
        for (int j = 0; j < 4; j++)
            if (t->rhythm != NO_DRUM || j % 2 == 0)
                NOTE(t->counter, humanize(beat + j + .52f, 7, t->bpm, &seed), .68f,
                     chord[(j + bar) % 3], (.40f + lift) * .63f, -.37f);
        for (int j = 0; j < 2; j++)
            PHRASE_NOTE(LEAF_BASS, LEAF_TENUTO, humanize(beat + 2 * j, 4, t->bpm, &seed), 1.8f,
                        scale_note(t->root - 12, t->mode, degree), .42f, .02f);
        for (int j = 0; j < 8; j++)
            if (t->motif[j] != -99 && !(bar % 4 == 3 && j == 7))
                PHRASE_NOTE(t->lead, t->lead == LEAF_FLUTE ? LEAF_LEGATO : LEAF_NORMAL,
                            humanize(beat + .5f * j, 5, t->bpm, &seed),
                            j < 7 && t->motif[j + 1] == -99 ? .91f : .46f,
                            scale_note(t->root + 12, t->mode,
                                       degree + t->motif[j] + (bar % 4 == 2 && j >= 6)),
                            (.55f + lift + (j % 4 == 0 ? .09f : 0)) * .71f, .13f);
        for (int j = 0; j < (t->rhythm == NO_DRUM ? 0 : t->rhythm == SOFT ? 2 : 3); j++)
            NOTE(LEAF_DRUM, beat + (j == 2 ? 3.5f : j * 2), .34f, t->rhythm == SOFT ? 50 : 43,
                 t->rhythm == SOFT ? .12f : .26f, .26f);
    }
}
void leaf_score_valley(LeafScore *s, int biome, bool combat) {
    compose_theme(s, choose_theme(biome, combat ? LEAF_MUSIC_BATTLE : LEAF_MUSIC_WORLD));
}

static float noise_step(uint32_t *state) {
    *state = *state * 1664525u + 1013904223u;
    return (((*state >> 8) & 65535) * (2.f / 65535)) - 1;
}
static float osc(float phase, float hz, float sample_rate, float partial) {
    return hz * partial < sample_rate * .485f ? sinf(phase * partial) : 0;
}
static float instrument(LeafInstrument i, LeafArticulation articulation, float t, float dur,
                        float hz, float slide, float sample_rate) {
    if (t < 0 || t >= dur)
        return 0;
    float attack = .009f, release = .072f, decay = 0;
    switch (i) {
    case LEAF_FLUTE:
    case LEAF_OBOE:
        attack = .036f;
        release = .14f;
        break;
    case LEAF_STRINGS:
        attack = .18f;
        release = .25f;
        break;
    case LEAF_HARP:
        decay = 3.5f;
        break;
    case LEAF_BELL:
        decay = 2.f;
        break;
    case LEAF_DRUM:
        attack = .003f;
        decay = 11;
        break;
    case LEAF_MARIMBA:
        decay = 4.2f;
        break;
    case LEAF_BASS:
        decay = 1.5f;
        attack = .02f;
        break;
    case LEAF_PIANO:
        decay = 2.7f;
        break;
    default:
        return 0;
    }
    if (articulation == LEAF_LEGATO)
        attack *= .54f;
    if (articulation == LEAF_STACCATO)
        release *= .54f;
    float envelope = clampf(t / attack, 0, 1) * clampf((dur - t) / release, 0, 1);
    if (decay > 0)
        envelope *= expf(-t * decay);
    float p = LEAF_TAU * hz * t * (1 + .5f * slide * t / dur);
    if (i == LEAF_FLUTE || i == LEAF_OBOE)
        p += .085f * sinf(27 * t);
    float v = sinf(p);
    switch (i) {
    case LEAF_FLUTE:
        v = .78f * v + .15f * osc(p, hz, sample_rate, 2) + .049f * osc(p, hz, sample_rate, 3);
        break;
    case LEAF_OBOE:
        v = .66f * v + .22f * osc(p, hz, sample_rate, 3) + .07f * osc(p, hz, sample_rate, 5);
        break;
    case LEAF_STRINGS:
        v = .55f * v + .17f * sinf(2.003f * p + .16f * sinf(t * 5)) +
            .13f * osc(p, hz, sample_rate, 3) + .07f * osc(p, hz, sample_rate, 4) +
            .04f * osc(p, hz, sample_rate, 5);
        v *= .95f + .05f * sinf(t * 29);
        break;
    case LEAF_HARP:
        v = .61f * v + .24f * osc(p, hz, sample_rate, 2) + .11f * osc(p, hz, sample_rate, 3);
        break;
    case LEAF_BELL:
        v = .62f * v + .23f * osc(p, hz, sample_rate, 2.01f) +
            .13f * osc(p, hz, sample_rate, 4.02f);
        break;
    case LEAF_DRUM:
        v = .74f * sinf(p + hz * .005f * (1 - expf(-40 * t))) + .21f * sinf(1.52f * p);
        break;
    case LEAF_MARIMBA:
        v = .81f * v + .17f * osc(p, hz, sample_rate, 3.97f) * expf(-t * 8);
        break;
    case LEAF_BASS:
        v = .83f * v + .12f * osc(p, hz, sample_rate, 2) + .044f * osc(p, hz, sample_rate, 4);
        break;
    case LEAF_PIANO:
        v = .61f * v + .22f * osc(p, hz, sample_rate, 2) + .10f * osc(p, hz, sample_rate, 3.012f);
        break;
    default:
        break;
    }
    static const float loudness[LEAF_INSTRUMENT_COUNT] = {.52f, .43f, .48f, .46f, .65f,
                                                          .47f, .53f, .42f, .50f};
    return envelope * v * loudness[i];
}

static void compose_intro(LeafScore *score) {
    /* Seconds at 60 BPM. This is the handoff motif, interrupted by the
       arrival of the ink, from R9 intro-score.lisp. */
    static const struct {
        float at, dur;
        int pitch[3];
    } chord[] = {{0, 4.6f, {50, 57, 62}},  {4.2f, 4.8f, {55, 62, 66}}, {8.7f, 3.3f, {38, 45, 51}},
                 {11, 4.1f, {39, 46, 50}}, {15, 3.3f, {38, 45, 57}},   {18.4f, 5, {50, 57, 64}},
                 {23, 5.6f, {55, 62, 66}}, {28.1f, 4.9f, {50, 57, 66}}};
    static const float bells[][2] = {
        {.6f, 74},   {1.6f, 76},  {2.7f, 78},  {3.6f, 81},  {4.9f, 78},  {6, 76},  {7.1f, 74},
        {17, 69},    {19.2f, 74}, {20.4f, 76}, {21.7f, 78}, {23.8f, 81}, {25, 78}, {26.2f, 76},
        {28.4f, 74}, {29, 78},    {29.8f, 81}, {30.7f, 86}, {31.7f, 81}};
    static const float flutes[][2] = {
        {.85f, 74},  {2.65f, 78}, {4, 76},  {6.15f, 74}, {19.5f, 74}, {20.8f, 76}, {22, 78},
        {24.1f, 81}, {25.5f, 78}, {27, 76}, {28.8f, 74}, {30.1f, 78}, {31.4f, 74}};
    leaf_score_init(score, 60, 33);
    score->one_shot = true;
    for (size_t i = 0; i < sizeof chord / sizeof *chord; i++)
        for (int j = 0; j < 3; j++)
            PHRASE_NOTE(LEAF_STRINGS, LEAF_LEGATO, chord[i].at, chord[i].dur, chord[i].pitch[j],
                        .18f, (j - 1) * .22f);
    for (size_t i = 0; i < sizeof bells / sizeof *bells; i++)
        NOTE(LEAF_BELL, bells[i][0], 1.1f, bells[i][1], .25f, .18f);
    for (size_t i = 0; i < sizeof flutes / sizeof *flutes; i++)
        NOTE(LEAF_FLUTE, flutes[i][0], 1.16f, flutes[i][1], .18f, -.17f);
    NOTE(LEAF_DRUM, 12.3f, .75f, 29, .42f, 0);
    NOTE(LEAF_BELL, 13, 1.65f, 45, .24f, -.15f);
    NOTE(LEAF_BELL, 18.5f, .8f, 86, .20f, .17f);
}

static LeafAmbience choose_ambience(int biome, LeafMusicMode mode) {
    if (mode == LEAF_MUSIC_TITLE || mode == LEAF_MUSIC_INTRO || mode == LEAF_MUSIC_ARENA)
        return LEAF_AMBIENCE_QUIET;
    switch (biome) {
    case LEAF_REGION_MEADOW:
    case LEAF_REGION_WOOD:
    case LEAF_REGION_ORCHARD:
        return LEAF_AMBIENCE_FOREST;
    case LEAF_REGION_FEN:
    case LEAF_REGION_WATER:
    case LEAF_REGION_MARSH:
        return LEAF_AMBIENCE_WATER;
    case LEAF_REGION_PEAKS:
    case LEAF_REGION_TUNDRA:
        return LEAF_AMBIENCE_SNOW;
    case LEAF_REGION_STEPPE:
    case LEAF_REGION_DUNES:
        return LEAF_AMBIENCE_SAND;
    case LEAF_REGION_BARRENS:
        return LEAF_AMBIENCE_BARREN;
    default:
        return LEAF_AMBIENCE_WIND;
    }
}
void leaf_audio_scene(LeafAudio *a, int biome, LeafMusicMode mode, LeafAmbience style, float master,
                      float music, float ambience, float effects) {
    if (!a)
        return;
    int theme = choose_theme(biome, mode);
    style = style == LEAF_AMBIENCE_AUTO ? choose_ambience(biome, mode) : style;
    if ((unsigned)style > LEAF_AMBIENCE_RAIN)
        style = LEAF_AMBIENCE_QUIET;
    if (!a->scene_set || theme != a->theme) {
        /* Keep just two decks. When interrupted mid-fade, retain the louder
           deck instead of fading a barely started track back in. */
        if (a->scene_set && (a->crossfade >= .5f || a->fading_score.count == 0)) {
            a->fading_score = a->score;
            a->fading_sample = a->sample;
        }
        if (mode == LEAF_MUSIC_INTRO)
            compose_intro(&a->score);
        else
            compose_theme(&a->score, theme);
        a->sample = 0;
        a->crossfade = a->scene_set ? 0 : 1;
        a->theme = theme;
    }
    if (!a->scene_set || style != a->style) {
        a->fading_style = a->style;
        a->style = style;
        a->ambient_fade = a->scene_set ? 0 : 1;
    }
    a->master = clampf(master, 0, 1);
    a->music = clampf(music, 0, 1);
    a->ambience = clampf(ambience, 0, 1);
    a->effects = clampf(effects, 0, 1);
    if (!a->scene_set) {
        a->music_gain = a->music;
        a->ambience_gain = a->ambience;
        a->random = 1731;
    }
    a->scene_set = true;
}

void leaf_audio_seek(LeafAudio *a, float seconds, int rate) {
    if (!a || rate < 8000 || rate > 192000 || !isfinite(seconds))
        return;
    a->sample = fmaxf(0, seconds) * (double)rate;
    a->crossfade = 1;
    a->fading_score.count = 0;
    memset(a->delay_l, 0, sizeof a->delay_l);
    memset(a->delay_r, 0, sizeof a->delay_r);
}

typedef struct {
    float at, duration, pitch, level, sweep;
    LeafInstrument instrument;
} CueNote;
typedef struct {
    float duration, noise_at, noise_duration, noise_gain, noise_cutoff;
    bool swell;
    CueNote layer[5];
} CueRecipe;
#define T(A, D, P, L, S, I) {A, D, P, L, S, I}
static const CueRecipe cues[LEAF_CUE_COUNT] = {
    [LEAF_CUE_CAST] = {.85f,
                       0,
                       0,
                       0,
                       0,
                       false,
                       {T(0, .32f, 74, .24f, 0, LEAF_BELL), T(.10f, .46f, 81, .22f, 0, LEAF_BELL),
                        T(.23f, .55f, 86, .13f, 0, LEAF_FLUTE)}},
    [LEAF_CUE_WATER] = {.57f,
                        0,
                        .45f,
                        .38f,
                        .19f,
                        true,
                        {T(0, .24f, 59, .12f, -.48f, LEAF_MARIMBA),
                         T(.055f, .24f, 62, .12f, -.48f, LEAF_MARIMBA),
                         T(.11f, .24f, 65, .12f, -.48f, LEAF_MARIMBA),
                         T(.165f, .24f, 68, .12f, -.48f, LEAF_MARIMBA),
                         T(.22f, .24f, 71, .12f, -.48f, LEAF_MARIMBA)}},
    [LEAF_CUE_ICE] = {.57f,
                      0,
                      .18f,
                      .27f,
                      .28f,
                      false,
                      {T(0, .40f, 79, .15f, 0, LEAF_BELL), T(.055f, .40f, 84, .15f, 0, LEAF_BELL),
                       T(.11f, .40f, 89, .15f, 0, LEAF_BELL),
                       T(.165f, .40f, 94, .15f, 0, LEAF_BELL)}},
    [LEAF_CUE_SHATTER] = {.57f,
                          0,
                          .45f,
                          .58f,
                          .38f,
                          false,
                          {T(0, .3f, 66, .12f, -.22f, LEAF_BELL),
                           T(.035f, .3f, 71, .12f, -.22f, LEAF_BELL),
                           T(.07f, .3f, 76, .12f, -.22f, LEAF_BELL),
                           T(.105f, .3f, 81, .12f, -.22f, LEAF_BELL),
                           T(.14f, .3f, 86, .12f, -.22f, LEAF_BELL)}},
    [LEAF_CUE_FIRE] =
        {.57f, 0, .52f, .65f, .16f, true, {T(.05f, .40f, 41, .18f, -.20f, LEAF_OBOE)}},
    [LEAF_CUE_LIGHTNING] = {.85f,
                            0,
                            .23f,
                            .73f,
                            .53f,
                            false,
                            {T(0, .65f, 30, .48f, -.55f, LEAF_DRUM),
                             T(.025f, .34f, 74, .14f, -.35f, LEAF_BELL)}},
    [LEAF_CUE_WIND] =
        {.57f, 0, .50f, .45f, .06f, true, {T(.08f, .36f, 66, .14f, .50f, LEAF_FLUTE)}},
    [LEAF_CUE_HEAL] = {.9f,
                       0,
                       0,
                       0,
                       0,
                       false,
                       {T(0, .55f, 62, .18f, 0, LEAF_BELL), T(.085f, .55f, 66, .18f, 0, LEAF_BELL),
                        T(.17f, .55f, 69, .18f, 0, LEAF_BELL),
                        T(.255f, .55f, 74, .18f, 0, LEAF_BELL)}},
    [LEAF_CUE_WARD] =
        {.95f,
         0,
         0,
         0,
         0,
         false,
         {T(0, .85f, 50, .24f, 0, LEAF_STRINGS), T(.05f, .60f, 77, .19f, 0, LEAF_BELL),
          T(.18f, .65f, 81, .15f, 0, LEAF_BELL)}},
    [LEAF_CUE_STRIKE] =
        {.35f, 0, .25f, .40f, .21f, true, {T(.09f, .18f, 45, .25f, -.55f, LEAF_DRUM)}},
    [LEAF_CUE_IMPACT] =
        {.47f, 0, .22f, .43f, .23f, false, {T(0, .38f, 36, .53f, -.66f, LEAF_DRUM)}},
    [LEAF_CUE_STEP_GRASS] =
        {.22f, 0, .17f, .21f, .15f, false, {T(0, .09f, 39, .10f, -.45f, LEAF_DRUM)}},
    [LEAF_CUE_STEP_STONE] =
        {.22f, 0, .10f, .21f, .50f, false, {T(0, .12f, 54, .14f, -.35f, LEAF_MARIMBA)}},
    [LEAF_CUE_STEP_SAND] = {.22f, 0, .21f, .30f, .12f, false, {{0}}},
    [LEAF_CUE_STEP_SNOW] = {.22f, 0, .21f, .29f, .32f, true, {{0}}},
    [LEAF_CUE_STEP_WATER] =
        {.22f, 0, .19f, .32f, .22f, false, {T(.02f, .12f, 63, .09f, -.55f, LEAF_MARIMBA)}},
    [LEAF_CUE_JUMP] = {.30f, 0, .20f, .16f, .14f, true, {T(0, .25f, 59, .18f, .65f, LEAF_FLUTE)}},
    [LEAF_CUE_LAND] = {.42f, 0, .28f, .31f, .20f, false, {T(0, .32f, 38, .39f, -.52f, LEAF_DRUM)}},
    [LEAF_CUE_DODGE] =
        {.50f, 0, .45f, .39f, .11f, true, {T(.06f, .25f, 51, .16f, -.42f, LEAF_OBOE)}},
    [LEAF_CUE_HURT] = {.42f, 0, .15f, .29f, .23f, false, {T(0, .35f, 45, .35f, -.45f, LEAF_OBOE)}},
    [LEAF_CUE_REWARD] =
        {.9f,
         0,
         0,
         0,
         0,
         false,
         {T(0, .55f, 72, .18f, 0, LEAF_BELL), T(.09f, .55f, 76, .18f, 0, LEAF_BELL),
          T(.18f, .55f, 79, .18f, 0, LEAF_BELL), T(.27f, .55f, 84, .18f, 0, LEAF_BELL)}},
    [LEAF_CUE_UI] = {.12f, 0, 0, 0, 0, false, {T(0, .095f, 81, .16f, 0, LEAF_MARIMBA)}},
    [LEAF_CUE_SPEECH] = {.12f, 0, 0, 0, 0, false, {T(0, .08f, 71, .11f, 0, LEAF_HARP)}},
    [LEAF_CUE_BLOT] =
        {.36f, .02f, .24f, .18f, .12f, false, {T(0, .31f, 63, .32f, -.63f, LEAF_OBOE)}},
    [LEAF_CUE_SEAL] = {.9f,
                       0,
                       0,
                       0,
                       0,
                       false,
                       {T(0, .80f, 45, .26f, 0, LEAF_STRINGS), T(0, .55f, 69, .16f, 0, LEAF_BELL),
                        T(.12f, .55f, 74, .16f, 0, LEAF_BELL),
                        T(.24f, .55f, 81, .16f, 0, LEAF_BELL)}},
    [LEAF_CUE_DRUM] = {.48f, 0, .20f, .22f, .22f, false, {T(0, .40f, 35, .53f, -.6f, LEAF_DRUM)}}};
#undef T
void leaf_audio_cue(LeafAudio *a, LeafCue kind, float gain, float pan) {
    if (!a || (unsigned)kind >= LEAF_CUE_COUNT || gain <= 0 || !isfinite(gain))
        return;
    int k = 0;
    for (int i = 0; i < LEAF_AUDIO_VOICES; i++) {
        if (!a->voices[i].live) {
            k = i;
            break;
        }
        if (a->voices[i].age > a->voices[k].age)
            k = i;
    }
    pan = clampf(pan, -1, 1);
    gain = clampf(gain, 0, 1);
    a->voices[k] =
        (LeafAudioVoice){.kind = kind,
                         .random = leaf_hash(9841u + kind * 171u + (uint32_t)a->ambience_sample),
                         .left = gain * sqrtf(.5f * (1 - pan)),
                         .right = gain * sqrtf(.5f * (1 + pan)),
                         .live = true};
}
static float cue_sample(LeafAudioVoice *v, int rate) {
    const CueRecipe *r = &cues[v->kind];
    float t = v->age++ / (float)rate, out = 0;
    if (t >= r->duration) {
        v->live = false;
        return 0;
    }
    for (int j = 0; j < 5; j++) {
        const CueNote *n = &r->layer[j];
        if (!n->duration)
            break;
        float age = t - n->at;
        if (age < 0 || age >= n->duration)
            continue;
        out += n->level * instrument(n->instrument, LEAF_NORMAL, age, n->duration,
                                     440 * exp2f((n->pitch - 69) / 12), n->sweep, rate);
    }
    float age = t - r->noise_at;
    if (age >= 0 && age < r->noise_duration) {
        float u = age / r->noise_duration, n = noise_step(&v->random), env = 1 - u;
        if (r->swell)
            env = sinf(LEAF_PI * u);
        else
            env *= clampf(u * 80, 0, 1);
        v->filter += r->noise_cutoff * (n - v->filter);
        out += .44f * r->noise_gain * (n - v->filter) * env * env;
    }
    return out;
}

static void ambience_render(LeafAmbience style, float t, float lo, float mid, float hi, float *left,
                            float *right, int rate) {
    float n = 0, event = 0, p = .5f;
    float gust = .56f + .35f * sinf(LEAF_TAU * t / 8) + .09f * cosf(LEAF_TAU * t / 2);
    switch (style) {
    case LEAF_AMBIENCE_FOREST: {
        float at = floorf((t - .45f) / 1.43f);
        if (at >= 0 && at < 5) {
            float e = t - .45f - at * 1.43f;
            event =
                instrument(LEAF_FLUTE, LEAF_NORMAL, e, .13f, 987.8f + 61 * at, .65f, rate) * .058f +
                instrument(LEAF_FLUTE, LEAF_NORMAL, e - .17f, .18f, 1318.5f + 83 * at, -.40f,
                           rate) *
                    .042f;
            p = .17f + .15f * at;
        }
        n = .19f * lo * gust;
        break;
    }
    case LEAF_AMBIENCE_WATER: {
        float at = floorf((t - .23f) / .91f);
        if (at >= 0 && at < 8) {
            float e = t - .23f - at * .91f;
            event =
                instrument(LEAF_MARIMBA, LEAF_NORMAL, e, .21f, 210 + 31 * at, -.50f, rate) * .068f;
            if (e >= 0 && e < .37f)
                event += .075f * hi * powf(sinf(LEAF_PI * e / .37f), 2);
            p = .24f + .07f * at;
        }
        n = .15f * mid * gust;
        break;
    }
    case LEAF_AMBIENCE_SNOW: {
        float at = floorf((t - .75f) / 1.7f);
        if (at >= 0 && at < 4)
            event = .027f * instrument(LEAF_BELL, LEAF_NORMAL, t - .75f - at * 1.7f, .60f,
                                       415 + 72 * at, 0, rate);
        n = .26f * lo * gust;
        break;
    }
    case LEAF_AMBIENCE_SAND: {
        float at = floorf((t - .3f) / 2.2f);
        if (at >= 0 && at < 3) {
            float e = t - .3f - at * 2.2f;
            if (e >= 0 && e < 1.65f)
                event = .070f * (mid + .23f * hi) * powf(sinf(LEAF_PI * e / 1.65f), 2);
        }
        n = .18f * mid * gust;
        break;
    }
    case LEAF_AMBIENCE_BARREN:
        event = .085f * instrument(LEAF_STRINGS, LEAF_NORMAL, t - .2f, 6.5f, 49, -.10f, rate);
        n = .22f * lo * gust;
        break;
    case LEAF_AMBIENCE_RAIN:
        n = .12f * mid + .028f * hi + .07f * lo * gust;
        break;
    case LEAF_AMBIENCE_WIND:
        n = .23f * lo * gust;
        break;
    case LEAF_AMBIENCE_QUIET:
        n = .035f * lo * gust;
        break;
    default:
        break;
    }
    *left = n * .67f + event * (1 - p);
    *right = n * .75f + event * p;
}

/* An audio block intersects only a handful of notes. Test their time ranges
   once, not for every note on every sample. Copies are not needed on audio. */
#define AUDIO_BLOCK 48
typedef struct {
    const LeafNote *note[LEAF_SCORE_NOTES * 2];
    float start[LEAF_SCORE_NOTES * 2], duration[LEAF_SCORE_NOTES * 2];
    int count;
    float time, fade;
} ScoreBlock;
static void score_block(const LeafScore *s, double sample, int count, int rate, ScoreBlock *b) {
    b->time = b->fade = 0;
    b->count = 0;
    if (s->count <= 0 || s->count > LEAF_SCORE_NOTES || s->bpm <= 0 || s->length <= 0)
        return;
    float beat = 60 / s->bpm, loop = s->length * beat;
    double start = sample / rate;
    if (s->one_shot && start >= loop)
        return;
    b->time = (float)(s->one_shot ? start : fmod(start, loop));
    b->fade = s->one_shot ? clampf(loop - b->time, 0, 1) : 1;
    float end = b->time + count / (float)rate;
    for (int i = 0; i < s->count; i++) {
        const LeafNote *n = &s->notes[i];
        float at = n->beat * beat,
              dur = n->duration * beat * (n->articulation == LEAF_STACCATO ? .64f : 1);
        for (int j = s->one_shot ? 0 : -1; j <= (end >= loop && !s->one_shot ? 1 : 0); j++) {
            float t = at + j * loop;
            if (t >= end || t + dur <= b->time)
                continue;
            /* Durations are bounded by one cycle; at most two copies can
               intersect the short block (even across the loop boundary). */
            if (b->count >= LEAF_SCORE_NOTES * 2)
                return;
            int k = b->count++;
            b->note[k] = n;
            b->start[k] = t;
            b->duration[k] = dur;
        }
    }
}
static void score_sample(const ScoreBlock *b, float dt, int rate, float *left, float *right) {
    *left = *right = 0;
    float t = b->time + dt;
    for (int k = 0; k < b->count; k++) {
        const LeafNote *n = b->note[k];
        float v = instrument(n->instrument, n->articulation, t - b->start[k], b->duration[k],
                             n->frequency, 0, rate);
        *left += v * n->left;
        *right += v * n->right;
    }
    *left *= b->fade;
    *right *= b->fade;
}
void leaf_audio_render(LeafAudio *a, float *stereo, int frames, int rate) {
    if (!a || !stereo || frames <= 0)
        return;
    if (rate < 8000 || rate > 192000) {
        memset(stereo, 0, (size_t)frames * 2 * sizeof *stereo);
        return;
    }
    float dt = 1.f / rate, fade_speed = dt / 1.1f;
    int tap1 = (int)fminf(LEAF_AUDIO_DELAY - 1, .107f * rate);
    int tap2 = (int)fminf(LEAF_AUDIO_DELAY - 1, .173f * rate);
    float attack = 1 - expf(-dt / .02f), release = 1 - expf(-dt / .25f);
    float low = 1 - expf(-dt * LEAF_TAU * 190), mid = 1 - expf(-dt * LEAF_TAU * 990);
    for (int offset = 0; offset < frames; offset += AUDIO_BLOCK) {
        int count = frames - offset < AUDIO_BLOCK ? frames - offset : AUDIO_BLOCK;
        ScoreBlock old = {.count = 0}, now;
        score_block(&a->score, a->sample, count, rate, &now);
        if (a->scene_set && a->crossfade < 1)
            score_block(&a->fading_score, a->fading_sample, count, rate, &old);
        for (int i = 0; i < count; i++) {
            float l, r;
            score_sample(&now, i * dt, rate, &l, &r);
            if (a->scene_set) {
                if (a->crossfade < 1) {
                    float ml, mr;
                    score_sample(&old, i * dt, rate, &ml, &mr);
                    l = lerpf(ml, l, a->crossfade);
                    r = lerpf(mr, r, a->crossfade);
                    a->crossfade = fminf(1, a->crossfade + fade_speed);
                }
                a->music_gain += .001f * (a->music - a->music_gain);
                l *= a->music_gain;
                r *= a->music_gain;
            }
            float al = 0, ar = 0;
            if (a->scene_set) {
                float t = (float)fmod(a->ambience_sample / rate, 8);
                float raw = noise_step(&a->random);
                a->ambience_lp[0] += low * (raw - a->ambience_lp[0]);
                a->ambience_lp[1] += mid * (raw - a->ambience_lp[1]);
                float lo = a->ambience_lp[0], m = a->ambience_lp[1], hi = raw - m;
                ambience_render(a->style, t, lo, m, hi, &al, &ar, rate);
                if (a->ambient_fade < 1) {
                    float ol, orr;
                    ambience_render(a->fading_style, t, lo, m, hi, &ol, &orr, rate);
                    al = lerpf(ol, al, a->ambient_fade);
                    ar = lerpf(orr, ar, a->ambient_fade);
                    a->ambient_fade = fminf(1, a->ambient_fade + fade_speed);
                }
                a->ambience_gain += .001f * (a->ambience - a->ambience_gain);
                al *= a->ambience_gain;
                ar *= a->ambience_gain;
            }
            float sl = 0, sr = 0;
            for (int j = 0; j < LEAF_AUDIO_VOICES; j++) {
                LeafAudioVoice *v = &a->voices[j];
                if (!v->live)
                    continue;
                float s = cue_sample(v, rate);
                sl += s * v->left;
                sr += s * v->right;
            }
            if (a->scene_set) {
                sl *= a->effects;
                sr *= a->effects;
            }
            int i1 = (a->delay_at + LEAF_AUDIO_DELAY - tap1) & (LEAF_AUDIO_DELAY - 1);
            int i2 = (a->delay_at + LEAF_AUDIO_DELAY - tap2) & (LEAF_AUDIO_DELAY - 1);
            float reflection_l = a->delay_r[i1] * .17f + a->delay_l[i2] * .08f;
            float reflection_r = a->delay_l[i1] * .17f + a->delay_r[i2] * .08f;
            a->delay_l[a->delay_at] = l + sl * .36f + reflection_l;
            a->delay_r[a->delay_at] = r + sr * .36f + reflection_r;
            a->delay_at = (a->delay_at + 1) & (LEAF_AUDIO_DELAY - 1);
            l += reflection_l + al + sl;
            r += reflection_r + ar + sr;
            float meter = fmaxf(fabsf(l), fabsf(r));
            a->compressor_level +=
                (meter - a->compressor_level) * (meter > a->compressor_level ? attack : release);
            float gain = (a->scene_set ? a->master : .87f);
            gain /= 1 + .85f * fmaxf(0, a->compressor_level - .16f);
            stereo[2 * (offset + i)] = tanhf(l * gain);
            stereo[2 * (offset + i) + 1] = tanhf(r * gain);
            a->sample++;
            a->fading_sample++;
            a->ambience_sample++;
        }
    }
}
