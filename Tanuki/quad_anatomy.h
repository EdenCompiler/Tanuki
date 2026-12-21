#ifndef TANUKI_QUAD_ANATOMY_H
#define TANUKI_QUAD_ANATOMY_H
#include "world.h"
#include "../Leaf/motion.h"

/* Authored body proportions in metres, facing local +Z. The same skeleton
   serves wild and Firstborn animals; their costumes are separate. */
typedef struct {
    float spine, shoulder, hip, front_length, rear_length, front, back, head_y, head_z, radius;
} QuadRig;
QuadRig quad_rig(Species species);
const Mesh *quad_torso_mesh(Species species, int detail);
void quad_anatomy_destroy(void);
/* Source-stride target, adjusted to the real ground surface if supplied.
   Returned points are local to the animal root. */
LeafTwoBone quad_leg(QuadRig q, int leg, float bob, float cycle, float moving,
                     ModelRoot root, const Terrain *terrain, Vec3 *hip);
#endif
