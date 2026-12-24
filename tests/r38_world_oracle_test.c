#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Leaf/mesh_bank.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned u(FILE *f){unsigned x;unsigned char b[4];assert(fread(b,1,4,f)==4);x=b[0]|(unsigned)b[1]<<8|(unsigned)b[2]<<16|(unsigned)b[3]<<24;return x;}
static float ff(FILE *f){unsigned x=u(f);float v;memcpy(&v,&x,4);return v;}
static unsigned compare(Terrain *t,const char *name){
    FILE *f=fopen(name,"rb");assert(f);char magic[4];assert(fread(magic,1,4,f)==4&&!memcmp(magic,"LTS1",4));
    unsigned seed=u(f),count=u(f);assert(terrain_generate(t,seed));
    for(unsigned i=0;i<count;i++){float x=ff(f),z=ff(f),want=ff(f),got=terrain_visual_height(t,x,z);
        assert(!memcmp(&want,&got,4));}
    assert(fgetc(f)==EOF);fclose(f);return count;
}
int main(void){
    Terrain *t=calloc(1,sizeof *t);assert(t);
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_terrain_open("assets/reference-terrain-desktop.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    assert(reference_scenery_open("assets/reference-scenery-desktop.lsc",true));
    assert(leaf_reference_open("assets/reference-sculpts.lmf6"));
    unsigned a=compare(t,"tests/fixtures/reference-desktop-samples.lts");assert(t->reference_cells==720);
    assert(reference_scenery_instances(t)==13142&&reference_scenery_colliders(t)==1029);
    Mesh tile={0};terrain_tile_detail(t,&tile,176,176,16,false);assert(tile.count==32*32*6);
    for(size_t i=0;i<tile.count;i++)assert(fabsf(tile.v[i].position.y-terrain_visual_height(t,tile.v[i].position.x,tile.v[i].position.z))<.001f);
    mesh_free(&tile);
    unsigned b=compare(t,"tests/fixtures/reference-seeded-samples.lts");assert(t->reference_cells==360);
    assert(reference_scenery_instances(t)==13294&&reference_scenery_colliders(t)==1044);
    terrain_tile_detail(t,&tile,176,176,16,false);assert(tile.count==16*16*6);mesh_free(&tile);
    Mesh scene={0};SceneryOccluders *o=calloc(1,sizeof *o);assert(o);
    assert(reference_scenery_render(&scene,t,V3(0,0,8),43,o,NULL,NULL)&&scene.count>1000);
    printf("PASS: %u bit-exact desktop and %u seeded Lisp heights; original vegetation banks, %zu live mobile source placements, %zu visible arena-independent vertices.\n",a,b,reference_scenery_instances(t),scene.count);
    mesh_free(&scene);free(o);free(t);reference_scenery_close();leaf_reference_close();reference_terrain_close();
}
