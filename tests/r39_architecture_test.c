#include "../Tanuki/model_architecture.h"
#include "../Tanuki/room_plan.h"
#include "../Leaf/mesh_bank.h"
#include "../Leaf/shapes.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
typedef struct {const char *key,*surface;float matrix[16],color[4],emission;} PartFixture;
typedef struct {unsigned town,role,cottage,seed,first,count;} HouseFixture;
#include "fixtures/r39_architecture.h"
typedef struct {const HouseFixture *house;bool found[512];unsigned total,errors;} Check;
static void match(void *ctx,const char *key,Mat4 mat,Color color,const char *surface,float emission){
    Check *check=ctx;check->total++;
    const HouseFixture *h=check->house;
    float rgba[]={color.r,color.g,color.b,color.a};
    for(unsigned j=0;j<h->count;j++){
        const PartFixture *p=&architecture_parts[h->first+j];
        if(check->found[j]||strcasecmp(key,p->key)||strcmp(surface,p->surface))continue;
        bool same=fabsf(p->emission-emission)<.001f;
        for(int k=0;k<16&&same;k++){float scale=h->role==HALL?(k%4==0?1.22f:k%4==1||k%4==2?1.12f:1):1; same=fabsf(mat.m[k]-p->matrix[k]*scale)<.002f;}
        for(int k=0;k<4&&same;k++)same=fabsf(rgba[k]-p->color[k])<.001f;
        if(same){check->found[j]=true;return;}
    }
    if(check->errors<4)fprintf(stderr,"town %u role %u seed %u: unmatched %s %s at %.3f %.3f %.3f\n",h->town,h->role,h->seed,key,surface,mat.m[12],mat.m[13],mat.m[14]);
    check->errors++;
}
int main(void){
    assert(leaf_reference_open("assets/reference-sculpts.lmf6"));leaf_unit_mesh_economy(true);
    unsigned errors=0,parts=0,meshes=0;
    Mesh m={0};
    for(unsigned i=0;i<sizeof architecture_houses/sizeof *architecture_houses;i++){
        const HouseFixture *h=&architecture_houses[i];
        Vec3 p=village_blueprint(h->role,h->cottage,h->seed);
        Building b={.town=h->town,.role=h->role,.source_cottage=h->cottage,.source_room=0xa7,
                    .seed=h->seed,.width=p.x,.length=p.z,.height=p.y,.built=true,.hp=100};
        if(h->role==HALL){b.width*=1.22f;b.length*=1.12f;}
        /* The pure fixture evaluates at identity, so neutralize the hall's
           runtime fixed root transform for part comparisons separately. */
        Check c={.house=h};assert(h->count<512);
        if(h->role==HALL){
            /* Hall transform is already applied; compare actual source local
               parts lifted through the original 1.22/1.12/1.12 scaling. */
            b.width=p.x*1.22f;b.length=p.z*1.12f;
        }
        assert(model_source_building_parts(&b,match,&c));
        unsigned missing=0;for(unsigned k=0;k<h->count;k++)missing+=!c.found[k];
        if(c.errors||missing)fprintf(stderr,"house town %u role %u: source %u native %u; missing %u, extra %u\n",h->town,h->role,h->count,c.total,missing,c.errors);
        errors+=c.errors+missing;parts+=c.total;
        mesh_clear(&m);if(!model_source_building_exterior(&m,&b)){fprintf(stderr,"native mesh fallback town %u role %u\n",h->town,h->role);errors++;}
        else{assert(m.count>0&&!m.failed);meshes++;}
    }
    unsigned props=0;
    for(int kind=SOURCE_PAVILION;kind<=SOURCE_FARM;kind++){
        for(int town=0;town<6;town++){
            mesh_clear(&m);
            if(!model_source_structure(&m,(ModelRoot){V3(0,0,0),.37f,1},kind,town,10)){
                fprintf(stderr,"structure kind %d town %d fell back\n",kind,town);errors++;
            }else{assert(m.count&&!m.failed);props++;}
        }
    }
    printf("%u source civic/environment structure variants loaded.\n",props);
    printf("%u source-authored architecture pieces, %u complete building meshes, %u differences.\n",parts,meshes,errors);
    mesh_free(&m);model_architecture_cache_destroy();leaf_reference_close();return errors?1:0;
}
