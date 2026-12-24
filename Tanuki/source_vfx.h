#ifndef TANUKI_SOURCE_VFX_H
#define TANUKI_SOURCE_VFX_H
#include "world.h"
#include "source_vfx_state.h"
#include "../Leaf/vfx.h"
#include "../Leaf/volume_fx.h"
enum {SOURCE_VFX_EMITTERS=4,SOURCE_VFX_VOLUMES=16};
unsigned source_vfx_volume_items(const SourceVfxEvent*v,float time,float ground_y,bool low,LeafVolumeInstance out[SOURCE_VFX_VOLUMES]);
Color source_vfx_color(SourceVfxHue hue,bool dark,float alpha);
SourceVfxEvent source_vfx_event(SourceVfxKind kind,SourceVfxHue hue,Vec3 origin,Vec3 target,float born,float size,float life,unsigned variant);
void source_vfx_emit(Game *g,SourceVfxKind kind,SourceVfxHue hue,Vec3 origin,Vec3 target,float size,float life,unsigned variant);
unsigned source_vfx_emitters(const SourceVfxEvent *v,float time,float ground_y,float target_ground_y,LeafEmitter out[SOURCE_VFX_EMITTERS]);
/* Separate source shell material and alpha/additive particle streams. One
   frame budget prioritizes nearby, newest visual events independent of AI. */
float source_vfx_flash(const Game *g,Color *color);
void source_vfx_volumes(const Game *g,Mesh *out,Vec3 focus,bool low,bool reduced);
void source_vfx_toon(const Game *g,Mesh *out,Vec3 focus,bool low);
void source_vfx_paint(const Game *g,LeafVfxPass *pass,Mesh *shell,Mesh *alpha,Mesh *additive,Vec3 focus,bool reduced);
#endif
