#ifndef LEAF_TEXTURE_H
#define LEAF_TEXTURE_H
#include "math.h"
#include <stddef.h>
typedef float (*LeafField)(float u, float v, uint32_t seed);
typedef struct {
    LeafField field;
    Color low, high;
    uint32_t seed;
    float scale, roughness;
} TextureRecipe;
#define LEAF_FIELD(NAME) float NAME(float u, float v, uint32_t seed)
#define LEAF_TEXTURE(F, L, H, S, K, R) ((TextureRecipe){(F), (L), (H), (S), (K), (R)})
LEAF_FIELD(leaf_field_grain);
LEAF_FIELD(leaf_field_stone);
LEAF_FIELD(leaf_field_fabric);
Color leaf_texture_sample(TextureRecipe r, float u, float v);
bool leaf_texture_bake(TextureRecipe r, uint8_t *rgba, int width, int height);
/* R9-style field composition. Nodes are immutable and can share children.
   Set a,b,c for each operand, and xy/period/seed as needed. TEX_ANTIALIAS uses
   x for texel width and period for the 1..8 samples per axis. */
typedef enum {
    TEX_CONSTANT,
    TEX_NOISE,
    TEX_FBM,
    TEX_CELLS,
    TEX_SAW,
    TEX_STRIPES,
    TEX_WAVE,
    TEX_CHECKER,
    TEX_GRADIENT,
    TEX_BRICKS,
    TEX_ADD,
    TEX_MUL,
    TEX_MIN,
    TEX_MAX,
    TEX_MIX,
    TEX_INVERT,
    TEX_CONTRAST,
    TEX_SMOOTH,
    TEX_REMAP,
    TEX_RIDGED,
    TEX_SHIFT,
    TEX_TILE,
    TEX_WARP,
    TEX_ANTIALIAS,
    TEX_CUSTOM
} TextureOp;

typedef struct TextureField TextureField;
struct TextureField {
    TextureOp op;
    const TextureField *a, *b, *c;
    float x, y, softness, variation;
    unsigned period, octaves;
    uint32_t seed;
    LeafField custom; /* Native analytic field, borrowed code. */
};

typedef struct {
    float value;
    Color color;
} TextureStop;

float leaf_tile_noise(float u, float v, unsigned period, uint32_t seed);
float leaf_tile_fbm(float u, float v, unsigned period, unsigned octaves, uint32_t seed);
float leaf_tile_cells(float u, float v, unsigned period, uint32_t seed);
float leaf_texture_field(const TextureField *field, float u, float v);
Color leaf_texture_ramp(const TextureStop *stops, size_t count, float value);
bool leaf_texture_color_map(const TextureField *field, const TextureStop *stops, size_t count,
                            uint8_t *rgba, unsigned width, unsigned height);
bool leaf_texture_normal_map(const TextureField *height_field, float strength, uint8_t *rgba,
                             unsigned width, unsigned height);
bool leaf_texture_orm_map(const TextureField *occlusion, const TextureField *roughness,
                          const TextureField *metalness, uint8_t *rgba, unsigned width,
                          unsigned height);

/* A material owns three RGBA8 images, sharing dimensions. Recipes borrow
   immutable fields and ramps; the baked result is self-contained. */
typedef struct {
    const TextureField *pigment, *height, *occlusion, *roughness, *metalness;
    const TextureStop *ramp;
    size_t ramp_count;
    float normal_strength;
} LeafMaterialRecipe;
typedef struct {
    uint8_t *albedo, *normal, *orm;
    unsigned width, height;
} LeafMaterialMaps;
bool leaf_material_bake(LeafMaterialMaps *out,const LeafMaterialRecipe *recipe,
                        unsigned width,unsigned height);
void leaf_material_free(LeafMaterialMaps *maps);

#endif
