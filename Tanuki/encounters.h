#ifndef TANUKI_ENCOUNTERS_H
#define TANUKI_ENCOUNTERS_H
#include "world.h"

typedef enum {
    TRIAL_GAUNTLET,
    TRIAL_RUSH,
    TRIAL_CIRCUIT,
    TRIAL_ENDLESS,
    TRIAL_SIEGE,
    TRIAL_GAMA,
    TRIAL_KON,
    TRIAL_FUKURO,
    TRIAL_DARUMA,
    TRIAL_COUNT
} TrialKind;
typedef enum { TRIAL_GENTLE, TRIAL_NORMAL, TRIAL_FIERCE, TRIAL_DIFFICULTIES } TrialDifficulty;
typedef enum {
    TRIAL_READY,
    TRIAL_FIGHT,
    TRIAL_REST,
    TRIAL_KO,
    TRIAL_WON,
    TRIAL_FALLEN,
    TRIAL_TIMEOUT
} TrialPhase;
enum { TRIAL_PRESETS = 5, TRIAL_SLOTS = 5 };

typedef struct {
    unsigned runs, wins, best_wave, best_score, medal;
    float best_time;
    bool flawless;
} TrialRecord;
typedef struct {
    TrialRecord data[TRIAL_COUNT][TRIAL_DIFFICULTIES];
} TrialScorebook;

const char *trial_name(TrialKind kind);
const char *trial_description(TrialKind kind);
const char *trial_preset_name(unsigned preset);
const char *trial_preset_description(unsigned preset);
void trial_loadout_book(Game *g,unsigned preset);
typedef enum {TRIAL_TARGET_NONE,TRIAL_TARGET_FOE,TRIAL_TARGET_STUNNED,TRIAL_TARGET_GAPING} TrialTarget;
typedef enum {TRIAL_HUE_MOON,TRIAL_HUE_FIRE,TRIAL_HUE_LEAF,TRIAL_HUE_STORM,TRIAL_HUE_FROST,TRIAL_HUE_GOLD,TRIAL_HUE_TIDE} TrialHue;
typedef struct {const char *name,*role;int ink;TrialTarget target;TrialHue hue;} TrialSpellInfo;
bool trial_stock_info(const Game *g,School school,const char *source,TrialSpellInfo *out);
bool trial_spell_target(const Game *g,TrialTarget target);
const char *trial_preset_code(unsigned preset, School school, unsigned slot);
const char *trial_difficulty_name(TrialDifficulty difficulty);
const char *trial_phase_name(TrialPhase phase);
const char *trial_medal_name(unsigned medal);
unsigned trial_total(TrialKind kind);
void trial_mesh(Mesh *mesh, const Game *g);
void trial_inlays(Mesh *mesh,const Game *g,bool low);
unsigned trial_spawn_art(Mesh *glow,Mesh *shell,Mesh *paint,const Game *g,Vec3 right,Vec3 up,bool low,bool reduced);
Vec3 trial_camera(Vec3 eye);
float trial_time_left(const Game *g); /* -1 for trials with no time limit. */
bool trial_active(const Game *g);
bool trial_is_duel(const Game *g);
void trial_duel_book(Game *g, const Hero *previous);
int trial_duel_stock_spell(School school,const char *source);
TrialRecord trial_duel_record(const TrialScorebook *book, TrialKind kind);
float trial_spawn_age(const Game *g,const Creature *c);
bool trial_can_act(const Game *g);
bool trial_finished(const Game *g);
void trial_start(Game *g, TrialKind kind, TrialDifficulty difficulty, unsigned preset);
void trial_tick(Game *g, float dt, bool simulate);
float trial_enemy_damage(const Game *g);
float trial_enemy_timing(const Game *g);
float trial_ink_regen(const Game *g);
bool trial_rival_unlocked(const TrialScorebook *book, TrialKind kind);
TrialRecord trial_record_add(TrialScorebook *book, const Game *g);
bool trial_scorebook_load(TrialScorebook *book, const char *path);
bool trial_scorebook_save(const TrialScorebook *book, const char *path);
#endif
