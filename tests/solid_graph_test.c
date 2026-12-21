#include "../Leaf/solid.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

static void close_to(float actual,float expected) { assert(fabsf(actual-expected)<.002f); }
static Color stripe(Vec3 p,Vec3 n,float u,float v,void *ctx) {
    (void)n;(void)u;(void)v;(void)ctx;
    return p.y>0 ? RGBA(1,0,0,.5f) : RGBA(0,0,1,.5f);
}
static float bump(Vec3 p,void *ctx) {(void)ctx;return cosf(p.x)*cosf(p.y);}
static float bad_displace(Vec3 p,void *ctx) {(void)p;(void)ctx;return NAN;}
static Vec3 warp(Vec3 p,void *ctx) {(void)ctx;return vsub(p,V3(1,0,0));}
int main(void) {
    SolidGraph g;solid_graph_init(&g);
    Color cream=RGB(.9f,.8f,.5f),blue=RGB(.1f,.2f,.8f);
    SolidId ball=solid_sphere(&g,1,cream);
    assert(ball);
    close_to(solid_distance(&g,ball,V3(0,0,0)),-1);
    close_to(solid_distance(&g,ball,V3(1,0,0)),0);
    SolidId ellipsoid=solid_ellipsoid(&g,V3(1,2,3),cream);
    close_to(solid_distance(&g,ellipsoid,V3(0,2,0)),0);
    SolidId box=solid_box(&g,V3(1,1,1),.2f,cream);
    close_to(solid_distance(&g,box,V3(0,0,0)),-1);
    SolidId cylinder=solid_cylinder(&g,1,2,.2f,cream);
    close_to(solid_distance(&g,cylinder,V3(0,0,0)),-1);
    close_to(solid_distance(&g,cylinder,V3(0,2,0)),0);
    SolidId torus=solid_torus(&g,1,.2f,cream);
    close_to(solid_distance(&g,torus,V3(1,0,0)),-.2f);
    SolidId plane=solid_plane(&g,V3(0,2,0),.5f,cream);
    close_to(solid_distance(&g,plane,V3(0,1,0)),.5f);
    SolidId capsule=solid_capsule(&g,V3(0,-1,0),V3(0,1,0),.5f,cream);
    close_to(solid_distance(&g,capsule,V3(0,0,0)),-.5f);
    SolidId cone=solid_cone(&g,V3(0,-2,0),V3(0,2,0),.8f,.4f,cream);
    close_to(solid_distance(&g,cone,V3(0,3,0)),.6f);
    SolidId shifted=solid_move(&g,ball,V3(1,0,0));
    assert(solid_distance(&g,solid_union(&g,ball,shifted,.4f),V3(.5f,0,0))<-.5f);
    close_to(solid_distance(&g,solid_intersect(&g,ball,shifted,0),V3(.5f,0,0)),-.5f);
    SolidId drill=solid_sphere(&g,.4f,blue);
    SolidId hollow=solid_subtract(&g,ball,drill,0);
    close_to(solid_distance(&g,hollow,V3(0,0,0)),.4f);
    close_to(solid_sample(&g,hollow,V3(.4f,0,0)).color.b,blue.b);
    close_to(solid_distance(&g,solid_round(&g,ball,.2f),V3(1.2f,0,0)),0);
    close_to(solid_distance(&g,solid_scale(&g,ball,2),V3(2,0,0)),0);
    close_to(solid_distance(&g,solid_stretch(&g,ball,V3(2,1,1)),V3(2,0,0)),0);
    close_to(solid_distance(&g,solid_turn(&g,shifted,V3(0,0,LEAF_PI/2)),V3(0,1,0)),-1);
    close_to(solid_distance(&g,solid_mirror(&g,shifted,SOLID_X),V3(-1,0,0)),-1);
    close_to(solid_distance(&g,solid_shell(&g,ball,.2f),V3(1,0,0)),-.1f);
    assert(isfinite(solid_distance(&g,solid_twist(&g,box,.25f),V3(1,2,1))));
    assert(isfinite(solid_distance(&g,solid_bend(&g,box,.2f),V3(1,2,1))));
    close_to(solid_distance(&g,solid_displace(&g,ball,.1f,bump,NULL),V3(0,0,0)),-.9f);
    close_to(solid_distance(&g,solid_warp(&g,ball,warp,NULL),V3(1,0,0)),-1);
    SolidId painted=solid_paint(&g,ball,stripe,NULL);
    close_to(solid_sample(&g,painted,V3(0,1,0)).color.r,.95f);
    close_to(solid_sample(&g,solid_tint(&g,ball,RGBA(0,0,1,.5f)),V3(0,1,0)).color.b,.75f);
    close_to(solid_gradient(&g,ball,V3(1,0,0)).x,1);
    Vec3 points[]={V3(-1,0,0),V3(0,.2f,0),V3(1,0,0)};
    float radii[]={.3f,.5f,.2f};
    SolidId chain=solid_chain(&g,points,radii,3,.12f,cream);
    assert(chain);
    Mesh m={0};Bounds bounds={V3(-2,-1,-1),V3(2,1,1)};
    assert(solid_mesh(&m,&g,chain,bounds,24));assert(m.count>100);
    for(size_t i=0;i<m.count;i++) {
        Vertex v=m.v[i];
        assert(isfinite(v.position.x)&&isfinite(v.position.y)&&isfinite(v.position.z));
        assert(fabsf(vlen(v.normal)-1)<.02f);
        assert(fabsf(solid_distance(&g,chain,v.position))<.08f);
    }
    assert(!solid_mesh(&m,&g,ball,(Bounds){V3(1,1,1),V3(0,0,0)},8));
    size_t before=m.count;
    SolidId bad=solid_displace(&g,ball,1,bad_displace,NULL);
    assert(!solid_mesh(&m,&g,bad,bounds,8));assert(m.count==before);
    assert(!solid_sphere(&g,NAN,cream));assert(!solid_move(&g,0,V3(0,0,0)));
    assert(!solid_stretch(&g,ball,V3(1,0,1)));assert(!solid_plane(&g,V3(0,0,0),0,cream));
    assert(isinf(solid_distance(&g,0,V3(0,0,0))));
    SolidId repeat=ball;
    for(int i=0;i<9;i++){repeat=solid_union(&g,repeat,repeat,0);assert(repeat);}
    assert(!solid_union(&g,repeat,repeat,0));
    close_to(solid_distance(&g,solid_warp_scaled(&g,ball,warp,NULL,.5f),V3(1,0,0)),-.5f);
    const LeafArmatureNode nodes[]={{{0,0,0},.20f},{{0,1,0},.18f},{{-.6f,1.5f,0},.12f},{{.6f,1.5f,.2f},.14f}};
    const LeafArmatureEdge branches[]={{0,1},{1,2},{1,3}};
    const LeafArmatureEdge invalid[]={{0,1},{1,5}};
    SolidId saved=g.count;
    assert(!solid_armature(&g,nodes,4,invalid,2,.05f,cream)&&g.count==saved);
    assert(solid_armature(&g,nodes,4,branches,3,.05f,cream));
    Bounds arm;assert(solid_armature_bounds(nodes,4,.05f,.12f,&arm)&&arm.min.y<-.4f&&arm.max.x>.9f);
    assert(mesh_armature(&m,nodes,4,branches,3,.05f,26,cream,NULL,NULL));
    MeshTopology topology;assert(mesh_topology(&m,.00001f,&topology)&&topology.watertight&&topology.components==1);
    saved=g.count;const LeafArmatureEdge dup[]={{0,1},{1,0}};
    assert(!solid_armature(&g,nodes,4,dup,2,.05f,cream)&&g.count==saved);
    printf("solid graph: all primitives, CSG, modifiers, paint, %zu mesh vertices, validation passed\n",m.count);
    mesh_free(&m);
    return 0;
}
