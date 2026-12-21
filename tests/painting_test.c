#include "Leaf/painting.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int closef(float a,float b){return fabsf(a-b)<1e-4f;}
static float mask(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)n;(void)u;(void)v;(void)user;return p.x>0?1:0;
}
static float constant(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)p;(void)n;(void)u;(void)v;(void)user;return 1;
}
static float invalid(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)p;(void)n;(void)u;(void)v;(void)user;return NAN;
}
int main(void){
    LeafPaint red={.kind=LEAF_PAINT_SOLID,.a=RGBA(1,0,0,1)};
    LeafPaint blue={.kind=LEAF_PAINT_SOLID,.a=RGBA(0,0,1,.5f)};
    LeafPaint layer={.kind=LEAF_PAINT_LAYER,.base=&red,.layer=&blue};
    Color c=leaf_paint_sample(&layer,V3(0,0,0),V3(0,1,0),0,0);
    assert(closef(c.r,.5f)&&closef(c.b,.5f)&&closef(c.a,1));
    LeafPaint gradient={.kind=LEAF_PAINT_GRADIENT,.a=RGB(0,0,0),.b=RGB(1,1,1),
        .axis=V3(0,1,0),.low=0,.high=2};
    c=leaf_paint_sample(&gradient,V3(0,1,0),V3(0,1,0),0,0);assert(closef(c.r,.5f));
    LeafPaintStop stops[]={{0,RGB(1,0,0)},{1,RGB(0,1,0)},{2,RGB(0,0,1)}};
    LeafPaint multi={.kind=LEAF_PAINT_RAMP,.axis=V3(0,1,0),.stops=stops,.stop_count=3};
    c=leaf_paint_sample(&multi,V3(0,1.5f,0),V3(0,1,0),0,0);assert(closef(c.g,.5f)&&closef(c.b,.5f));
    LeafPaint masked={.kind=LEAF_PAINT_MASK,.base=&red,.layer=&blue,.field=mask};
    c=leaf_paint_sample(&masked,V3(1,0,0),V3(0,1,0),0,0);assert(closef(c.b,1));
    LeafPaint noise={.kind=LEAF_PAINT_NOISE,.a=RGB(0,0,0),.b=RGB(1,1,1),.scale=3,.octaves=4,.seed=17};
    c=leaf_paint_sample(&noise,V3(.5f,1,2),V3(0,1,0),0,0);
    assert(isfinite(c.r)&&c.r>=0&&c.r<=1);
    assert(closef(c.r,leaf_paint_sample(&noise,V3(.5f,1,2),V3(0,1,0),0,0).r));
    LeafPaint stripes={.kind=LEAF_PAINT_STRIPES,.a=RGBA(0,0,0,0),.b=RGB(1,1,1),
        .axis=V3(1,0,0),.scale=1,.duty=.5f,.softness=.03f};
    assert(closef(leaf_paint_sample(&stripes,V3(.5f,0,0),V3(0,1,0),0,0).a,1));
    assert(closef(leaf_paint_sample(&stripes,V3(0,0,0),V3(0,1,0),0,0).a,0));
    LeafPaint slope={.kind=LEAF_PAINT_SLOPE,.a=RGBA(0,0,0,0),.b=RGB(1,1,1),
        .axis=V3(0,1,0),.low=.35f,.high=.65f};
    assert(closef(leaf_paint_sample(&slope,V3(0,0,0),V3(0,1,0),0,0).a,1));
    assert(closef(leaf_paint_sample(&slope,V3(0,0,0),V3(0,-1,0),0,0).a,0));
    LeafUV uv=leaf_uv_project(LEAF_UV_SPHERE,V3(0,1,0),V3(0,1,0),V3(0,0,0),V3(1,1,1));
    assert(closef(uv.v,1));
    Mesh box={0};mesh_box(&box,V3(0,0,0),V3(1,1,1),0,RGBA(.6f,.6f,.6f,.75f));
    assert(box.count==36);
    for(size_t i=0;i<box.count;i++){memset(box.v[i].surface,19,4);memset(box.v[i].optics,33,4);}
    assert(mesh_paint_apply(&box,&blue,LEAF_PAINT_OVER,LEAF_UV_BOX,V3(0,0,0),V3(2,2,2)));
    for(size_t i=0;i<box.count;i++){
        assert(closef(box.v[i].color.a,.75f)&&closef(box.v[i].color.b,.8f));
        assert(box.v[i].surface[3]==19&&box.v[i].optics[3]==33);
    }
    assert(mesh_cavity_shade(&box,1e-4f,1,.3f,.2f));
    assert(mesh_relax_welded(&box,1e-4f,2,.2f));assert(box.count==36);
    for(size_t i=0;i<box.count;i++){
        assert(isfinite(vlen(box.v[i].position))&&closef(vlen(box.v[i].normal),1));
        assert(vlen(box.v[i].position)<sqrtf(3));
        assert(box.v[i].surface[0]==19&&box.v[i].optics[0]==33);
    }
    Vec3 old=box.v[0].position;
    assert(!mesh_displace_welded(&box,1e-4f,invalid,NULL,1));
    assert(closef(vlen(vsub(old,box.v[0].position)),0));
    assert(mesh_displace_welded(&box,1e-4f,constant,NULL,.05f));
    assert(closef(vlen(vsub(old,box.v[0].position)),.05f));
    assert(mesh_smooth_welded(&box,1e-4f));
    mesh_free(&box);
    Mesh fixture={0};mesh_flat(&fixture,V3(-1,0,-1),V3(0,0,1),V3(1,0,-1),RGB(1,1,1));
    mesh_flat(&fixture,V3(-1,.25f,-1),V3(0,.25f,1),V3(1,.25f,-1),RGB(1,1,1));
    assert(mesh_bake_occlusion(&fixture,3,1,32));
    assert(fixture.v[0].color.r<1&&closef(fixture.v[3].color.r,1));
    mesh_free(&fixture);puts("painting/sculpt: layers, gradients, ramps, masks, noise, UV, welded geometry, cavity, AO passed");
    return 0;
}
