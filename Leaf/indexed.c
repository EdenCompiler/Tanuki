#include "indexed.h"
#include <stdlib.h>
#include <string.h>

void indexed_free(LeafIndexedMesh *m) {
    if (!m) return;
    free(m->vertices); free(m->indices);
    *m = (LeafIndexedMesh){0};
}
static bool finite_vertex(const LeafIndexedVertex *v) {
    const Vertex *p=&v->vertex;
    return isfinite(p->position.x)&&isfinite(p->position.y)&&isfinite(p->position.z)&&
        isfinite(p->normal.x)&&isfinite(p->normal.y)&&isfinite(p->normal.z)&&
        isfinite(p->color.r)&&isfinite(p->color.g)&&isfinite(p->color.b)&&isfinite(p->color.a)&&
        isfinite(v->uv.u)&&isfinite(v->uv.v);
}
bool indexed_valid(const LeafIndexedMesh *m) {
    if(!m||!m->vertices||!m->indices||!m->vertex_count||!m->index_count||
       m->index_count%3||m->vertex_count>UINT32_MAX) return false;
    for(size_t i=0;i<m->vertex_count;i++) if(!finite_vertex(m->vertices+i))return false;
    for(size_t i=0;i<m->index_count;i++) if(m->indices[i]>=m->vertex_count)return false;
    return true;
}
static uint32_t hash_vertex(const LeafIndexedVertex *v) {
    /* Normalize signed zero without treating distinct UV seams as duplicates. */
    const float a[]={v->vertex.position.x,v->vertex.position.y,v->vertex.position.z,
        v->vertex.normal.x,v->vertex.normal.y,v->vertex.normal.z,
        v->vertex.color.r,v->vertex.color.g,v->vertex.color.b,v->vertex.color.a,v->uv.u,v->uv.v};
    uint32_t h=2166136261u;
    for(size_t i=0;i<sizeof a/sizeof *a;i++){
        uint32_t bits=0;if(a[i]!=0)memcpy(&bits,a+i,4);
        h=(h^bits)*16777619u;
    }
    for(int i=0;i<4;i++){
        h=(h^v->vertex.surface[i])*16777619u;
        h=(h^v->vertex.optics[i])*16777619u;
        h=(h^v->vertex.art[i])*16777619u;
    }
    return leaf_hash(h);
}
static bool same_vertex(const LeafIndexedVertex *a,const LeafIndexedVertex *b) {
    Vertex x=a->vertex,y=b->vertex;
    return x.position.x==y.position.x&&x.position.y==y.position.y&&x.position.z==y.position.z&&
        x.normal.x==y.normal.x&&x.normal.y==y.normal.y&&x.normal.z==y.normal.z&&
        x.color.r==y.color.r&&x.color.g==y.color.g&&x.color.b==y.color.b&&x.color.a==y.color.a&&
        a->uv.u==b->uv.u&&a->uv.v==b->uv.v&&
        !memcmp(x.surface,y.surface,4)&&!memcmp(x.optics,y.optics,4)&&!memcmp(x.art,y.art,4);
}
bool indexed_tangents(LeafIndexedMesh *m) {
    if(!indexed_valid(m)||m->vertex_count>SIZE_MAX/(2*sizeof(Vec3)))return false;
    Vec3 *sum=calloc(m->vertex_count*2,sizeof(Vec3));if(!sum)return false;
    Vec3 *bit=sum+m->vertex_count;
    for(size_t i=0;i<m->index_count;i+=3){
        uint32_t a=m->indices[i],b=m->indices[i+1],c=m->indices[i+2];
        const LeafIndexedVertex *x=m->vertices+a,*y=m->vertices+b,*z=m->vertices+c;
        Vec3 e=vsub(y->vertex.position,x->vertex.position),f=vsub(z->vertex.position,x->vertex.position);
        float u=y->uv.u-x->uv.u,v=y->uv.v-x->uv.v,w=z->uv.u-x->uv.u,q=z->uv.v-x->uv.v;
        float det=u*q-v*w;
        if(fabsf(det)<1e-10f||!isfinite(det))continue;
        Vec3 t=vmul(vsub(vmul(e,q),vmul(f,v)),1/det),
            s=vmul(vsub(vmul(f,u),vmul(e,w)),1/det);
        uint32_t ids[]={a,b,c};
        for(int j=0;j<3;j++){uint32_t k=ids[j];sum[k]=vadd(sum[k],t);bit[k]=vadd(bit[k],s);}
    }
    for(size_t i=0;i<m->vertex_count;i++){
        LeafIndexedVertex *v=m->vertices+i; Vec3 n=vunit(v->vertex.normal);
        Vec3 t=vsub(sum[i],vmul(n,vdot(n,sum[i])));
        if(vlen(t)<1e-5f||!isfinite(vlen(t)))t=vcross(fabsf(n.y)<.95f?V3(0,1,0):V3(1,0,0),n);
        t=vunit(t);
        v->tangent[0]=t.x;v->tangent[1]=t.y;v->tangent[2]=t.z;
        v->tangent[3]=vdot(vcross(n,t),bit[i])<0?-1:1;
    }
    free(sum);return true;
}
bool indexed_from_mesh(LeafIndexedMesh *out,const Mesh *src,const LeafUV *uv,
                       LeafUVMode projection,Vec3 origin,Vec3 size) {
    if(!out||!src||src->failed||!src->v||!src->count||src->count%3||
       src->count>UINT32_MAX/2||src->count>SIZE_MAX/sizeof(LeafIndexedVertex))return false;
    LeafIndexedMesh m={0};
    size_t cap=1;while(cap<src->count*2)cap*=2;
    uint32_t *slots=calloc(cap,sizeof *slots);
    m.vertices=malloc(src->count*sizeof *m.vertices);
    m.indices=malloc(src->count*sizeof *m.indices);
    if(!slots||!m.vertices||!m.indices)goto fail;
    m.index_count=src->count;
    for(size_t i=0;i<src->count;i+=3){
        LeafIndexedVertex tri[3]={0};
        for(int k=0;k<3;k++){
            tri[k].vertex=src->v[i+k];
            tri[k].uv=uv?uv[i+k]:leaf_uv_project(projection,tri[k].vertex.position,
                tri[k].vertex.normal,origin,size);
        }
        /* Periodic projection unwraps per triangle rather than interpolating
           across the entire texture at the cylindrical/spherical seam. */
        if(!uv&&(projection==LEAF_UV_CYLINDER||projection==LEAF_UV_SPHERE)){
            float lo=fminf(tri[0].uv.u,fminf(tri[1].uv.u,tri[2].uv.u));
            float hi=fmaxf(tri[0].uv.u,fmaxf(tri[1].uv.u,tri[2].uv.u));
            if(hi-lo>.5f)for(int k=0;k<3;k++)if(tri[k].uv.u<.5f)tri[k].uv.u+=1;
        }
        for(int k=0;k<3;k++){
            if(!finite_vertex(tri+k))goto fail;
            size_t slot=hash_vertex(tri+k)&(cap-1);
            while(slots[slot]&&!same_vertex(m.vertices+slots[slot]-1,tri+k))
                slot=(slot+1)&(cap-1);
            if(!slots[slot]){
                m.vertices[m.vertex_count]=tri[k];slots[slot]=(uint32_t)++m.vertex_count;
            }
            m.indices[i+k]=slots[slot]-1;
        }
    }
    free(slots); slots=NULL;
    if(!indexed_tangents(&m))goto fail;
    LeafIndexedVertex *small=realloc(m.vertices,m.vertex_count*sizeof *m.vertices);
    if(small)m.vertices=small;
    indexed_free(out);*out=m;return true;
fail:
    free(slots);indexed_free(&m);return false;
}
bool indexed_to_mesh(Mesh *out,const LeafIndexedMesh *src) {
    if(!out||!indexed_valid(src))return false;
    Mesh m={0};
    for(size_t i=0;i<src->index_count;i+=3)
        mesh_triangle(&m,src->vertices[src->indices[i]].vertex,
            src->vertices[src->indices[i+1]].vertex,src->vertices[src->indices[i+2]].vertex);
    if(m.failed){mesh_free(&m);return false;}
    mesh_free(out);*out=m;return true;
}

