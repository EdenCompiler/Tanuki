#include "profile.h"
#include <stdlib.h>
#include <string.h>
typedef LeafPoint2 P;
static P add(P a,P b){return (P){a.x+b.x,a.y+b.y};}
static P sub(P a,P b){return (P){a.x-b.x,a.y-b.y};}
static P mul(P a,float b){return (P){a.x*b,a.y*b};}
static float dot(P a,P b){return a.x*b.x+a.y*b.y;}
static float cross(P a,P b){return a.x*b.y-a.y*b.x;}
static P unit(P a){float l=hypotf(a.x,a.y);return l>1e-8f?mul(a,1/l):(P){0,0};}
static P edge_normal(P a,P b){P v=unit(sub(b,a));return (P){v.y,-v.x};}
static P point(const LeafContour *s,size_t i){return s->points[i%s->count];}
static bool intersects(P a,P b,P c,P d){
    float p=cross(sub(b,a),sub(c,a)),q=cross(sub(b,a),sub(d,a));
    float r=cross(sub(d,c),sub(a,c)),t=cross(sub(d,c),sub(b,c));
    if(p*q<0&&r*t<0)return true;
    /* Include endpoint overlaps, excluding adjacent edges at the caller. */
    P x[]={a,b,c,d};float z[]={r,t,p,q};
    for(int i=0;i<4;i++)if(fabsf(z[i])<1e-7f){
        P u=x[i<2?2:0],v=x[i<2?3:1];
        if(dot(sub(x[i],u),sub(x[i],v))<=0)return true;
    }
    return false;
}
static bool simple(const LeafContour *s){
    if(!s||!s->points||s->count<3||s->count>2048||fabs(contour_area(s))<1e-7)return false;
    for(size_t i=0;i<s->count;i++){
        P a=point(s,i),b=point(s,i+1);
        if(!isfinite(a.x)||!isfinite(a.y)||hypotf(b.x-a.x,b.y-a.y)<1e-6f)return false;
        for(size_t j=i+2;j<s->count;j++){
            if(!i&&j==s->count-1)continue;
            if(intersects(a,b,point(s,j),point(s,j+1)))return false;
        }
    }
    return true;
}
static bool ccw(LeafContour *dst,const LeafContour *src){
    if(!simple(src)||!contour_set(dst,src->points,src->count))return false;
    if(contour_area(dst)<0)for(size_t i=0;i<dst->count/2;i++){
        P t=dst->points[i];dst->points[i]=dst->points[dst->count-i-1];dst->points[dst->count-i-1]=t;
    }
    return true;
}
bool contour_offset(LeafContour *out,const LeafContour *src,float distance){
    LeafContour s={0},result={0};if(!out||!isfinite(distance)||!ccw(&s,src))return false;
    P *p=malloc(s.count*sizeof *p);if(!p){contour_free(&s);return false;}
    bool ok=true;
    for(size_t i=0;i<s.count;i++){
        P a=edge_normal(point(&s,i+s.count-1),point(&s,i)),
          b=edge_normal(point(&s,i),point(&s,i+1));
        float denom=1+dot(a,b);if(denom<.001f){ok=false;break;}
        P shift=mul(add(a,b),distance/denom);
        p[i]=add(point(&s,i),shift);
    }
    if(ok)ok=contour_set(&result,p,s.count)&&result.count==s.count&&simple(&result)&&contour_area(&result)>0;
    if(ok&&distance<0){
        /* A too-large negative offset can flip past itself. Each new edge
           must keep its source direction and the enclosed area must shrink. */
        ok=contour_area(&result)<contour_area(&s);
        for(size_t i=0;ok&&i<s.count;i++)
            ok=dot(sub(point(&s,i+1),point(&s,i)),sub(point(&result,i+1),point(&result,i)))>0;
    }
    free(p);contour_free(&s);
    if(!ok){contour_free(&result);return false;}
    contour_free(out);*out=result;return true;
}
bool contour_mirror(LeafContour *out,const LeafContour *src,bool horizontal){
    return contour_transform(out,src,horizontal?-1:1,horizontal?1:-1,0,0,0);
}
/* Ear clipping keeps the exact boundary vertices, unlike slab triangulation.
   This is important for bevel/sweep caps: no T-junction along the rim. */
