#include "../Leaf/indexed.h"
#include <stdlib.h>
#include "../Leaf/catalogue.h"
#include "../Leaf/profile.h"
#include "../Leaf/topology.h"
#include "../Leaf/showcase.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Vec3 plane(float u,float v,void *ctx){
    (void)ctx;assert(u>=0&&u<=1&&v>=0&&v<=1);return V3(u,0,v);
}
static Vec3 spiral(float u,void *ctx){
    (void)ctx;return V3(cosf(u*1.8f),3*u,sinf(u*1.8f));
}
static float scale(float u,void *ctx){(void)ctx;return 1-.5f*u;}
static float twist(float u,void *ctx){(void)ctx;return u;}
static bool create(LeafIndexedMesh *out,void *ctx){
    (*(int*)ctx)++;return indexed_parametric(out,plane,NULL,NULL,8,8,false);
}
static void closed(const LeafIndexedMesh *m){
    Mesh soup={0};MeshTopology t;
    assert(indexed_to_mesh(&soup,m));assert(mesh_topology(&soup,.0001f,&t));
    assert(t.watertight&&t.signed_volume>0&&t.degenerate_triangles==0);
    mesh_free(&soup);
}
int main(void){
    LeafIndexedMesh m={0},copy={0},reflected={0},joined={0};
    assert(indexed_parametric(&m,plane,NULL,NULL,8,8,false));
    assert(m.vertex_count==81&&m.index_count==384);
    for(size_t i=0;i<m.vertex_count;i++){
        const LeafIndexedVertex *v=m.vertices+i;
        assert(fabsf(v->vertex.normal.y-1)<1e-5f);
        assert(fabsf(v->tangent[0]-1)<1e-5f);
        assert(v->tangent[3]==-1);
    }
    Mesh soup={0};assert(indexed_to_mesh(&soup,&m));
    assert(indexed_from_mesh(&copy,&soup,NULL,LEAF_UV_PLANAR,V3(.5f,0,.5f),V3(1,1,1)));
    assert(copy.vertex_count==81&&copy.index_count==m.index_count);
    /* Identical positions keep explicit UV seams, not just geometry. */
    LeafUV uv[384];for(size_t i=0;i<384;i++)uv[i]=(LeafUV){(float)i,0};
    assert(indexed_from_mesh(&copy,&soup,uv,LEAF_UV_PLANAR,V3(0,0,0),V3(1,1,1)));
    assert(copy.vertex_count==384);
    mesh_free(&soup);
    LeafContour s={0},offset={0};assert(contour_rect(&s,2,1));
    assert(contour_offset(&offset,&s,.2f));assert(fabs(contour_area(&offset)-3.36)<1e-4);
    assert(!contour_offset(&offset,&s,-1.1f));assert(fabs(contour_area(&offset)-3.36)<1e-4);
    assert(contour_star(&s,.6f,.42f,5));
    assert(profile_extrude(&m,&s,.4f,.04f,5,2,.6f,true,RGB(.4,.6,.8)));
    closed(&m);
    assert(profile_sweep(&copy,&s,spiral,(LeafSweepOptions){48,.7f,true,scale,twist},RGB(1,1,1),NULL));
    closed(&copy);
    Mat4 mirror=mat_identity();mirror.m[0]=-2;mirror.m[5]=.6f;mirror.m[12]=5;
    assert(indexed_transform(&reflected,&copy,mirror));closed(&reflected);
    const LeafIndexedMesh *parts[]={&copy,&reflected};assert(indexed_merge(&joined,parts,2));
    assert(joined.vertex_count==copy.vertex_count+reflected.vertex_count);
    assert(joined.indices[copy.index_count]==reflected.indices[0]+copy.vertex_count);
    assert(!indexed_transform(&joined,&copy,(Mat4){0}));
    FILE *f=tmpfile();assert(f&&indexed_write_obj(&copy,f,"sample.mtl"));fclose(f);
    LeafModelCatalogue cat={0};int calls=0;
    assert(catalogue_register(&cat,"grid",create,NULL,&calls));assert(!catalogue_register(&cat,"grid",create,NULL,&calls));
    assert(catalogue_mesh(&cat,"grid")==catalogue_mesh(&cat,"grid")&&calls==1);
    assert(!catalogue_mesh(&cat,"missing"));catalogue_destroy(&cat);
    for(int i=8;i<=9;i++){
        LeafMaterialMaps maps={0};assert(leaf_showcase_maps(&maps,i));
        assert(maps.width==256&&maps.height==256);
        unsigned varied=0,bump=0;
        for(size_t k=0;k<256u*256*4;k+=4){
            if(memcmp(maps.albedo,maps.albedo+k,3))varied++;
            if(abs((int)maps.normal[k]-128)>2||abs((int)maps.normal[k+1]-128)>2)bump++;
        }
        assert(varied>30000&&bump>100);
        leaf_material_free(&maps);
    }
    contour_free(&offset);contour_free(&s);
    indexed_free(&m);indexed_free(&copy);indexed_free(&reflected);indexed_free(&joined);
    puts("Indexed mesh grid, UV seams, tangent frames, convex/concave offsets, quarter-circle bevel, swept star sections, mirror/merge, OBJ, lazy catalogue, procedural material maps passed");
}
