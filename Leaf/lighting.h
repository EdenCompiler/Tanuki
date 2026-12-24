#ifndef LEAF_LIGHTING_H
#define LEAF_LIGHTING_H
#include "math.h"
/* Scene-linear atmosphere, independent from any world or GL context.
   Colors are radiance (not display RGB); HDR values may exceed 1. */
typedef struct {
    Vec3 sun_dir;
    Color sun,ambient,fog,horizon,zenith,water;
    float density, fog_layer[4], clouds[4], stars, moon_size;
} LeafAtmosphere;
LeafAtmosphere leaf_atmosphere_default(void);
float leaf_fog_amount(const LeafAtmosphere *a,Vec3 eye,Vec3 p);
Color leaf_illustration_light(Color pigment,Vec3 normal,const LeafAtmosphere *a,float visibility);
Color leaf_display_aces(Color linear,float exposure);
Color leaf_atmosphere_wash(Color c,float restored);
#endif
