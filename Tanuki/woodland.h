#ifndef TANUKI_WOODLAND_H
#define TANUKI_WOODLAND_H
#include "world.h"
#include "../Leaf/scatter.h"
typedef enum { WOOD_QUOTE,WOOD_ROUND,WOOD_PINE,WOOD_MUSHROOM,WOOD_GRASS,WOOD_ROCK } WoodlandKind;
typedef struct {Vec3 position;float scale,radius;uint32_t seed;WoodlandKind kind;} WoodlandPlant;
enum {WOODLAND_MAX=1200};
typedef struct { WoodlandPlant plants[WOODLAND_MAX];size_t count;LeafScatter occupancy;} WoodlandLayout;
void woodland_generate(WoodlandLayout *out,const Terrain *terrain,uint32_t seed);
const WoodlandLayout *woodland_layout(const Terrain *terrain);
float woodland_trail_distance(float x,float z);
void woodland_pigment(float x,float z,float *wear,float *court);
bool woodland_blocks(const Terrain *terrain,Vec3 position,float radius);
#endif
