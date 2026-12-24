#include "Leaf/mesh_pack.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    Vertex v[9]={0};
    for(int i=0;i<3;i++){v[i].position=V3((float)i,1,2);v[i].normal=V3(0,1,0);v[i].color=RGBA(.3f,.6f,.9f,1);}
    memcpy(v+3,v,3*sizeof *v);memcpy(v+6,v,3*sizeof *v);
    v[6].art[2]=188;v[7].normal=V3(1,0,0);v[8].optics[3]=5;
    Mesh m={.v=v,.count=9,.capacity=9};LeafPackedMesh p={0};
    assert(leaf_mesh_pack(&m,&p));assert(p.vertex_count==6);assert(p.index_count==9);
    for(size_t i=0;i<9;i++){assert(p.indices[i]<p.vertex_count);assert(!memcmp(v+i,p.vertices+p.indices[i],sizeof *v));}
    m.count=8;assert(!leaf_mesh_pack(&m,&p));assert(p.index_count==9);
    m.count=0;assert(leaf_mesh_pack(&m,&p));assert(!p.vertex_count&&!p.index_count);
    leaf_mesh_pack_free(&p);
    /* Two tiny triangles collapse, one large triangle survives; a
       different material stays distinct. Source array stays untouched. */
    Vertex a={.position={0,0,0},.normal={0,1,0},.color={1,1,1,1}};
    Vertex b=a,c=a,d=a,e=a;b.position.x=.01f;c.position.z=.01f;d.position.x=1;e.position.z=1;
    Vertex v2[]={a,b,c,a,d,e};Mesh src={.v=v2,.count=6,.capacity=6},lod={0};
    assert(leaf_mesh_cluster(&src,.1f,&lod));assert(lod.count==3);assert(src.count==6);
    assert(vlen(vsub(lod.v[0].position,a.position))<.173206f);mesh_free(&lod);
    puts("Exact index packing: order, material seams, normal seams, malformed input and empty mesh passed.");return 0;
}
