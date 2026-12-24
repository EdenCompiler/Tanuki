#include "../Leaf/volume_fx.h"
#include "../Leaf/motion.h"
#include "../Tanuki/models.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static bool near(float a,float b){return fabsf(a-b)<.001f;}
int main(void){
    Mesh m={0};size_t verts=0,low_verts=0;
    for(int k=0;k<FX_VOLUME_COUNT;k++){
        const Mesh *high=leaf_volume_mesh((LeafVolumeKind)k,false),*low=leaf_volume_mesh((LeafVolumeKind)k,true);
        assert(high&&low&&high==leaf_volume_mesh((LeafVolumeKind)k,false));
        assert(high->count>0&&low->count>0&&(k==FX_WARD?low->count==high->count:low->count<high->count));
        verts+=high->count;low_verts+=low->count;
        for(size_t j=0;j<high->count;j++){
            Vertex v=high->v[j];
            assert(isfinite(v.position.x)&&isfinite(v.position.y)&&isfinite(v.position.z));
            assert(near(vlen(v.normal),1));
        }
        LeafVolumeFrame f=leaf_volume_along(V3(1,2,3),V3(1,-2,3));
        assert(near(vdot(f.right,f.up),0)&&near(vdot(f.forward,f.up),0));
        LeafVolumeInstance i={(LeafVolumeKind)k,f,V3(.5f,1.2f,1.5f),RGBA(.8f,.8f,1,.7f),.2f,1,true};
        assert(leaf_volume_emit(&m,&i));assert(m.count==low->count);
        for(size_t j=0;j<m.count;j++)assert(near(vlen(m.v[j].normal),1)&&m.v[j].color.a<=.701f);
        mesh_clear(&m);
    }
    /* Source-shaped shots must use the correct family and never leak
       packed attributes into the ordinary pigment stream. */
    Mesh material={0};
    const Element element[]={FIRE,WATER,COLD,CHARGE,STEAM};
    const unsigned family[]={191,64,128,255,64};
    for(size_t k=0;k<sizeof element/sizeof *element;k++){
        Projectile shot={.active=true,.pos=V3(3,4,5),.vel=V3(0,12,0),.element=element[k]};
        model_projectile_view(&m,&material,&shot,1.25f,true);
        assert(!m.count&&material.count);
        assert(abs((int)material.v[0].surface[0]-(int)family[k])<=1);
        for(size_t j=0;j<material.count;j++){
            Vertex v=material.v[j];
            assert(v.surface[3]==255&&v.color.a<=1&&near(vlen(v.normal),1));
            assert(vlen(vsub(v.position,shot.pos))<3);
        }
        mesh_clear(&material);
        model_projectile_quality(&m,&shot,1.25f,true);
        assert(m.count>0&&m.v[0].surface[3]!=255);mesh_clear(&m);
    }
    mesh_free(&material);
    /* Animated instance deformation never mutates the cached shape. */
    const Mesh *flame=leaf_volume_mesh(FX_FLAME_A,true);Vec3 static_vertex=flame->v[flame->count/2].position;
    LeafVolumeInstance i={FX_FLAME_A,leaf_volume_upright(V3(0,0,0),0),V3(1,1,1),RGB(1,.3f,.1f),.2f,0,true};
    leaf_volume_emit(&m,&i);Vec3 a=m.v[m.count/2].position;mesh_clear(&m);
    i.time=1;leaf_volume_emit(&m,&i);Vec3 b=m.v[m.count/2].position;
    assert(vlen(vsub(a,b))>.001f&&near(vlen(vsub(static_vertex,flame->v[flame->count/2].position)),0));
    mesh_clear(&m);
    LeafRitualPose start=leaf_ritual_pose(.1f,true,.48f,.48f,true,1);
    LeafRitualPose midway=leaf_ritual_pose(.2f,true,.24f,.48f,true,1);
    LeafRitualPose done=leaf_ritual_pose(.4f,false,0,.48f,true,1);
    assert(start.reveal<midway.reveal&&midway.reveal<done.reveal&&near(done.focus,1));
    const char *source="warp 2 2 2 thread wind form disc flow orbit 1 hold 1 bind";
    model_loom_animated(&m,V3(0,2,-4),V3(0,2,0),1,.1f,true,true,source,0,start);
    size_t early=m.count;mesh_clear(&m);
    model_loom_animated(&m,V3(0,2,-4),V3(0,2,0),1,.4f,true,true,source,0,done);
    assert(m.count>early+1000);
    mesh_clear(&m);mesh_free(&m);leaf_volume_release();
    assert(leaf_volume_mesh(FX_DROPLET,true)!=NULL);leaf_volume_release();
    printf("15 source cached volumes, %zu high / %zu low vertices, animated normals, progressive ritual and active loom rows passed.\n",verts,low_verts);
}
