#include "../Tanuki/bestiary.h"
#include "../Tanuki/models.h"
#include "../Tanuki/sculpts.h"
#include "../Leaf/shapes.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {const char*key;float matrix[16],color[4],emission;} SourceBeastPart;
typedef struct {int species,stage;float clock,walk,dist,cr,lu,st,fl,guard;int count;SourceBeastPart parts[64];} SourceBeastFrame;
#include "fixtures/r39_beast_art.h"
#define COUNT(a) (sizeof(a)/sizeof(*a))
typedef struct {const SourceBeastFrame*f;unsigned pass,fail,index;} Check;
static bool compare(void*user,const char*key,Mat4 m,Color c,float em){
    Check*a=user;assert(a->index<(unsigned)a->f->count);const SourceBeastPart*p=a->f->parts+a->index++;
    float d=0;for(int k=0;k<16;k++)d=fmaxf(d,fabsf(m.m[k]-p->matrix[k]));
    bool ok=d<.002f&&!strcmp(key,p->key)&&fabsf(c.r-p->color[0])<.0001f&&fabsf(c.g-p->color[1])<.0001f&&fabsf(c.b-p->color[2])<.0001f&&fabsf(c.a-p->color[3])<.0001f&&fabsf(em-p->emission)<.0001f;
    if(!ok&&a->fail<3)fprintf(stderr,"species%d stage%d part%u %s/%s diff %.4f emission%.3f/%.3f\n",a->f->species,a->f->stage,a->index-1,key,p->key,d,em,p->emission);
    a->pass+=ok;a->fail+=!ok;return true;
}
int main(void){
    const Species species[]={LANTERN_MOTH,BRIAR_MAW,PAPER_MANTIS,GLASS_WISP,ARCHIVE_WARDEN,RED_SENTINEL,ASTRONOMER};unsigned full=0,matched=0,total=0;
    for(unsigned j=0;j<COUNT(frames);j++){
        const SourceBeastFrame*f=frames+j;Check check={.f=f};
        FoePose pose={.clock=f->clock,.distance=f->dist,.walk=f->walk,.crouch=f->cr,.lunge=f->lu,.stun=f->st,.flash=f->fl,.guard=f->guard,.emerge=1};
        beast_source_part_sink(compare,&check);
        assert(beast_source_art(NULL,species[f->species],(ModelRoot){V3(0,0,0),0,1},pose,f->stage,false));
        assert(check.index==(unsigned)f->count);full+=!check.fail;matched+=check.pass;total+=f->count;
    }
    beast_source_part_sink(NULL,NULL);
    Mesh m={0};leaf_unit_mesh_economy(true);game_sculpt_economy(true);
    for(unsigned j=0;j<COUNT(species);j++){m.count=0;assert(beast_source_art(&m,species[j],(ModelRoot){V3(0,0,0),0,1},FoePose_rest(),3,true)&&m.count>30&&!m.failed);}
    printf("Source bestiary: %u/%u exact named part transforms, pigments and emissive channels; %u/%zu complete poses. CPU meshing all seven passes.\n",matched,total,full,COUNT(frames));
    mesh_free(&m);beast_models_destroy();model_wildlife_cache_destroy();game_sculpt_destroy();
    return full!=COUNT(frames);
}
