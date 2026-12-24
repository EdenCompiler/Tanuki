#ifndef TANUKI_REFERENCE_SCENERY_H
#define TANUKI_REFERENCE_SCENERY_H
#include "models.h"
/* Original Lisp static vegetation instances, keyed by immutable 24m tiles.
   The matching mesh bank must be loaded first. */
bool reference_scenery_open(const char *path,bool desktop);
bool reference_scenery_open_memory(const void *bytes,size_t length,bool desktop);
void reference_scenery_close(void);
bool reference_scenery_active(const Terrain *terrain);
size_t reference_scenery_instances(const Terrain *terrain);
size_t reference_scenery_colliders(const Terrain *terrain);
Vec3 reference_scenery_resolve(const Terrain *terrain,Vec3 point,float radius);
bool reference_scenery_blocks(const Terrain *terrain,Vec3 point,float radius);
bool reference_scenery_render(Mesh *out,const Terrain *terrain,Vec3 focus,float range,
                              SceneryOccluders *occluders,SceneryExclusion exclusion,void *user);
/* Independently stream the original immutable 24m batch grid; level 1/2
   select source mid/far meshes; level 3 additionally compacts far meshes. */
bool reference_scenery_chunk(Mesh *out,const Terrain *terrain,int cx,int cz,unsigned level,
                             SceneryOccluders *occluders,SceneryExclusion exclusion,void *user);
#include "../Leaf/physics.h"
float reference_scenery_entry(const Terrain *terrain,Vec3 from,Vec3 to,float radius);
DiscSweep reference_scenery_sweep(const Terrain *terrain,Vec3 from,Vec3 delta,float radius,const float *extra,size_t extra_count);

#endif
