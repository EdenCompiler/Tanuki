#ifndef LEAF_VOLUME_FX_H
#define LEAF_VOLUME_FX_H
#include "geometry.h"

/* Leaf's code-generated, cached counterpart of the Lisp fx-volume catalogue.
   Profiles are normalized in Y; callers provide world-space scale and basis. */
typedef enum {
    FX_FLAME_A,FX_FLAME_B,FX_DROPLET,FX_COMET,FX_WAVE,FX_FOAM,FX_VAPOR,FX_POOL,
    FX_ICE,FX_WIND,FX_LEAF,FX_BOLT_0,FX_BOLT_1,FX_BOLT_2,FX_WARD,FX_VOLUME_COUNT
} LeafVolumeKind;
typedef struct { Vec3 origin,right,up,forward; } LeafVolumeFrame;
typedef struct {
    LeafVolumeKind kind;
    LeafVolumeFrame frame;
    Vec3 scale;
    Color tint;
    float time,phase;
    bool low;
} LeafVolumeInstance;
LeafVolumeFrame leaf_volume_upright(Vec3 origin,float yaw);
LeafVolumeFrame leaf_volume_along(Vec3 origin,Vec3 axis);
/* Returned mesh is read-only. Cache owns the geometry and is released once
   at engine shutdown. All animated instances use the same canonical shape. */
const Mesh *leaf_volume_mesh(LeafVolumeKind kind,bool low);
bool leaf_volume_emit(Mesh *out,const LeafVolumeInstance *instance);
/* GPU volume materials pack independent UV, age, seed and element family into existing Vertex bytes. */
bool leaf_volume_emit_shader(Mesh *out,const LeafVolumeInstance *instance,unsigned family);
/* Select the source material from the procedural silhouette. If no
   material stream is supplied, preserve the CPU-pigmented fallback. */
bool leaf_volume_paint(Mesh *pigment,Mesh *material,const LeafVolumeInstance *instance);
void leaf_volume_release(void);
#endif
