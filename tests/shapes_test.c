#include "../Leaf/shapes.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static float ripple(Vec3 p,const void *unused){(void)unused;return sinf(p.x*4)+cosf(p.y*3);}
static float nanfield(Vec3 p,const void *unused){(void)p;(void)unused;return NAN;}
int main(void){
    LeafModelCatalogue db={0};assert(leaf_unit_catalogue(&db));assert(db.count==LEAF_UNIT_COUNT);
    char key[64];unsigned closed=0;
    for(unsigned i=0;i<LEAF_UNIT_COUNT;i++){
        const LeafIndexedMesh *m=catalogue_mesh(&db,leaf_unit_name(i,key));
        if(!m){fprintf(stderr,"factory fails %u %s\n",i,key);return 2;}
        assert(indexed_valid(m));
        assert(catalogue_mesh(&db,key)==m);
        Mesh soup={0};MeshTopology t;
        assert(indexed_to_mesh(&soup,m));assert(mesh_topology(&soup,.0001f,&t));
        bool is_closed=i!=4&&i!=5&&i!=6;
        if(is_closed&&(!t.watertight||t.signed_volume<=0||t.degenerate_triangles)){
            fprintf(stderr,"%s: watertight %d volume %g degenerate %zu boundary %zu inconsistent %zu\n",
                key,t.watertight,t.signed_volume,t.degenerate_triangles,t.boundary_edges,t.inconsistent_edges);return 3;
        }
        if(is_closed)closed++;
        for(size_t v=0;v<m->vertex_count;v++){
            const LeafIndexedVertex *p=m->vertices+v;
            assert(fabsf(vlen(p->vertex.normal)-1)<.02f);
            assert(fabsf(vlen(V3(p->tangent[0],p->tangent[1],p->tangent[2]))-1)<.02f);
        }
        mesh_free(&soup);
    }
    const Mesh *horn=leaf_unit_mesh_cached("horn");
    assert(horn&&horn->count>0&&leaf_unit_mesh_cached("horn")==horn);
    assert(!leaf_unit_mesh_cached("unknown"));
    size_t count=horn->count;leaf_unit_mesh_cache_destroy();
    assert(leaf_unit_mesh_cached("horn")->count==count);
    leaf_unit_mesh_cache_destroy();
    LeafLimbChoice match;assert(leaf_limb_choice(.60f,6.3f,true,&match)&&match.end_radius==.62f&&match.aspect==6.5f);
    assert(strstr(leaf_unit_name(match.index,key),"muscle-bone-6.5"));
    /* Actual untouched Lisp limb-placement outputs: the two kettle spout
       links, two tail links, trunk links and a reversed taper. */
    const struct {Vec3 a,b;float ra,rb;bool muscle;const char *key;float matrix[16];} refs[]={
        {V3(.8f,.86f,.05f),V3(1.05f,1,.05f),0.17f,0.12f,true,"muscle-bone-3.2",{-0.08746604f,0.15618935f,0.00000000f,0.00000000f,0.15822780f,0.08860758f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,-0.17901234f,0.00000000f,0.64177220f,0.77139246f,0.05000000f,1.00000000f}},
        {V3(1.05f,1,.05f),V3(1.2f,1.26f,.05f),0.12f,0.09f,true,"muscle-bone-3.8",{-0.11228331f,0.06477888f,0.00000000f,0.00000000f,0.06880739f,0.11926605f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,-0.12962964f,0.00000000f,0.98119260f,0.88073397f,0.05000000f,1.00000000f}},
        {V3(0,.55f,-.86f),V3(0,.62f,-1.2f),0.2f,0.19f,false,"capsule-3.8",{-0.00000000f,0.19099413f,0.03932231f,0.00000000f,0.00000000f,0.03888888f,-0.18888890f,0.00000000f,-0.19500000f,0.00000000f,-0.00000000f,0.00000000f,0.00000000f,0.51111114f,-0.67111110f,1.00000000f}},
        {V3(0,.62f,-1.2f),V3(0,.78f,-1.5f),0.19f,0.07f,false,"spike-3.2",{-0.20000000f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,0.08421050f,-0.15789470f,0.00000000f,-0.00000000f,-0.17647060f,-0.09411764f,0.00000000f,0.00000000f,0.53578950f,-1.04210530f,1.00000000f}},
        {V3(0,.05f,0),V3(0,1.05f,0),0.42f,0.39f,true,"muscle-capsule-4.5",{-0.40499997f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,0.39999998f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,-0.40499997f,0.00000000f,0.00000000f,-0.34999996f,0.00000000f,1.00000000f}},
        {V3(0,1.05f,0),V3(0,2.1f,0),0.39f,0.3f,true,"muscle-bone-3.8",{-0.42592590f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,0.48165140f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,-0.42592590f,0.00000000f,0.00000000f,0.56834850f,0.00000000f,1.00000000f}},
        {V3(0,1,0),V3(0,0,0),0.05f,0.2f,true,"muscle-spike-6.5",{-0.19230770f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,0.19230770f,0.00000000f,0.00000000f,0.00000000f,0.00000000f,-0.19230770f,0.00000000f,0.00000000f,-0.19230770f,0.00000000f,1.00000000f}},
    };float worst=0;
    for(unsigned i=0;i<sizeof refs/sizeof refs[0];i++){
        LeafLimbPlacement p;
        assert(leaf_limb_placement(refs[i].a,refs[i].b,refs[i].ra,refs[i].rb,refs[i].muscle,&p));
        assert(!strcmp(leaf_unit_name(p.choice.index,key),refs[i].key));
        const float m[]={p.x.x*p.scale.x,p.x.y*p.scale.x,p.x.z*p.scale.x,0,
                         p.y.x*p.scale.y,p.y.y*p.scale.y,p.y.z*p.scale.y,0,
                         p.z.x*p.scale.z,p.z.y*p.scale.z,p.z.z*p.scale.z,0,
                         p.origin.x,p.origin.y,p.origin.z,1};
        for(int j=0;j<16;j++){float delta=fabsf(m[j]-refs[i].matrix[j]);worst=fmaxf(worst,delta);assert(delta<.000002f);}
    }
    printf("7 original joint matrices, max error %.8g\n",worst);
    Mesh limb={0};assert(leaf_append_joint_limb(&limb,(ModelRoot){V3(2,3,4),.4f,1.5f},refs[0].a,refs[0].b,.17f,.12f,true,RGB(1,1,1)));
    assert(limb.count>0);for(size_t i=0;i<limb.count;i++)assert(fabsf(vlen(limb.v[i].normal)-1)<.001f);
    mesh_free(&limb);
    LeafIndexedMesh m={0},sub={0},out={0};
    assert(leaf_unit_named(&m,"egg"));
    assert(indexed_subdivide(&sub,&m,1)&&sub.index_count==m.index_count*4);
    assert(sub.vertex_count<m.vertex_count+m.index_count);
    assert(indexed_displace(&out,&sub,ripple,NULL,.03f,.0001f));
    assert(out.index_count==sub.index_count);
    for(size_t i=0;i<out.vertex_count;i++)assert(!memcmp(&out.vertices[i].uv,&sub.vertices[i].uv,sizeof(LeafUV)));
    Mesh soup={0};MeshTopology t;assert(indexed_to_mesh(&soup,&out)&&mesh_topology(&soup,.0001f,&t)&&t.watertight);
    assert(!indexed_displace(&out,&sub,nanfield,NULL,.03f,.0001f));
    assert(indexed_flat_normals(&out,&m)&&out.vertex_count==m.index_count);
    assert(indexed_deform(&out,&m,deform_twist,&(Twist){.4f}));
    catalogue_destroy(&db);indexed_free(&m);indexed_free(&sub);indexed_free(&out);mesh_free(&soup);
    printf("Leaf original unit catalogue: %u named assets, %u closed manifold models; indexed sculpt suite passed\n",LEAF_UNIT_COUNT,closed);
}
