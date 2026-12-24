#include "source_vfx.h"
#include "../Leaf/fxgeo.h"
#include "../Leaf/shapes.h"
#include "../Leaf/geometry.h"
#include "../Leaf/volume_fx.h"
#include <math.h>
#include <string.h>
static const float hues[SV_HUE_COUNT][2][3]={
 {{1,.73f,.28f},{.89f,.41f,.12f}},{{1,.49f,.13f},{1,.16f,.047f}},{{1,.96f,.75f},{1,.72f,.30f}},
 {{.48f,.76f,1},{.33f,.47f,.92f}},{{.26f,.65f,1},{.18f,.40f,.96f}},{{.65f,1,.65f},{.30f,.85f,.55f}},
 {{.60f,.30f,.90f},{.18f,.06f,.32f}},{{1,.45f,.55f},{.85f,.12f,.28f}},{{.95f,.74f,.42f},{.62f,.42f,.26f}},
 {{.90f,.85f,.76f},{.58f,.55f,.52f}},{{.88f,1,1},{.55f,.88f,1}},{{.24f,.93f,.98f},{.10f,.50f,.76f}},
 {{.83f,1,1},{.43f,.70f,.96f}},{{1,.92f,.76f},{.70f,.65f,.60f}},{{.87f,.65f,1},{.26f,.52f,1}}};
