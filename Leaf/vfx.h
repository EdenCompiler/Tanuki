#ifndef LEAF_VFX_H
#define LEAF_VFX_H
#include "particles.h"
/* Code-authored, composable particle effects. Each graph contains bounded
   local-space emitter layers; pass budgets are shared across instances. */
enum { LEAF_VFX_LAYERS=8 };
typedef enum { LEAF_VFX_ALPHA,LEAF_VFX_ADDITIVE } LeafVfxBlend;
typedef struct {
    LeafEmitter emitter; /* local origin, delay in start; zero duration loops */
    LeafVfxBlend blend;
} LeafVfxLayer;
typedef struct { LeafVfxLayer layers[LEAF_VFX_LAYERS]; unsigned count; } LeafVfxGraph;
typedef struct { Vec3 position; float started, scale, intensity; unsigned seed; } LeafVfxInstance;
typedef struct {
    LeafParticlePass particles;
    Vec3 eye;
    float range;
} LeafVfxPass;
bool leaf_vfx_add(LeafVfxGraph *graph, LeafVfxLayer layer);
void leaf_vfx_begin(LeafVfxPass *pass, Vec3 eye, Vec3 target, bool low, unsigned budget,float range);
void leaf_vfx_paint(const LeafVfxGraph *graph,const LeafVfxInstance *instance,LeafVfxPass *pass,
                    Mesh *alpha,Mesh *additive,float now);
LeafVfxGraph leaf_vfx_lantern(Color tint);
LeafVfxGraph leaf_vfx_spell(Color tint,LeafParticleKind particle);
#endif
