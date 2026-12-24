#include "forge.h"
#include <stdlib.h>
#include <string.h>

static bool good(float x) {return isfinite(x);}
static bool vecgood(Vec3 p) {return good(p.x)&&good(p.y)&&good(p.z);}
static bool positive(float x) {return good(x)&&x>0;}
static bool publish(Mesh *dst,Mesh *result) {
    if(!dst||result->failed||!result->count){mesh_free(result);return false;}
    mesh_free(dst);*dst=*result;return true;
}
static void outward(Mesh *m,Vertex a,Vertex b,Vertex c) {
    Vec3 n=vcross(vsub(b.position,a.position),vsub(c.position,a.position));
    if(vdot(n,vadd(vadd(a.normal,b.normal),c.normal))<0)mesh_triangle(m,a,c,b);
    else mesh_triangle(m,a,b,c);
}
static Vertex torus_vertex(float a,float b,float r,float t,Color color) {
    Vec3 n=V3(cosf(a)*cosf(b),sinf(b),sinf(a)*cosf(b));
    return (Vertex){V3((r+t*cosf(b))*cosf(a),t*sinf(b),(r+t*cosf(b))*sinf(a)),n,color};
}
bool forge_torus(Mesh *out,float major,float minor,float arc,unsigned segments,unsigned sides,Color color) {
    if(!out||!positive(major)||!positive(minor)||major<=minor||!positive(arc)||
       arc>LEAF_TAU+.0001f||segments<3||segments>512||sides<3||sides>96)return false;
    Mesh m={0};
    bool closed=fabsf(arc-LEAF_TAU)<.0001f;
    for(unsigned i=0;i<segments;i++) {
        float a=arc*i/segments,b=closed&&i+1==segments?0:arc*(i+1)/segments;
        for(unsigned j=0;j<sides;j++) {
            float u=LEAF_TAU*j/sides,v=j+1==sides?0:LEAF_TAU*(j+1)/sides;
            Vertex p=torus_vertex(a,u,major,minor,color),q=torus_vertex(b,u,major,minor,color),
                   r=torus_vertex(b,v,major,minor,color),s=torus_vertex(a,v,major,minor,color);
            outward(&m,p,q,r);outward(&m,p,r,s);
        }
    }
    return publish(out,&m);
}
static unsigned gcd(unsigned a,unsigned b){while(b){unsigned q=a%b;a=b;b=q;}return a;}
static Vertex knot_vertex(unsigned p,unsigned q,float u,float v,float radius,float tube,Color color) {
    float a=LEAF_TAU*p*u,b=LEAF_TAU*q*u,r=radius*(.60f+.25f*cosf(b));
    Vec3 point=V3(r*cosf(a),radius*.25f*sinf(b),r*sinf(a));
    Vec3 radial=V3(cosf(a)*cosf(b),sinf(b),sinf(a)*cosf(b));
    float dr=-radius*.25f*sinf(b)*q;
    Vec3 tangent=vunit(V3(dr*cosf(a)-r*sinf(a)*p,radius*.25f*cosf(b)*q,
                          dr*sinf(a)+r*cosf(a)*p));
    /* The normal of the underlying torus is orthogonal to the curve
       tangent. Analytic frames close exactly without seam-twist drift. */
    Vec3 side=vunit(vcross(tangent,radial));
    Vec3 n=vunit(vadd(vmul(radial,cosf(v)),vmul(side,sinf(v))));
    return (Vertex){vadd(point,vmul(n,tube)),n,color};
}
bool forge_torus_knot(Mesh *out,unsigned p,unsigned q,float radius,float tube,
                      unsigned segments,unsigned sides,Color color) {
    if(!out||!p||!q||p>12||q>12||gcd(p,q)!=1||!positive(radius)||!positive(tube)||
       tube>=radius*.3f||segments<16||segments>512||sides<3||sides>96)return false;
    Mesh m={0};
    for(unsigned i=0;i<segments;i++)for(unsigned j=0;j<sides;j++) {
        float a=(float)i/segments,b=(float)((i+1)%segments)/segments;
        float u=LEAF_TAU*j/sides,v=LEAF_TAU*((j+1)%sides)/sides;
        Vertex w=knot_vertex(p,q,a,u,radius,tube,color),x=knot_vertex(p,q,b,u,radius,tube,color),
               y=knot_vertex(p,q,b,v,radius,tube,color),z=knot_vertex(p,q,a,v,radius,tube,color);
        outward(&m,w,x,y);outward(&m,w,y,z);
    }
    return publish(out,&m);
}
static void poly_triangle(Mesh *m,Vec3 a,Vec3 b,Vec3 c,float rad,unsigned detail,bool flat,Color color) {
    if(detail) {
        Vec3 ab=vunit(vadd(a,b)),bc=vunit(vadd(b,c)),ca=vunit(vadd(c,a));
        poly_triangle(m,a,ab,ca,rad,detail-1,flat,color);
        poly_triangle(m,b,bc,ab,rad,detail-1,flat,color);
        poly_triangle(m,c,ca,bc,rad,detail-1,flat,color);
        poly_triangle(m,ab,bc,ca,rad,detail-1,flat,color);
    } else {
        if(flat) {
            Vec3 n=vunit(vcross(vsub(b,a),vsub(c,a)));
            if(vdot(n,a)<0)mesh_flat(m,vmul(a,rad),vmul(c,rad),vmul(b,rad),color);
            else mesh_flat(m,vmul(a,rad),vmul(b,rad),vmul(c,rad),color);
        } else outward(m,(Vertex){vmul(a,rad),a,color},(Vertex){vmul(b,rad),b,color},
                         (Vertex){vmul(c,rad),c,color});
    }
}
bool forge_polyhedron(Mesh *out,const Vec3 *v,size_t nv,const unsigned (*f)[3],size_t nf,
                      float rad,unsigned detail,bool flat,Color color) {
    if(!out||!v||!f||nv<4||nv>1024||!nf||nf>1024||!positive(rad)||detail>4||
       nf*((size_t)1<<(detail*2))>300000)return false;
    for(size_t i=0;i<nv;i++)if(!vecgood(v[i])||vlen(v[i])<.00001f)return false;
    Mesh m={0};
    for(size_t i=0;i<nf;i++) {
        unsigned a=f[i][0],b=f[i][1],c=f[i][2];
        if(a>=nv||b>=nv||c>=nv||a==b||a==c||b==c){mesh_free(&m);return false;}
        Vec3 x=vunit(v[a]),y=vunit(v[b]),z=vunit(v[c]);
        if(vlen(vcross(vsub(y,x),vsub(z,x)))<.000001f||
           vlen(vadd(x,y))<.0001f||vlen(vadd(x,z))<.0001f||vlen(vadd(y,z))<.0001f){mesh_free(&m);return false;}
        poly_triangle(&m,x,y,z,rad,detail,flat,color);
    }
    return publish(out,&m);
}
static const Vec3 tetra[]={{1,1,1},{-1,-1,1},{-1,1,-1},{1,-1,-1}};
static const unsigned tetraf[][3]={{0,2,1},{0,1,3},{0,3,2},{1,2,3}};
static const Vec3 octa[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
static const unsigned octaf[][3]={{0,2,4},{4,2,1},{1,2,5},{5,2,0},{4,3,0},{1,3,4},{5,3,1},{0,3,5}};
#define PHI 1.61803398875f
static const Vec3 ico[]={{-1,PHI,0},{1,PHI,0},{-1,-PHI,0},{1,-PHI,0},{0,-1,PHI},{0,1,PHI},
                        {0,-1,-PHI},{0,1,-PHI},{PHI,0,-1},{PHI,0,1},{-PHI,0,-1},{-PHI,0,1}};
static const unsigned icof[][3]={{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},
    {10,7,6},{7,1,8},{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};
static bool dodeca(Mesh *out,float radius,bool flat,Color color) {
    Vec3 dual[20];unsigned faces[36][3];size_t count=0;
    for(int i=0;i<20;i++)dual[i]=vunit(vadd(vadd(ico[icof[i][0]],ico[icof[i][1]]),ico[icof[i][2]]));
    for(unsigned i=0;i<12;i++) {
        unsigned ids[5];float angles[5];int n=0;
        Vec3 axis=vunit(ico[i]),right=vunit(vcross(axis,fabsf(axis.y)>.9f?V3(1,0,0):V3(0,1,0))),up=vcross(axis,right);
        for(unsigned k=0;k<20;k++)if(icof[k][0]==i||icof[k][1]==i||icof[k][2]==i) {
            ids[n]=k;angles[n++]=atan2f(vdot(dual[k],up),vdot(dual[k],right));
        }
        for(int a=1;a<n;a++)for(int b=a;b>0&&angles[b]<angles[b-1];b--) {
            float t=angles[b];angles[b]=angles[b-1];angles[b-1]=t;
            unsigned v=ids[b];ids[b]=ids[b-1];ids[b-1]=v;
        }
        for(int k=1;k+1<n;k++){faces[count][0]=ids[0];faces[count][1]=ids[k];faces[count++][2]=ids[k+1];}
    }
    return forge_polyhedron(out,dual,20,faces,count,radius,0,flat,color);
}
static Vertex ellipsoid_vertex(Vec3 r,unsigned i,unsigned j,unsigned seg,unsigned rings,Color c){
    float t=LEAF_TAU*(i%seg)/seg,a=LEAF_PI*j/rings;
    Vec3 u=j==0?V3(0,-1,0):j==rings?V3(0,1,0):V3(sinf(a)*cosf(t),-cosf(a),sinf(a)*sinf(t));
    return (Vertex){V3(r.x*u.x,r.y*u.y,r.z*u.z),vunit(V3(u.x/r.x,u.y/r.y,u.z/r.z)),c};
}
static void closed_ellipsoid(Mesh *m,Vec3 r,unsigned seg,unsigned rings,Color c) {
    for(unsigned j=0;j<rings;j++)for(unsigned i=0;i<seg;i++){
        Vertex a=ellipsoid_vertex(r,i,j,seg,rings,c),b=ellipsoid_vertex(r,i+1,j,seg,rings,c),
               d=ellipsoid_vertex(r,i,j+1,seg,rings,c),e=ellipsoid_vertex(r,i+1,j+1,seg,rings,c);
        if(j)outward(m,a,b,d);
        if(j+1<rings)outward(m,b,e,d);
    }
}
bool forge_primitive(Mesh *out,ForgePrimitive p) {
    if(!out||!vecgood(p.size)||p.segments>512||p.sides>96)return false;
    int seg=p.segments?(int)p.segments:32,sides=p.sides?(int)p.sides:16;
    if(seg<3||sides<3)return false;
    Mesh m={0};
    switch(p.kind) {
    case FORGE_BOX:
        if(!positive(p.size.x)||!positive(p.size.y)||!positive(p.size.z))return false;
        mesh_box(&m,V3(0,0,0),p.size,0,p.color);break;
    case FORGE_ELLIPSOID:
        if(!positive(p.size.x)||!positive(p.size.y)||!positive(p.size.z))return false;
        closed_ellipsoid(&m,p.size,(unsigned)seg,(unsigned)sides,p.color);break;
    case FORGE_CYLINDER:
        if(!positive(p.size.x)||!positive(p.size.y)||p.size.z<0)return false;
        {LathePoint profile[]={{p.size.x,0},{p.size.z,p.size.y}};
         if(!mesh_lathe(&m,profile,2,seg>96?96:seg,true,NULL,NULL))return false;
         for(size_t i=0;i<m.count;i++)m.v[i].color=p.color;}break;
    case FORGE_CAPSULE: {
        if(!positive(p.size.x)||!positive(p.size.y))return false;
        LathePoint profile[50];size_t count=0;
        for(int i=0;i<=12;i++) {
            float a=-LEAF_PI*.5f+i*LEAF_PI/24;
            profile[count++]=(LathePoint){i?cosf(a)*p.size.x:0,sinf(a)*p.size.x};
        }
        for(int i=0;i<=12;i++) {
            float a=i*LEAF_PI/24;
            profile[count++]=(LathePoint){i==12?0:cosf(a)*p.size.x,p.size.y+sinf(a)*p.size.x};
        }
        if(!mesh_lathe(&m,profile,count,seg>96?96:seg,true,NULL,NULL))return false;
        for(size_t i=0;i<m.count;i++)m.v[i].color=p.color;
        break;}
    case FORGE_TORUS:return forge_torus(out,p.size.x,p.size.y,p.size.z>0?p.size.z:LEAF_TAU,seg,sides,p.color);
    case FORGE_TORUS_KNOT:return forge_torus_knot(out,p.p?p.p:2,p.q?p.q:3,p.size.x,p.size.y,seg,sides,p.color);
    case FORGE_PLANE:
        if(!positive(p.size.x)||!positive(p.size.z))return false;
        for(int i=0;i<seg;i++)for(int j=0;j<sides;j++) {
            float x=p.size.x*(2.f*i/seg-1),xx=p.size.x*(2.f*(i+1)/seg-1);
            float z=p.size.z*(2.f*j/sides-1),zz=p.size.z*(2.f*(j+1)/sides-1);
            mesh_flat(&m,V3(x,0,z),V3(x,0,zz),V3(xx,0,z),p.color);
            mesh_flat(&m,V3(xx,0,z),V3(x,0,zz),V3(xx,0,zz),p.color);
        }break;
    case FORGE_DISC:
        if(!positive(p.size.x))return false;
        for(int i=0;i<seg;i++) {
            float a=LEAF_TAU*i/seg,b=LEAF_TAU*((i+1)%seg)/seg;
            mesh_flat(&m,V3(0,0,0),V3(p.size.x*cosf(b),0,p.size.x*sinf(b)),
                      V3(p.size.x*cosf(a),0,p.size.x*sinf(a)),p.color);
        }break;
    case FORGE_TETRAHEDRON:return forge_polyhedron(out,tetra,4,tetraf,4,p.size.x,p.detail,p.flat,p.color);
    case FORGE_OCTAHEDRON:return forge_polyhedron(out,octa,6,octaf,8,p.size.x,p.detail,p.flat,p.color);
    case FORGE_ICOSAHEDRON:case FORGE_ICOSPHERE:
        return forge_polyhedron(out,ico,12,icof,20,p.size.x,p.kind==FORGE_ICOSPHERE&&!p.detail?2:p.detail,p.flat,p.color);
    case FORGE_DODECAHEDRON:
        if(!positive(p.size.x))return false;return dodeca(out,p.size.x,p.flat,p.color);
    default:return false;
    }
    return publish(out,&m);
}
static Transform identity(void){return (Transform){.translation=V3(0,0,0),.scale=V3(1,1,1),.rotation={0,0,0,1}};}
static Quat multiply_quat(Quat a,Quat b){
    return (Quat){a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
                  a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
                  a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
                  a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
static bool copy_mesh(Mesh *out,const Mesh *in) {
    if(!in||!in->count||in->failed||in->count%3)return false;
    mesh_append_pose(out,in,identity(),RGB(1,1,1));return !out->failed;
}
static bool transform_step(Mesh *dst,const Mesh *src,Transform t) {
    return mesh_transform(dst,src,transform_matrix(t));
}
bool forge_mesh(Mesh *out,const Mesh *source,const ForgeStep *steps,size_t count) {
    if(!out||(count&&!steps)||count>64)return false;
    Mesh m={0};if(!copy_mesh(&m,source)){mesh_free(&m);return false;}
    for(size_t i=0;i<count;i++) {
        ForgeStep s=steps[i];Mesh r={0};Transform t=identity();bool ok=false;
        if(!vecgood(s.value))goto failed;
        switch(s.op) {
        case FORGE_MOVE:t.translation=s.value;ok=transform_step(&r,&m,t);break;
        case FORGE_TURN:
            t.rotation=multiply_quat(quat_axis(V3(0,0,1),s.value.z),multiply_quat(quat_axis(V3(0,1,0),s.value.y),quat_axis(V3(1,0,0),s.value.x)));
            ok=transform_step(&r,&m,t);break;
        case FORGE_SCALE:t.scale=s.value;ok=transform_step(&r,&m,t);break;
        case FORGE_GROUND:case FORGE_RECENTRE: {
            Bounds b;if(!mesh_bounds(&m,&b))break;
            t.translation=s.op==FORGE_GROUND?V3(0,-b.min.y,0):vmul(vadd(b.min,b.max),-.5f);
            ok=transform_step(&r,&m,t);break;}
        case FORGE_MIRROR_X:t.scale.x=-1;ok=transform_step(&r,&m,t);break;
        case FORGE_SYMMETRY_X:{
            Mesh reflected={0};t.scale.x=-1;
            ok=transform_step(&reflected,&m,t)&&copy_mesh(&r,&m)&&copy_mesh(&r,&reflected);
            mesh_free(&reflected);break;}
        case FORGE_COPIES_Y:
            if(!s.count||s.count>128||m.count>3000000u/s.count)break;
            ok=true;
            for(unsigned k=0;k<s.count&&ok;k++) {
                t.rotation=quat_axis(V3(0,1,0),LEAF_TAU*k/s.count);
                t.translation=rotate_y(s.value,LEAF_TAU*k/s.count);
                Mesh piece={0};ok=transform_step(&piece,&m,t)&&copy_mesh(&r,&piece);mesh_free(&piece);
            }break;
        case FORGE_BEND:{Bend b={s.value.x,s.value.y};ok=positive(b.length)&&mesh_deform(&r,&m,deform_bend,&b);break;}
        case FORGE_TWIST:{Twist b={s.value.x};ok=mesh_deform(&r,&m,deform_twist,&b);break;}
        case FORGE_TAPER:{Taper b={s.value.x,s.value.y,s.value.z};ok=positive(b.length)&&mesh_deform(&r,&m,deform_taper,&b);break;}
        case FORGE_SUBDIVIDE:ok=s.count<=3&&mesh_loop_subdivide(&r,&m,.0001f,s.value.x,s.count);break;
        case FORGE_INFLATE:
            ok=copy_mesh(&r,&m);
            for(size_t k=0;k<r.count;k++)r.v[k].position=vadd(r.v[k].position,vmul(r.v[k].normal,s.value.x));
            break;
        default:break;
        }
        if(!ok||r.failed||!r.count){mesh_free(&r);goto failed;}
        mesh_free(&m);m=r;
    }
    return publish(out,&m);
failed:mesh_free(&m);return false;
}
bool forge_build(Mesh *out,ForgePrimitive primitive,const ForgeStep *steps,size_t count) {
    Mesh m={0};if(!forge_primitive(&m,primitive))return false;
    bool ok=forge_mesh(out,&m,steps,count);mesh_free(&m);return ok;
}