Color source_vfx_color(SourceVfxHue h,bool dark,float alpha){if((unsigned)h>=SV_HUE_COUNT)h=SV_GOLD;const float *c=hues[h][dark];return RGBA(c[0],c[1],c[2],alpha);}
SourceVfxEvent source_vfx_event(SourceVfxKind kind,SourceVfxHue hue,Vec3 o,Vec3 to,float born,float size,float life,unsigned variant){
    int n=31*(int)nearbyintf(o.x)+17*(int)nearbyintf(o.z)+(kind==SV_CLAW?(variant==2?4:variant==1?4:5):0);
    int seed=n%97;if(seed<0)seed+=97;
    return (SourceVfxEvent){o,to,born,size,life,(float)seed,kind,hue,(uint8_t)variant,true};
}
void source_vfx_emit(Game *g,SourceVfxKind kind,SourceVfxHue hue,Vec3 o,Vec3 to,float size,float life,unsigned variant){
    if(!g||!g->terrain||!g->terrain->reference_grid||kind>=SV_COUNT||life<=0||size<=0||!isfinite(o.x)||!isfinite(o.y)||!isfinite(o.z))return;
    int index=0;float oldest=INFINITY;
    for(int i=0;i<SOURCE_VFX_CAPACITY;i++){SourceVfxEvent *v=g->source_vfx+i;if(!v->active||g->time>v->born+v->life){index=i;break;}if(v->born<oldest){oldest=v->born;index=i;}}
    g->source_vfx[index]=source_vfx_event(kind,hue,o,to,g->time,size,life,variant);
}
static Vec3 lift(Vec3 p,float y){p.y+=y;return p;}
static float ease(float e){return 1-(1-e)*(1-e);}
static LeafEmitter spray(const SourceVfxEvent*v,LeafParticleKind kind,Vec3 p,unsigned count,float radius,float size,float speed,float gravity,SourceVfxHue hue,float alpha,float duration){
    return (LeafEmitter){.kind=kind,.origin=p,.start=v->born,.duration=duration,.count=count,.radius=radius,.size=size,.speed=speed,.gravity=gravity,.from=source_vfx_color(hue,false,alpha),.to=source_vfx_color(hue,true,0),.seed=v->seed};
}
static LeafEmitter smoke(const SourceVfxEvent*v,Vec3 p,unsigned count,float r,float size,float speed,float alpha){return (LeafEmitter){.kind=LEAF_SMOKE,.origin=p,.start=v->born,.duration=v->life,.count=count,.radius=r,.size=size,.speed=speed,.from=RGBA(.62f,.60f,.66f,alpha),.to=RGBA(.25f,.24f,.30f,0),.seed=v->seed+3};}
unsigned source_vfx_emitters(const SourceVfxEvent*v,float now,float ground_y,float target_ground_y,LeafEmitter out[SOURCE_VFX_EMITTERS]){
    if(!v||!v->active||v->life<=0||now<v->born||now>=v->born+v->life)return 0;
    float age=now-v->born,e=clampf(age/v->life,0,1),s=v->size,life=v->life;
    Vec3 o=v->origin,b=v->target,g=V3(o.x,ground_y,o.z),mid=vmul(vadd(o,b),.5f);SourceVfxKind kind=(SourceVfxKind)v->kind;SourceVfxHue h=(SourceVfxHue)v->hue;unsigned n=0;
    if(kind==SV_BURST){if(h==SV_FIRE_HUE)kind=SV_FIRE;else if(h==SV_TIDE)kind=SV_WATER;else if(h==SV_FROST)kind=SV_FRACTURE;}
#define SP(K,P,N,R,S,V,G,H,A,D) out[n++]=spray(v,K,P,N,R,S,V,G,H,A,D)
#define SM(P,N,R,S,V,A) out[n++]=smoke(v,P,N,R,S,V,A)
    switch(kind){
    case SV_BURST:
        SP(LEAF_SPARK,o,(unsigned)nearbyintf(12+10*s),1.2f*s,.08f*(.6f+s),1.9f*s,-3,h,1,life);
        SP(LEAF_STREAK,o,(unsigned)nearbyintf(8+6*s),1,.05f,3.4f*s,-5,h,1,life);
        SP(LEAF_STAR,o,7,.8f*s,.13f*(.5f+s),1,0,h,1,1.3f*life);break;
    case SV_RING:if(h==SV_LEAF)SP(LEAF_PETAL,o,14,s*(.25f+.75f*ease(e)),.13f,-1,0,h,1,life);break;
    case SV_SHOCK:
        SP(LEAF_SPARK,lift(o,.2f),22,s,.12f,1.5f*s,-2,h,.9f,life);
        SP(LEAF_STREAK,lift(o,.3f),20,1,.06f,2.2f*s,-4,h,1,life);
        SM(o,12,.45f*s,.18f*(1+s),.9f,.4f);break;
    case SV_PILLAR:{float height=3.4f*s*smoothstep(0,.16f,e);
        SP(LEAF_STAR,lift(g,.5f*height),14,.9f*s,.16f,1,0,h,1,life);
        SP(LEAF_EMBER,lift(g,.2f),14,.5f*s,.09f,2.5f*s,0,h,1,life);break;}
    case SV_BOLT:SP(LEAF_STREAK,b,12,1,.05f,2.5f*s,-5,h,1,life);SP(LEAF_SPARK,o,6,.4f*s,.07f,1.2f*s,-2,h,1,life);break;
    case SV_SLASH:SP(LEAF_STREAK,o,10,1,.05f,3*s,-4,h,1,life);break;
    case SV_HEAL:SP(LEAF_PETAL,lift(o,1.4f),26,1.1f,.12f,-2.2f,0,h,1,life);SP(LEAF_STAR,o,12,1.1f,.15f,1,0,h,1,life);break;
    case SV_SIGIL:SP(LEAF_GLYPH,o,8,.7f*s,.24f,1.4f,0,h,1,life);break;
    case SV_FISSURE:{Vec3 a=lift(g,.15f),z=V3(b.x,target_ground_y+.15f,b.z);float len=vlen(vsub(a,z));mid=vmul(vadd(a,z),.5f);
        SP(LEAF_SPARK,mid,30,.5f*len,.13f,1.4f,-3,h,.9f,life);SP(LEAF_EMBER,mid,24,.5f*len,.1f,2,0,h,1,life);SM(mid,14,.5f*len,.45f,1.1f,.4f);break;}
    case SV_RUNES:SP(LEAF_GLYPH,lift(g,.12f),16,.85f*s,.28f,2,0,h,1,life);SP(LEAF_STAR,lift(g,.12f),12,.9f*s,.14f,1,0,h,1,life);break;
    case SV_FIRE:{s=fminf(3,s);g=lift(g,.065f);float height=s*(.22f+.95f*smoothstep(0,.16f,e))*(1-.44f*smoothstep(.48f,1,e));
        SP(LEAF_FLAME,lift(g,.12f),6,.33f*s,.10f,.95f*s,0,SV_FIRE_HUE,.47f,life);SP(LEAF_EMBER,lift(g,.24f),17,.40f*s,.038f,1.7f*s,0,h,1,life);SM(lift(g,height*.71f),7,.28f*s,.24f,1.3f,.26f);break;}
    case SV_WATER:{s=fminf(4.5f,s);float r=s*(.22f+.82f*ease(e));SP(LEAF_DROPLET,lift(g,.28f),21,.68f*r,.075f,1.2f+.38f*s,-6,SV_TIDE,.72f,life);break;}
    case SV_ICE:{s=fminf(2.5f,s);float r=s*(.25f+.53f*fmaxf(.04f,smoothstep(0,.26f,e)));SP(LEAF_ICEFLAKE,lift(g,.97f),28,r,.14f,1.4f,0,SV_FROST,1,life);break;}
    case SV_FRACTURE:s=fminf(2.5f,s);SP(LEAF_ICEFLAKE,o,36,.8f*s,.16f,2.2f,0,SV_FROST,1,life);SP(LEAF_STREAK,o,14,.7f,.05f,3,-5,SV_FROST,1,life);break;
    case SV_STEAM:s=fminf(3,s);SP(LEAF_SMOKE,lift(g,.62f),16,.8f*s,.25f,2.3f,0,SV_STEAM_HUE,.38f,life);SP(LEAF_DROPLET,lift(g,.52f),9,.5f,.07f,1.2f,-3.5f,SV_TIDE,1,life);SP(LEAF_EMBER,lift(g,.12f),10,.5f,.075f,1.6f,0,SV_FIRE_HUE,1,life);break;
    case SV_TEMPEST:s=fminf(3.2f,s);SP(LEAF_SMOKE,lift(g,.07f+2.7f+.45f*s),16,.55f*s,.35f,.6f,0,SV_INK,.5f,life);SP(LEAF_STREAK,o,25,.9f,.06f,3.4f,-3.5f,SV_STORM,1,life);break;
    default:break;
    }
#undef SP
#undef SM
    return n;
}
static float flat_floor(const void *ctx,float x,float z){(void)x;(void)z;return *(const float*)ctx;}
static void ring(Mesh*m,Vec3 p,float r,float width,Color c,float glow,float melt,float seed,bool low){if(r<.01f||glow<=0)return;float y=p.y-.14f;leaf_shell_ring(m,p,fmaxf(0,r-width),r,flat_floor,&y,c,(LeafShellStyle){glow,melt,seed,0},low);}
static void shape(Mesh*m,const char*mesh,Vec3 p,Vec3 size,Color c,LeafShellStyle style){if(size.x<=0||size.y<=0||size.z<=0||style.glow<=0)return;const Mesh*unit=leaf_unit_mesh_cached(mesh);if(!unit)return;size_t first=m->count;mesh_append_pose(m,unit,(Transform){p,size,quat_axis(V3(0,1,0),0)},c);leaf_shell_style_range(m,first,style);}
static void shell_paint(Mesh*m,const SourceVfxEvent*v,float now,float floor,bool low,float light){
    float age=now-v->born,e=clampf(age/v->life,0,1),fade=(1-e)*light,s=v->size,r;Vec3 o=v->origin,g=V3(o.x,floor+.12f,o.z);Color a=source_vfx_color(v->hue,false,1),b=source_vfx_color(v->hue,true,1);float seed=v->seed*.01f;
    switch(v->kind){
    case SV_CLAW:{r=s*(.88f+.22f*e);float yaw=atan2f(v->target.x-o.x,v->target.z-o.z),side=v->variant==1?-1:1;
        if(v->variant==2){ring(m,o,r,.16f*r,a,2*fade,e,seed,low);break;}
        size_t first=m->count;leaf_fx_crescent(m,o,yaw+side*lerpf(-.55f,.8f,e),r,LEAF_PI,.27f,.12f,side*.18f,e,a);leaf_shell_style_range(m,first,(LeafShellStyle){2*fade,e,seed,0});
        first=m->count;leaf_fx_crescent(m,o,yaw+side*lerpf(-.55f,.8f,e),r*1.1f,LEAF_PI,.40f,.12f,side*.18f,e,b);leaf_shell_style_range(m,first,(LeafShellStyle){1.3f*fade,e,seed,0});break;}
    case SV_SLASH:{float sweep=ease(fminf(1,3*e)),yaw=6.28f*leaf_unit(leaf_hash2((int)nearbyintf(10*v->seed),5)),tilt=-.9f+1.8f*leaf_unit(leaf_hash2((int)nearbyintf(10*v->seed),9));r=1.6f*s*(.55f+.45f*sweep);
        for(int i=0;i<(low?2:3);i++){float scale=i==1?.9f:i==2?1.2f:1;size_t first=m->count;leaf_fx_crescent(m,o,yaw+(i==1?LEAF_PI*.5f:0)-1.2f+2.6f*sweep,r*scale,LEAF_PI,i==2?.6f:.4f,.12f,tilt,e*e,i==2?b:a);leaf_shell_style_range(m,first,(LeafShellStyle){3.6f*fade*(i==1?.7f:i==2?.9f:1),e*e,seed,0});}break;}
    case SV_BURST:if(v->hue==SV_FIRE_HUE||v->hue==SV_TIDE||v->hue==SV_FROST)break;r=s*(.18f+.4f*ease(e));shape(m,"sphere",o,V3(r,r,r),a,(LeafShellStyle){1.4f*fade*(1-e),.7f*e*e,seed,.5f});break;
    case SV_RING:r=s*(.25f+.75f*ease(e));ring(m,o,r,r*.07f,a,1.55f*(1-smoothstep(.25f,1,e))*light,.75f*e,seed,low);break;
    case SV_SHOCK:r=s*ease(e);ring(m,o,r,.055f*r,a,3.2f*fade,.7f*e,seed,low);ring(m,o,.7f*r,.14f*r,b,2*fade*(1-e),.9f*e,seed+.1f,low);if(!low)shape(m,"dome",o,V3(.85f*r,.35f*r,.85f*r),a,(LeafShellStyle){1.6f*fade*(1-e),.8f*e,seed+.2f,1});break;
    case SV_PILLAR:{float h=3.4f*s*smoothstep(0,.16f,e),w=.34f*s*(1-.72f*e);ring(m,g,s*(.35f+.60f*ease(e)),.055f*s,a,1.15f*fade,.55f*e,seed,low);shape(m,"cylinder",lift(g,h*.5f),V3(w,h*.5f,w),a,(LeafShellStyle){1.05f*fade,.6f*e*e,seed,.9f});shape(m,"cylinder",lift(g,h*.5f),V3(.35f*w,h*.5f,.35f*w),b,(LeafShellStyle){1.45f*fade,.7f*e,seed+.1f,0});break;}
    case SV_HEAL:ring(m,g,1.6f*(1-.4f*e),.07f,a,2*fade,.7f*e,seed,low);break;
    case SV_SIGIL:r=s*.95f*(.5f+.5f*ease(e));ring(m,o,r,.08f*r,a,2.2f*fade,.7f*e,seed,low);for(int k=0;k<6;k++){float theta=age*3+k*LEAF_TAU/6;leaf_shell_gem(m,vadd(o,V3(.9f*s*cosf(theta),0,.9f*s*sinf(theta))),V3(.11f,.11f,.11f),theta,a,(LeafShellStyle){3*fade,0,seed,.5f});}break;
    case SV_DOME:r=s*(.6f+.6f*ease(e));shape(m,"sphere",o,V3(r,r,r),b,(LeafShellStyle){.95f*fade,.8f*e,seed,1});ring(m,g,s*1.6f*ease(e),.08f*s,a,2.6f*fade,.8f*e,seed,low);break;
    case SV_RUNES:r=s*ease(fminf(1,4*e));ring(m,g,1.08f*r,.035f*r,a,2.16f*(1-e*e)*light,.6f*e*e,seed,low);ring(m,lift(g,.02f),.6f*r,.045f*r,b,1.92f*(1-e*e)*light,.5f*e,seed,low);break;
    case SV_ICE:case SV_FRACTURE:leaf_shell_snow(m,g,s,flat_floor,&floor,a,(LeafShellStyle){1.2f*fade,.68f*e,seed,0});break;
    default:break;
    }
}
void source_vfx_paint(const Game*g,LeafVfxPass*pass,Mesh*shell,Mesh*alpha,Mesh*add,Vec3 focus,bool reduced){
    if(!g||!g->terrain->reference_grid||!pass)return;
    unsigned shown=0,limit=pass->particles.low?8:24;
    /* Stable nearest-first ordering; at most 72 comparisons per selected event. */
    bool used[SOURCE_VFX_CAPACITY]={0};for(unsigned j=0;j<limit;j++){
        int best=-1;float d=pass->range;
        for(int i=0;i<SOURCE_VFX_CAPACITY;i++){const SourceVfxEvent*v=g->source_vfx+i;if(used[i]||!v->active||g->time<v->born||g->time>=v->born+v->life)continue;float q=xzdist(focus,v->origin);if(q<d){d=q;best=i;}}
        if(best<0)break;used[best]=true;const SourceVfxEvent*v=g->source_vfx+best;float floor=terrain_height(g->terrain,v->origin.x,v->origin.z),end=terrain_height(g->terrain,v->target.x,v->target.z);
        shell_paint(shell,v,g->time,floor,pass->particles.low,reduced?.40f:1);shown++;
        LeafEmitter emit[SOURCE_VFX_EMITTERS];unsigned n=source_vfx_emitters(v,g->time,floor,end,emit);
        for(unsigned i=0;i<n&&pass->particles.remaining;i++){LeafEmitter*e=emit+i;if(reduced){e->from.a*=.4f;e->to.a*=.4f;}leaf_emitter_paint(e->kind==LEAF_SMOKE||e->kind==LEAF_PETAL?alpha:add,&pass->particles,e,g->time);}
    }
    (void)shown;
}
float source_vfx_flash(const Game*g,Color*color){float best=0;SourceVfxHue hue=SV_SPARK;
    for(int i=0;i<SOURCE_VFX_CAPACITY;i++){const SourceVfxEvent*v=g->source_vfx+i;if(!v->active||v->kind!=SV_FLASH||g->time<v->born||g->time>=v->born+v->life)continue;float value=v->size*(1-(g->time-v->born)/v->life);if(value>best){best=value;hue=(SourceVfxHue)v->hue;}}
    if(color)*color=source_vfx_color(hue,false,1);return best;
}
static void volume_emit(Mesh*out,LeafVolumeKind kind,Vec3 p,Vec3 scale,float yaw,Color tint,float phase,float seed,bool low){
    leaf_volume_emit_shader(out,&(LeafVolumeInstance){kind,leaf_volume_upright(p,yaw),scale,tint,phase,seed,low},kind==FX_FLAME_A||kind==FX_FLAME_B?3:kind==FX_ICE?2:kind>=FX_BOLT_0?4:kind==FX_POOL||kind==FX_WAVE||kind==FX_FOAM||kind==FX_DROPLET?1:0);
}
void source_vfx_volumes(const Game*g,Mesh*out,Vec3 focus,bool low,bool reduced){unsigned count=0;
    for(int i=0;i<SOURCE_VFX_CAPACITY&&count<(low?6u:16u);i++){const SourceVfxEvent*v=g->source_vfx+i;float age=g->time-v->born;if(!v->active||age<0||age>=v->life||xzdist(focus,v->origin)>45)continue;SourceVfxKind kind=(SourceVfxKind)v->kind;float e=age/v->life,fade=(1-smoothstep(.25f,1,e))*(reduced?.4f:1),s=v->size,seed=v->seed;Vec3 o=v->origin,gnd=V3(o.x,terrain_height(g->terrain,o.x,o.z),o.z);if(kind==SV_BURST){if(v->hue==SV_FIRE_HUE)kind=SV_FIRE;else if(v->hue==SV_TIDE)kind=SV_WATER;else if(v->hue==SV_FROST)kind=SV_FRACTURE;}
        switch(kind){
        case SV_FIRE:{s=fminf(3,s);float h=s*(.22f+.95f*smoothstep(0,.16f,e))*(1-.44f*smoothstep(.48f,1,e)),phase=1.7f*age;gnd.y+=.065f;
            for(int j=0;j<(low?3:5);j++){float a=j*2.39996f,rad=j?.44f*s*(.64f+.32f*leaf_unit(leaf_hash2(j,17))):0,pulse=.68f+.25f*sinf(phase*8+j*2.1f),height=h*(j?.32f+pulse:1.16f);Vec3 p=vadd(gnd,V3(rad*cosf(a),0,rad*sinf(a)));volume_emit(out,j%2?FX_FLAME_B:FX_FLAME_A,p,V3(fmaxf(.025f,.62f*h),fmaxf(.025f,height),fmaxf(.025f,.51f*h)),a,RGBA(1,.38f,.13f,.94f*fade),phase,j,low);}
            volume_emit(out,FX_FLAME_B,vadd(gnd,V3(.015f,.02f,0)),V3(fmaxf(.025f,.35f*h),fmaxf(.025f,.74f*h),fmaxf(.025f,.30f*h)),.5f,RGBA(1,.98f,.35f,.94f*fade),phase,8,low);count++;break;}
        case SV_WATER:{s=fminf(4.5f,s);gnd.y+=.08f;float r=s*(.22f+.82f*ease(e)),h=fmaxf(.025f,s*(.035f+.87f*sinf(LEAF_PI*powf(e,.68f)))),grow=smoothstep(0,.13f,e);volume_emit(out,FX_POOL,gnd,V3(r,.55f,r),.2f,RGBA(.075f,.34f,.61f,.74f*fade*grow),age,seed,low);volume_emit(out,FX_WAVE,lift(gnd,.04f),V3(r,h,r),.14f*seed,RGBA(.12f,.49f,.84f,.98f*fade*grow),age,seed,low);volume_emit(out,FX_FOAM,lift(gnd,.04f),V3(r,h,r),.14f*seed,RGBA(.77f,.91f,1,.88f*fade*grow),age,seed,low);count++;break;}
        case SV_BOLT:case SV_TEMPEST:{Vec3 a=o,b=v->target;if(kind==SV_TEMPEST){a=lift(gnd,.07f+2.7f+.45f*fminf(3.2f,s));b=o;}Vec3 d=vsub(b,a);float len=vlen(d);if(len<.025f)break;float side=fminf(len,1.2f+.26f*len);Color c=source_vfx_color(v->hue,false,kind==SV_BOLT?.92f*(1-e):fade);LeafVolumeKind k=(LeafVolumeKind)(FX_BOLT_0+((int)nearbyintf(seed)+(int)floorf(age*16))%3);leaf_volume_emit_shader(out,&(LeafVolumeInstance){k,leaf_volume_along(a,d),V3(side,len,side),c,age,seed,low},4);count++;break;}
        case SV_ICE:{s=fminf(2.5f,s);gnd.y+=.07f;float grow=fmaxf(.04f,smoothstep(0,.26f,e)),r=s*(.25f+.53f*grow);for(int j=0;j<(low?2:4);j++){float a=j*LEAF_TAU/4+.2f*seed,h=s*grow*(.45f+.45f*leaf_unit(leaf_hash2(j,13)));volume_emit(out,FX_ICE,vadd(gnd,V3(.78f*r*cosf(a),0,.78f*r*sinf(a))),V3(fmaxf(.015f,.52f*s*fade),fmaxf(.025f,h*(.35f+.65f*fade)),fmaxf(.015f,.52f*s*fade)),a,RGBA(.36f,.75f,.95f,.86f),age,seed,low);}count++;break;}
        default:break;
        }
    }
}
