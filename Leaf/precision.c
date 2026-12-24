#include "precision.h"
#include "organic.h"
#include "surface.h"
#include <stdlib.h>
#include <string.h>

/* Four independent normal/UV corners per creased face, six indices.
   Sampling the angular modulo exactly also welds the closing seam. */
bool precision_annular(LeafIndexedMesh *out,const LeafAnnularRing *p,size_t n,
                       unsigned segments,LeafRadialScale scale,void *user,Color color){
    if(!out||!p||n<3||n>64||segments<3||segments>512)return false;
    double area=0;
    for(size_t i=0;i<n;i++){
        LeafAnnularRing a=p[i],b=p[(i+1)%n];
        if(!isfinite(a.radius)||!isfinite(a.z)||a.radius<=0||
           hypotf(a.radius-b.radius,a.z-b.z)<1e-6f)return false;
        area+=(double)a.radius*b.z-(double)b.radius*a.z;
    }
    if(area>=-1e-8)return false; /* clockwise, outward-facing */
    size_t faces=n*segments;
    LeafIndexedMesh m={calloc(faces*4,sizeof *m.vertices),malloc(faces*6*sizeof *m.indices),faces*4,faces*6};
    Vec3 *points=malloc(faces*sizeof *points);
    if(!m.vertices||!m.indices||!points)goto fail;
    for(size_t i=0;i<n;i++)for(unsigned j=0;j<segments;j++){
        float a=LEAF_TAU*j/segments,r=p[i].radius*(scale?scale((unsigned)i,a,user):1);
        if(!isfinite(r)||r<=0)goto fail;
        points[i*segments+j]=V3(r*cosf(a),r*sinf(a),p[i].z);
    }
    for(size_t i=0;i<n;i++)for(unsigned j=0;j<segments;j++){
        size_t next=(i+1)%n,jn=(j+1)%segments,face=i*segments+j;
        Vec3 q[]={points[i*segments+j],points[next*segments+j],points[next*segments+jn],points[i*segments+jn]};
        Vec3 norm=vunit(vcross(vsub(q[1],q[0]),vsub(q[3],q[0])));
        if(vlen(norm)<.5f)goto fail;
        uint32_t v=(uint32_t)(face*4);
        for(unsigned k=0;k<4;k++){
            m.vertices[v+k].vertex=(Vertex){q[k],norm,color};
            m.vertices[v+k].uv=(LeafUV){(j+(k>=2))/(float)segments,(k==1||k==2)?1.f:0.f};
        }
        uint32_t idx[]={v,v+1,v+2,v,v+2,v+3};memcpy(m.indices+face*6,idx,sizeof idx);
    }
    free(points);
    if(!indexed_tangents(&m)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
fail:
    free(points);indexed_free(&m);return false;
}
typedef struct {LeafGearSpec spec;bool bevel;} GearScale;
static float gear_radial(unsigned i,float a,void *user){
    GearScale *g=user;
    if(g->bevel?(i<1||i>4):(i!=1&&i!=2))return 1;
    unsigned phase=(unsigned)lroundf(4*g->spec.teeth*a/LEAF_TAU)%4;
    return phase==0||phase==3?g->spec.root_ratio:1;
}
bool precision_gear(LeafIndexedMesh *out,LeafGearSpec s,Color color){
    if(!out||!isfinite(s.radius)||!isfinite(s.thickness)||!isfinite(s.bore)||!isfinite(s.bevel)||
       !isfinite(s.root_ratio)||s.teeth<6||s.teeth>96||s.radius<=0||
       s.root_ratio<.55f||s.root_ratio>.95f||s.bore<=0||s.bore>=s.radius*s.root_ratio*.7f||
       s.bevel<0||s.thickness<=2*s.bevel)return false;
    float h=.5f*s.thickness,b=fminf(s.bevel,.2f*s.thickness),r=s.radius,i=s.bore;
    if(i+b>=(r-b)*s.root_ratio)return false;
    GearScale scale={s,b>1e-6f};
    LeafAnnularRing rings[]={{i+b,h},{r-b,h},{r,h-b},{r,-h+b},{r-b,-h},{i+b,-h},{i,-h+b},{i,h-b}};
    LeafAnnularRing square[]={{i,h},{r,h},{r,-h},{i,-h}};
    return precision_annular(out,scale.bevel?rings:square,scale.bevel?8:4,4*s.teeth,gear_radial,&scale,color);
}
typedef struct {LeafFlutedSpec spec;Color color;} FlutedContext;
static Vec3 column_path(float u,void *user){FlutedContext *c=user;return V3(0,c->spec.height*u,0);}
static Vec3 column_section(float u,float a,void *user){
    LeafFlutedSpec s=((FlutedContext*)user)->spec;
    float end=fmaxf(1-smoothstep(0,.1f,u),smoothstep(.9f,1,u));
    float ring=.15f*end+.03f*cosf(LEAF_TAU*2*u);
    float r=s.radius*(1-s.taper*u)*(1+ring-(1-end)*s.depth*(.5f+.5f*cosf(s.flutes*a)));
    return V3(r*cosf(a),r*sinf(a),0);
}
static Color column_paint(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)p;(void)n;(void)u;(void)v;return ((FlutedContext*)user)->color;
}
bool precision_fluted(LeafIndexedMesh *out,LeafFlutedSpec s,Color color){
    if(!out||!isfinite(s.radius)||!isfinite(s.height)||!isfinite(s.depth)||!isfinite(s.taper)||
       s.radius<=0||s.height<=0||s.flutes<3||s.flutes>48||s.depth<=0||s.depth>=.38f||
       s.taper<0||s.taper>.6f||s.steps<4||s.steps>128||s.segments<s.flutes*3||s.segments>256)return false;
    FlutedContext c={s,color};Mesh mesh={0};
    bool ok=mesh_flex_sweep(&mesh,column_path,column_section,NULL,s.steps,s.segments,true,false,column_paint,&c)&&
        indexed_from_mesh(out,&mesh,NULL,LEAF_UV_CYLINDER,V3(0,0,0),V3(s.radius*2,s.height,s.radius*2));
    mesh_free(&mesh);return ok;
}
static bool valid_masonry(LeafMasonrySpec s){
    return isfinite(s.width)&&isfinite(s.height)&&isfinite(s.brick_width)&&isfinite(s.brick_height)&&
        isfinite(s.depth)&&isfinite(s.mortar)&&isfinite(s.bevel)&&s.width>0&&s.height>0&&s.depth>0&&
        s.brick_width>0&&s.brick_height>0&&s.mortar>=0&&s.bevel>=0&&
        s.brick_width>2*s.mortar&&s.brick_height>2*s.mortar&&
        s.width/s.brick_width<80&&s.height/s.brick_height<80;
}
bool precision_masonry_emit(Mesh *out,ModelRoot root,Vec3 center,LeafMasonrySpec s,Color color,bool detailed){
    if(!out||!valid_masonry(s)||!isfinite(root.scale)||root.scale<=0)return false;
    int rows=(int)ceilf(s.height/s.brick_height);
    for(int row=0;row<rows;row++){
        float y0=row*s.brick_height,y1=fminf(s.height,y0+s.brick_height);
        float offset=row%2?-.5f*s.brick_width:0;
        for(int col=0;;col++){
            float x0=offset+col*s.brick_width;if(x0>=s.width)break;
            float lo=fmaxf(0,x0),hi=fminf(s.width,x0+s.brick_width);
            float w=hi-lo-s.mortar,h=y1-y0-s.mortar;
            if(w<=s.mortar||h<=s.mortar)continue;
            float tone=.82f+.17f*leaf_unit(leaf_hash2((int32_t)(s.seed+(uint32_t)col),row));
            Color pigment=RGBA(color.r*tone,color.g*tone*.96f,color.b*tone*.92f,color.a);
            Vec3 at=vadd(center,V3((lo+hi-s.width)*.5f,(y0+y1-s.height)*.5f,0));
            float bevel=fminf(s.bevel,.2f*fminf(w,fminf(h,s.depth)));
            Vec3 half=vmul(V3(w*.5f,h*.5f,s.depth*.5f),root.scale);
            if(detailed&&bevel>0)mesh_beveled_box(out,model_point(root,at),half,bevel*root.scale,root.yaw,pigment);
            else mesh_box(out,model_point(root,at),half,root.yaw,pigment);
            if(out->failed)return false;
        }
    }
    return true;
}
bool precision_masonry_panel(LeafIndexedMesh *out,LeafMasonrySpec spec,Color color){
    Mesh mesh={0};
    bool ok=out&&precision_masonry_emit(&mesh,(ModelRoot){V3(0,0,0),0,1},V3(0,0,0),spec,color,true)&&
        indexed_from_mesh(out,&mesh,NULL,LEAF_UV_BOX,V3(0,0,0),V3(spec.width,spec.height,spec.depth));
    mesh_free(&mesh);return ok;
}
/* Exact source normalized resources, baked in two geometric detail levels.
   Animating a wheel only changes its transform, never regenerates teeth. */
