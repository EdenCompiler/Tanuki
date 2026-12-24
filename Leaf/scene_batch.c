#include "scene_batch.h"
#include <stdlib.h>
#include <string.h>
typedef struct {size_t range;float distance;} Candidate;
static int compare(const void *a,const void *b){
    const Candidate *x=a,*y=b;
    return x->distance<y->distance?-1:x->distance>y->distance?1:x->range<y->range?-1:x->range>y->range?1:0;
}
bool leaf_scene_partition(Mesh *src,Mesh *near,const LeafSceneRange *ranges,size_t count,Vec3 focus,float radius,size_t budget){
    if(!src||!near||src==near||src->failed||(!ranges&&count)||radius<0)return false;
    for(size_t i=0,end=0;i<count;i++){
        LeafSceneRange r=ranges[i];
        if(r.first%3||r.count%3||r.first<end||r.first>src->count||r.count>src->count-r.first)return false;
        end=r.first+r.count;
    }
    if(!count){mesh_clear(near);return true;}
    Candidate *choice=malloc(count*sizeof *choice);
    bool *selected=calloc(count,sizeof *selected);
    if(!choice||!selected){free(choice);free(selected);return false;}
    size_t n=0,used=0;
    for(size_t i=0;i<count;i++){
        float d=xzdist(focus,ranges[i].center);
        if(d<=radius)choice[n++]=(Candidate){i,d};
    }
    qsort(choice,n,sizeof *choice,compare);
    for(size_t i=0;i<n;i++){
        size_t k=choice[i].range;
        if(ranges[k].count<=budget-used){selected[k]=true;used+=ranges[k].count;}
    }
    mesh_clear(near);
    for(size_t i=0;i<count;i++)if(selected[i]){
        LeafSceneRange r=ranges[i];
        for(size_t k=r.first;k<r.first+r.count;k+=3)
            mesh_triangle(near,src->v[k],src->v[k+1],src->v[k+2]);
    }
    if(near->failed){mesh_clear(near);free(choice);free(selected);return false;}
    size_t read=0,write=0;
    for(size_t i=0;i<count;i++)if(selected[i]){
        LeafSceneRange r=ranges[i];size_t size=r.first-read;
        memmove(src->v+write,src->v+read,size*sizeof(Vertex));write+=size;read=r.first+r.count;
    }
    memmove(src->v+write,src->v+read,(src->count-read)*sizeof(Vertex));
    src->count=write+src->count-read;
    free(choice);free(selected);return true;
}
