#ifndef TANUKI_LANDMARKS_H
#define TANUKI_LANDMARKS_H
#include "world.h"
enum { LORE_COUNT=28, SHRINE_COUNT=8, INK_RING_COUNT=16 };
enum { SHRINE_PROP=0, SHRINE_PLINTH=1 };
typedef struct {const char *title,*text;float x,z;} LorePage;
typedef struct {const char *title,*hint;float x,z,reach;uint16_t prerequisite;} ShrineDef;
typedef struct {Species species[3];uint8_t count[3];} InkWave;
typedef struct {const char *title;float x,z,radius;InkWave waves[3];uint8_t wave_count,coins,praise,heal;} InkRingDef;
extern const LorePage lore_pages[LORE_COUNT];
extern const ShrineDef shrine_defs[SHRINE_COUNT];
extern const InkRingDef ink_rings[INK_RING_COUNT];
void landmarks_init(Game *g);
void landmarks_tick(Game *g);
int landmarks_collect(Game *g,float reach);
int landmarks_lore_count(Game const *g);
void landmarks_draw(Mesh *m,const Game *g,Vec3 focus,float reach);
bool landmark_fragment_light(const Game *g,int index,Vec3 *position);
void landmark_fragment_glow(Mesh *mesh,const Game *g,Vec3 focus,float reach);
#endif
