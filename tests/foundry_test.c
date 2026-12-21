#include "../Leaf/foundry.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>

static Color color={.r=.4f,.g=.7f,.b=.3f,.a=1};
static void check_closed(Mesh *m,double volume){
    MeshTopology t;
    assert(mesh_topology(m,1e-5f,&t));
    printf("triangles=%zu boundaries=%zu inconsistent=%zu euler=%lld volume=%.5f\n",
        t.triangles,t.boundary_edges,t.inconsistent_edges,(long long)t.euler,t.signed_volume);
    assert(t.watertight&&t.inconsistent_edges==0&&t.signed_volume>0);
    if(volume>0)assert(fabs(t.signed_volume-volume)<1e-3);
}
static bool cap_hit(const Mesh *m,float x,float y){
    for(size_t i=0;i<m->count;i+=3){
        Vec3 a=m->v[i].position,b=m->v[i+1].position,c=m->v[i+2].position;
        if(fabsf(a.z-b.z)>1e-5f||fabsf(a.z-c.z)>1e-5f)continue;
        float e=(b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
        float f=(c.x-b.x)*(y-b.y)-(c.y-b.y)*(x-b.x);
        float g=(a.x-c.x)*(y-c.y)-(a.y-c.y)*(x-c.x);
        if((e>=-1e-5f&&f>=-1e-5f&&g>=-1e-5f)||(e<=1e-5f&&f<=1e-5f&&g<=1e-5f))return true;
    }
    return false;
}
int main(void){
    Mesh m={0};LeafContour outer={0},h[2]={{0}},star={0},rounded={0},smooth={0};
    assert(contour_rect(&outer,10,8));assert(contour_arch(&h[0],2,3,12));
    assert(contour_transform(&h[0],&h[0],1,1,0,-2,0));
    assert(contour_circle(&h[1],1,16));assert(contour_transform(&h[1],&h[1],1,1,0,2,0));
    double area=contour_area(&outer)-contour_area(&h[0])-contour_area(&h[1]);
    assert(foundry_extrude(&m,&outer,h,2,.6f,true,color));
    check_closed(&m,area*.6);assert(!cap_hit(&m,-2,0)&&!cap_hit(&m,2,0)&&cap_hit(&m,0,0));
    Vertex *previous=m.v;assert(!foundry_extrude(&m,&outer,h,2,-1,true,color));assert(m.v==previous);
    assert(contour_star(&star,3,1.2f,7));
    assert(contour_round_rect(&rounded,4,3,.6f,6));
    LeafBounds2 bounds;
    assert(contour_bounds(&rounded,&bounds));
    assert(fabsf(bounds.min.x+2)<1e-5f&&fabsf(bounds.max.y-1.5f)<1e-5f);
    assert(contour_smooth(&smooth,&star,4));
    assert(smooth.count==star.count*4);
    assert(contour_resample(&smooth,&smooth,48));
    assert(smooth.count==48);
    assert(foundry_extrude(&m,&rounded,NULL,0,.5f,false,color));
    check_closed(&m,contour_area(&rounded)*.5);
    assert(contour_transform(&rounded,&rounded,-1,1,.3f,0,0));
    assert(contour_area(&rounded)<0);
    assert(foundry_extrude(&m,&rounded,NULL,0,.5f,false,color));
    check_closed(&m,-contour_area(&rounded)*.5);

    assert(foundry_triangulate(&m,&star,NULL,0,color));
    double sum=0;for(size_t i=0;i<m.count;i+=3){Vec3 a=m.v[i].position,b=m.v[i+1].position,c=m.v[i+2].position;sum+=vcross(vsub(b,a),vsub(c,a)).z*.5;}
    assert(fabs(sum-contour_area(&star))<1e-4);
    assert(foundry_extrude(&m,&star,NULL,0,.8f,false,color));check_closed(&m,contour_area(&star)*.8);
    Vec3 controls[4][4];for(int y=0;y<4;y++)for(int x=0;x<4;x++)controls[y][x]=V3(x,y,(x==1||x==2)&&(y==1||y==2)?1:0);
    assert(vlen(vsub(foundry_bezier_point(controls,0,0),controls[0][0]))<1e-6);
    assert(foundry_bezier_patch(&m,controls,16,12,false,color));
    assert(m.count==16*12*6);
    assert(foundry_bezier_shell(&m,controls,16,12,.22f,color));check_closed(&m,0);
    contour_free(&outer);contour_free(&h[0]);contour_free(&h[1]);contour_free(&star);contour_free(&rounded);contour_free(&smooth);mesh_free(&m);
    puts("foundry: all tests passed");
}
