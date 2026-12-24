#ifndef LEAF_FOUNDRY_H
#define LEAF_FOUNDRY_H
#include "model.h"

/* Authoring primitives for planar profiles and curved panels. Initialize
   contours and mesh destinations to zero; successful calls replace them. */
typedef struct { float x, y; } LeafPoint2;
typedef struct { LeafPoint2 *points; size_t count; } LeafContour;
typedef struct { LeafPoint2 min, max; } LeafBounds2;
void contour_free(LeafContour *contour);
bool contour_set(LeafContour *out, const LeafPoint2 *points, size_t count);
bool contour_rect(LeafContour *out, float width, float height);
bool contour_round_rect(LeafContour *out, float width, float height, float radius,
                        unsigned corner_steps);
bool contour_smooth(LeafContour *out, const LeafContour *control, unsigned samples);
bool contour_resample(LeafContour *out, const LeafContour *src, unsigned count);
bool contour_circle(LeafContour *out, float radius, unsigned segments);
bool contour_ellipse(LeafContour *out, float rx, float ry, unsigned segments);
bool contour_ngon(LeafContour *out, float radius, unsigned sides);
bool contour_star(LeafContour *out, float outer, float inner, unsigned tips);
bool contour_arch(LeafContour *out, float width, float height, unsigned segments);
double contour_area(const LeafContour *contour);
bool contour_bounds(const LeafContour *contour, LeafBounds2 *bounds);
bool contour_transform(LeafContour *out, const LeafContour *src,
                       float sx, float sy, float radians, float tx, float ty);

/* All contours are simple nonintersecting polygons. Holes must be contained
   by the outer contour and may not touch or overlap. Input winding is free.
   The resulting geometry includes real holes, not an overlay cutout. */
bool foundry_triangulate(Mesh *out, const LeafContour *outer,
                        const LeafContour *holes, size_t n_holes, Color color);
bool foundry_extrude(Mesh *out, const LeafContour *outer,
                     const LeafContour *holes, size_t n_holes,
                     float depth, bool centered, Color color);

/* Four rows of v and four columns of u. Shell thickness is centered about
   the curved sheet; its rim is closed and attached to both surfaces. */
Vec3 foundry_bezier_point(const Vec3 controls[4][4], float u, float v);
bool foundry_bezier_patch(Mesh *out, const Vec3 controls[4][4],
                          unsigned u_steps, unsigned v_steps, bool flip, Color color);
bool foundry_bezier_shell(Mesh *out, const Vec3 controls[4][4],
                          unsigned u_steps, unsigned v_steps, float thickness, Color color);
#endif
