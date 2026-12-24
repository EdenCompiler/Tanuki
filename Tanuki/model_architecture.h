#ifndef TANUKI_MODEL_ARCHITECTURE_H
#define TANUKI_MODEL_ARCHITECTURE_H
#include "world.h"
/* Read-only native translation of painted-house-local. Coordinates are
 * source architecture units; dynamic lot transform applied once. */
typedef void (*ArchitecturePartSink)(void *context,const char *key,Mat4 transform,Color tint,const char *surface,float emission);
bool model_source_building_parts(const Building *building,ArchitecturePartSink sink,void *context);
bool model_source_building_exterior(Mesh *mesh,const Building *building);
bool model_source_room_mark(Mesh *mesh,const Building *building);
bool model_source_room_door(Mesh *mesh,const Building *building,float angle);
void model_architecture_cache_destroy(void);
/* Source civic fixtures and the opening pavilion share the same mesh kit. */
typedef enum {SOURCE_PAVILION,SOURCE_FERRY,SOURCE_CAVE,SOURCE_STALL,SOURCE_GATE,SOURCE_GARDEN,SOURCE_LANTERN,SOURCE_WELL,SOURCE_FARM} SourceStructure;
bool model_source_structure(Mesh *mesh,ModelRoot root,SourceStructure kind,int town,float clock);
#endif
