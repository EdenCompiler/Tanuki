#ifndef TANUKI_STORY_H
#define TANUKI_STORY_H
#include "story_state.h"
#include "world.h"

typedef enum { PILGRIM_TALK, PILGRIM_LIGHT, PILGRIM_BLOOM, PILGRIM_BATTLE, PILGRIM_COLLECT } PilgrimageAction;
typedef struct {
    Species species[3];
    uint8_t amount[3];
} PilgrimageWave;
typedef struct {
    const char *title, *speaker;
    float x, z;
    PilgrimageAction action;
    uint8_t pigment;
    const char *lines[6];
    PilgrimageWave waves[4];
} PilgrimageStage;

typedef enum { ACCORD_BUNBUKU, ACCORD_MOMO, ACCORD_AZRI } AccordNPC;
typedef enum { ACCORD_TALK_NONE, ACCORD_TALK_MEET, ACCORD_TALK_SHOP,
    ACCORD_TALK_FIND_TALE, ACCORD_TALK_RETURN_TALE, ACCORD_TALK_SUNREED,
    ACCORD_TALK_WAIT, ACCORD_TALK_PEACE } AccordTalk;
AccordTalk accord_npc_talk(const Game *g,AccordNPC npc);
const PilgrimageStage *accord_talk_stage(AccordTalk talk);
const char *accord_talk_speaker(AccordTalk talk,unsigned page);
bool accord_talk_finish(Game *g,AccordTalk talk);
bool accord_resident_known(const Game *g,const Creature *c);
const char *pilgrimage_story_chapter(const Pilgrimage *run);
Vec3 pilgrimage_dialogue_position(const Game *g,const Pilgrimage *run);
void witness_start(Game *g, Pilgrimage *run);
/* Ordinary exploration can discover the same quest at the Stone Circle. */
bool witness_discover(Game *g, Pilgrimage *run);
bool witness_bell_near(const Game *g, const Pilgrimage *run);
bool witness_choice_pending(const Pilgrimage *run);
bool pilgrimage_witness_demo(const Pilgrimage *run);
bool witness_choose(Game *g, Pilgrimage *run, bool remember);
void lantern_accord_start(Game *g, Pilgrimage *run);
void pilgrimage_start(Game *g, Pilgrimage *run);
void pilgrimage_tick(Game *g, Pilgrimage *run);
bool pilgrimage_interact(Game *g, Pilgrimage *run);
typedef struct { float x, z, radius; } PilgrimagePigment;
/* Renderer-facing stage geometry, including the stage whose dialogue is open.
   These facts are reconstructed from saved progress, not GPU timestamps. */
unsigned pilgrimage_pigment_count(const Pilgrimage *run);
bool pilgrimage_pigment_at(const Pilgrimage *run,unsigned index,PilgrimagePigment *zone);
unsigned pilgrimage_colours(const Pilgrimage *run);
float pilgrimage_saturation(const Pilgrimage *run, Vec3 focus);
unsigned pilgrimage_length(void);
unsigned pilgrimage_route_length(const Pilgrimage *run);
const PilgrimageStage *pilgrimage_current(const Pilgrimage *run);
const PilgrimageStage *pilgrimage_stage_at(const Pilgrimage *run,unsigned stage);
const PilgrimageStage *pilgrimage_dialogue_stage(const Pilgrimage *run);
const char *pilgrimage_dialogue_speaker(const Pilgrimage *run);
unsigned pilgrimage_dialogue_count(const Pilgrimage *run);
bool pilgrimage_dialogue_is_story(const Pilgrimage *run);
void pilgrimage_skip_dialogue(Game *g,Pilgrimage *run);
const char *pilgrimage_hint(const Pilgrimage *run);
const char *pilgrimage_dialogue(const Pilgrimage *run);
void pilgrimage_retry(Game *g, Pilgrimage *run);
Vec3 pilgrimage_target(const Game *g, const Pilgrimage *run);
void pilgrimage_draw(Mesh *mesh, const Game *g, const Pilgrimage *run, Vec3 focus, float reach);
#endif
