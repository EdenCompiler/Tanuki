#include "../Leaf/showcase.h"
#include "../Leaf/topology.h"
#include "../Leaf/deform.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    Mesh m={0};
    for(int i=0;i<leaf_showcase_count();i++){
        assert(leaf_showcase(&m,i));MeshTopology t;Bounds b;
        assert(mesh_topology(&m,.0001f,&t));assert(mesh_bounds(&m,&b));
        assert(fabsf(b.min.y)<.0001f&&b.max.y>.1f);
        fprintf(stderr,"sample %d: watertight=%d vol=%f boundary=%zu inconsistent=%zu degenerate=%zu duplicate=%zu nonmanifold=%zu\n",i,t.watertight,t.signed_volume,t.boundary_edges,t.inconsistent_edges,t.degenerate_triangles,t.duplicate_triangles,t.nonmanifold_edges);assert(t.watertight&&t.signed_volume>0&&t.degenerate_triangles==0);
        printf("%s: %zu triangles, %zu components, watertight\n",leaf_showcase_name(i),m.count/3,t.components);
    }
    mesh_free(&m);
}
