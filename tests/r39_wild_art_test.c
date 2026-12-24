#include "../Tanuki/models.h"
#include "../Tanuki/sculpts.h"
#include "../Leaf/shapes.h"
#include "../Tanuki/quad_anatomy.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {float matrix[16],color[4];} SourceWildPart;
typedef struct {int species;float clock,moving,walk;int count;SourceWildPart parts[40];} SourceWildFrame;
#include "fixtures/r39_wild_art.h"
#define COUNT(a) (sizeof(a)/sizeof(*(a)))
typedef struct {SourceWildPart parts[40];unsigned cnt;size_t vertices;} Actual;
static bool capture(void*user,const Mesh*asset,Transform t,Color c){
    Actual*a=user;assert(a->cnt<40&&asset&&asset->count);
    SourceWildPart*p=a->parts+a->cnt++;Mat4 m=transform_matrix(t);
    for(int k=0;k<16;k++)p->matrix[k]=m.m[k];
    p->color[0]=c.r;p->color[1]=c.g;p->color[2]=c.b;p->color[3]=c.a;
    a->vertices+=asset->count;
    return true;
}
int main(void){
    static const Species species[]={FOX,WOLF,DEER,HARE,SONGBIRD,HAWK};
    Mesh m={0};unsigned matched=0,full=0,want=0,fail=0;size_t max=0;
    leaf_unit_mesh_economy(true);game_sculpt_economy(true);
    for(unsigned j=0;j<COUNT(wildframes);j++){
        const SourceWildFrame*f=wildframes+j;Actual a={0};
        model_wildlife_part_sink(capture,&a);
        assert(model_source_wildlife(&m,species[f->species],(ModelRoot){V3(0,0,0),0,1},f->clock,f->moving,f->walk,0));
        assert(a.cnt==(unsigned)f->count&&!m.count);bool ok=true;want+=f->count;
        if(a.vertices>max)max=a.vertices;
        for(int p=0;p<f->count;p++){
            const SourceWildPart*x=a.parts+p,*y=f->parts+p;float diff=0,cdiff=0;
            for(int i=0;i<16;i++)diff=fmaxf(diff,fabsf(x->matrix[i]-y->matrix[i]));
            for(int i=0;i<4;i++)cdiff=fmaxf(cdiff,fabsf(x->color[i]-y->color[i]));
            bool same=diff<.0015f&&cdiff<.0001f;ok&=same;matched+=same;
            if(!same&&fail++<16)fprintf(stderr,"species%d frame%u part%d matrix diff%.4f color%.4f pos=%.3f %.3f %.3f / %.3f %.3f %.3f\n",f->species,j,p,diff,cdiff,x->matrix[12],x->matrix[13],x->matrix[14],y->matrix[12],y->matrix[13],y->matrix[14]);
        }
        full+=ok;
    }
    model_wildlife_part_sink(NULL,NULL);
    assert(model_source_wildlife(&m,HAWK,(ModelRoot){V3(1,4,2),.6f,1.55f},.9f,1,.5f,0)&&m.count);
    printf("R39 wildlife: %u/%u authored part matrix/color matches, %u/%zu full frames; low detail peak %zu instanced triangles.\n",matched,want,full,COUNT(wildframes),max/3);
    mesh_free(&m);model_wildlife_cache_destroy();game_sculpt_destroy();quad_anatomy_destroy();leaf_unit_mesh_cache_destroy();
    return full!=COUNT(wildframes);
}
