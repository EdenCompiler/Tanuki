#ifndef LEAF_ATELIER_H
#define LEAF_ATELIER_H

#include "geometry.h"

/* Named, typed model recipes. Registry definitions and source meshes are
   borrowed and immutable during traversal. No parser or renderer dependency. */
#define LEAF_ATELIER_LIMIT 64
#define LEAF_ATELIER_NAME 40
#define LEAF_ATELIER_PLACEMENTS 4096
typedef enum { ATELIER_TOON, ATELIER_SMOOTH } AtelierStyle;
typedef enum { ATELIER_PLAIN, ATELIER_WOOD, ATELIER_WEAVE, ATELIER_GRAIN,
               ATELIER_STRIPE, ATELIER_CHECKER, ATELIER_SCALES } AtelierPattern;
typedef struct {
    AtelierStyle style;
    AtelierPattern pattern;
    Color pigment, pattern_color;
    float roughness, metalness, specular, reflection, rim, fuzz, translucency, emission;
    float pattern_scale, pattern_amount, bump, outline;
    uint32_t seed;
} AtelierSurface;
typedef enum { ATELIER_MATTE, ATELIER_TIMBER, ATELIER_CLOTH, ATELIER_GOLD,
               ATELIER_PAPER, ATELIER_LACQUER, ATELIER_HIDE } AtelierPreset;
AtelierSurface atelier_surface(AtelierPreset preset);
Color atelier_pigment(const AtelierSurface *, Vec3 object_position, Color vertex_color);

typedef enum { ATELIER_JOINT, ATELIER_MESH, ATELIER_INSTANCE, ATELIER_LIMB } AtelierKind;
typedef struct {
    const char *name;
    AtelierKind kind;
    const char *parent;
    Transform transform;
    const char *asset;           /* Named mesh or nested model. */
    const char *surface;         /* Overrides model default. */
    Color tint;
    const char *from, *to;       /* Named joint endpoints for a limb. */
    float radius, radius_end;
    bool hidden;
    bool muscle; /* limb uses the anatomical shaft profile */
} AtelierPart;
typedef struct {
    const char *name, *default_surface;
    const AtelierPart *parts;
    size_t count;
} AtelierModel;
typedef struct { const char *name; const Mesh *mesh; } AtelierMeshBinding;
typedef struct { const char *name; AtelierSurface surface; } AtelierSurfaceBinding;
typedef struct {
    AtelierMeshBinding meshes[LEAF_ATELIER_LIMIT];
    AtelierSurfaceBinding surfaces[LEAF_ATELIER_LIMIT];
    const AtelierModel *models[LEAF_ATELIER_LIMIT];
    size_t mesh_count, surface_count, model_count;
} Atelier;
typedef struct {
    const AtelierPart *part;
    const Mesh *mesh;            /* NULL for a procedural limb. */
    const AtelierSurface *surface;
    Mat4 matrix;
    Color tint;
    Vec3 from, to;               /* Limb endpoints before applying matrix. */
} AtelierPlacement;
typedef bool (*AtelierVisitor)(const AtelierPlacement *, void *);
/* Pose expressions may vary a part's transform, tint, asset, visibility or
   limb radii per frame. Structural name, parent, kind and joint endpoints
   remain immutable. Callback receives an initialized copy of the recipe. */
typedef bool (*AtelierPoseFn)(const char *model,const AtelierPart *base,
                              AtelierPart *resolved,void *context);
bool atelier_mesh(Atelier *, const char *name, const Mesh *);
bool atelier_material(Atelier *, const char *name, AtelierSurface);
bool atelier_model(Atelier *, const AtelierModel *);
bool atelier_visit(const Atelier *, const char *model, Transform root,
                   AtelierVisitor, void *context, char error[128]);
bool atelier_visit_pose(const Atelier *,const char *model,Transform root,
                        AtelierPoseFn pose,void *pose_context,AtelierVisitor visit,
                        void *visit_context,char error[128]);
bool atelier_bake_pose(Mesh *destination,const Atelier *,const char *model,Transform root,
                       AtelierPoseFn pose,void *pose_context,char error[128]);
/* Replaces an initialized destination on success; leaves it alone on failure. */
bool atelier_bake(Mesh *destination, const Atelier *, const char *model, Transform root,
                  char error[128]);
AtelierPart atelier_mirror_x(AtelierPart, const char *name, const char *parent,
                              const char *from, const char *to);
#define ATELIER_XFORM(P, Q, S) ((Transform){.translation=(P),.rotation=(Q),.scale=(S)})
#define ATELIER_IDENTITY ATELIER_XFORM(V3(0,0,0), ((Quat){0,0,0,1}), V3(1,1,1))
#define ATELIER_PART(N,K,P,T) .name=(N),.kind=(K),.parent=(P),.transform=(T),.tint=RGB(1,1,1)

/* Profiles describe increasingly high horizontal rings. Radii may be
   different along X/Z, and the center may move from ring to ring. */
typedef struct { float y, radius_x, radius_z, center_x, center_z; } AtelierRing;
bool atelier_loft(Mesh *, const AtelierRing *, int count, int sides, int subdivisions,
                  bool cap_ends, const AtelierSurface *);

bool atelier_lantern(Mesh *destination, bool lit);
#endif