static bool ears(const LeafContour *s,uint32_t *tri){
    size_t n=s->count,k=0;uint32_t *p=malloc(n*sizeof *p);if(!p)return false;
    for(size_t i=0;i<n;i++)p[i]=(uint32_t)i;
    while(n>3){
        bool found=false;
        for(size_t i=0;i<n;i++){
            uint32_t a=p[(i+n-1)%n],b=p[i],c=p[(i+1)%n];
            P x=point(s,a),y=point(s,b),z=point(s,c);
            if(cross(sub(y,x),sub(z,y))<=1e-8f)continue;
            bool contains=false;
            for(size_t j=0;j<n;j++)if(p[j]!=a&&p[j]!=b&&p[j]!=c){
                P v=point(s,p[j]);
                if(cross(sub(y,x),sub(v,x))>=-1e-8f&&cross(sub(z,y),sub(v,y))>=-1e-8f&&
                   cross(sub(x,z),sub(v,z))>=-1e-8f){contains=true;break;}
            }
            if(contains)continue;
            tri[k++]=a;tri[k++]=b;tri[k++]=c;
            memmove(p+i,p+i+1,(n-i-1)*sizeof *p);n--;found=true;break;
        }
        if(!found){free(p);return false;}
    }
    tri[k++]=p[0];tri[k++]=p[1];tri[k++]=p[2];free(p);return true;
}
typedef struct { Vec3 origin,x,y,z; float normal_z,normal_out,scale; } Row;
static Vec3 place(Row r,P p){return vadd(r.origin,vadd(vmul(r.x,p.x*r.scale),vmul(r.y,p.y*r.scale)));}
static P corner_normal(const LeafContour *s,size_t i,bool outgoing,float crease){
    P a=edge_normal(point(s,i+s->count-1),point(s,i)),b=edge_normal(point(s,i),point(s,i+1));
    if(dot(a,b)>=cosf(crease))return unit(add(a,b));
    return outgoing?b:a;
}
static bool build(LeafIndexedMesh *out,const LeafContour *s,const Row *rows,
                  const LeafContour *profiles,size_t count,float crease,bool caps,Color color){
    size_t n=s->count, stride=n*2;
    LeafIndexedMesh m={.vertex_count=count*stride+(caps?2*n:0),
        .index_count=(count-1)*n*6+(caps?(n-2)*6:0)};
    m.vertices=calloc(m.vertex_count,sizeof *m.vertices);
    m.indices=malloc(m.index_count*sizeof *m.indices);
    uint32_t *tri=caps?malloc((n-2)*3*sizeof *tri):NULL;
    float *arc=calloc(n+1,sizeof *arc);
    if(!m.vertices||!m.indices||!arc||(caps&&(!tri||!ears(profiles?profiles:s,tri))))goto fail;
    for(size_t j=0;j<n;j++){P d=sub(point(s,j+1),point(s,j));arc[j+1]=arc[j]+hypotf(d.x,d.y);}
    size_t k=0;
    for(size_t i=0;i<count;i++){
        Row r=rows[i];const LeafContour *p=profiles?profiles+i:s;
        for(size_t j=0;j<n;j++)for(int end=0;end<2;end++){
            size_t v=(j+end)%n,id=i*stride+j*2+end;
            P no=corner_normal(s,v,!end,crease);
            Vec3 normal=vunit(vadd(vmul(r.z,r.normal_z),vmul(vadd(vmul(r.x,no.x),vmul(r.y,no.y)),r.normal_out)));
            if(!profiles){
                /* Actual swept surface derivative includes scale, curved
                   path and user twist, not just the transverse outline. */
                Vec3 across=vadd(vmul(r.x,-no.y),vmul(r.y,no.x));
                Vec3 along=vsub(place(rows[i+1<count?i+1:i],point(s,v)),
                                place(rows[i?i-1:i],point(s,v)));
                normal=vunit(vcross(across,along));
            }
            m.vertices[id]=(LeafIndexedVertex){.vertex={place(r,point(p,v)),normal,color},
                .uv={arc[j+end]/arc[n],(float)i/(count-1)}};
        }
        if(i)for(size_t j=0;j<n;j++){
            uint32_t a=(uint32_t)((i-1)*stride+j*2),b=a+1,c=(uint32_t)(i*stride+j*2),d=c+1;
            m.indices[k++]=a;m.indices[k++]=b;m.indices[k++]=d;
            m.indices[k++]=a;m.indices[k++]=d;m.indices[k++]=c;
        }
    }
    if(caps)for(int end=0;end<2;end++){
        size_t row=end?count-1:0;Row r=rows[row];const LeafContour *p=profiles?profiles+row:s;
        LeafBounds2 b;if(!contour_bounds(p,&b))goto fail;
        uint32_t base=(uint32_t)(count*stride+end*n);
        for(size_t j=0;j<n;j++){
            P v=point(p,j);
            m.vertices[base+j]=(LeafIndexedVertex){.vertex={place(r,v),vmul(r.z,end?1:-1),color},
                .uv={(v.x-b.min.x)/(b.max.x-b.min.x),(v.y-b.min.y)/(b.max.y-b.min.y)}};
        }
        if(!ears(p,tri))goto fail;
        for(size_t j=0;j<(n-2)*3;j+=3){
            m.indices[k++]=base+tri[j];m.indices[k++]=base+tri[j+(end?1:2)];m.indices[k++]=base+tri[j+(end?2:1)];
        }
    }
    if(k!=m.index_count||!indexed_tangents(&m))goto fail;
    free(arc);free(tri);indexed_free(out);*out=m;return true;
fail:
    free(arc);free(tri);indexed_free(&m);return false;
}
bool profile_extrude(LeafIndexedMesh *out,const LeafContour *shape,float depth,float bevel,
                     unsigned bs,unsigned steps,float crease,bool centered,Color color){
    LeafContour s={0};if(!out||!isfinite(depth)||depth<=0||!isfinite(bevel)||bevel<0||
       !steps||steps>256||bs>64||!isfinite(crease)||!ccw(&s,shape))return false;
    bevel=fminf(bevel,.45f*depth);if(bevel>0&&!bs){contour_free(&s);return false;}
    size_t count=steps+1+(bevel>0?2*bs:0);
    Row *rows=calloc(count,sizeof *rows);LeafContour *p=calloc(count,sizeof *p);
    if(!rows||!p){free(rows);free(p);contour_free(&s);return false;}
    float z0=centered?-depth*.5f:0;
    bool ok=true;
    for(size_t i=0;i<count;i++){
        float z,inset=0,nz=0,no=1;
        if(bevel>0&&i<bs){
            float a=(float)i/bs*LEAF_PI*.5f;
            z=bevel*(1-cosf(a));inset=bevel*(1-sinf(a));nz=-cosf(a);no=sinf(a);
        }else if(bevel>0&&i>bs+steps){
            float a=(float)(count-1-i)/bs*LEAF_PI*.5f;
            z=depth-bevel*(1-cosf(a));inset=bevel*(1-sinf(a));nz=cosf(a);no=sinf(a);
        }else z=bevel+(depth-2*bevel)*(float)(i-(bevel>0?bs:0))/steps;
        rows[i]=(Row){V3(0,0,z0+z),V3(1,0,0),V3(0,1,0),V3(0,0,1),nz,no,1};
        ok=inset>1e-7f?contour_offset(p+i,&s,-inset):contour_set(p+i,s.points,s.count);
        if(!ok)break;
    }
    if(ok)ok=build(out,&s,rows,p,count,crease,true,color);
    for(size_t i=0;i<count;i++)contour_free(p+i);
    free(rows);free(p);contour_free(&s);return ok;
}
bool profile_sweep(LeafIndexedMesh *out,const LeafContour *shape,OrganicPathFn path,
                   LeafSweepOptions o,Color color,void *user){
    LeafContour s={0};if(!out||!path||!o.steps||o.steps>512||!isfinite(o.crease)||!ccw(&s,shape))return false;
    size_t n=o.steps+1;Row *rows=calloc(n,sizeof *rows);Vec3 *p=malloc(n*sizeof *p);
    if(!rows||!p){free(rows);free(p);contour_free(&s);return false;}
    bool ok=true;Vec3 frame=V3(1,0,0);
    for(size_t i=0;i<n;i++){p[i]=path((float)i/o.steps,user);if(!isfinite(vlen(p[i])))ok=false;}
    for(size_t i=0;ok&&i<n;i++){
        Vec3 d=vsub(p[i+1<n?i+1:i],p[i?i-1:i]);
        if(vlen(d)<1e-6f){ok=false;break;}
        Vec3 z=vunit(d);
        if(!i)frame=vunit(vcross(fabsf(z.y)<.92f?V3(0,1,0):V3(0,0,1),z));
        else{
            /* Rotation-minimizing transport: shortest rotation between tangents. */
            Vec3 old=rows[i-1].z,axis=vcross(old,z);float c=vdot(old,z);
            if(c<-.999f){ok=false;break;}
            frame=vadd(frame,vadd(vcross(axis,frame),vmul(vcross(axis,vcross(axis,frame)),1/(1+c))));
            frame=vunit(vsub(frame,vmul(z,vdot(frame,z))));
        }
        Vec3 y=vcross(z,frame);float u=(float)i/o.steps,a=o.twist?o.twist(u,user):0,scale=o.scale?o.scale(u,user):1;
        if(!isfinite(a)||!isfinite(scale)||scale<=0){ok=false;break;}
        rows[i]=(Row){p[i],vadd(vmul(frame,cosf(a)),vmul(y,sinf(a))),
            vadd(vmul(frame,-sinf(a)),vmul(y,cosf(a))),z,0,1,scale};
    }
    if(ok)ok=build(out,&s,rows,NULL,n,o.crease,o.caps,color);
    free(p);free(rows);contour_free(&s);return ok;
}
