#include "../Tanuki/quad_anatomy.h"
#include "../Tanuki/models.h"
#include "../Leaf/topology.h"
#include "../Leaf/deform.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    const Species species[]={FOX,WOLF,DEER,OTTER,TANUKI};
    Terrain *terrain=calloc(1,sizeof *terrain);assert(terrain);
    for(int z=0;z<TERRAIN_STRIDE;z++)for(int x=0;x<TERRAIN_STRIDE;x++)
        terrain->height[z*TERRAIN_STRIDE+x]=(x-180)*1.2f+(z-180)*.7f;
    ModelRoot root={V3(300,terrain_height(terrain,300,300),300),.8f,1};
    unsigned planted=0;
    for(int s=0;s<5;s++){
        QuadRig q=quad_rig(species[s]);size_t count=0;
        for(int d=0;d<3;d++){
            const Mesh *m=quad_torso_mesh(species[s],d);
            assert(m&&m->count>count&&m==quad_torso_mesh(species[s],d));count=m->count;
            MeshTopology topo;assert(mesh_topology(m,.00001f,&topo)&&topo.watertight&&topo.signed_volume>0);
            Bounds bounds;assert(mesh_bounds(m,&bounds)&&fabsf(bounds.min.z-(q.back-.23f))<.001f&&fabsf(bounds.max.z-(q.front+.30f))<.001f);
        }
        for(int leg=0;leg<4;leg++){
            Vec3 hip;
            for(int i=0;i<30;i++){
                float phase=i/30.f;LeafTwoBone p=quad_leg(q,leg,0,phase,.75f,root,terrain,&hip);
                float length=leg<2?q.front_length:q.rear_length;
                assert(fabsf(vlen(vsub(hip,p.knee))-length)<.002f);
                assert(fabsf(vlen(vsub(p.knee,p.ankle))-length)<.002f);
                float f=phase+((leg==0||leg==3)?0:.5f);f-=floorf(f);
                if(f<.59f&&!p.clamped){
                    Vec3 world=model_point(root,p.ankle);
                    assert(fabsf((world.y-terrain_height(terrain,world.x,world.z))-.105f)<.003f);
                    planted++;
                }
            }
        }
    }
    assert(planted>150);
    Mesh m={0};Creature fox={.species=FOX,.habitat=1,.age=300};
    assert(model_wildlife_terrain(&m,&fox,root,.7f,.6f,false,terrain));size_t near=m.count;
    mesh_clear(&m);assert(model_wildlife_terrain(&m,&fox,root,.7f,.6f,true,terrain));
    assert(m.count<near*.65f);
    printf("Five watertight source torsos at 3 tiers; %u slope contacts; fox vertices %zu near / %zu low.\n",planted,near,m.count);
    mesh_free(&m);quad_anatomy_destroy();free(terrain);
}
