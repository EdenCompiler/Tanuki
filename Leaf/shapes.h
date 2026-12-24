#ifndef LEAF_SHAPES_H
#define LEAF_SHAPES_H
#include "catalogue.h"
#include "foundry.h"
#include "sculpt.h"

typedef struct {
    float radius,y; /* rising or horizontal profile */
    bool sharp;     /* preserve a hard crease at this ring */
} LeafLatheRing;
bool indexed_lathe(LeafIndexedMesh *out,const LeafLatheRing *profile,size_t count,
                   unsigned segments,bool caps);
bool indexed_pillow(LeafIndexedMesh *out,const LeafPoint2 *outline,size_t count,
                    LeafPoint2 center,float thickness,unsigned segments,unsigned rings);
bool indexed_limb(LeafIndexedMesh *out,float aspect,float end_radius,bool muscle,unsigned segments);
bool indexed_horn(LeafIndexedMesh *out,float height,float bend,float base,unsigned segments,unsigned steps);

/* 21 standard keys + 3 limb families * 12 aspects * 2 profiles, like the
   original unit-mesh catalogue. Keys use lowercase native names. */
enum { LEAF_UNIT_COUNT=93 };
const char *leaf_unit_name(unsigned index,char name[64]);
bool leaf_unit_build(LeafIndexedMesh *out,unsigned index);
bool leaf_unit_catalogue(LeafModelCatalogue *out);
bool leaf_unit_named(LeafIndexedMesh *out,const char *key);
/* Retained, immutable triangle form. Valid until cache destruction. */
const Mesh *leaf_unit_mesh_cached(const char *key);
void leaf_unit_mesh_economy(bool enabled);
bool leaf_unit_mesh_economy_enabled(void);
void leaf_unit_mesh_cache_destroy(void);
/* Select the closest original limb family/aspect to desired radii/length.
   aspect is full end-to-end length in thick-base radii. */
typedef struct { unsigned index;float aspect,end_radius; } LeafLimbChoice;
bool leaf_limb_choice(float ratio,float aspect,bool muscle,LeafLimbChoice *out);
/* Rounded end centres match the original articulated model DSL.
   The same cached primitive may be scaled in the longitudinal direction. */
typedef struct {
    LeafLimbChoice choice;
    Vec3 origin, x, y, z, scale;
} LeafLimbPlacement;
bool leaf_limb_placement(Vec3 from,Vec3 to,float radius,float radius_end,bool muscle,LeafLimbPlacement *out);
bool leaf_append_joint_limb(Mesh *mesh,ModelRoot root,Vec3 from,Vec3 to,
                            float radius,float radius_end,bool muscle,Color color);
#endif
