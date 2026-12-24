#include "vfx.h"
static bool valid_color(Color c){return isfinite(c.r)&&isfinite(c.g)&&isfinite(c.b)&&isfinite(c.a);}
bool leaf_vfx_add(LeafVfxGraph *g,LeafVfxLayer l){
    LeafEmitter *e=&l.emitter;
    if(!g||g->count>=LEAF_VFX_LAYERS||(unsigned)l.blend>LEAF_VFX_ADDITIVE||
       (unsigned)e->kind>LEAF_SNOW||!e->count||e->count>1024||!isfinite(e->start)||e->start<0||
       !isfinite(e->duration)||e->duration<0||!isfinite(e->radius)||e->radius<0||
       !isfinite(e->size)||e->size<=0||!isfinite(e->speed)||!isfinite(e->gravity)||!isfinite(e->seed)||
       !isfinite(e->origin.x)||!isfinite(e->origin.y)||!isfinite(e->origin.z)||
       !valid_color(e->from)||!valid_color(e->to))return false;
    g->layers[g->count++]=l;return true;
}
void leaf_vfx_begin(LeafVfxPass *p,Vec3 eye,Vec3 target,bool low,unsigned budget,float range){
    Vec3 f=vunit(vsub(target,eye)),r=vcross(f,V3(0,1,0));
    r=vlen(r)>.01f?vunit(r):V3(1,0,0);
    *p=(LeafVfxPass){.particles={r,vunit(vcross(r,f)),budget,low},.eye=eye,.range=range};
}
void leaf_vfx_paint(const LeafVfxGraph *g,const LeafVfxInstance *in,LeafVfxPass *p,Mesh *alpha,Mesh *add,float now){
    if(!g||!in||!p||!alpha||!add||!isfinite(now)||in->scale<=0||in->intensity<=0||
       vlen(vsub(in->position,p->eye))>p->range)return;
    for(unsigned i=0;i<g->count&&i<LEAF_VFX_LAYERS&&p->particles.remaining;i++){
        LeafVfxLayer l=g->layers[i];LeafEmitter e=l.emitter;
        e.origin=vadd(in->position,vmul(e.origin,in->scale));
        e.start+=in->started;
        if(now<e.start||(e.duration>0&&now>=e.start+e.duration))continue;
        e.radius*=in->scale;e.size*=in->scale;e.speed*=in->scale;
        e.seed+=(float)(in->seed%65521u);
        e.from.a*=in->intensity;e.to.a*=in->intensity;
        leaf_emitter_paint(l.blend==LEAF_VFX_ADDITIVE?add:alpha,&p->particles,&e,now);
    }
}
static Color opacity(Color c,float a){c.a=a;return c;}
LeafVfxGraph leaf_vfx_lantern(Color c){
    LeafVfxGraph g={0};
    leaf_vfx_add(&g,(LeafVfxLayer){.blend=LEAF_VFX_ADDITIVE,.emitter={
        .kind=LEAF_STAR,.origin=V3(0,.2f,0),.radius=.38f,.size=.055f,.count=7,
        .from=opacity(c,.75f),.to=opacity(RGB(1,.91f,.59f),.65f),.seed=21}});
    leaf_vfx_add(&g,(LeafVfxLayer){.blend=LEAF_VFX_ADDITIVE,.emitter={
        .kind=LEAF_EMBER,.radius=.28f,.size=.046f,.speed=.65f,.count=9,
        .from=opacity(c,.75f),.to=opacity(c,.20f),.seed=24}});
    return g;
}
LeafVfxGraph leaf_vfx_spell(Color c,LeafParticleKind kind){
    LeafVfxGraph g={0};
    leaf_vfx_add(&g,(LeafVfxLayer){.blend=LEAF_VFX_ADDITIVE,.emitter={
        .kind=LEAF_STAR,.radius=.38f,.size=.10f,.count=8,
        .from=opacity(c,.80f),.to=opacity(RGB(1,.95f,.8f),.72f),.seed=26}});
    leaf_vfx_add(&g,(LeafVfxLayer){.blend=LEAF_VFX_ADDITIVE,.emitter={
        .kind=kind,.radius=.20f,.size=.075f,.speed=.66f,.gravity=-.5f,.count=12,
        .from=opacity(c,.9f),.to=opacity(c,.36f),.seed=42}});
    leaf_vfx_add(&g,(LeafVfxLayer){.blend=LEAF_VFX_ALPHA,.emitter={
        .kind=LEAF_SMOKE,.radius=.31f,.size=.18f,.speed=.48f,.gravity=1.8f,.count=6,
        .from=opacity(c,.20f),.to=opacity(c,.09f),.seed=55}});
    return g;
}
