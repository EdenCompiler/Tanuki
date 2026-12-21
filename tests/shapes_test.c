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
