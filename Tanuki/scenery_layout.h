#ifndef TANUKI_SCENERY_LAYOUT_H
#define TANUKI_SCENERY_LAYOUT_H
#include "world.h"

/* The original habitat generator uses one ordered pass per biome/species.
   A plant's key is the accepted-index salt, not the failed-attempt number.
   Solid plants share one 5m spatial hash for generation and collision. */
typedef enum {
    FLORA_PINE, FLORA_SNOW_PINE, FLORA_ROUND, FLORA_QUOTE,
    FLORA_WILLOW, FLORA_REED, FLORA_CACTUS, FLORA_SPIRE,
    FLORA_MUSHROOM, FLORA_ROCK, FLORA_SANDSTONE, FLORA_ICE_ROCK,
    FLORA_GRASS, FLORA_DRY_GRASS, FLORA_FEN_GRASS, FLORA_FROST_GRASS,
    FLORA_KIND_COUNT
} FloraKind;
typedef struct {
    Vec3 position;
    float radius;
    uint16_t key, next;
    uint8_t kind, area;
} FloraPlacement;
enum { FLORA_CAPACITY=8192, FLORA_BUCKETS=4096 };
typedef struct {
    FloraPlacement plants[FLORA_CAPACITY];
    uint16_t head[FLORA_BUCKETS];
    size_t count;
} FloraLayout;

void flora_reference_generate(FloraLayout *out,const Terrain *terrain);
const FloraLayout *flora_reference_layout(const Terrain *terrain);
bool flora_reference_blocks(const Terrain *terrain,Vec3 position,float radius);
float flora_reference_scale(FloraKind kind,uint32_t key);
#endif
