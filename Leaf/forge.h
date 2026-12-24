#ifndef LEAF_FORGE_H
#define LEAF_FORGE_H
#include "deform.h"
#include "topology.h"

/* Typed version of the original Leaf FORGE pipeline. Geometry is baked
   into a caller-owned mesh. No evaluation of arbitrary source code. */
typedef enum {
    FORGE_BOX, FORGE_ELLIPSOID, FORGE_CYLINDER, FORGE_CAPSULE,
    FORGE_TORUS, FORGE_TORUS_KNOT, FORGE_PLANE, FORGE_DISC,
    FORGE_TETRAHEDRON, FORGE_OCTAHEDRON, FORGE_ICOSAHEDRON,
    FORGE_DODECAHEDRON, FORGE_ICOSPHERE
} ForgeKind;
typedef struct {
    ForgeKind kind;
    Vec3 size; /* half-extents/radii; torus: major, minor, arc radians */
    Color color;
    unsigned segments, sides, detail;
    unsigned p, q; /* torus knot winding numbers */
    bool flat;
} ForgePrimitive;

typedef enum {
    FORGE_MOVE, FORGE_TURN, FORGE_SCALE, FORGE_MIRROR_X,
    FORGE_SYMMETRY_X, FORGE_COPIES_Y, FORGE_GROUND, FORGE_RECENTRE,
    FORGE_BEND, FORGE_TWIST, FORGE_TAPER, FORGE_SUBDIVIDE,
    FORGE_INFLATE
} ForgeOp;
typedef struct {
    ForgeOp op;
    Vec3 value; /* translation, Euler rotation, scale or deformer parameters */
    unsigned count; /* copies or subdivisions */
} ForgeStep;

bool forge_primitive(Mesh *out, ForgePrimitive primitive);
bool forge_mesh(Mesh *out, const Mesh *source, const ForgeStep *steps,size_t count);
bool forge_build(Mesh *out, ForgePrimitive primitive,const ForgeStep *steps,size_t count);
bool forge_torus(Mesh *out,float major,float minor,float arc,unsigned segments,unsigned sides,Color color);
bool forge_torus_knot(Mesh *out,unsigned p,unsigned q,float radius,float tube,unsigned segments,unsigned sides,Color color);
bool forge_polyhedron(Mesh *out,const Vec3 *vertices,size_t vertex_count,
                      const unsigned (*faces)[3],size_t face_count,
                      float radius,unsigned detail,bool flat,Color color);
#define FORGE_STEP(OP,X,Y,Z,N) ((ForgeStep){OP,{X,Y,Z},N})
#endif
