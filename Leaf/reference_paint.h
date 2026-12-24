#ifndef LEAF_REFERENCE_PAINT_H
#define LEAF_REFERENCE_PAINT_H
#include "model.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { LEAF_PAINT_ATLAS_SIZE=1024, LEAF_PAINT_MAP_COUNT=11 };
typedef bool (*LeafPaintLoader)(void *context,const char *relative,uint8_t *output,size_t bytes);
typedef struct {unsigned x,y,size;} LeafPaintTile;
LeafPaintTile leaf_reference_paint_tile(unsigned map);
bool leaf_reference_paint_file(void *context,const char *relative,uint8_t *output,size_t bytes);
bool leaf_reference_paint_atlas(uint8_t *rgba,size_t bytes,LeafPaintLoader loader,void *context);
bool leaf_reference_paint_recipe(unsigned tag,unsigned *map,float *scale,float *strength);
Color leaf_reference_paint_sample(const uint8_t *atlas,Vec3 local,Vec3 normal,unsigned tag);
#endif
