#ifndef TANUKI_ROOM_CONTENTS_H
#define TANUKI_ROOM_CONTENTS_H
#include "room_plan.h"
#include "../Leaf/grammar.h"
/* Source semantic furniture positions; geometry, collision and services all
   use these local metre coordinates. Slots never change with the camera. */
typedef enum { ROOM_BED,ROOM_TABLE,ROOM_STOOL,ROOM_SHELF,ROOM_CHEST,ROOM_HEARTH,ROOM_BENCH,
    ROOM_COUNTER,ROOM_GOODS,ROOM_DISPLAY,ROOM_WORKBENCH,ROOM_ANVIL,ROOM_CRATE,ROOM_SACK,
    ROOM_COUNCIL,ROOM_PARTITION,ROOM_STAIRS } RoomFurniture;
typedef struct {RoomFurniture kind;float x,z,width,depth;} RoomSlot;
typedef struct {RoomSlot slots[16];size_t count;} RoomContents;
RoomContents room_contents(const Building *b,int floor);
bool room_furniture_blocks(const Building *b,int floor,Vec3 local,float radius);
bool room_furniture_occludes(const Building *b,int floor,Vec3 eye,Vec3 target);
bool room_furniture_crossed(const Building *b,int floor,Vec3 before,Vec3 after,float radius);
bool room_service_slot(const Building *b,int floor,RoomSlot *out);
const Building *room_service_at(const Game *g,BuildingKind *role);
const char *room_service_hint(BuildingKind role);
/* Window bay geometry is shared by the wall hole and both sides of its frame. */
size_t room_window_bays(const Building *b,float width,float height,unsigned face,
                        bool doorway_side,LeafOpening out[2]);
#endif
