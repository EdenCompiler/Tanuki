#ifndef LEAF_FXGEO_H
#define LEAF_FXGEO_H
#include "model.h"
#include "physics.h"
/* Source Leaf fxgeo: tapered crescent surfaces with a feathered edge and
   alpha increasing toward the moving head. No static billboard textures. */
void leaf_fx_crescent(Mesh *m,Vec3 origin,float yaw,float radius,float angle,
                      float width,float horn,float tilt,float melt,Color color);
void leaf_fx_ring(Mesh *m,Vec3 origin,float radius,float width,float melt,Color color);
/* Exact ground warning footprint, with per-vertex floor sampling. */
void leaf_fx_sector(Mesh *m,Vec3 origin,float yaw,float half_angle,float inner,float outer,
                    HeightFn floor,const void *context,Color color);
void leaf_fx_lane(Mesh *m,Vec3 from,Vec3 to,float half_width,HeightFn floor,const void *context,Color color);
/* Source translucent shell channels, packed into otherwise unused
   material bytes: glow (0..4), melt, seed, rim; optics.rg stores UV. */
typedef struct {float glow,melt,seed,rim;} LeafShellStyle;
void leaf_shell_style_range(Mesh *mesh,size_t first,LeafShellStyle style);
void leaf_shell_lane(Mesh *mesh,Vec3 from,Vec3 to,float half_width,HeightFn floor,
                     const void *context,Color color,LeafShellStyle style,bool low);
void leaf_shell_sector(Mesh *mesh,Vec3 origin,float yaw,float half_angle,float inner,float outer,
                       HeightFn floor,const void *context,Color color,LeafShellStyle style,bool low);
void leaf_shell_gem(Mesh *m,Vec3 origin,Vec3 size,float yaw,Color hue,LeafShellStyle style);
void leaf_shell_snow(Mesh *m,Vec3 origin,float radius,HeightFn floor,const void *context,Color hue,LeafShellStyle style);
void leaf_shell_ring(Mesh *m,Vec3 origin,float inner,float outer,HeightFn floor,const void *context,Color hue,LeafShellStyle style,bool low);
/* Independent, alpha-over storm material. UVs remain periodic at
   the seam; age and seed are in seconds / source units, not world time. */
typedef enum {LEAF_VORTEX_NATURAL,LEAF_VORTEX_ARCANE,LEAF_VORTEX_FIRE,LEAF_VORTEX_WATER} LeafVortexFamily;
typedef struct {float strength,age,seed;LeafVortexFamily family;} LeafVortexStyle;
void leaf_vortex_funnel(Mesh *m,Vec3 origin,float radius,float height,float yaw,
                        Color tint,LeafVortexStyle style,bool low);
/* Source glow material: a flat light contribution that preserves the
   stone beneath it. Intensity is stored in the existing surface byte. */
void leaf_glow_style_range(Mesh *m,size_t first,float intensity);
void leaf_glow_annulus(Mesh *m,Vec3 origin,float inner,float outer,HeightFn floor,
                        const void *ctx,Color hue,float intensity,bool low);
void leaf_glow_rune_ring(Mesh *m,Vec3 origin,float radius,float yaw,HeightFn floor,
                         const void *ctx,Color hue,float intensity,bool low);
#endif
