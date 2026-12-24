#include "../Leaf/reference_paint.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{unsigned w,h;uint32_t hash;} PaintOracle;
#include "fixtures/r39_paint.h"
static uint32_t hash(const uint8_t *p,size_t n){uint32_t h=0x811c9dc5u;for(size_t i=0;i<n;i++){h^=p[i];h*=0x01000193u;}return h;}
int main(void){
    size_t bytes=(size_t)LEAF_PAINT_ATLAS_SIZE*LEAF_PAINT_ATLAS_SIZE*4;
    uint8_t *atlas=malloc(bytes),*rgb=malloc(256*256*3);
    assert(atlas&&rgb&&leaf_reference_paint_atlas(atlas,bytes,leaf_reference_paint_file,NULL));
    unsigned pixels=0;
    for(unsigned i=1;i<=LEAF_PAINT_MAP_COUNT;i++){
        const PaintOracle *o=paint_oracle+i-1;
        LeafPaintTile t=leaf_reference_paint_tile(i);
        assert(t.size==o->w&&o->w==o->h);
        char name[64];snprintf(name,sizeof name,"reference-paint/paint-%02u.rgb",i);
        size_t size=(size_t)o->w*o->h*3;
        assert(leaf_reference_paint_file(NULL,name,rgb,size)&&hash(rgb,size)==o->hash);
        for(unsigned y=0;y<t.size;y++)for(unsigned x=0;x<t.size;x++){
            size_t from=((size_t)y*t.size+x)*3,to=((size_t)(y+t.y)*LEAF_PAINT_ATLAS_SIZE+x+t.x)*4;
            assert(!memcmp(rgb+from,atlas+to,3));pixels++;
        }
        size_t left=((size_t)t.y*LEAF_PAINT_ATLAS_SIZE+t.x-1)*4,right=((size_t)t.y*LEAF_PAINT_ATLAS_SIZE+t.x+t.size-1)*4;
        assert(!memcmp(atlas+left,atlas+right,3));
    }
    for(unsigned tag=1;tag<=255;tag++){
        unsigned map;float scale,strength;if(!leaf_reference_paint_recipe(tag,&map,&scale,&strength))continue;
        assert(map<=LEAF_PAINT_MAP_COUNT&&scale>0&&strength>0&&strength<=1);
        Color a=leaf_reference_paint_sample(atlas,V3(.23f,.78f,.91f),V3(1,0,0),tag),
              b=leaf_reference_paint_sample(atlas,V3(.23f,.78f,.91f+1/scale),V3(1,0,0),tag);
        assert(fabsf(a.r-b.r)<.0001f&&fabsf(a.g-b.g)<.0001f&&fabsf(a.b-b.b)<.0001f);
    }
    free(rgb);free(atlas);printf("R39 source texture atlas: 11 source maps, %u exact RGB texels, all wrap gutters and triplanar recipes passed.\n",pixels);
}
