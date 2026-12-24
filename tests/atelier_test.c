#include "../Leaf/atelier.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { int n; AtelierPlacement placed[16]; } Placements;
static bool collect(const AtelierPlacement *part, void *context) {
    Placements *p=context;
    assert(p->n<16);
    p->placed[p->n++]=*part; return true;
}
static bool pose_test(const char *model,const AtelierPart *base,AtelierPart *state,void *ctx){
    float t=*(float*)ctx;
    if(!strcmp(model,"case")&&!strcmp(base->name,"mount"))state->transform.translation.x+=t;
    if(!strcmp(base->name,"cap"))state->hidden=true;
    if(!strcmp(base->name,"crossbar"))state->muscle=true;
    return true;
}
static Transform offset(float x, float y, float z) {
    Transform t=ATELIER_IDENTITY; t.translation=V3(x,y,z); return t;
}
static void near(float x,float y) { assert(fabsf(x-y)<.002f); }

int main(void) {
    Atelier db={0};
    const AtelierRing profile[]={{0,.5f,.5f,0,0},{.4f,.8f,.61f,.14f,0},{1,.33f,.4f,.24f,0}};
    Mesh mesh={0}, generated={0};
    assert(atelier_loft(&mesh,profile,3,24,4,true,NULL));
    MeshTopology topology;
    assert(mesh_topology(&mesh,.0001f,&topology));
    assert(topology.watertight && topology.components==1 && topology.signed_volume>0);
    assert(atelier_mesh(&db,"body",&mesh) && !atelier_mesh(&db,"body",&mesh));

    AtelierSurface woven=atelier_surface(ATELIER_CLOTH), gold=atelier_surface(ATELIER_GOLD);
    woven.pattern=ATELIER_CHECKER;
    woven.pattern_amount=1;
    woven.pigment=RGB(.83f,.75f,.67f);
    assert(atelier_material(&db,"woven",woven) && atelier_material(&db,"gold",gold));
    Color light=atelier_pigment(&woven,V3(0,0,0),RGB(1,1,1));
    Color dark=atelier_pigment(&woven,V3(.13f,0,0),RGB(1,1,1));
    assert(light.r>.8f && dark.r<.1f);

    const AtelierPart inner[]={
        {ATELIER_PART("body",ATELIER_MESH,NULL,offset(1,0,0)),.asset="body"},
        {ATELIER_PART("cap",ATELIER_MESH,"body",offset(0,1,0)),.asset="body",.surface="gold"}
    };
    const AtelierModel drawer={"drawer",NULL,inner,2};
    AtelierPart outer[]={
        {ATELIER_PART("mount",ATELIER_JOINT,NULL,offset(1,1,0))},
        {ATELIER_PART("nest",ATELIER_INSTANCE,"mount",offset(2,0,0)),.asset="drawer"},
        {ATELIER_PART("joint-l",ATELIER_JOINT,"mount",offset(.5f,0,0))},
        {ATELIER_PART("joint-r",ATELIER_JOINT,"mount",offset(0,0,0))},
        {ATELIER_PART("crossbar",ATELIER_LIMB,NULL,ATELIER_IDENTITY),
         .from="joint-l",.to="joint-r",.radius=.14f,.radius_end=.08f}
    };
    outer[0].transform.scale=V3(99,99,99); /* Part children do not inherit it. */
    outer[0].transform.rotation=quat_axis(V3(0,0,1),LEAF_PI/2);
    outer[1].transform.scale=V3(2,3,1); /* Instance geometry does inherit it. */
    outer[3]=atelier_mirror_x(outer[2],"joint-r","mount",NULL,NULL);
    assert(outer[3].transform.translation.x==-.5f);
    const AtelierModel case_model={"case","woven",outer,5};
    assert(atelier_model(&db,&case_model)&&atelier_model(&db,&drawer));
    assert(!atelier_model(&db,&drawer));
    Placements places={0};
    char error[128];
    assert(atelier_visit(&db,"case",offset(10,0,0),collect,&places,error));
    assert(places.n==3 && places.placed[0].surface->pattern==ATELIER_CHECKER &&
           places.placed[1].surface->metalness==1 && places.placed[2].mesh==NULL);
    near(places.placed[0].matrix.m[12],11);
    near(places.placed[0].matrix.m[13],5);
    near(places.placed[1].matrix.m[12],8);
    near(places.placed[2].from.y,1.5f);
    near(places.placed[2].to.y,.5f);
    Placements animated={0};float time=2.f;
    assert(atelier_visit_pose(&db,"case",offset(10,0,0),pose_test,&time,collect,&animated,error));
    assert(animated.n==2);near(animated.placed[0].matrix.m[12],13);
    assert(atelier_bake_pose(&generated,&db,"case",ATELIER_IDENTITY,pose_test,&time,error));
    assert(generated.count>mesh.count);
    assert(atelier_bake(&generated,&db,"case",ATELIER_IDENTITY,error));
    assert(generated.count>2*mesh.count);
    for (size_t i=0;i<generated.count;++i) near(vlen(generated.v[i].normal),1);
    size_t count=generated.count;
    const AtelierPart loop[]={{ATELIER_PART("loop",ATELIER_INSTANCE,NULL,ATELIER_IDENTITY),.asset="cycle"}};
    const AtelierModel cycle={"cycle",NULL,loop,1};
    assert(atelier_model(&db,&cycle));
    assert(!atelier_bake(&generated,&db,"cycle",ATELIER_IDENTITY,error));
    assert(strstr(error,"cycle") && generated.count==count);
    assert(atelier_lantern(&generated,true));
    bool emits=false;
    float lo=100,hi=-100;
    for (size_t i=0;i<generated.count;++i) {
        lo=fminf(lo,generated.v[i].position.y); hi=fmaxf(hi,generated.v[i].position.y);
        emits|=generated.v[i].surface[2]>0;
    }
    assert(emits && lo>-.01f && hi>2 && hi<2.35f);
    assert(atelier_lantern(&generated,false));
    for (size_t i=0;i<generated.count;++i) assert(generated.v[i].surface[2]==0);
    mesh_free(&generated);mesh_free(&mesh);
    puts("Leaf Atelier nested authored geometry, material inheritance, and shrine lantern passed.");
}
