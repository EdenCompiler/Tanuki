#ifndef TANUKI_HYDROLOGY_H
#define TANUKI_HYDROLOGY_H
#include "world.h"
typedef struct {float depth,level;Vec3 current;bool wet,river;} WaterSample;
/* One authored channel network drives continent carving, current and rendering. */
float water_channel_distance(float x,float z,Vec3 *downstream);
WaterSample water_sample(const Terrain *t,float x,float z);
/* Clips each terrain triangle at the waterline, retaining an exact shoreline. */
void water_surface_mesh(Mesh *out,const Mesh *terrain);
bool water_body_step(const Terrain *terrain,Body *body,float dt);
#endif
