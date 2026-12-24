#ifndef TANUKI_SOURCE_VFX_STATE_H
#define TANUKI_SOURCE_VFX_STATE_H
#include "../Leaf/math.h"
#include <stdint.h>
/* Original world VFX capacity. Events only describe transient visual art. */
enum { SOURCE_VFX_CAPACITY=72 };
typedef enum { SV_BURST,SV_RING,SV_SHOCK,SV_PILLAR,SV_BOLT,SV_BEAM,SV_SLASH,SV_CLAW,SV_HEAL,SV_SIGIL,SV_FISSURE,SV_DOME,SV_RUNES,SV_FIRE,SV_WATER,SV_ICE,SV_FRACTURE,SV_STEAM,SV_TEMPEST,SV_FLASH,SV_TEXT,SV_COUNT } SourceVfxKind;
typedef enum { SV_GOLD,SV_FIRE_HUE,SV_SPARK,SV_MOON,SV_BOLT_HUE,SV_LEAF,SV_INK,SV_BLOOD,SV_EARTH,SV_DUST,SV_MIRROR,SV_TIDE,SV_FROST,SV_STEAM_HUE,SV_STORM,SV_HUE_COUNT } SourceVfxHue;
typedef struct {Vec3 origin,target;float born,size,life,seed;uint8_t kind,hue,variant,active;} SourceVfxEvent;
#endif
