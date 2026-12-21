#include "organic.h"
#include "path.h"
#include <stdlib.h>
#include <string.h>
static bool finite_vec(Vec3 p) {return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z);}
static bool dimensions(size_t rings,unsigned segments) {
    return rings>=2&&rings<=4096&&segments>=3&&segments<=256&&rings*segments<=500000;
}
static bool valid_color(Color c) {
    return isfinite(c.r)&&isfinite(c.g)&&isfinite(c.b)&&isfinite(c.a);
}
static bool loft(Mesh *out,const Vec3 *p,size_t count,unsigned seg,bool caps,PaintFn paint,void *user) {
    if(!out||!p||!dimensions(count,seg))return false;
    Mesh m={0};
    Vertex *v=calloc(count*seg,sizeof *v);
    if(!v)return false;
    for(size_t i=0;i<count;i++)for(unsigned j=0;j<seg;j++){
        size_t k=i*seg+j;
        Vec3 x=p[k], da=vsub(p[i*seg+(j+1)%seg],p[i*seg+(j+seg-1)%seg]),
            du=vsub(p[(i+1<count?i+1:i)*seg+j],p[(i?i-1:0)*seg+j]);
        Vec3 n=vcross(da,du);
        if(!finite_vec(x)||!finite_vec(n)||vlen(n)<1e-9f)goto fail;
        n=vunit(n);
        Color c=paint?paint(x,n,(float)j/seg,(float)i/(count-1),user):RGB(1,1,1);
        if(!valid_color(c))goto fail;
        v[k]=(Vertex){.position=x,.normal=n,.color=c};
    }
    for(size_t i=0;i+1<count;i++)for(unsigned j=0;j<seg;j++){
        unsigned next=(j+1)%seg;
        Vertex a=v[i*seg+j],b=v[i*seg+next],c=v[(i+1)*seg+j],d=v[(i+1)*seg+next];
        mesh_triangle(&m,a,b,c);mesh_triangle(&m,b,d,c);
    }
    if(caps)for(int end=0;end<2;end++){
        size_t i=end?count-1:0;Vec3 center={0},normal={0};
        for(unsigned j=0;j<seg;j++)center=vadd(center,vmul(p[i*seg+j],1.f/seg));
        for(unsigned j=0;j<seg;j++)normal=vadd(normal,vcross(vsub(p[i*seg+j],center),vsub(p[i*seg+(j+1)%seg],center)));
        if(!finite_vec(normal)||vlen(normal)<1e-9f)goto fail;
        normal=vmul(vunit(normal),end?1:-1);
        Vertex middle={.position=center,.normal=normal,.color=paint?paint(center,normal,.5f,end,user):RGB(1,1,1)};
        if(!valid_color(middle.color))goto fail;
        for(unsigned j=0;j<seg;j++){
            Vertex a=v[i*seg+j],b=v[i*seg+(j+1)%seg];
            a.normal=b.normal=normal;
            mesh_triangle(&m,middle,end?a:b,end?b:a);
        }
    }
    free(v);if(m.failed){mesh_free(&m);return false;}
    mesh_free(out);*out=m;return true;
fail:free(v);mesh_free(&m);return false;
}
bool mesh_anatomy_loft(Mesh *out,const AnatomyStation *st,size_t count,unsigned seg,unsigned steps,PaintFn paint,void *user){
    if(!out||!st||count<2||count>128||seg<8||seg>96||steps<1||steps>32)return false;
    for(size_t i=0;i<count;i++){
        const AnatomyStation a=st[i];
        if(!isfinite(a.height)||!isfinite(a.half_width)||!isfinite(a.half_depth)||!isfinite(a.center_x)||!isfinite(a.center_z)||
           a.half_width<=0||a.half_depth<=0||(i&&a.height<=st[i-1].height))return false;
    }
    size_t nr=(count-1)*steps+1;if(!dimensions(nr,seg))return false;
    Vec3 *p=malloc(nr*seg*sizeof *p);if(!p)return false;
    for(size_t i=0;i<nr;i++){
        size_t k=i==nr-1?count-2:i/steps;
        float t=i==nr-1?1.f:(float)(i%steps)/steps,s=t*t*(3-2*t);
        AnatomyStation a=st[k],b=st[k+1];
        for(unsigned j=0;j<seg;j++){
            float q=LEAF_TAU*j/seg;
            p[i*seg+j]=V3(lerpf(a.center_x,b.center_x,s)+lerpf(a.half_width,b.half_width,s)*sinf(q),
                          lerpf(a.height,b.height,t),
                          lerpf(a.center_z,b.center_z,s)+lerpf(a.half_depth,b.half_depth,s)*cosf(q));
        }
    }
    bool ok=loft(out,p,nr,seg,true,paint,user);free(p);return ok;
}
bool mesh_morph_loft(Mesh *out,const Vec3 *rings,size_t count,unsigned seg,unsigned samples,bool caps,PaintFn paint,void *user){
    if(!out||!rings||count<2||count>128||samples<1||samples>32||!dimensions(count,seg))return false;
    size_t nr=(count-1)*samples+1;if(!dimensions(nr,seg))return false;
    Vec3 *p=malloc(nr*seg*sizeof *p),*column=malloc(count*sizeof *column);
    if(!p||!column){free(p);free(column);return false;}
    for(unsigned j=0;j<seg;j++){
        for(size_t i=0;i<count;i++)column[i]=rings[i*seg+j];
        for(size_t i=0;i<nr;i++)p[i*seg+j]=i==nr-1?column[count-1]:path_catmull(column,(int)count,(float)i/(nr-1));
    }
    bool ok=loft(out,p,nr,seg,caps,paint,user);free(p);free(column);return ok;
}
bool mesh_flex_sweep(Mesh *out,OrganicPathFn path,OrganicSectionFn section,OrganicTwistFn twist,unsigned steps,unsigned seg,bool caps,bool arc,PaintFn paint,void *user){
    if(!out||!path||!section||steps<2||steps>256||seg<3||seg>256)return false;
    Vec3 *p=malloc((steps+1)*seg*sizeof *p),*centers=malloc((steps+1)*sizeof *centers);
    if(!p||!centers){free(p);free(centers);return false;}
    unsigned ns=steps*8;float lengths[2049]={0};
    if(arc){
        Vec3 prev=path(0,user);if(!finite_vec(prev))goto fail;
        for(unsigned k=1;k<=ns;k++){Vec3 q=path((float)k/ns,user);if(!finite_vec(q))goto fail;lengths[k]=lengths[k-1]+vlen(vsub(q,prev));prev=q;}
        if(lengths[ns]<=1e-6f||!isfinite(lengths[ns]))goto fail;
    }
    unsigned k=1;
    for(unsigned i=0;i<=steps;i++){
        float t=(float)i/steps;
        if(arc){float d=t*lengths[ns];while(k<ns&&lengths[k]<d)k++;float span=lengths[k]-lengths[k-1];t=((k-1)+(span>0?(d-lengths[k-1])/span:0))/ns;}
        centers[i]=path(t,user);if(!finite_vec(centers[i]))goto fail;
    }
    Vec3 normal={0};
    for(unsigned i=0;i<=steps;i++){
        Vec3 tangent=vsub(centers[i<steps?i+1:i],centers[i?i-1:0]);
        if(vlen(tangent)<1e-6f)goto fail;
        tangent=vunit(tangent);
        /* Parallel transport by projection; deterministic fallback axis for a reversal. */
        normal=vsub(normal,vmul(tangent,vdot(normal,tangent)));
        if(vlen(normal)<1e-5f){Vec3 axis=fabsf(tangent.y)<.85f?V3(0,1,0):V3(1,0,0);normal=vsub(axis,vmul(tangent,vdot(axis,tangent)));}
        normal=vunit(normal);Vec3 binormal=vcross(tangent,normal);
        float u=(float)i/steps,rot=twist?twist(u,user):0,c=cosf(rot),s=sinf(rot);
        if(!isfinite(rot))goto fail;
        for(unsigned j=0;j<seg;j++){
            Vec3 q=section(u,LEAF_TAU*j/seg,user);
            if(!finite_vec(q))goto fail;
            p[i*seg+j]=vadd(centers[i],vadd(vmul(normal,c*q.x-s*q.y),vmul(binormal,s*q.x+c*q.y)));
        }
    }
    {bool ok=loft(out,p,steps+1,seg,caps,paint,user);free(p);free(centers);return ok;}
fail:free(p);free(centers);return false;
}
const char *mesh_lod_key(float distance,const MeshLodLevel *levels,size_t count){
    if(!levels||!count||!isfinite(distance))return NULL;
    const char *key=levels[0].key;
    for(size_t i=0;i<count;i++){if(!levels[i].key||!isfinite(levels[i].minimum_distance)||(i&&levels[i].minimum_distance<levels[i-1].minimum_distance))return NULL;if(distance>=levels[i].minimum_distance)key=levels[i].key;}
    return key;
}
typedef struct {float lo,hi,depth,fold_depth,twist,lean;unsigned folds;} Sculpt;
static Vec3 sculpt(Vec3 p,const void *user){
    const Sculpt *s=user;float u=clampf((p.y-s->lo)/(s->hi-s->lo),0,1),angle=atan2f(p.z,p.x);
    float f=1+s->fold_depth*sinf(LEAF_PI*u)*cosf(s->folds*angle+s->twist*u);
    return V3(p.x*f,p.y,p.z*s->depth*f+s->lean*u*u);
}
bool mesh_sculpted_profile(Mesh *out,const LathePoint *profile,size_t count,unsigned seg,unsigned samples,float depth,unsigned folds,float fold_depth,float twist,float lean,PaintFn paint,void *user){
    if(!out||!profile||count<2||count>128||seg<8||seg>96||samples<1||samples>32||
       !isfinite(depth)||depth<=0||!isfinite(fold_depth)||fabsf(fold_depth)>=.95f||!isfinite(twist)||!isfinite(lean))return false;
    for(size_t i=0;i<count;i++)if(!isfinite(profile[i].radius)||profile[i].radius<0||!isfinite(profile[i].y)||(i&&profile[i].y<=profile[i-1].y))return false;
    size_t nr=(count-1)*samples+1;LathePoint *ps=malloc(nr*sizeof *ps);if(!ps)return false;
    /* Match the Lisp atelier profile-curve: interpolate radius and height
       together with Catmull-Rom, then clamp radius at the axis. */
    Vec3 points[128];
    for(size_t i=0;i<count;i++)points[i]=V3(profile[i].radius,profile[i].y,0);
    for(size_t i=0;i<nr;i++){
        Vec3 q=count==2?vlerp(points[0],points[1],(float)i/(nr-1)):
                       path_catmull(points,(int)count,(float)i/(nr-1));
        ps[i]=(LathePoint){fmaxf(0,q.x),q.y};
    }
    Mesh base={0},deformed={0};bool ok=false;
    Sculpt s={profile[0].y,profile[count-1].y,depth,fold_depth,twist,lean,folds};
    if(mesh_lathe(&base,ps,nr,seg,true,NULL,NULL)&&mesh_deform(&deformed,&base,sculpt,&s)){
        if(paint)for(size_t i=0;i<deformed.count;i++){Vertex *v=&deformed.v[i];v->color=paint(v->position,v->normal,0,clampf((v->position.y-s.lo)/(s.hi-s.lo),0,1),user);if(!valid_color(v->color))goto done;}
        mesh_free(out);*out=deformed;deformed=(Mesh){0};ok=true;
    }
done:free(ps);mesh_free(&base);mesh_free(&deformed);return ok;
}

