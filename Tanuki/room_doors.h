#ifndef TANUKI_ROOM_DOORS_H
#define TANUKI_ROOM_DOORS_H
#include "room_plan.h"

/* Kept in Game's append-only state, never inside mesh data. */
bool room_door_valid(const Building *building);
float room_door_angle(const Game *game,const Building *building);
void room_door_segment(RoomPlan plan,float angle,Vec3 *hinge,Vec3 *tip);
void room_doors_step(Game *game,float dt);
const Building *room_door_near(const Game *game);
const char *room_door_hint(const Game *game);
bool room_door_interact(Game *game);
bool room_door_crossed(const Game *game,const Building *building,Vec3 before,Vec3 after,float radius);
void model_room_door(Mesh *mesh,const Building *building,float angle);
#endif
