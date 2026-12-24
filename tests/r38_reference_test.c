#include "../Leaf/mesh_bank.h"
#include "../Leaf/fixed_step.h"
#include "../Leaf/spatial.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/sculpts.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void compare(LeafMeshBank *a,LeafMeshBank *b){
    assert(leaf_bank_count(a)==leaf_bank_count(b));
    for(size_t n=0;n<leaf_bank_count(a);n++){
        LeafBankView x,y;assert(!strcmp(leaf_bank_key(a,n),leaf_bank_key(b,n)));
        assert(leaf_bank_view(a,n,&x)&&leaf_bank_view(b,n,&y));
        assert(x.vertex_count==y.vertex_count&&x.index_count==y.index_count);
        assert(!memcmp(x.vertex_words,y.vertex_words,x.vertex_count*48));
        assert(!memcmp(x.indices,y.indices,x.index_count*4));
    }
}
int main(void){
    LeafMeshBank *bank=leaf_bank_open("assets/reference-sculpts.lmf6");
    assert(bank&&leaf_bank_version(bank)==6&&leaf_bank_count(bank)==484);
    assert(leaf_bank_write(bank,"build/r38-roundtrip-v4.lmf",4));
    LeafMeshBank *v4=leaf_bank_open("build/r38-roundtrip-v4.lmf");assert(v4);compare(bank,v4);
    assert(leaf_bank_write(v4,"build/r38-roundtrip-v6.lmf",6));
    LeafMeshBank *v6=leaf_bank_open("build/r38-roundtrip-v6.lmf");assert(v6);compare(v4,v6);
    leaf_bank_close(v4);leaf_bank_close(v6);remove("build/r38-roundtrip-v4.lmf");remove("build/r38-roundtrip-v6.lmf");
    LeafBankView view;assert(leaf_bank_find(bank,"tanuki-head",&view));Mesh m={0};
    assert(leaf_bank_mesh(bank,"TANUKI-HEAD",&m)&&m.count==view.index_count);mesh_free(&m);
    LeafIndexedMesh mesh={0};assert(leaf_bank_indexed(bank,"FOUNDRY-GATE",&mesh)&&indexed_valid(&mesh));indexed_free(&mesh);
    leaf_bank_close(bank);
    unsigned char bad[]={0x4c,0x46,0x4d,0x36,0xff,0xff,0xff,0xff};assert(!leaf_bank_read_memory(bad,sizeof bad));
    assert(leaf_reference_open("assets/reference-sculpts.lmf6"));
    const Mesh *gate=game_sculpt_mesh(SC_GATE,false);assert(gate&&gate->count);
    Mesh exact={0};assert(leaf_reference_mesh("FOUNDRY-GATE",&exact));assert(gate->count==exact.count);
    assert(!memcmp(gate->v,exact.v,gate->count*sizeof(Vertex)));mesh_free(&exact);game_sculpt_destroy();leaf_reference_close();
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Terrain *t=calloc(1,sizeof *t),*u=calloc(1,sizeof *u);assert(t&&u);
    assert(terrain_generate(t,0)&&t->reference_grid&&terrain_generate(u,12345678)&&u->reference_grid);
    unsigned changed=0;
    for(size_t k=0;k<TERRAIN_STRIDE*TERRAIN_STRIDE;k++){
        if(t->height[k]!=u->height[k])changed++;
        if(k%127==0){float x=(float)(k%TERRAIN_STRIDE)*10-1800,z=(float)(k/TERRAIN_STRIDE)*10-1800;
            assert(fabsf(terrain_visual_height(t,x,z)-t->height[k])<.001f);}
    }
    assert(changed>100000);
    /* Authored center site is protected; same seed yields identical grid. */
    size_t center=180*TERRAIN_STRIDE+180;assert(t->height[center]==u->height[center]);
    assert(terrain_generate(t,12345678)&&!memcmp(t->height,u->height,sizeof t->height));
    float masks[4];assert(reference_terrain_masks(0,0,masks));
    float atlas[5];assert(reference_terrain_atlas(t,3.25f,-7.55f,atlas));
    assert(fabsf(atlas[0]-terrain_visual_height(t,3.25f,-7.55f))<.0001f);
    assert(isfinite(atlas[1])&&isfinite(atlas[2])&&fabsf(atlas[3])<=1&&fabsf(atlas[4])<=1);
    reference_terrain_close();free(t);free(u);
    LeafFixedStep s={0};Input in={0},out;float dt;
    in.pressed[KEY_E]=true;in.down[KEY_W]=true;in.touch_turn=1;
    assert(leaf_fixed_offer(&s,&in,.01)==0);
    in.pressed[KEY_E]=false;in.touch_turn=2;assert(leaf_fixed_offer(&s,&in,.06)==2);
    assert(leaf_fixed_take(&s,&out,&dt)&&out.pressed[KEY_E]&&out.down[KEY_W]&&out.touch_turn==3);
    assert(leaf_fixed_take(&s,&out,&dt)&&!out.pressed[KEY_E]&&out.down[KEY_W]&&out.touch_turn==0);
    assert(!leaf_fixed_take(&s,&out,&dt));
    float xs[]={0,3,4,5,0},zs[]={0,4,3,0,6},ds[5];uint32_t ids[5];
    assert(leaf_near_xz(xs,zs,5,0,0,5,false,ids,ds,5)==4&&ids[0]==0&&ids[3]==3&&ds[1]==5);
    assert(leaf_near_xz(xs,zs,5,0,0,5,true,ids,ds,5)==1&&ids[0]==0);
    printf("PASS: 484 exact meshes, V6->V4->V6; native reference gate; %u seeded grid nodes, protected site; 30Hz input; stable exact radius kernel.\n",changed);
    return 0;
}
