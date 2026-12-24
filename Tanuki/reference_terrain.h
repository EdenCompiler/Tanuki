#ifndef TANUKI_REFERENCE_TERRAIN_H
#define TANUKI_REFERENCE_TERRAIN_H
#include "world.h"
/* Optional exact stock 360x360-cell R38 mobile grid and its authored sites. */
bool reference_terrain_open(const char *path);
bool reference_terrain_open_memory(const void *data,size_t size);
void reference_terrain_close(void);
bool reference_terrain_generate(Terrain *terrain,uint32_t seed);
bool reference_terrain_masks(float x,float z,float masks[4]);
bool reference_terrain_masks_for(const Terrain *t,float x,float z,float masks[4]);
bool reference_terrain_node(const Terrain *t,int x,int z,float *height,Vec3 *normal,float masks[4]);
bool reference_terrain_active(void);
float reference_terrain_base_height(const Terrain *t,float x,float z);
/* Actual visual-grid triangle sample: height, ground UV, normal X/Z. */
bool reference_terrain_atlas(const Terrain *t,float x,float z,float out[5]);
#endif
