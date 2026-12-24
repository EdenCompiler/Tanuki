#include "sculpt.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static bool copy_mesh(LeafIndexedMesh *out,const LeafIndexedMesh *in) {
    const LeafIndexedMesh *parts[]={in};
    return indexed_merge(out,parts,1);
}
typedef struct { uint64_t key; uint32_t id; bool used; } Edge;
static uint32_t midpoint(LeafIndexedMesh *m,Edge *table,size_t mask,uint32_t a,uint32_t b) {
    uint32_t lo=a<b?a:b, hi=a<b?b:a;
    uint64_t key=((uint64_t)lo<<32)|hi;
    size_t h=leaf_hash(lo^leaf_hash(hi))&mask;
    while(table[h].used&&table[h].key!=key)h=(h+1)&mask;
    if(table[h].used)return table[h].id;
    LeafIndexedVertex x=m->vertices[a],y=m->vertices[b],z=x;
    z.vertex.position=vmul(vadd(x.vertex.position,y.vertex.position),.5f);
    z.vertex.normal=vunit(vadd(x.vertex.normal,y.vertex.normal));
    z.vertex.color=RGBA((x.vertex.color.r+y.vertex.color.r)*.5f,
                        (x.vertex.color.g+y.vertex.color.g)*.5f,
                        (x.vertex.color.b+y.vertex.color.b)*.5f,
                        (x.vertex.color.a+y.vertex.color.a)*.5f);
    z.uv=(LeafUV){(x.uv.u+y.uv.u)*.5f,(x.uv.v+y.uv.v)*.5f};
    for(int i=0;i<4;i++){
        z.vertex.surface[i]=(uint8_t)(((unsigned)x.vertex.surface[i]+y.vertex.surface[i]+1)/2);
        z.vertex.optics[i]=(uint8_t)(((unsigned)x.vertex.optics[i]+y.vertex.optics[i]+1)/2);
    }
    uint32_t id=(uint32_t)m->vertex_count++;
    m->vertices[id]=z;table[h]=(Edge){key,id,true};return id;
}
static bool subdivide_once(LeafIndexedMesh *out,const LeafIndexedMesh *in) {
    if(!indexed_valid(in)||in->index_count>3000000||in->vertex_count>UINT32_MAX-in->index_count)
        return false;
    size_t cap=1;while(cap<2*in->index_count)cap*=2;
    Edge *table=calloc(cap,sizeof *table);
    LeafIndexedMesh m={.vertex_count=in->vertex_count,.index_count=in->index_count*4};
    m.vertices=malloc((in->vertex_count+in->index_count)*sizeof *m.vertices);
    m.indices=malloc(m.index_count*sizeof *m.indices);
    if(!table||!m.vertices||!m.indices){free(table);indexed_free(&m);return false;}
    memcpy(m.vertices,in->vertices,in->vertex_count*sizeof *m.vertices);
    for(size_t i=0;i<in->index_count;i+=3){
        uint32_t a=in->indices[i],b=in->indices[i+1],c=in->indices[i+2];
        uint32_t ab=midpoint(&m,table,cap-1,a,b),bc=midpoint(&m,table,cap-1,b,c),ca=midpoint(&m,table,cap-1,c,a);
        const uint32_t ids[]={a,ab,ca,ab,b,bc,ca,bc,c,ab,bc,ca};
        memcpy(m.indices+i*4,ids,sizeof ids);
    }
    free(table);
    if(!indexed_tangents(&m)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
bool indexed_subdivide(LeafIndexedMesh *out,const LeafIndexedMesh *src,unsigned levels) {
    if(!out||levels>5||!indexed_valid(src))return false;
    LeafIndexedMesh m={0};if(!copy_mesh(&m,src))return false;
    for(unsigned i=0;i<levels;i++)if(!subdivide_once(&m,&m)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
typedef struct { int64_t x,y,z; size_t index; } Weld;
static int compare_weld(const void *a,const void *b) {
    const Weld *x=a,*y=b;
    if(x->x!=y->x)return x->x<y->x?-1:1;
    if(x->y!=y->y)return x->y<y->y?-1:1;
    if(x->z!=y->z)return x->z<y->z?-1:1;
    return 0;
}
bool indexed_smooth_normals(LeafIndexedMesh *m,float weld) {
    if(!indexed_valid(m)||!isfinite(weld)||weld<0)return false;
    size_t n=m->vertex_count;
    Vec3 *sum=calloc(n,sizeof *sum);Weld *groups=weld>0?malloc(n*sizeof *groups):NULL;
    if(!sum||(weld>0&&!groups)){free(sum);free(groups);return false;}
    for(size_t i=0;i<m->index_count;i+=3){
        uint32_t a=m->indices[i],b=m->indices[i+1],c=m->indices[i+2];
        Vec3 x=m->vertices[a].vertex.position,y=m->vertices[b].vertex.position,z=m->vertices[c].vertex.position;
        Vec3 normal=vcross(vsub(y,x),vsub(z,x));
        sum[a]=vadd(sum[a],normal);sum[b]=vadd(sum[b],normal);sum[c]=vadd(sum[c],normal);
    }
    if(groups){
        for(size_t i=0;i<n;i++){
            Vec3 p=m->vertices[i].vertex.position;
            double x=(double)p.x/weld,y=(double)p.y/weld,z=(double)p.z/weld;
            if(fabs(x)>9e18||fabs(y)>9e18||fabs(z)>9e18){free(sum);free(groups);return false;}
            groups[i]=(Weld){llround(x),llround(y),llround(z),i};
        }
        qsort(groups,n,sizeof *groups,compare_weld);
        for(size_t i=0;i<n;){
            size_t j=i+1;Vec3 normal=sum[groups[i].index];
            while(j<n&&!compare_weld(groups+i,groups+j)){normal=vadd(normal,sum[groups[j].index]);j++;}
            for(size_t k=i;k<j;k++)sum[groups[k].index]=normal;
            i=j;
        }
    }
    for(size_t i=0;i<n;i++)if(vlen(sum[i])>1e-10f)m->vertices[i].vertex.normal=vmul(sum[i],1.f/vlen(sum[i]));
    free(sum);free(groups);return indexed_tangents(m);
}
bool indexed_flat_normals(LeafIndexedMesh *out,const LeafIndexedMesh *src) {
    if(!out||!indexed_valid(src)||src->index_count>UINT32_MAX)return false;
    LeafIndexedMesh m={.vertex_count=src->index_count,.index_count=src->index_count};
    m.vertices=malloc(m.vertex_count*sizeof *m.vertices);m.indices=malloc(m.index_count*sizeof *m.indices);
    if(!m.vertices||!m.indices){indexed_free(&m);return false;}
    for(size_t i=0;i<m.index_count;i+=3){
        for(int j=0;j<3;j++){m.vertices[i+j]=src->vertices[src->indices[i+j]];m.indices[i+j]=(uint32_t)(i+j);}
        Vec3 a=m.vertices[i].vertex.position,b=m.vertices[i+1].vertex.position,c=m.vertices[i+2].vertex.position;
        Vec3 n=vunit(vcross(vsub(b,a),vsub(c,a)));
        for(int j=0;j<3;j++)m.vertices[i+j].vertex.normal=n;
    }
    if(!indexed_tangents(&m)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
bool indexed_deform(LeafIndexedMesh *out,const LeafIndexedMesh *src,MeshDeformer fn,const void *user) {
    if(!out||!fn||!indexed_valid(src))return false;
    LeafIndexedMesh m={0};if(!copy_mesh(&m,src))return false;
    for(size_t i=0;i<m.vertex_count;i++){
        Vertex *v=&m.vertices[i].vertex;
        Vec3 p=v->position,n=vunit(v->normal),a=vunit(vcross(fabsf(n.y)<.9f?V3(0,1,0):V3(1,0,0),n));
        Vec3 b=vcross(n,a);
        float e=.0005f;
        Vec3 dx=vsub(fn(vadd(p,vmul(a,e)),user),fn(vsub(p,vmul(a,e)),user));
        Vec3 dy=vsub(fn(vadd(p,vmul(b,e)),user),fn(vsub(p,vmul(b,e)),user));
        Vec3 normal=vcross(dx,dy);
        if(vlen(normal)<1e-12f||!isfinite(vlen(normal))){indexed_free(&m);return false;}
        v->position=fn(p,user);v->normal=vmul(normal,1.f/vlen(normal));
    }
    if(!indexed_tangents(&m)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
bool indexed_displace(LeafIndexedMesh *out,const LeafIndexedMesh *src,LeafDisplacement fn,
                      const void *user,float amount,float weld) {
    if(!out||!fn||!isfinite(amount)||!indexed_valid(src))return false;
    LeafIndexedMesh m={0};if(!copy_mesh(&m,src))return false;
    /* Welded normals keep UV seam duplicates together during displacement. */
    if(!indexed_smooth_normals(&m,weld)){indexed_free(&m);return false;}
    for(size_t i=0;i<m.vertex_count;i++){
        Vertex *v=&m.vertices[i].vertex;float d=amount*fn(v->position,user);
        if(!isfinite(d)){indexed_free(&m);return false;}
        v->position=vadd(v->position,vmul(v->normal,d));
    }
    if(!indexed_smooth_normals(&m,weld)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
