#include "../Tanuki/woodland.h"
#include "../Tanuki/climate.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
    LeafScatter grid;leaf_scatter_init(&grid,-20,-20,5);
    assert(leaf_scatter_reserve(&grid,-.1f,0,.7f,.7f));
    assert(!leaf_scatter_reserve(&grid,.8f,0,.7f,.7f));
    assert(leaf_scatter_reserve(&grid,3.1f,0,.7f,.7f));
    assert(!leaf_scatter_clear(&grid,0,0,.2f,0));
    Terrain *t=calloc(1,sizeof *t);WoodlandLayout *a=malloc(sizeof *a),*b=malloc(sizeof *b);
    assert(t&&a&&b&&terrain_generate(t,12345678));
    woodland_generate(a,t,t->seed);woodland_generate(b,t,t->seed);
    assert(a->count>180&&a->count<WOODLAND_MAX&&a->count==b->count);
    assert(!memcmp(a,b,sizeof *a));
    unsigned species[6]={0};int solids=0;
    for(size_t i=0;i<a->count;i++){
        WoodlandPlant p=a->plants[i];species[p.kind]++;
        assert(region_at(p.position)==REGION_WOOD);
        assert(fabsf(p.position.y-terrain_height(t,p.position.x,p.position.z))<.0001f);
        assert(woodland_trail_distance(p.position.x,p.position.z)>=(p.radius>0?2.5f:.9f));
        if(p.radius>0){
            solids++;assert(woodland_blocks(t,p.position,.1f));
            for(size_t j=0;j<i;j++)if(a->plants[j].radius>0)
                assert(xzdist(p.position,a->plants[j].position)+.0001f>=p.radius+a->plants[j].radius+.7f);
        }
    }
    for(int i=0;i<6;i++)assert(species[i]>0);
    assert(!woodland_blocks(t,V3(-112,terrain_height(t,-112,108),108),.35f));
    assert(!woodland_blocks(t,V3(-119,terrain_height(t,-119,112),112),.35f));
    woodland_generate(b,t,t->seed+1);assert(memcmp(a,b,sizeof *a));
    float wear,court;woodland_pigment(-112,108,&wear,&court);assert(wear>.95f&&court>.95f);
    printf("Woodland: %zu deterministic placements, %d solid colliders, quote/round/pine/mushroom/grass/rock %u/%u/%u/%u/%u/%u.\n",a->count,solids,species[0],species[1],species[2],species[3],species[4],species[5]);
    free(a);free(b);free(t);
}
