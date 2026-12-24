#include "../Tanuki/model_architecture.h"
#include "../Tanuki/room_plan.h"
#include "../Tanuki/dungeons.h"
#include "../Leaf/mesh_bank.h"
#include "../Leaf/shapes.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
typedef struct {const char *key,*surface;int matrix[12],color[4],emission;} PartFixture;
typedef struct {unsigned town,role,cottage,seed,floor,first,count;} RoomFixture;
typedef struct {unsigned id,first,count;} RuinFixture;
typedef struct {unsigned id,phase,secret;float time;unsigned first,count;} DynamicFixture;
#include "fixtures/r39_interiors_ruins.h"
#include "fixtures/r39_ruin_dynamic_models.h"
typedef struct {unsigned first,count,total,errors;bool hall,*found;const PartFixture *parts;} Check;
static void match(void *context,const char *key,Mat4 mat,Color tint,const char *surface,float emission){
    Check *q=context;q->total++;
    static const int indices[]={0,1,2,4,5,6,8,9,10,12,13,14};
    float rgba[]={tint.r,tint.g,tint.b,tint.a};
    for(unsigned i=0;i<q->count;i++){
        const PartFixture *p=&(q->parts?q->parts:source_parts)[q->first+i];
        if(q->found[i]||strcasecmp(key,p->key)||strcmp(surface,p->surface))continue;
        bool same=fabsf(1000*emission-p->emission)<=1.1f;
        for(int k=0;k<12&&same;k++){
            float scale=q->hall?(indices[k]%4==0?1.22f:1.12f):1;
            same=fabsf(mat.m[indices[k]]*1000-p->matrix[k]*scale)<=1.8f;
        }
        for(int k=0;k<4&&same;k++)same=fabsf(1000*rgba[k]-p->color[k])<=1.1f;
        if(same){q->found[i]=true;return;}
    }
    if(q->errors<4)fprintf(stderr,"unmatched %s (%s) at %.4f %.4f %.4f scale %.3f %.3f %.3f\n",key,surface,mat.m[12],mat.m[13],mat.m[14],mat.m[0],mat.m[5],mat.m[10]);q->errors++;
}
static unsigned finish(Check *q){
    unsigned missing=0;for(unsigned i=0;i<q->count;i++)missing+=!q->found[i];
    free(q->found);return missing+q->errors;
}
int main(void){
    assert(leaf_reference_open("assets/reference-sculpts.lmf6"));leaf_unit_mesh_economy(true);
    Mesh m={0};unsigned errors=0,room_pieces=0,ruin_pieces=0,floors=0,ruins=0;
    for(unsigned i=0;i<sizeof source_rooms/sizeof *source_rooms;i++){
        const RoomFixture *r=&source_rooms[i];Vec3 dims=village_blueprint(r->role,r->cottage,r->seed);
        Building b={.town=r->town,.role=r->role,.source_cottage=r->cottage,.source_room=0xa7,
                    .seed=r->seed,.width=dims.x,.length=dims.z,.height=dims.y,.built=true,.hp=100};
        if(r->role==HALL){b.width*=1.22f;b.length*=1.12f;}
        Check q={.first=r->first,.count=r->count,.hall=r->role==HALL,.found=calloc(r->count,sizeof(bool))};assert(q.found);
        assert(model_source_furniture_parts(&b,r->floor,match,&q));
        unsigned bad=finish(&q);if(bad)fprintf(stderr,"town %u role %u seed %u floor %u: %u mismatches (%u vs %u parts)\n",r->town,r->role,r->seed,r->floor,bad,q.total,q.count);
        errors+=bad;room_pieces+=q.total;
        mesh_clear(&m);assert(model_source_building_cutaway(&m,&b,r->floor)&&m.count&&!m.failed);floors++;
    }
    for(unsigned i=0;i<sizeof source_ruins/sizeof *source_ruins;i++){
        const RuinFixture *r=&source_ruins[i];Check q={.first=r->first,.count=r->count,.found=calloc(r->count,sizeof(bool))};assert(q.found);
        assert(model_source_ruin_parts(r->id,match,&q));
        unsigned bad=finish(&q);if(bad)fprintf(stderr,"ruin %u: %u mismatches (%u vs %u parts)\n",r->id,bad,q.total,q.count);
        errors+=bad;ruin_pieces+=q.total;
        mesh_clear(&m);assert(model_source_ruin_static(&m,r->id)&&m.count&&!m.failed);ruins++;
        mesh_clear(&m);assert(model_source_ruin_dynamic(&m,r->id,false,true,false,false,2)&&m.count&&!m.failed);
        size_t locked=m.count;
        mesh_clear(&m);assert(model_source_ruin_dynamic(&m,r->id,true,false,true,true,2)&&m.count<locked);
    }
    unsigned dynamic=0;
    for(unsigned i=0;i<sizeof source_dynamic/sizeof *source_dynamic;i++){
        const DynamicFixture *r=&source_dynamic[i];
        Check q={.first=r->first,.count=r->count,.found=calloc(r->count,sizeof(bool)),.parts=dynamic_parts};assert(q.found);
        assert(model_source_ruin_dynamic_parts(r->id,r->phase>=RUIN_READY,r->phase==RUIN_KEY,
            r->phase==RUIN_TREASURE,r->secret,r->time,match,&q));
        unsigned bad=finish(&q);if(bad)fprintf(stderr,"dynamic ruin %u phase %u secret %u: %u discrepancies\n",r->id,r->phase,r->secret,bad);
        errors+=bad;dynamic+=q.total;
    }
    printf("%u source dynamic ruin phase/secret parts.\n",dynamic);
    printf("%u room floors, %u source furniture parts; %u complete ruins, %u source masonry/portal/paving pieces; %u mismatches.\n",floors,room_pieces,ruins,ruin_pieces,errors);
    mesh_free(&m);model_architecture_cache_destroy();leaf_reference_close();return errors?1:0;
}
