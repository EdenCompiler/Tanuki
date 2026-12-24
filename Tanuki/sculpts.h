#ifndef TANUKI_SCULPTS_H
#define TANUKI_SCULPTS_H
#include "../Leaf/geometry.h"
#include "../Leaf/indexed.h"

/* Game-authored catalogue, separate from Leaf's neutral unit shapes.
   Immutable cached source meshes use the same local coordinates as the
   Lisp recipes. Geometry is generated only when first requested. */
typedef enum {
    SC_GATE, SC_ARCH_TRIM, SC_CREST, SC_HALL_SCREEN, SC_LANTERN_CAGE,
    SC_LOTUS, SC_STONE_FOOT, SC_MOON_RELIEF, SC_VINE_PANEL, SC_LANTERN_CAP,
    SC_FINIAL, SC_STONE_BASE, SC_BEAST_BODY, SC_INSECT_BODY, SC_CLOTH_BODY,
    SC_PAW, SC_FIST, SC_HOOF, SC_BOOT, SC_WING, SC_HUMAN_HEAD, SC_HUMAN_HAND_L,
    SC_HUMAN_HAND_R, SC_ORGANIC_LEAF, SC_VILLAGE_GATE, SC_FRONTIER_LANTERN, SC_HARE_BODY, SC_HARE_EAR,
    SC_SONGBIRD_BODY, SC_HAWK_BODY, SC_GARDEN_TREE, SC_BIRD_WING, SC_COUNT
} GameSculpt;
const char *game_sculpt_name(GameSculpt id);
bool game_sculpt_build(Mesh *out,GameSculpt id,bool lite);
const Mesh *game_sculpt_mesh(GameSculpt id,bool lite);
void game_sculpt_economy(bool enabled);
const Mesh *game_sculpt_compact(GameSculpt id);
bool game_sculpt_part(Mesh *out,GameSculpt id,bool lite,ModelRoot root,
                     Vec3 offset,Vec3 size,Color tint);
bool game_scene_model(Mesh *out,GameSculpt model,bool lite,float time);
const Mesh *game_bird_wing(bool right,bool lite,float bend);
void game_sculpt_destroy(void);
#endif
