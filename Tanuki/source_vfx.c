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
/* Source energy strands use camera-facing ribbons with a tapered width.
   Build only bounded strip triangles, retaining the canonical centreline. */
static void strand(Mesh*m,const Vec3*p,const float*w,int n,Vec3 eye,float width,Color c,float glow){
    if(n<2||width<=0||glow<=0)return;Vec3 left[64],right[64];if(n>64)return;c.a=clampf(glow*.45f,0,1);
    for(int j=0;j<n;j++){Vec3 tangent=vunit(vsub(p[j<n-1?j+1:j],p[j>0?j-1:j])),side=vunit(vcross(tangent,vsub(eye,p[j])));if(vlen(side)<.01f)side=vunit(vcross(tangent,V3(0,1,0)));side=vmul(side,.5f*width*w[j]);left[j]=vsub(p[j],side);right[j]=vadd(p[j],side);}
    for(int j=0;j<n-1;j++){Vec3 normal=vunit(vsub(eye,p[j]));Vertex a={left[j],normal,c},b={right[j],normal,c},d={left[j+1],normal,c},e={right[j+1],normal,c};mesh_triangle(m,a,b,d);mesh_triangle(m,b,e,d);}
}
static Vec3 strand_transform(LeafVolumeFrame f,Vec3 s,Vec3 p){return vadd(f.origin,vadd(vmul(f.right,s.x*p.x),vadd(vmul(f.up,s.y*p.y),vmul(f.forward,s.z*p.z))));}
static LeafVolumeFrame source_aim(Vec3 p,Vec3 dir);
static void curl(Mesh*m,Vec3 pos,float yaw,Vec3 scale,Vec3 eye,float width,Color c,float glow,bool low,int type){
    int n=(type==0?48:30)/(low?2:1);Vec3 p[64];float w[64];
    for(int j=0;j<=n;j++){float u=(float)j/n,a=(type==0?2.2f:type==1?1.5f:.75f)*LEAF_TAU*u,r=type==0?1:lerpf(.46f,1,u),y=type==0?u:.68f*u*u;p[j]=strand_transform(leaf_volume_upright(pos,yaw),scale,V3(r*cosf(a),y,r*sinf(a)));w[j]=sinf(LEAF_PI*u)*(type==0?.9f:.25f+.75f*u);}
    strand(m,p,w,n+1,eye,width,c,glow);
}
static void rays(Mesh*m,Vec3 p,float reach,Vec3 eye,float width,Color c,float glow,bool low){
    int count=14;for(int i=0;i<count;i+=(low?2:1)){float y=1-2*(i+.5f)/count,r=sqrtf(fmaxf(0,1-y*y)),a=i*2.399963f,len=lerpf(.6f,1,leaf_unit(leaf_hash2(3,i)));Vec3 d=V3(r*cosf(a),y,r*sinf(a)),pts[4];float w[4];for(int k=0;k<4;k++){float u=k/3.f;pts[k]=vadd(p,vmul(d,reach*lerpf(.25f,len,u)));w[k]=1-powf(u,1.3f);}strand(m,pts,w,4,eye,width,c,glow);}
}
static void beam_strand(Mesh*m,Vec3 a,Vec3 b,Vec3 eye,int k,float width,Color c,float glow,bool low){Vec3 delta=vsub(b,a);float len=vlen(delta);if(len<.01f)return;LeafVolumeFrame f=source_aim(a,delta);int n=low?14:28;Vec3 p[29];float w[29];for(int j=0;j<=n;j++){float u=(float)j/n,phase=2.1f*k+(2.5f+k)*LEAF_TAU*u,env=sinf(LEAF_PI*u),amp=.03f+.012f*k;p[j]=strand_transform(f,V3(len,len,len),V3(amp*env*sinf(phase),u,amp*env*cosf(.7f*phase)));w[j]=.55f+.45f*env;}strand(m,p,w,n+1,eye,width,c,glow);}
static void painter_strands(Mesh*shell,Mesh*add,const SourceVfxEvent*v,float now,float floor,float end,Vec3 eye,bool low,float light){
    float age=now-v->born,e=age/v->life,fade=(1-e)*light,art=(1-smoothstep(.25f,1,e))*light,s=v->size,seed=v->seed,r;Vec3 o=v->origin,b=v->target,g=V3(o.x,floor+.12f,o.z);Color ca=source_vfx_color(v->hue,false,1),cb=source_vfx_color(v->hue,true,1);SourceVfxKind kind=v->kind;
    if(kind==SV_BURST){if(v->hue==SV_FIRE_HUE)kind=SV_FIRE;else if(v->hue==SV_TIDE)kind=SV_WATER;else if(v->hue==SV_FROST)kind=SV_FRACTURE;}
    switch(kind){
    case SV_BURST:rays(add,o,s*(.5f+1.1f*ease(e)),eye,.07f*s*(1-e),ca,2.6f*fade,low);break;
    case SV_RING:if(v->hue==SV_LEAF){r=s*(.25f+.75f*ease(e));curl(add,o,age*4.6f,V3(r,.42f,r),eye,.08f,ca,1.35f*art,low,1);curl(add,lift(o,.36f),2.1f+age*4.6f,V3(r,.4f,r),eye,.05f,ca,.75f*art,low,2);}break;
    case SV_SHOCK:{float y=o.y-.14f;leaf_glow_rune_ring(add,o,.8f*s*ease(e),2.5f*age,flat_floor,&y,cb,1.6f*fade,low);break;}
    case SV_PILLAR:{float h=fmaxf(.01f,3.4f*s*smoothstep(0,.16f,e)),w=.34f*s*(1-.72f*e);Vec3 foot=V3(o.x,floor,o.z);curl(add,foot,3*age,V3(.9f*w,h,.9f*w),eye,.06f*s,cb,2*fade,low,0);curl(add,foot,3.14f+3*age,V3(.9f*w,h,.9f*w),eye,.05f*s,ca,2*fade,low,0);float y=floor-.04f;leaf_glow_rune_ring(add,lift(foot,.1f),s*(.4f+.8f*e),1.8f*age,flat_floor,&y,cb,2.2f*fade,low);break;}
    case SV_BOLT:shape(shell,"sphere",b,V3(.19f*s,.19f*s,.19f*s),cb,(LeafShellStyle){2.4f*fade,.6f*e,seed*.01f,.6f});rays(add,b,.9f*s,eye,.05f*s,ca,2*fade,low);/* solid forked bolt is submitted in volume pass */break;
    case SV_BEAM:{int k=((int)nearbyintf(5*seed)+(int)floorf(age*9))%3;beam_strand(add,o,b,eye,k,.07f*s,cb,2.2f*fade,low);for(int j=0;j<6;j++){float u=fmodf(1.7f*age+j/6.f,1),r=.16f*s*sinf(LEAF_PI*u);shape(shell,"sphere",lift(vlerp(o,b,u),.3f*sinf(6*u)),V3(r,r,r),ca,(LeafShellStyle){3*fade,0,j*.01f,.4f});}break;}
    case SV_SLASH:rays(add,o,.7f*s,eye,.05f*s,ca,2.4f*fade,low);break;
    case SV_HEAL:{float h=fmaxf(.01f,2.4f*smoothstep(0,.25f,e));curl(add,g,2.2f*age,V3(.9f,h,.9f),eye,.07f,ca,2.4f*fade,low,0);curl(add,g,3.14f+2.2f*age,V3(.9f,h,.9f),eye,.06f,cb,2*fade,low,0);ring(shell,g,1.55f*(1-.28f*e),.035f,ca,.85f*fade,0,.4f,low);break;}
    case SV_STEAM:{s=fminf(3,s);r=s*(.18f+.82f*ease(e));ring(shell,g,r,.06f*r,ca,1.15f*art,.55f*e,.4f,low);ring(shell,lift(g,.08f),.65f*r,.06f*r,source_vfx_color(SV_FIRE_HUE,false,1),.6f*art,.6f*e,.4f,low);for(int j=0;j<3;j++)curl(add,lift(g,e*1.3f),2*age+j*LEAF_TAU/3,V3(.6f*r,.5f+e,.6f*r),eye,.065f,ca,.63f*art,low,1);break;}
    case SV_TEMPEST:{s=fminf(3.2f,s);r=s*(.3f+.65f*ease(e));Vec3 top=lift(g,2.65f+.45f*s);ring(shell,lift(g,-.05f),r,.06f*r,ca,1.25f*art,.5f*e,.4f,low);for(int j=0;j<4;j++)curl(add,lift(top,-.1f*j),age*3+j*LEAF_TAU/4,V3(.7f*r,.45f,.7f*r),eye,.075f,ca,.85f*art,low,1);break;}
    case SV_FISSURE:o.y=floor+.15f;b.y=end+.15f;beam_strand(add,o,b,eye,1,.32f*s,cb,3.36f*fade,low);beam_strand(add,o,b,eye,2,.13f*s*(1-.5f*e),ca,2.8f*fade,low);break;
    case SV_DOME:r=s*(.6f+.6f*ease(e));for(int j=0;j<6;j++){float a=1.5f*age+j*LEAF_TAU/6;leaf_shell_gem(shell,vadd(o,V3(.95f*r*cosf(a),.3f*sinf(3*a),.95f*r*sinf(a))),V3(.12f,.12f,.12f),3*a,ca,(LeafShellStyle){2.4f*fade,0,j*.01f,.6f});}break;
    case SV_RUNES:{float grow=ease(fminf(1,4*e)),glow=2.4f*(1-e*e)*light,y=floor-.02f;leaf_glow_rune_ring(add,g,s*grow,.8f*age,flat_floor,&y,ca,glow,low);leaf_glow_rune_ring(add,lift(g,.02f),.6f*s*grow,-1.3f*age,flat_floor,&y,cb,.8f*glow,low);break;}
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
        shell_paint(shell,v,g->time,floor,pass->particles.low,reduced?.40f:1);painter_strands(shell,add,v,g->time,floor,end,pass->eye,pass->particles.low,reduced?.40f:1);shown++;
        LeafEmitter emit[SOURCE_VFX_EMITTERS];unsigned n=source_vfx_emitters(v,g->time,floor,end,emit);
        for(unsigned i=0;i<n&&pass->particles.remaining;i++){LeafEmitter*e=emit+i;if(reduced){e->from.a*=.4f;e->to.a*=.4f;}leaf_emitter_paint(e->kind==LEAF_SMOKE||e->kind==LEAF_PETAL?alpha:add,&pass->particles,e,g->time);}
    }
    (void)shown;
}
float source_vfx_flash(const Game*g,Color*color){float best=0;SourceVfxHue hue=SV_SPARK;
    for(int i=0;i<SOURCE_VFX_CAPACITY;i++){const SourceVfxEvent*v=g->source_vfx+i;if(!v->active||v->kind!=SV_FLASH||g->time<v->born||g->time>=v->born+v->life)continue;float value=v->size*(1-(g->time-v->born)/v->life);if(value>best){best=value;hue=(SourceVfxHue)v->hue;}}
    if(color)*color=source_vfx_color(hue,false,1);return best;
}
static LeafVolumeFrame source_turn(Vec3 p,float yaw,float tilt,Vec3 axis){
    LeafVolumeFrame f=leaf_volume_upright(p,yaw);
    Mat4 m=transform_matrix((Transform){V3(0,0,0),V3(1,1,1),quat_axis(axis,tilt)});
    Vec3 axes[3]={V3(m.m[0],m.m[1],m.m[2]),V3(m.m[4],m.m[5],m.m[6]),V3(m.m[8],m.m[9],m.m[10])};
    f.right=rotate_y(axes[0],yaw);f.up=rotate_y(axes[1],yaw);f.forward=rotate_y(axes[2],yaw);return f;
}
static LeafVolumeFrame source_aim(Vec3 p,Vec3 dir){
    float len=vlen(dir);Vec3 d=len>.00001f?vmul(dir,1/len):V3(0,1,0);
    Vec3 axis=vcross(V3(0,1,0),d);float a=acosf(clampf(d.y,-1,1));
    return source_turn(p,0,a,vlen(axis)>.0001f?axis:V3(1,0,0));
}
unsigned source_vfx_volume_items(const SourceVfxEvent*v,float now,float floor,bool low,LeafVolumeInstance out[SOURCE_VFX_VOLUMES]){
    if(!v||!v->active||v->life<=0||now<v->born||now>=v->born+v->life)return 0;
    SourceVfxKind kind=v->kind;float age=now-v->born,e=age/v->life,fade=1-smoothstep(.25f,1,e),s=v->size,seed=v->seed;
    Vec3 o=v->origin,gnd=V3(o.x,floor,o.z);unsigned n=0;
    if(kind==SV_BURST){if(v->hue==SV_FIRE_HUE)kind=SV_FIRE;else if(v->hue==SV_TIDE)kind=SV_WATER;else if(v->hue==SV_FROST)kind=SV_FRACTURE;}
#define ITEM(K,F,X,Y,Z,C,T,S) out[n++]=(LeafVolumeInstance){K,F,V3(X,Y,Z),C,T,S,low}
    switch(kind){
    case SV_FIRE:{s=fminf(3,s);float h=s*(.22f+.95f*smoothstep(0,.16f,e))*(1-.44f*smoothstep(.48f,1,e)),phase=1.7f*age;gnd.y+=.065f;
        for(int j=0;j<5;j++){float a=j*2.39996f,rad=j?.44f*s*(.64f+.32f*leaf_unit(leaf_hash2(j,17))):0,pulse=.68f+.25f*sinf(phase*8+j*2.1f),height=h*(j?.32f+pulse:1.16f);Vec3 p=vadd(gnd,V3(rad*cosf(a),0,rad*sinf(a)));
            ITEM(j%2?FX_FLAME_B:FX_FLAME_A,source_turn(p,a,.10f*sinf(a+phase),V3(0,0,1)),fmaxf(.025f,.62f*h),fmaxf(.025f,height),fmaxf(.025f,.51f*h),RGBA(1,.38f,.13f,.94f*fade),phase,j);}
        ITEM(FX_FLAME_B,leaf_volume_upright(vadd(gnd,V3(.015f,.02f,0)),.5f),fmaxf(.025f,.35f*h),fmaxf(.025f,.74f*h),fmaxf(.025f,.30f*h),RGBA(1,.98f,.35f,.94f*fade),phase,8);break;}
    case SV_WATER:{s=fminf(4.5f,s);gnd.y+=.08f;float r=s*(.22f+.82f*ease(e)),h=fmaxf(.025f,s*(.035f+.87f*sinf(LEAF_PI*powf(e,.68f)))),grow=smoothstep(0,.13f,e);
        ITEM(FX_POOL,leaf_volume_upright(gnd,.2f),r,.55f,r,RGBA(.075f,.34f,.61f,.74f*fade*grow),age,seed);
        ITEM(FX_WAVE,leaf_volume_upright(lift(gnd,.04f),.14f*seed),r,h,r,RGBA(.12f,.49f,.84f,.98f*fade*grow),age,seed);
        ITEM(FX_FOAM,leaf_volume_upright(lift(gnd,.04f),.14f*seed),r,h,r,RGBA(.77f,.91f,1,.88f*fade*grow),age,seed);
        for(int j=0;j<11;j++){float a=j*2.39996f,delay=.08f*leaf_unit(leaf_hash2(j,31)),u=clampf((e-delay)/(1-delay),0,1),travel=1.15f*r*(.79f+1.12f*u),h=.85f*s*fmaxf(.015f,(.53f+.25f*leaf_unit(leaf_hash2(j,15)))*4*u*(1-u)),k=.85f*s*(.105f+.055f*leaf_unit(leaf_hash2(j,11)));
            Vec3 p=vadd(gnd,V3(travel*cosf(a),h,travel*sinf(a))),vel=V3(-.95f*cosf(a),-2.5f*(.5f-u),-.95f*sinf(a));
            ITEM(FX_DROPLET,source_aim(p,vel),k,k*(1.3f+fabsf(.5f-u)),k,RGBA(.14f,.48f,.8f,.92f*fade*smoothstep(0,.10f,u)),e,j);}break;}
    case SV_HEAL:{float rise=2.4f*smoothstep(0,.25f,e);gnd.y+=.12f;for(int k=0;k<10;k++){float a=k*2.39996f+age*3,h=rise*fmodf(k/10.f+age*.55f,1);Vec3 p=vadd(gnd,V3(.82f*cosf(a),h,.82f*sinf(a)));ITEM(FX_LEAF,source_turn(p,a,.8f*sinf(a+age),V3(0,0,1)),.33f,.48f,.33f,RGBA(.65f,1,.54f,.85f*(1-e)),age,k);}break;}
    case SV_DOME:{float r=s*(.6f+.6f*ease(e));ITEM(FX_WARD,leaf_volume_upright(o,age*1.5f),r,r,r,source_vfx_color(v->hue,false,.38f*(1-e)),age,seed);break;}
    case SV_STEAM:{s=fminf(3,s);gnd.y+=.12f;float r=s*(.18f+.82f*ease(e));for(int k=0;k<4;k++){float a=k*2.39996f+age*1.8f,h=s*(.10f+.85f*e+.10f*k),sz=s*(.22f+.23f*e);Vec3 p=vadd(gnd,V3(.38f*r*cosf(a),h,.38f*r*sinf(a)));ITEM(FX_VAPOR,leaf_volume_upright(p,a),sz,1.7f*sz,sz,RGBA(.76f,.81f,.83f,.61f*fade),age,k);}break;}
    case SV_FRACTURE:{s=fminf(2.5f,s);gnd.y+=.07f;for(int k=0;k<4;k++){float a=k*1.63f+seed,d=s*(.25f+1.2f*e),sc=s*fmaxf(.03f,fade);Vec3 p=vadd(gnd,V3(d*cosf(a),s*sinf(LEAF_PI*e),d*sinf(a)));ITEM(FX_ICE,source_turn(p,a,age*6,V3(1,0,0)),.17f*sc,.36f*sc,.17f*sc,RGBA(.42f,.8f,1,fade),age,k);}break;}
    case SV_BOLT:case SV_TEMPEST:{Vec3 a=o,b=v->target;if(kind==SV_TEMPEST){a=lift(gnd,.07f+2.7f+.45f*fminf(3.2f,s));b=o;}Vec3 d=vsub(b,a);float len=fmaxf(.025f,vlen(d)),side=fminf(len,1.2f+.26f*len);Color c=source_vfx_color(v->hue,false,kind==SV_BOLT?.92f*(1-e):fade);if(kind==SV_TEMPEST)c=source_vfx_color(SV_STORM,false,fade);int idx=((int)nearbyintf(seed)+(int)floorf(age*16))%3;if(idx<0)idx+=3;ITEM((LeafVolumeKind)(FX_BOLT_0+idx),source_aim(a,d),side,len,side,c,age,seed);break;}
    default:break;
    }
#undef ITEM
    return n;
}
void source_vfx_volumes(const Game*g,Mesh*out,Vec3 focus,bool low,bool reduced){unsigned count=0;
    for(int i=0;i<SOURCE_VFX_CAPACITY&&count<(low?6u:16u);i++){const SourceVfxEvent*v=g->source_vfx+i;if(!v->active||xzdist(focus,v->origin)>45)continue;
        LeafVolumeInstance items[SOURCE_VFX_VOLUMES];unsigned n=source_vfx_volume_items(v,g->time,terrain_height(g->terrain,v->origin.x,v->origin.z),low,items);if(n)count++;
        for(unsigned j=0;j<n;j++){LeafVolumeInstance*q=items+j;if(reduced)q->tint.a*=.4f;unsigned family=q->kind==FX_FLAME_A||q->kind==FX_FLAME_B?3:q->kind==FX_ICE?2:q->kind>=FX_BOLT_0&&q->kind<=FX_BOLT_2?4:q->kind==FX_POOL||q->kind==FX_WAVE||q->kind==FX_FOAM||q->kind==FX_DROPLET?1:0;leaf_volume_emit_shader(out,q,family);}
    }
}
void source_vfx_toon(const Game*g,Mesh*out,Vec3 focus,bool low){
    unsigned count=0;
    for(int i=0;i<SOURCE_VFX_CAPACITY&&count<(low?6u:16u);i++){
        const SourceVfxEvent*v=g->source_vfx+i;if(!v->active||v->life<=0||g->time<v->born||g->time>=v->born+v->life||xzdist(focus,v->origin)>45)continue;
        SourceVfxKind kind=v->kind;if(kind==SV_BURST&&v->hue==SV_FROST)kind=SV_FRACTURE;if(kind!=SV_ICE&&kind!=SV_FRACTURE)continue;
        float age=g->time-v->born,e=age/v->life,fade=1-smoothstep(.25f,1,e),s=fminf(2.5f,v->size),seed=v->seed;
        Vec3 ground=V3(v->origin.x,terrain_height(g->terrain,v->origin.x,v->origin.z)+.07f,v->origin.z);
        if(kind==SV_ICE){
            float grow=fmaxf(.04f,smoothstep(0,.26f,e)),r=s*(.25f+.53f*grow);
            for(int k=0;k<4;k++){float a=k*LEAF_TAU/4+.2f*seed,h=s*grow*(.45f+.45f*leaf_unit(leaf_hash2(k,13)));Vec3 p=vadd(ground,V3(.78f*r*cosf(a),0,.78f*r*sinf(a)));
                LeafVolumeInstance q={FX_ICE,source_turn(p,a,.18f,V3(0,0,1)),V3(fmaxf(.015f,.52f*s*fade),fmaxf(.025f,h*(.35f+.65f*fade)),fmaxf(.015f,.52f*s*fade)),RGBA(.36f,.75f,.95f,1),age,seed,low};leaf_volume_emit(out,&q);}
        }else{
            static const Vec3 vertices[]={{1,0,0},{0,0,1},{-1,0,0},{0,0,-1},{0,1,0},{0,-1,0}};
            for(int k=0;k<9;k++){float a=k*2.39996f+seed,d=s*(.2f+1.2f*e),y=s*(.1f+(.55f+.45f*leaf_unit(leaf_hash2(k,82)))*sinf(LEAF_PI*e));
                Vec3 p=vadd(ground,V3(d*cosf(a),y,d*sinf(a)));LeafVolumeFrame f=source_turn(p,a+4.5f*age,age*5,V3(1,0,0));Vec3 scale=V3(fmaxf(.015f,.16f*s*fade),fmaxf(.02f,.38f*s*fade),fmaxf(.015f,.16f*s*fade));
                for(unsigned j=0;j<8;j++){Vec3 v[]={vertices[j%4],vertices[(j+1)%4],vertices[j<4?4:5]};Vertex tri[3];for(unsigned n=0;n<3;n++){Vec3 q=v[n];tri[n].position=vadd(p,vadd(vmul(f.right,q.x*scale.x),vadd(vmul(f.up,q.y*scale.y),vmul(f.forward,q.z*scale.z))));tri[n].color=RGB(.43f,.79f,.94f);}Vec3 normal=vcross(vsub(tri[1].position,tri[0].position),vsub(tri[2].position,tri[0].position));if(vdot(normal,vsub(tri[0].position,p))<0){Vertex tmp=tri[1];tri[1]=tri[2];tri[2]=tmp;normal=vmul(normal,-1);}tri[0].normal=tri[1].normal=tri[2].normal=vunit(normal);mesh_triangle(out,tri[0],tri[1],tri[2]);}
            }
        }count++;
    }
}