bool indexed_parametric(LeafIndexedMesh *out,ParametricFn surface,PaintFn paint,
                        void *user,unsigned nu,unsigned nv,bool flip){
    if(!out||!surface||nu<1||nv<1||nu>512||nv>512)return false;
    LeafIndexedMesh m={.vertex_count=(size_t)(nu+1)*(nv+1),.index_count=(size_t)nu*nv*6};
    m.vertices=calloc(m.vertex_count,sizeof *m.vertices);m.indices=malloc(m.index_count*sizeof *m.indices);
    if(!m.vertices||!m.indices)goto fail;
    for(unsigned j=0;j<=nv;j++)for(unsigned i=0;i<=nu;i++){
        float u=(float)i/nu,v=(float)j/nv,uc=clampf(u,.001f,.999f),vc=clampf(v,.001f,.999f);
        Vec3 p=surface(u,v,user),du=vsub(surface(uc+.001f,vc,user),surface(uc-.001f,vc,user)),
            dv=vsub(surface(uc,vc+.001f,user),surface(uc,vc-.001f,user));
        Vec3 n=vunit(vcross(dv,du));if(flip)n=vmul(n,-1);
        m.vertices[(size_t)j*(nu+1)+i]=(LeafIndexedVertex){
            .vertex={p,n,paint?paint(p,n,u,v,user):RGB(1,1,1)},.uv={u,v}};
    }
    size_t k=0;
    for(unsigned j=0;j<nv;j++)for(unsigned i=0;i<nu;i++){
        uint32_t a=j*(nu+1)+i,b=a+1,c=a+nu+1,d=c+1;
        m.indices[k++]=a;m.indices[k++]=flip?b:c;m.indices[k++]=flip?c:b;
        m.indices[k++]=b;m.indices[k++]=flip?d:c;m.indices[k++]=flip?c:d;
    }
    if(!indexed_tangents(&m))goto fail;
    indexed_free(out);*out=m;return true;
fail:indexed_free(&m);return false;
}
bool indexed_merge(LeafIndexedMesh *out,const LeafIndexedMesh *const *parts,size_t count){
    if(!out||!parts||!count)return false;
    LeafIndexedMesh m={0};
    for(size_t i=0;i<count;i++){
        if(!indexed_valid(parts[i])||parts[i]->vertex_count>UINT32_MAX-m.vertex_count||
           parts[i]->index_count>SIZE_MAX/sizeof(uint32_t)-m.index_count)return false;
        m.vertex_count+=parts[i]->vertex_count;m.index_count+=parts[i]->index_count;
    }
    if(m.vertex_count>SIZE_MAX/sizeof *m.vertices)return false;
    m.vertices=malloc(m.vertex_count*sizeof *m.vertices);m.indices=malloc(m.index_count*sizeof *m.indices);
    if(!m.vertices||!m.indices){indexed_free(&m);return false;}
    size_t v=0,k=0;
    for(size_t i=0;i<count;i++){
        const LeafIndexedMesh *p=parts[i];
        memcpy(m.vertices+v,p->vertices,p->vertex_count*sizeof *m.vertices);
        for(size_t j=0;j<p->index_count;j++)m.indices[k++]=(uint32_t)v+p->indices[j];
        v+=p->vertex_count;
    }
    indexed_free(out);*out=m;return true;
}
bool indexed_transform(LeafIndexedMesh *out,const LeafIndexedMesh *src,Mat4 x){
    if(!out||!indexed_valid(src))return false;
    for(int i=0;i<16;i++)if(!isfinite(x.m[i]))return false;
    if(x.m[3]!=0||x.m[7]!=0||x.m[11]!=0||x.m[15]!=1)return false;
    Vec3 a=V3(x.m[0],x.m[1],x.m[2]),b=V3(x.m[4],x.m[5],x.m[6]),c=V3(x.m[8],x.m[9],x.m[10]),
        t=V3(x.m[12],x.m[13],x.m[14]),an=vcross(b,c),bn=vcross(c,a),cn=vcross(a,b);
    float det=vdot(a,an);if(!isfinite(det)||fabsf(det)<1e-9f)return false;
    LeafIndexedMesh m={0};const LeafIndexedMesh *parts[]={src};
    if(!indexed_merge(&m,parts,1))return false;
    for(size_t i=0;i<m.vertex_count;i++){
        Vertex *v=&m.vertices[i].vertex;Vec3 p=v->position,n=v->normal;
        v->position=vadd(t,vadd(vmul(a,p.x),vadd(vmul(b,p.y),vmul(c,p.z))));
        v->normal=vunit(vmul(vadd(vmul(an,n.x),vadd(vmul(bn,n.y),vmul(cn,n.z))),1/det));
    }
    if(det<0)for(size_t i=0;i<m.index_count;i+=3){uint32_t k=m.indices[i+1];m.indices[i+1]=m.indices[i+2];m.indices[i+2]=k;}
    if(!indexed_tangents(&m)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
bool indexed_write_obj(const LeafIndexedMesh *m,FILE *out,const char *mtl){
    if(!out||!indexed_valid(m))return false;
    fprintf(out,"# Leaf indexed procedural model\n");
    if(mtl)fprintf(out,"mtllib %s\nusemtl leaf\n",mtl);
    for(size_t i=0;i<m->vertex_count;i++){
        Vec3 p=m->vertices[i].vertex.position;fprintf(out,"v %.9g %.9g %.9g\n",p.x,p.y,p.z);
    }
    for(size_t i=0;i<m->vertex_count;i++){
        LeafUV uv=m->vertices[i].uv;fprintf(out,"vt %.9g %.9g\n",uv.u,uv.v);
    }
    for(size_t i=0;i<m->vertex_count;i++){
        Vec3 n=m->vertices[i].vertex.normal;fprintf(out,"vn %.9g %.9g %.9g\n",n.x,n.y,n.z);
    }
    for(size_t i=0;i<m->index_count;i+=3){
        fputs("f",out);
        for(int j=0;j<3;j++){unsigned long k=(unsigned long)m->indices[i+j]+1;fprintf(out," %lu/%lu/%lu",k,k,k);}
        fputc('\n',out);
    }
    return !ferror(out);
}
