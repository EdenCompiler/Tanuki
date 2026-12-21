#ifndef LEAF_SOLID_H
#define LEAF_SOLID_H
#include "geometry.h"

/* Code-generated constructive solids. Nodes are immutable once added; IDs
   belong to one graph. No heap allocation or source-language interpreter.
   Explicit clipping bounds are required for tessellation, including planes. */
#define SOLID_CAPACITY 256
#define SOLID_MAX_DEPTH 32
#define SOLID_MAX_EXPANDED_NODES 1024
typedef uint16_t SolidId;
typedef enum {
    SOLID_SPHERE, SOLID_ELLIPSOID, SOLID_BOX, SOLID_CYLINDER, SOLID_TORUS,
    SOLID_CONE, SOLID_CAPSULE, SOLID_PLANE,
    SOLID_UNION, SOLID_INTERSECT, SOLID_SUBTRACT,
    SOLID_MOVE, SOLID_TURN, SOLID_STRETCH, SOLID_MIRROR, SOLID_ROUND,
    SOLID_SHELL, SOLID_DISPLACE, SOLID_TWIST, SOLID_BEND, SOLID_TINT,
    SOLID_PAINT, SOLID_WARP
} SolidKind;
typedef enum { SOLID_X, SOLID_Y, SOLID_Z } SolidAxis;
typedef Vec3 (*SolidWarpFn)(Vec3 point, void *user);
typedef struct {
    SolidKind kind;
    SolidId a,b;
    uint8_t depth;
    uint16_t expanded_nodes;
    Vec3 p,q;
    float x,y;
    Color color;
    DistanceFn displacement;
    PaintFn paint;
    SolidWarpFn warp;
    void *user;
} SolidNode;
typedef struct { SolidNode nodes[SOLID_CAPACITY]; SolidId count; } SolidGraph;
typedef struct { float distance; Color color; } SolidSample;
/* A connected branch network or arbitrary graph of radius-bearing nodes.
   Isolated nodes are spheres. All branch junctions share one implicit skin. */
typedef struct { Vec3 position; float radius; } LeafArmatureNode;
typedef struct { uint16_t a,b; } LeafArmatureEdge;
#define LEAF_ARMATURE_LIMIT 64
SolidId solid_armature(SolidGraph *g,const LeafArmatureNode *nodes,size_t count,
                       const LeafArmatureEdge *edges,size_t edge_count,float blend,Color color);
bool solid_armature_bounds(const LeafArmatureNode *nodes,size_t count,float blend,float padding,Bounds *out);
bool mesh_armature(Mesh *out,const LeafArmatureNode *nodes,size_t count,
                   const LeafArmatureEdge *edges,size_t edge_count,float blend,int resolution,
                   Color color,PaintFn paint,void *user);

void solid_graph_init(SolidGraph *g);
SolidId solid_sphere(SolidGraph *g, float radius, Color c);
SolidId solid_ellipsoid(SolidGraph *g, Vec3 radii, Color c);
SolidId solid_box(SolidGraph *g, Vec3 half, float round, Color c);
SolidId solid_cylinder(SolidGraph *g, float radius, float half_height, float round, Color c);
SolidId solid_torus(SolidGraph *g, float radius, float tube, Color c);
SolidId solid_cone(SolidGraph *g, Vec3 a, Vec3 b, float ra, float rb, Color c);
static inline SolidId solid_round_cone(SolidGraph *g, Vec3 a, Vec3 b, float ra, float rb, Color c) {
    return solid_cone(g,a,b,ra,rb,c);
}
SolidId solid_capsule(SolidGraph *g, Vec3 a, Vec3 b, float radius, Color c);
SolidId solid_plane(SolidGraph *g, Vec3 normal, float offset, Color c);
/* blend == 0 selects hard CSG; positive blend smooths its boundary. */
SolidId solid_union(SolidGraph *g, SolidId a, SolidId b, float blend);
SolidId solid_intersect(SolidGraph *g, SolidId a, SolidId b, float blend);
SolidId solid_subtract(SolidGraph *g, SolidId a, SolidId b, float blend);
SolidId solid_move(SolidGraph *g, SolidId a, Vec3 offset);
SolidId solid_turn(SolidGraph *g, SolidId a, Vec3 radians_xyz);
SolidId solid_scale(SolidGraph *g, SolidId a, float scale);
SolidId solid_stretch(SolidGraph *g, SolidId a, Vec3 axes);
SolidId solid_mirror(SolidGraph *g, SolidId a, SolidAxis axis);
SolidId solid_round(SolidGraph *g, SolidId a, float radius);
SolidId solid_shell(SolidGraph *g, SolidId a, float thickness);
SolidId solid_twist(SolidGraph *g, SolidId a, float rate);
SolidId solid_bend(SolidGraph *g, SolidId a, float curvature);
SolidId solid_displace(SolidGraph *g, SolidId a, float amplitude, DistanceFn fn, void *user);
SolidId solid_warp(SolidGraph *g, SolidId a, SolidWarpFn fn, void *user);
/* A stretch-inducing inverse warp can reduce the distance estimate. */
SolidId solid_warp_scaled(SolidGraph *g, SolidId a, SolidWarpFn fn, void *user, float lipschitz);
SolidId solid_tint(SolidGraph *g, SolidId a, Color c);
/* Paint alpha is the mixing factor; callbacks must remain live while sampled. */
SolidId solid_paint(SolidGraph *g, SolidId a, PaintFn fn, void *user);
SolidId solid_chain(SolidGraph *g, const Vec3 *points, const float *radii, int count, float blend, Color c);
bool solid_valid(const SolidGraph *g, SolidId id);
SolidSample solid_sample(const SolidGraph *g, SolidId id, Vec3 point);
float solid_distance(const SolidGraph *g, SolidId id, Vec3 point);
Vec3 solid_gradient(const SolidGraph *g, SolidId id, Vec3 point);
bool solid_mesh(Mesh *mesh, const SolidGraph *g, SolidId id, Bounds bounds, int resolution);
#endif
