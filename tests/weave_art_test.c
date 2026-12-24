#include "../Tanuki/models.h"
#include "../Leaf/volume_fx.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    Mesh shell={0},volume={0};Field f={.pos=V3(0,0,0),.active=true,.radius=3,.height=2,.power=2,.life=4,.shape=DISC,.source=NATURAL,.flow=JET};
    WeaveArt a=model_source_weave(&shell,&volume,&f,NULL,0,true,false);assert(!a.fade&&!shell.count&&!volume.count);
    a=model_source_weave(&shell,&volume,&f,NULL,.11f,true,false);assert(a.fade>.49f&&a.fade<.51f&&a.rings==1&&a.motes==9&&!a.wind&&!volume.count&&shell.count);
    size_t low=shell.count;mesh_clear(&shell);mesh_clear(&volume);
    a=model_source_weave(&shell,&volume,&f,NULL,1,false,false);assert(shell.count>low);
    unsigned natural=shell.v[0].surface[0];mesh_clear(&shell);mesh_clear(&volume);
    f.source=ARCANE;f.shape=RING;f.flow=ORBIT;f.element=FIRE;
    a=model_source_weave(&shell,&volume,&f,NULL,1,true,false);
    assert(a.rings==2&&a.wind==1&&a.flames==9&&!a.motes&&volume.count&&shell.v[0].surface[0]>natural);
    size_t shader_fire=0;for(size_t i=0;i<volume.count;i++){
        Vertex v=volume.v[i];assert(v.surface[0]>=190&&v.surface[0]<=192&&v.color.r>.99f&&v.color.b<.06f);
        shader_fire++;
    }assert(shader_fire);
    size_t fire_vertices=volume.count;mesh_clear(&shell);mesh_clear(&volume);
    f.element=WATER;f.shape=BEAM;f.flow=JET;
    a=model_source_weave(&shell,&volume,&f,NULL,1,true,false);assert(a.beam==1&&a.motes==9&&!a.rings&&!volume.count);
    assert(shell.v[0].color.b>shell.v[0].color.r);
    mesh_clear(&shell);f.life=.175f;a=model_source_weave(&shell,&volume,&f,NULL,1,true,true);assert(a.fade>.49f&&a.fade<.51f);
    printf("Source weave art: newborn/expiry fades, nine motes/flames, two-ring annulus, beam shell, wind volume and %zu packed fire vertices.\n",fire_vertices);
    mesh_free(&shell);mesh_free(&volume);return 0;
}