/* Radial cross sections may double back inside a mug, jar or bell. Unlike
   height-monotone sculpted_profile, the contour describes both outer and
   inner walls. Axis endpoints close the vessel without degenerate faces. */
bool mesh_revolve_profile(Mesh *out,const LathePoint *p,size_t count,unsigned sides,
                          bool smooth,PaintFn paint,void *user){
    if(!out||!p||count<3||count>128||sides<6||sides>96||
       p[0].radius!=0||p[count-1].radius!=0)return false;
    for(size_t i=0;i<count;i++)if(!isfinite(p[i].radius)||!isfinite(p[i].y)||p[i].radius<0)return false;
    Mesh built={0};
    for(size_t j=0;j+1<count;j++){
        float dr=p[j+1].radius-p[j].radius,dy=p[j+1].y-p[j].y;
        if((dr==0&&dy==0)||(p[j].radius==0&&p[j+1].radius==0))continue;
        for(unsigned k=0;k<sides;k++){
            Vertex v[4];
            for(int a=0;a<4;a++){
                size_t q=j+(a/2);float u=(k+(unsigned)(a%2))/(float)sides,ang=u*LEAF_TAU;
                float tr=dr,ty=dy;
                if(smooth&&q>0&&q+1<count){
                    Vec3 left=vunit(V3(p[q].radius-p[q-1].radius,p[q].y-p[q-1].y,0));
                    Vec3 right=vunit(V3(p[q+1].radius-p[q].radius,p[q+1].y-p[q].y,0));
                    if(vdot(left,right)>.28f){Vec3 tangent=vadd(left,right);tr=tangent.x;ty=tangent.y;}
                }
                Vec3 pos=V3(p[q].radius*cosf(ang),p[q].y,p[q].radius*sinf(ang));
                Vec3 normal=vunit(V3(ty*cosf(ang),-tr,ty*sinf(ang)));
                v[a]=(Vertex){pos,normal,paint?paint(pos,normal,u,q/(float)(count-1),user):RGB(1,1,1)};
            }
            if(p[j].radius>0)mesh_triangle(&built,v[0],v[2],v[1]);
            if(p[j+1].radius>0)mesh_triangle(&built,v[1],v[2],v[3]);
        }
    }
    if(built.failed||!built.count){mesh_free(&built);return false;}
    mesh_free(out);*out=built;return true;
}
