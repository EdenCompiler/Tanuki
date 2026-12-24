#include "../Leaf/precision.h"
#include "../Leaf/topology.h"
#include "../Leaf/deform.h"
#include <assert.h>
#include <stdio.h>
static MeshTopology check(const LeafIndexedMesh *g,Mesh *m){
    MeshTopology t;assert(indexed_valid(g)&&indexed_to_mesh(m,g)&&mesh_topology(m,.00001f,&t));
    assert(t.watertight&&t.signed_volume>0&&!t.degenerate_triangles&&!t.inconsistent_edges);
    return t;
}
int main(void){
    LeafIndexedMesh g={0};Mesh m={0};MeshTopology t;
    LeafGearSpec gear={1,.82f,.27f,.18f,.025f,20};
    assert(precision_gear(&g,gear,RGB(1,1,1)));t=check(&g,&m);
    assert(t.euler==0&&t.components==1&&t.triangles==1280);
    float bore=2,outer=0;
    for(size_t i=0;i<g.vertex_count;i++){
        Vec3 p=g.vertices[i].vertex.position;
        float r=hypotf(p.x,p.y);bore=fminf(bore,r);outer=fmaxf(outer,r);
        assert(fabsf(p.z)<=.09001f);
    }
    assert(fabsf(bore-.27f)<.0001f&&fabsf(outer-1)<.0001f);
    size_t count=g.index_count;gear.bore=.9f;
    assert(!precision_gear(&g,gear,RGB(1,1,1))&&g.index_count==count);
    gear.bore=.27f;gear.bevel=0;assert(precision_gear(&g,gear,RGB(1,1,1)));t=check(&g,&m);assert(t.euler==0);
    assert(precision_fluted(&g,(LeafFlutedSpec){.45f,3,.14f,.14f,12,24,72},RGB(1,1,1)));
    t=check(&g,&m);assert(t.euler==2&&t.components==1);
    Bounds b;assert(mesh_bounds(&m,&b)&&fabsf(b.min.y)<.0001f&&fabsf(b.max.y-3)<.0001f);
    LeafMasonrySpec wall={2.79f,1.91f,.52f,.29f,.17f,.026f,.02f,42};
    assert(precision_masonry_panel(&g,wall,RGB(1,1,1)));t=check(&g,&m);
    assert(t.components>30&&mesh_bounds(&m,&b)&&b.min.x>=-wall.width*.5f&&b.max.x<=wall.width*.5f&&
        b.min.y>=-wall.height*.5f&&b.max.y<=wall.height*.5f);
    Mesh same={0};assert(precision_masonry_emit(&same,(ModelRoot){V3(0,0,0),0,1},V3(0,0,0),wall,RGB(1,1,1),true));
    assert(same.count==m.count);
    mesh_free(&same);mesh_free(&m);indexed_free(&g);precision_release_cache();
    puts("Leaf precision: true beveled gear bore, zero-bevel profile, closed fluted column, clipped and deterministic masonry.");
}
