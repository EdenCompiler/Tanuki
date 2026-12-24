#ifndef TANUKI_DUNGEONS_H
#define TANUKI_DUNGEONS_H
#include "world.h"

typedef enum {
    RUIN_UNSEEN,
    RUIN_GUARDS,
    RUIN_KEY,
    RUIN_READY,
    RUIN_BOSS,
    RUIN_TREASURE,
    RUIN_DONE
} RuinPhase;

RuinPhase dungeon_phase(const Game *game, int ruin);
bool dungeon_done(const Game *game, int ruin);
bool dungeon_secret_found(const Game *game, int ruin);
const char *dungeon_objective(const Game *game, int ruin);
const char *dungeon_lore(int ruin);
int dungeon_near(Vec3 position, float margin);
float dungeon_foundation_height(float base, float x, float z);
bool dungeon_floor_at(float x, float z, float *height);
void dungeon_tick(Game *game);
bool dungeon_interact(Game *game);
const char *dungeon_prompt(const Game *game);
Vec3 dungeon_source_resolve(int id,bool locked,Vec3 point,float radius);
void dungeon_resolve_move(const Game *game, Body *body, Vec3 before);
typedef struct {float ax,az,bx,bz,height;} RuinVisualWall;
size_t dungeon_visual_walls(int id,RuinVisualWall out[15]);
void dungeon_visual_anchors(int id,float *pass,float *gate,float *key,float *secret);
void dungeon_static_mesh(Mesh *mesh, int ruin);
void dungeon_dynamic_mesh(Mesh *mesh, const Game *game, Vec3 focus);
void cavern_static_mesh(Mesh *mesh, int cave, const Terrain *terrain);
void dungeon_camera(const Game *game, Vec3 focus, Vec3 *eye, Vec3 *aim);

size_t dungeon_source_gate_circles(const Game *game,float *packed,size_t capacity);

#endif
