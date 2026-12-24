#include "frame_plan.h"
#include "spatial.h"
#include <stdlib.h>

void leaf_frame_subject(LeafFrameSubject *s,LeafFrameView view){
    Vec3 ray=vsub(s->center,view.eye);
    s->distance=vlen(ray);
    float depth=vdot(ray,view.forward);
    s->visible=screen_sphere_visible(view.eye,view.forward,view.right,view.up,
                    view.half_width,view.half_height,s->center,s->radius);
    /* Projected diameter in pixels, bounded near the camera plane. */
    s->pixels=s->visible?clampf(view.height*s->radius/(fmaxf(depth,s->radius*.7f)*
                                        fmaxf(view.half_height,.01f)),0,2.f*view.height):0;
    s->priority=(s->important?100000.f:0)+(s->urgent&&s->visible?1000.f:0)+
                   (s->visible?200.f:0)+s->pixels-fminf(s->distance,150)*.20f;
}
static int compare(const void *a,const void *b){
    const LeafFrameSubject *x=a,*y=b;
    return x->priority>y->priority?-1:x->priority<y->priority?1:x->id<y->id?-1:x->id>y->id?1:0;
}
void leaf_frame_sort(LeafFrameSubject *s,size_t n){if(n>1)qsort(s,n,sizeof *s,compare);}
LeafFrameStats leaf_frame_budget(bool low){
    return (LeafFrameStats){.ink_budget=low?170000:390000,
                            .detail_budget=low?125000:310000,
                            .total_budget=low?300000:510000};
}
int leaf_frame_detail(const LeafFrameSubject *s,LeafFrameLod *h,bool low,size_t used){
    float high=low?108:78, middle=low?45:33;
    int detail=s->pixels>=high?2:s->pixels>=middle?1:0;
    if(h->ready&&h->key==s->key&&s->visible){
        if(h->detail==2&&s->pixels>=high*.86f)detail=2;
        if(h->detail==1&&s->pixels>=middle*.86f&&s->pixels<high*1.14f)detail=1;
        if(h->detail==0&&s->pixels<middle*1.14f)detail=0;
    }
    if(!s->visible)detail=0;
    if(s->urgent&&s->visible&&s->pixels>middle)detail=detail<1?1:detail;
    if(s->important)detail=2;
    else{
        LeafFrameStats b=leaf_frame_budget(low);
        if(used>b.detail_budget&&detail==2)detail=1;
        if(used>b.total_budget)detail=0;
    }
    *h=(LeafFrameLod){s->key,(uint8_t)detail,true};return detail;
}
bool leaf_frame_wants_ink(const LeafFrameSubject *s,const LeafFrameStats *stats){
    return (s->important||(s->visible&&s->pixels>=18))&&stats->ink_vertices<stats->ink_budget;
}
bool leaf_frame_commit(LeafFrameStats *stats,Mesh *ink,Mesh *plain,Mesh *built,
                       size_t start,int detail,const LeafFrameSubject *s){
    if(!stats||!ink||!plain||!built||built->failed||start>built->count)return false;
    size_t n=built->count-start;
    if(built==ink&&n>stats->ink_budget-stats->ink_vertices){
        /* Move the complete actor range, never split anatomy across passes. */
        if(!mesh_append_vertices(plain,built->v+start,n))return false;
        built->count=start;built=plain;
    }
    stats->subjects++;stats->detail[detail<0?0:detail>2?2:detail]++;
    if(!s->visible)stats->offscreen++;
    if(built==ink){stats->ink_vertices+=n;stats->inked++;}
    else stats->plain_vertices+=n;
    return true;
}
