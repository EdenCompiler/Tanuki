#ifndef LEAF_PARTICLES_H
#define LEAF_PARTICLES_H
#include "model.h"

typedef enum {
    LEAF_SPARK, LEAF_EMBER, LEAF_SMOKE, LEAF_STREAK, LEAF_PETAL, LEAF_STAR,
    LEAF_GLYPH, LEAF_DROPLET, LEAF_ICEFLAKE, LEAF_FLAME, LEAF_INK_FLECK, LEAF_RUNE,
    LEAF_FIREFLY, LEAF_BLOOM, LEAF_CURSE, LEAF_LEAF, LEAF_RAIN, LEAF_SNOW
} LeafParticleKind;

/* Finite bursts use a configured duration, while duration zero loops each
   particle independently. Painting never modifies an emitter or game state. */
typedef struct {
    LeafParticleKind kind;
    Vec3 origin;
    float start, duration, radius, size, speed, gravity, seed;
    Color from, to;
    unsigned count;
} LeafEmitter;

typedef struct {
    Vec3 position, axis;
    Color color;
    float size, stretch, angle;
    unsigned glyph;
} LeafParticleSample;

/* One frame budget, shared by all spells in a view. */
typedef struct {
    Vec3 right, up;
    unsigned remaining;
    bool low;
} LeafParticlePass;

bool leaf_particle_sample(const LeafEmitter *emitter, float time, unsigned index,
                          LeafParticleSample *sample);
void leaf_particle_paint(Mesh *mesh, LeafParticlePass *pass, LeafParticleKind kind,
                         const LeafParticleSample *sample);
/* Six packed vertices per source font/star billboard, consumed by the
   additive renderer particle pass. No atlas dependency in the simulation. */
void leaf_particle_atlas(Mesh *mesh,LeafParticlePass *pass,LeafParticleKind kind,
                         const LeafParticleSample *sample);
void leaf_emitter_paint(Mesh *mesh, LeafParticlePass *pass, const LeafEmitter *emitter, float time);
#endif
