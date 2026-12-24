#include "../Tanuki/source_vfx.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
typedef struct {int kind,hue;float time;unsigned count;LeafVolumeInstance items[SOURCE_VFX_VOLUMES];} VolumeCase;
#include "fixtures/r39_volumes.h"
static bool near(float a,float b){return fabsf(a-b)<.0002f;}
static bool vn(Vec3 a,Vec3 b){return vlen(vsub(a,b))<.0003f;}
int main(void){
 unsigned count=0;
 for(unsigned i=0;i<sizeof volume_cases/sizeof *volume_cases;i++){
  const VolumeCase*q=volume_cases+i;SourceVfxEvent e=source_vfx_event(q->kind,q->hue,V3(2,1.7f,3),V3(5,3,7),10,1.4f,.8f,0);e.seed=7;
  LeafVolumeInstance items[SOURCE_VFX_VOLUMES];unsigned n=source_vfx_volume_items(&e,q->time,.8f,false,items);assert(n==q->count);
  for(unsigned j=0;j<n;j++){
   const LeafVolumeInstance*a=items+j,*b=q->items+j;bool ok=a->kind==b->kind&&vn(a->frame.origin,b->frame.origin)&&vn(a->frame.right,b->frame.right)&&vn(a->frame.up,b->frame.up)&&vn(a->frame.forward,b->frame.forward)&&vn(a->scale,b->scale)&&near(a->tint.r,b->tint.r)&&near(a->tint.g,b->tint.g)&&near(a->tint.b,b->tint.b)&&near(a->tint.a,b->tint.a)&&near(a->time,b->time)&&near(a->phase,b->phase);
   if(!ok){fprintf(stderr,"case %u item %u kind %d/%d origin %g/%g,%g/%g,%g/%g scale %g/%g,%g/%g,%g/%g axis %g,%g,%g time %g/%g phase %g/%g opacity %g/%g\\n",i,j,a->kind,b->kind,a->frame.origin.x,b->frame.origin.x,a->frame.origin.y,b->frame.origin.y,a->frame.origin.z,b->frame.origin.z,a->scale.x,b->scale.x,a->scale.y,b->scale.y,a->scale.z,b->scale.z,vlen(vsub(a->frame.right,b->frame.right)),vlen(vsub(a->frame.up,b->frame.up)),vlen(vsub(a->frame.forward,b->frame.forward)),a->time,b->time,a->phase,b->phase,a->tint.a,b->tint.a);return 1;}count++;
  }
 }
 printf("%zu source volume-painter cases, %u matching instance transforms, phase, hue and opacity.\\n",sizeof volume_cases/sizeof *volume_cases,count);
 return 0;
}
