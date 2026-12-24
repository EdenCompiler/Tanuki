#include "mesh_pack.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
_Static_assert(sizeof(Vertex)%4==0,"Vertex hash requires complete 32-bit words");
static uint32_t hash_vertex(const Vertex *v){
    /* Hash every packed field, including the optical and art bytes. */
    uint32_t h=2166136261u;
    for(size_t i=0;i<sizeof *v;i+=4){uint32_t w;memcpy(&w,(const unsigned char*)v+i,4);h=(h^w)*16777619u;}
    h^=h>>16;h*=0x7feb352du;h^=h>>15;return h;
}
bool leaf_mesh_pack(const Mesh *source,LeafPackedMesh *pack){
    if(!source||!pack||source->failed||source->count%3||source->count>3000000||
       (source->count&&!source->v))return false;
    size_t n=source->count;
    if(!n){leaf_mesh_pack_free(pack);return true;}
    LeafPackedMesh p={.vertices=malloc(n*sizeof(Vertex)),.indices=malloc(n*4),.index_count=n};
    size_t cap=64;while(cap<n*2)cap*=2;
    uint32_t *slots=calloc(cap,sizeof *slots);
    if(!p.vertices||!p.indices||!slots){free(slots);leaf_mesh_pack_free(&p);return false;}
    for(size_t i=0;i<n;i++){
        const Vertex *v=source->v+i;size_t at=hash_vertex(v)&(cap-1);
        while(slots[at]&&memcmp(v,p.vertices+slots[at]-1,sizeof *v))at=(at+1)&(cap-1);
        if(!slots[at]){p.vertices[p.vertex_count]=*v;slots[at]=(uint32_t)++p.vertex_count;}
        p.indices[i]=slots[at]-1;
    }
    free(slots);leaf_mesh_pack_free(pack);*pack=p;return true;
}
void leaf_mesh_pack_free(LeafPackedMesh *p){if(p){free(p->vertices);free(p->indices);*p=(LeafPackedMesh){0};}}

/* Lindstrom-style spatial vertex clustering. Keep different materials, art
   tags, hard normal regions, and strongly different pigments separate. */
typedef struct {int32_t xyz[3];uint8_t direction[3],rgba[4],surface[4],optics[4],art[4];} LodKey;
typedef struct {LodKey key;Vertex v;uint32_t n;} LodCell;
static uint32_t lod_hash(const LodKey *key) {
    uint32_t h=2166136261u;
    for(size_t i=0;i<sizeof *key;i++)h=(h^((const uint8_t*)key)[i])*16777619u;
    return h^(h>>16);
}
bool leaf_mesh_cluster(const Mesh *source,float cell,Mesh *out) {
    if(!source||!out||source==out||source->failed||!source->v||source->count%3||
       source->count>1000000||cell<=0||!isfinite(cell))return false;
    size_t n=source->count,cap=64,count=0;while(cap<n*2)cap*=2;
    LodCell *cells=calloc(n,sizeof *cells);uint32_t *slots=calloc(cap,4),*indices=malloc(n*4);
    Mesh result={0};bool ok=cells&&slots&&indices;
    float inv=1.f/cell;
    if(ok)for(size_t i=0;i<n;i++){
        const Vertex *v=source->v+i;LodKey key={0};
        float pp[]={v->position.x,v->position.y,v->position.z};
        float nn[]={v->normal.x,v->normal.y,v->normal.z};
        float rgba[]={v->color.r,v->color.g,v->color.b,v->color.a};
        for(int k=0;k<3;k++){
            double x=(double)pp[k]*inv;if(!isfinite(x)||x<-2147483647.||x>2147483647.){ok=false;break;}
            key.xyz[k]=(int32_t)floor(x);key.direction[k]=(uint8_t)(clampf(nn[k]*1.5f+1.5f,0,3.99f));
        }
        if(!ok)break;
        for(int k=0;k<4;k++)key.rgba[k]=(uint8_t)(clampf(rgba[k],0,1)*15.99f);
        memcpy(key.surface,v->surface,4);memcpy(key.optics,v->optics,4);memcpy(key.art,v->art,4);
        size_t at=lod_hash(&key)&(cap-1);
        while(slots[at]&&memcmp(&cells[slots[at]-1].key,&key,sizeof key))at=(at+1)&(cap-1);
        if(!slots[at]){slots[at]=(uint32_t)++count;cells[count-1]=(LodCell){.key=key,.v=*v,.n=1};}
        else {
            LodCell *c=cells+slots[at]-1;float f=1.f/(float)++c->n;
            c->v.position=vlerp(c->v.position,v->position,f);
            c->v.normal=vlerp(c->v.normal,v->normal,f);
            c->v.color=RGBA(lerpf(c->v.color.r,v->color.r,f),lerpf(c->v.color.g,v->color.g,f),
                lerpf(c->v.color.b,v->color.b,f),lerpf(c->v.color.a,v->color.a,f));
        }
        indices[i]=slots[at]-1;
    }
    if(ok){
        for(size_t i=0;i<count;i++)cells[i].v.normal=vunit(cells[i].v.normal);
        float eps=cell*cell*1e-6f;eps*=eps;
        for(size_t i=0;i<n;i+=3){
            uint32_t a=indices[i],b=indices[i+1],c=indices[i+2];
            if(a==b||b==c||c==a)continue;
            Vec3 cross=vcross(vsub(cells[b].v.position,cells[a].v.position),vsub(cells[c].v.position,cells[a].v.position));
            if(vdot(cross,cross)<=eps)continue;
            mesh_triangle(&result,cells[a].v,cells[b].v,cells[c].v);
        }
        ok=!result.failed&&result.count>0;
    }
    free(cells);free(slots);free(indices);
    if(!ok){mesh_free(&result);return false;}
    mesh_free(out);*out=result;return true;
}

bool leaf_mesh_reduce_relative(const Mesh *m,float fraction,Mesh *out){
    if(!m||!m->v||m->count<600||!out||fraction<=0)return false;
    Vec3 lo=m->v[0].position,hi=lo;
    for(size_t i=1;i<m->count;i++){Vec3 p=m->v[i].position;lo=V3(fminf(lo.x,p.x),fminf(lo.y,p.y),fminf(lo.z,p.z));hi=V3(fmaxf(hi.x,p.x),fmaxf(hi.y,p.y),fmaxf(hi.z,p.z));}
    float d=fmaxf(hi.x-lo.x,fmaxf(hi.y-lo.y,hi.z-lo.z));
    if(!(d>0)||!leaf_mesh_cluster(m,d*fraction,out))return false;
    if(out->count>=m->count*9/10){mesh_free(out);return false;}return true;
}
