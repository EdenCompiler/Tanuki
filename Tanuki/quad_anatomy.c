#include "quad_anatomy.h"
#include "../Leaf/organic.h"

typedef struct { Species species; QuadRig anatomy; } QuadSpecies;
static const QuadSpecies species_table[] = {
    {FOX, {.60f,.20f,.19f,.29f,.29f,.36f,-.38f,.30f,.61f,.092f}},
    {TANUKI,{.55f,.24f,.25f,.26f,.26f,.34f,-.38f,.31f,.58f,.105f}},
    {OTTER,{.40f,.19f,.20f,.19f,.19f,.39f,-.45f,.20f,.65f,.089f}},
    {WOLF,{.79f,.24f,.23f,.38f,.36f,.47f,-.46f,.30f,.76f,.110f}},
    {DEER,{.99f,.19f,.18f,.49f,.46f,.43f,-.44f,.58f,.70f,.075f}}
};
static Mesh cache[5][3];
static unsigned species_index(Species species) {
    for(unsigned k=0;k<5;k++) if(species_table[k].species==species)return k;
    return 1;
}
QuadRig quad_rig(Species species){return species_table[species_index(species)].anatomy;}

/* The reference geo-anatomy-loft is built along Y and rotated 90 degrees
   into the body axis. Paint is evaluated in final local coordinates. */
const Mesh *quad_torso_mesh(Species species,int detail){
    unsigned k=species_index(species),d=(unsigned)clampf(detail,0,2);
    Mesh *m=&cache[k][d];if(m->count)return m;
    QuadRig q=species_table[k].anatomy;
    float h=species==DEER?.33f:species==OTTER?.23f:.31f;
    AnatomyStation st[]={
        {q.back-.23f,.022f,.022f,0,0},
        {q.back-.13f,q.hip*1.02f,h*.65f,0,0},
        {q.back,q.hip*1.35f,h*.95f,0,.015f},
        {-.10f,q.shoulder*1.14f,h*.85f,0,.025f},
        {q.front,q.shoulder*1.36f,h,0,-.035f},
        {q.front+.19f,q.shoulder*.93f,h*.72f,0,-.085f},
        {q.front+.30f,.025f,.025f,0,-.12f}
    };
    const unsigned sides[]={12,24,36},steps[]={2,3,5};
    if(!mesh_anatomy_loft(m,st,7,sides[d],steps[d],NULL,NULL))return NULL;
    for(size_t i=0;i<m->count;i++){
        Vertex *v=&m->v[i];Vec3 p=v->position,n=v->normal;
        v->position=V3(p.x,-p.z,p.y);v->normal=V3(n.x,-n.z,n.y);
        v->color=color_mix(RGB(1,1,1),RGB(.89f,.80f,.69f),
                           1-smoothstep(-.27f,-.05f,v->position.y));
    }
    return m;
}
void quad_anatomy_destroy(void){for(int i=0;i<5;i++)for(int d=0;d<3;d++)mesh_free(&cache[i][d]);}
LeafTwoBone quad_leg(QuadRig q,int leg,float bob,float cycle,float moving,
                     ModelRoot root,const Terrain *terrain,Vec3 *hip){
    bool front=leg<2;int side=(leg&1)?-1:1;
    float length=front?q.front_length:q.rear_length,
          width=front?q.shoulder:q.hip,z=front?q.front:q.back;
    Vec3 stride=leaf_stride_target(cycle+((leg==0||leg==3)?0:.5f),.60f,length*.94f,length*.46f,moving);
    *hip=V3(side*width,q.spine-.07f+bob,z);
    Vec3 foot=V3(side*(width+.025f),.105f+stride.y,z+(front?.03f:-.025f)+stride.z);
    if(terrain&&root.scale>0){
        Vec3 p=model_point(root,foot);
        float ground=terrain_height(terrain,p.x,p.z);
        foot.y += clampf((ground-root.origin.y)/root.scale,-length*.55f,length*.55f);
    }
    Vec3 pole=V3(side*width,q.spine*.45f,z+(front?-.55f:.55f));
    return leaf_solve_two_bone(*hip,foot,pole,length,length);
}
