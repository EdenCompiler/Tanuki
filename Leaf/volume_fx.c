#include "volume_fx.h"
#include "forge.h"
/* Source: leaf/fxgeo.lisp volume-loft, volume-sweep and catalogue. */
static Mesh cache[FX_VOLUME_COUNT][2];
static const float golden=2.399963f;
static uint8_t volume_byte(float v);
static void chart_uv(Mesh*m,size_t start,int nu,int nv){for(int j=0;j<nv;j++)for(int i=0;i<nu;i++){int x[]={i,i,i+1,i,i+1,i+1},y[]={j,j+1,j+1,j,j+1,j};for(int n=0;n<6;n++){Vertex*v=m->v+start++;v->optics[0]=volume_byte((float)x[n]/nu);v->optics[1]=volume_byte((float)y[n]/nv);}}}
typedef struct {LeafVolumeKind kind;float phase;unsigned seed;int branch;} Profile;
static float crest(float a){
    return .42f+.37f*powf(.5f+.5f*sinf(4*a+.7f),1.18f)+.09f*sinf(7*a+1.3f);
}
static float zig(float v,float amp,unsigned seed,int phase){
    float q=9*v,f=q-floorf(q);int i=(int)floorf(q);
    float x=2*leaf_unit(leaf_hash2((int)seed+i,phase))-1;
    float y=2*leaf_unit(leaf_hash2((int)seed+i+1,phase))-1;
    return amp*sinf(LEAF_PI*v)*lerpf(x,y,f);
}
static Vec3 bolt_main(float v,unsigned seed){return V3(zig(v,.14f,seed,11),v,zig(v,.12f,seed,29));}
static Vec3 path(float v,const Profile *p){
    if(p->kind==FX_WIND){
        float a=4.6f*v,r=.12f+.82f*powf(fmaxf(0,v),1.42f);
        return V3(r*cosf(a),v,r*sinf(a));
    }
    if(p->branch<0)return bolt_main(v,p->seed);
    float h=.23f+.22f*p->branch,a=p->seed*.37f+p->branch*2.1f;
    return vadd(bolt_main(h,p->seed),V3(cosf(a)*.34f*v,.22f*v,sinf(a)*.34f*v+zig(v,.06f,p->seed,53)));
}
static Vec3 sweep(float u,float v,const Profile *p){
    v=clampf(v,0,1);float a=LEAF_TAU*u;
    Vec3 center=path(v,p),tangent=vunit(vsub(path(fminf(1,v+.002f),p),path(fmaxf(0,v-.002f),p)));
    Vec3 ref=fabsf(tangent.z)>.93f?V3(1,0,0):V3(0,0,1);
    Vec3 x=vunit(vcross(tangent,ref)),z=vunit(vcross(x,tangent));
    float r=p->kind==FX_WIND?.115f*powf(fmaxf(0,sinf(LEAF_PI*v)),.54f):
        p->branch<0?.034f*(.25f+.75f*sinf(LEAF_PI*v)):.02f*(1-v);
    return vadd(center,vadd(vmul(x,r*cosf(a)),vmul(z,r*sinf(a)*(p->kind==FX_WIND?.5f:1))));
}
static Vec3 profile(float u,float h,void *ctx){
    Profile *p=ctx;
    h=clampf(h,0,1);
    float a=u*LEAF_TAU,b=h*LEAF_TAU,hump=fmaxf(0,sinf(LEAF_PI*h)),rx=0,rz=0,cx=0,cz=0;
    switch(p->kind){
    case FX_FLAME_A:case FX_FLAME_B:{
        float waist=.74f+.16f*sinf(11*h+p->phase)+.10f*cosf(3*a+8*h+p->phase);
        float r=.49f*powf(hump,.52f)*powf(1-h,.65f)*waist,bend=h*h*(.18f+.10f*sinf(p->phase));
        rx=r*(1+.12f*cosf(2*a));rz=r*.60f*(1+.14f*sinf(3*a+9*h));
        cx=bend*sinf(p->phase+3.5f*h);cz=bend*cosf(p->phase+3*h);break;
    }
    case FX_DROPLET:case FX_COMET:
        rx=rz=.39f*powf(hump,.8f)*(1.22f-.83f*h);cx=p->kind==FX_COMET?.14f*h*h:0;break;
    case FX_VAPOR:{
        float r=.63f*hump*(1+.19f*sinf(4*a+10*h)+.12f*cosf(7*a+16*h));
        rx=rz=r;cx=.18f*sinf(7*h)*h;cz=.10f*cosf(7*h)*h;break;
    }
    case FX_WAVE:{
        float y=.5f*(1-cosf(b));
        float r=.19f+.76f*y+.13f*sinf(LEAF_PI*y)+.11f*powf(y,6)+.039f*sinf(b)+.055f*y*sinf(4*a+2.7f);
        return V3(r*cosf(a),.018f+crest(a)*powf(y,1.64f)+.02f*sinf(b),r*sinf(a));
    }
    case FX_FOAM:{
        float r=1.06f+.055f*sinf(4*a+2.7f)+.018f*cosf(b);
        return V3(r*cosf(a),.018f+crest(a)+.022f*sinf(b),r*sinf(a));
    }
    case FX_POOL:{
        float r=hump*(.88f+.10f*sinf(5*a)+.05f*cosf(9*a));
        return V3(r*cosf(a),.07f+.07f*cosf(LEAF_PI*h)+.016f*sinf(12*r)*hump,r*sinf(a));
    }
    case FX_LEAF:
        rx=.45f*powf(hump,.82f);rz=.13f*rx;cx=.14f*h*h;cz=.21f*h*h;break;
    case FX_WIND:case FX_BOLT_0:case FX_BOLT_1:case FX_BOLT_2:return sweep(u,h,p);
    default:break;
    }
    return V3(cx+rx*cosf(a),h,cz+rz*sinf(a));
}
static Color pigment(Vec3 p,Vec3 n,float u,float v,void *ctx){
    (void)p;(void)n;Profile *s=ctx;
    if(s->kind==FX_WAVE){
        float h=.5f*(1-cosf(LEAF_TAU*v)),rim=smoothstep(.86f,.99f,h);
        return RGBA(lerpf(.28f,.92f,rim*(.9f+.1f*sinf(18*u))),lerpf(.73f,1,rim),1,lerpf(.92f,.62f,rim));
    }
    if(s->kind==FX_FOAM)return RGBA(.90f,1,1,.95f*smoothstep(-.62f,-.28f,sinf(LEAF_TAU*6*u+.55f)));
    if(s->kind==FX_LEAF)return RGB(lerpf(.40f,.83f,v),1,.30f+.18f*sinf(LEAF_TAU*u));
    return RGB(1,1,1);
}
static void flat_face(Mesh *m,Vec3 a,Vec3 b,Vec3 c,Vec3 center){
    Vec3 normal=vcross(vsub(b,a),vsub(c,a));
    if(vdot(normal,vsub(a,center))<0){Vec3 t=b;b=c;c=t;normal=vmul(normal,-1);}
    normal=vunit(normal);
    Vec3 v[]={a,b,c};Vertex out[3];
    for(int i=0;i<3;i++){float light=lerpf(.55f,1,clampf(v[i].y,0,1));out[i]=(Vertex){v[i],normal,RGB(light,light,lerpf(.60f,1,v[i].y))};}
    mesh_triangle(m,out[0],out[1],out[2]);
}
static Vec3 crystal_point(Vec3 p,float angle,float length,Vec3 offset,float tilt){
    Quat q=quat_axis(V3(-sinf(angle),0,cosf(angle)),tilt);
    Mat4 m=transform_matrix((Transform){offset,V3(length,length,length),q});
    return V3(m.m[0]*p.x+m.m[4]*p.y+m.m[8]*p.z+m.m[12],
              m.m[1]*p.x+m.m[5]*p.y+m.m[9]*p.z+m.m[13],
              m.m[2]*p.x+m.m[6]*p.y+m.m[10]*p.z+m.m[14]);
}
static void crystal(Mesh *m,int index){
    int sides=index?5:6;float a=golden*index,len=index?.38f+.42f*leaf_unit(leaf_hash2(index,19)):1;
    Vec3 off=index?V3(.34f*cosf(a),0,.34f*sinf(a)):V3(0,0,0);
    float tilt=index?.34f:0;
    Vec3 center=crystal_point(V3(0,.5f,0),a,len,off,tilt);
    Vec3 top=crystal_point(V3(0,1,0),a,len,off,tilt),bottom=off;
    for(int i=0;i<sides;i++){
        float u=LEAF_TAU*i/sides,v=LEAF_TAU*(i+1)/sides;
        Vec3 p=crystal_point(V3(.26f*cosf(u),.12f,.26f*sinf(u)),a,len,off,tilt);
        Vec3 q=crystal_point(V3(.26f*cosf(v),.12f,.26f*sinf(v)),a,len,off,tilt);
        Vec3 r=crystal_point(V3(.26f*cosf(v),.63f,.26f*sinf(v)),a,len,off,tilt);
        Vec3 s=crystal_point(V3(.26f*cosf(u),.63f,.26f*sinf(u)),a,len,off,tilt);
        flat_face(m,p,q,r,center);flat_face(m,p,r,s,center);
        flat_face(m,bottom,q,p,center);flat_face(m,top,s,r,center);
    }
}
const Mesh *leaf_volume_mesh(LeafVolumeKind kind,bool low){
    if(kind<0||kind>=FX_VOLUME_COUNT)return NULL;
    Mesh *m=&cache[kind][low];
    if(m->count&&!m->failed)return m;
    if(m->failed)mesh_free(m);
    Profile s={.kind=kind,.phase=kind==FX_FLAME_B?2.1f:0,.seed=(unsigned)(31+(kind-FX_BOLT_0)*23),.branch=-1};
    int u=20,v=18;
    switch(kind){
    case FX_FLAME_A:case FX_FLAME_B:u=v=24;break;
    case FX_WAVE:u=64;v=18;break;
    case FX_FOAM:u=64;v=8;break;
    case FX_POOL:u=40;v=14;break;
    case FX_WIND:u=12;v=34;break;
    case FX_LEAF:u=12;v=16;break;
    case FX_WARD: return forge_primitive(m,(ForgePrimitive){.kind=FORGE_ICOSAHEDRON,.size=V3(1,1,1),.color=RGB(1,1,1),.flat=true})?m:NULL;
    case FX_ICE:
        for(int i=0;i<(low?4:7);i++)crystal(m,i);
        return m->failed?NULL:m;
    case FX_BOLT_0:case FX_BOLT_1:case FX_BOLT_2:u=8;v=36;break;
    default:break;
    }
    if(low){u=u/2<5?5:u/2;v=v/2<4?4:v/2;}
    if(!mesh_parametric(m,profile,pigment,&s,u,v))return NULL;chart_uv(m,0,u,v);
    if(kind>=FX_BOLT_0&&kind<=FX_BOLT_2)for(int i=0;i<3;i++){
        s.branch=i;
        size_t start=m->count;if(!mesh_parametric(m,profile,NULL,&s,low?4:6,low?6:12))return NULL;chart_uv(m,start,low?4:6,low?6:12);
    }
    /* The pool's source parametric chart is explicitly flipped. Drop
       pole degeneracies once, and align all winding with its normals. */
    size_t write=0;
    for(size_t k=0;k+2<m->count;k+=3){
        Vertex a=m->v[k],b=m->v[k+1],c=m->v[k+2];
        Vec3 n=vcross(vsub(b.position,a.position),vsub(c.position,a.position));
        if(vdot(n,n)<1e-16f)continue;
        if(kind==FX_POOL){a.normal=vmul(a.normal,-1);b.normal=vmul(b.normal,-1);c.normal=vmul(c.normal,-1);}
        if(vdot(n,vadd(a.normal,vadd(b.normal,c.normal)))<0){Vertex q=b;b=c;c=q;}
        m->v[write++]=a;m->v[write++]=b;m->v[write++]=c;
    }
    m->count=write;
    return m;
}
LeafVolumeFrame leaf_volume_upright(Vec3 o,float yaw){
    return (LeafVolumeFrame){o,rotate_y(V3(1,0,0),yaw),V3(0,1,0),rotate_y(V3(0,0,1),yaw)};
}
LeafVolumeFrame leaf_volume_along(Vec3 o,Vec3 axis){
    Vec3 up=vunit(axis),ref=fabsf(up.z)>.92f?V3(1,0,0):V3(0,0,1);
    Vec3 right=vunit(vcross(up,ref));
    return (LeafVolumeFrame){o,right,up,vunit(vcross(right,up))};
}
static Vec3 basis(LeafVolumeFrame f,Vec3 p){return vadd(vadd(vmul(f.right,p.x),vmul(f.up,p.y)),vmul(f.forward,p.z));}
static Color shade_volume(const LeafVolumeInstance *i,Vertex v){
    Color t=i->tint,c=v.color;float h=clampf(v.position.y,0,1),phase=i->phase+i->time*5.2f;
    float noise=.5f+.5f*sinf(v.position.x*29+v.position.z*17-h*21+phase);
    float rim=1-fabsf(v.normal.z);
    if(i->kind==FX_FLAME_A||i->kind==FX_FLAME_B){
        float heat=clampf(.72f*noise+.28f*(1-h),0,1),core=smoothstep(.72f,.97f,t.g);
        Color edge=color_mix(RGB(.65f,.025f,.008f),RGB(.97f,.26f,.02f),heat);
        Color hot=color_mix(RGB(.96f,.32f,.028f),RGB(1,.78f,.16f),heat);
        c=color_mix(edge,hot,core);c.a=t.a*(.49f+.48f*noise)*(1-.38f*rim)*(1-.68f*smoothstep(.75f,1,h));
    } else if(i->kind==FX_VAPOR){
        c=color_mix(RGB(.43f,.48f,.49f),RGB(.89f,.91f,.88f),noise);
        c.a=t.a*powf(fmaxf(0,sinf(LEAF_PI*h)),.6f)*(.23f+.57f*noise)*(1-.45f*rim);
    } else if(i->kind==FX_DROPLET||i->kind==FX_COMET||i->kind==FX_POOL){
        float light=clampf(.55f+.45f*vdot(v.normal,V3(-.48f,.82f,.36f)),0,1);
        float glint=powf(fmaxf(0,vdot(v.normal,V3(-.29f,.46f,.84f))),16);
        c=color_mix(shade(t,.32f+.56f*light),RGB(.56f,.90f,.99f),clampf(.78f*glint+.16f*rim*rim+.07f*noise,0,1));
        c.a=t.a*(.62f+.19f*rim+.19f*glint);
    } else {
        c=RGBA(c.r*t.r,c.g*t.g,c.b*t.b,c.a*t.a);
        if(i->kind==FX_WIND)c.a*=smoothstep(0,.16f,h)*(1-smoothstep(.65f,1,h));
    }
    return c;
}
static uint8_t volume_byte(float v){return (uint8_t)lroundf(clampf(v,0,1)*255);}
static bool volume_emit(Mesh *out,const LeafVolumeInstance *i,bool shader,unsigned family){
    if(!out||!i||i->scale.x<=0||i->scale.y<=0||i->scale.z<=0||i->tint.a<=0)return false;
    const Mesh *src=leaf_volume_mesh(i->kind,i->low);
    if(!src)return false;
    for(size_t k=0;k+2<src->count;k+=3){
        Vertex v[3];
        for(int j=0;j<3;j++){
            v[j]=src->v[k+j];Vec3 p=v[j].position,n=v[j].normal;
            if(shader){
                /* UV on the canonical object, not the deformed world. */
                float u=(float)v[j].optics[0]/255,h=(float)v[j].optics[1]/255;Color tint=i->tint;
                tint.r*=v[j].color.r;tint.g*=v[j].color.g;tint.b*=v[j].color.b;tint.a*=v[j].color.a;v[j].color=tint;
                v[j].surface[0]=volume_byte(family*.25f);
                v[j].surface[1]=volume_byte(fmodf(fmaxf(0,i->time),8)/8);
                v[j].surface[2]=volume_byte(fmodf(fmaxf(0,i->phase),16)/16);
                v[j].surface[3]=255;
                v[j].optics[0]=volume_byte(u);v[j].optics[1]=volume_byte(h);
            }else v[j].color=shade_volume(i,v[j]);
            if(i->kind==FX_FLAME_A||i->kind==FX_FLAME_B){
                float h=clampf(p.y,0,1),phase=i->time,seed=i->phase;
                p.x+=h*h*.19f*sinf(phase*8.4f+seed+h*6);
                p.z+=h*h*.13f*cosf(phase*6.2f+seed*1.7f+h*5);
                p.y*=.91f+.13f*sinf(phase*6.3f+seed);
            }
            p=V3(p.x*i->scale.x,p.y*i->scale.y,p.z*i->scale.z);
            n=V3(n.x/i->scale.x,n.y/i->scale.y,n.z/i->scale.z);
            v[j].position=vadd(i->frame.origin,basis(i->frame,p));v[j].normal=vunit(basis(i->frame,n));
        }
        mesh_triangle(out,v[0],v[1],v[2]);
    }
    return !out->failed;
}
bool leaf_volume_emit(Mesh *out,const LeafVolumeInstance *i){return volume_emit(out,i,false,0);}
bool leaf_volume_emit_shader(Mesh *out,const LeafVolumeInstance *i,unsigned family){return volume_emit(out,i,true,family);}
bool leaf_volume_paint(Mesh *pigment,Mesh *material,const LeafVolumeInstance *i){
    if(!i)return false;
    if(!material)return leaf_volume_emit(pigment,i);
    unsigned family;
    switch(i->kind){
        case FX_FLAME_A:case FX_FLAME_B: family=3;break;
        case FX_DROPLET:case FX_WAVE:case FX_FOAM:case FX_POOL: family=1;break;
        case FX_ICE: family=2;break;
        case FX_BOLT_0:case FX_BOLT_1:case FX_BOLT_2: family=4;break;
        case FX_VAPOR:case FX_WIND: family=0;break;
        default:return leaf_volume_emit(pigment,i);
    }
    return leaf_volume_emit_shader(material,i,family);
}
void leaf_volume_release(void){for(int k=0;k<FX_VOLUME_COUNT;k++)for(int d=0;d<2;d++)mesh_free(&cache[k][d]);}
