#include "../Leaf/forge.h"
#include <assert.h>
#include <stdio.h>

static void closed(Mesh *m,int faces) {
    MeshTopology t;
    assert(mesh_topology(m,1e-4f,&t));
    if(!t.watertight)fprintf(stderr,"mesh %zu faces: %zu boundaries, %zu nonmanifold, %zu inconsistent, %zu degenerate\n",
                             m->count/3,t.boundary_edges,t.nonmanifold_edges,t.inconsistent_edges,t.degenerate_triangles);
    assert(t.watertight&&t.signed_volume>0);
    if(faces)assert(m->count/3==(size_t)faces);
}
int main(void) {
    Mesh m={0},stage={0};Color ink=RGB(.72f,.45f,.32f);
    assert(forge_torus(&m,1,.2f,LEAF_TAU,48,16,ink));closed(&m,48*16*2);
    assert(forge_torus_knot(&m,2,3,1.5f,.09f,144,12,ink));closed(&m,144*12*2);
    const ForgeKind types[]={FORGE_TETRAHEDRON,FORGE_OCTAHEDRON,FORGE_ICOSAHEDRON,FORGE_DODECAHEDRON,FORGE_ICOSPHERE};
    const int faces[]={4,8,20,36,320};
    for(unsigned i=0;i<5;i++){
        assert(forge_primitive(&m,(ForgePrimitive){.kind=types[i],.size=V3(1,0,0),.color=ink,.flat=i<4}));
        closed(&m,faces[i]);
    }
    assert(forge_primitive(&m,(ForgePrimitive){.kind=FORGE_CAPSULE,.size=V3(.3f,1,0),.color=ink,.segments=24}));
    closed(&m,0);
    assert(forge_primitive(&m,(ForgePrimitive){.kind=FORGE_CYLINDER,.size=V3(.5f,1,0),.color=ink,.segments=24}));
    closed(&m,0);
    ForgePrimitive seed={.kind=FORGE_ICOSAHEDRON,.size=V3(.25f,0,0),.color=ink};
    ForgeStep steps[]={FORGE_STEP(FORGE_SCALE,.85f,1.4f,1,0),FORGE_STEP(FORGE_COPIES_Y,1.2f,.3f,0,8),
                       FORGE_STEP(FORGE_GROUND,0,0,0,0)};
    assert(forge_build(&m,seed,steps,3));
    MeshTopology t;assert(mesh_topology(&m,1e-4f,&t)&&t.components==8&&t.watertight);
    Bounds b;assert(mesh_bounds(&m,&b)&&fabsf(b.min.y)<1e-5f&&b.max.x>1.25f);
    ForgeStep mirror=FORGE_STEP(FORGE_MIRROR_X,0,0,0,0);
    assert(forge_mesh(&stage,&m,&mirror,1));closed(&stage,160);
    size_t saved=m.count;
    ForgeStep invalid=FORGE_STEP(FORGE_SCALE,0,1,1,0);
    assert(!forge_mesh(&m,&m,&invalid,1)&&m.count==saved);
    mesh_free(&stage);mesh_free(&m);
    puts("Forge: closed torus and knot, Platonic solids, geodesic sphere, capsule, cone, copies, mirrored transforms and atomic rejection passed.");
}