static Mesh gears[2],columns[2],tires[2];
static bool obtain(Mesh *m,bool low,bool gear){
    if(m->count)return true;
    LeafIndexedMesh src={0};bool ok=gear?
        precision_gear(&src,(LeafGearSpec){1,.82f,.27f,.18f,.025f,low?10u:20u},RGB(1,1,1)):
        precision_fluted(&src,(LeafFlutedSpec){1,1,.10f,.14f,10,low?6u:12u,low?30u:50u},RGB(1,1,1));
    if(ok)ok=indexed_to_mesh(m,&src);indexed_free(&src);
    if(ok)mesh_surface_range(m,0,leaf_surface_preset(gear?"iron":"stone"),false);
    return ok;
}
static Quat multiply(Quat a,Quat b){
    return (Quat){a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
        a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
bool precision_gear_part(Mesh *out,ModelRoot root,Vec3 at,float radius,float pitch,float yaw,float roll,bool low,Color c){
    if(!out||radius<=0||!obtain(&gears[low],low,true))return false;
    Quat q=multiply(quat_axis(V3(0,1,0),root.yaw+yaw),
                    multiply(quat_axis(V3(1,0,0),pitch),quat_axis(V3(0,0,1),roll)));
    float s=radius*root.scale;
    mesh_append_pose(out,&gears[low],(Transform){model_point(root,at),V3(s,s,s),q},c);
    return !out->failed;
}
/* Source railway wheels are toroidal. This closed annulus keeps the
   outer contact radius equal to the axle's height rather than sinking. */
bool precision_tire_part(Mesh *out,ModelRoot root,Vec3 at,float radius,float yaw,float roll,bool low,Color c){
    if(!out||radius<=0)return false;
    Mesh *tire=&tires[low];
    if(!tire->count){
        LeafAnnularRing ring[12];unsigned rings=low?8:12;
        for(unsigned i=0;i<rings;i++){
            float a=-LEAF_TAU*i/rings;ring[i]=(LeafAnnularRing){.83f+.17f*cosf(a),.24f*sinf(a)};
        }
        LeafIndexedMesh m={0};
        bool ok=precision_annular(&m,ring,rings,low?24:40,NULL,NULL,RGB(1,1,1))&&indexed_to_mesh(tire,&m);
        indexed_free(&m);if(!ok)return false;
        mesh_surface_range(tire,0,leaf_surface_preset("iron"),false);
    }
    float s=radius*root.scale;
    Quat q=multiply(quat_axis(V3(0,1,0),root.yaw+yaw),quat_axis(V3(0,0,1),roll));
    mesh_append_pose(out,tire,(Transform){model_point(root,at),V3(s,s,s),q},c);
    return !out->failed;
}
bool precision_column_part(Mesh *out,ModelRoot root,Vec3 at,float radius,float height,bool low,Color c){
    if(!out||radius<=0||height<=0||!obtain(&columns[low],low,false))return false;
    mesh_append_pose(out,&columns[low],(Transform){model_point(root,at),V3(radius*root.scale,height*root.scale,radius*root.scale),
        quat_axis(V3(0,1,0),root.yaw)},c);
    return !out->failed;
}
void precision_release_cache(void){for(int i=0;i<2;i++){mesh_free(&gears[i]);mesh_free(&columns[i]);mesh_free(&tires[i]);}}
