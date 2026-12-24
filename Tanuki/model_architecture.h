#ifndef TANUKI_MODEL_ARCHITECTURE_H
#define TANUKI_MODEL_ARCHITECTURE_H
#include "world.h"
/* Read-only native translation of painted-house-local. Coordinates are
 * source architecture units; dynamic lot transform applied once. */
typedef void (*ArchitecturePartSink)(void *context,const char *key,Mat4 transform,Color tint,const char *surface,float emission);
bool model_source_building_parts(const Building *building,ArchitecturePartSink sink,void *context);
bool model_source_building_exterior(Mesh *mesh,const Building *building);
bool model_source_furniture_parts(const Building *building,int floor,ArchitecturePartSink sink,void *context);
bool model_source_room_furniture(Mesh *mesh,const Building *building,int floor);
bool model_source_building_cutaway(Mesh *mesh,const Building *building,int floor);
bool model_source_ruin_parts(int ruin,ArchitecturePartSink sink,void *context);
bool model_source_ruin_static(Mesh *mesh,int ruin);
bool model_source_ruin_dynamic_parts(int ruin,bool unlocked,bool key_active,bool treasure_active,bool secret_found,float clock,ArchitecturePartSink sink,void *context);
bool model_source_ruin_dynamic(Mesh *mesh,int ruin,bool unlocked,bool key_active,bool treasure_active,bool secret_found,float clock);
bool model_source_room_mark(Mesh *mesh,const Building *building);
bool model_source_room_door(Mesh *mesh,const Building *building,float angle);
void model_architecture_cache_destroy(void);
/* Source civic fixtures and the opening pavilion share the same mesh kit. */
typedef enum {SOURCE_PAVILION,SOURCE_FERRY,SOURCE_CAVE,SOURCE_STALL,SOURCE_GATE,SOURCE_GARDEN,SOURCE_LANTERN,SOURCE_WELL,SOURCE_FARM} SourceStructure;
bool model_source_structure(Mesh *mesh,ModelRoot root,SourceStructure kind,int town,float clock);
#endif
