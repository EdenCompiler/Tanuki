#include "../Tanuki/bestiary.h"
#include "../Tanuki/models.h"
#include "../Tanuki/sculpts.h"
#include "../Leaf/mesh_bank.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {const char*key;size_t vertices;uint64_t hash;} RedactorGeometry;
typedef struct {const char*key;float matrix[16],color[4],emission;} RedactorPart;
typedef struct {int attack,stage;float clock,walk,dist,cr,lu,st,fl,dying;int count;RedactorPart parts[96];} RedactorFrame;
typedef struct{int phase;float now,at,duration,born,step,dist,hit,look[12];} RedactorPhase;
#include "fixtures/r39_redactor_art.h"
#define COUNT(a) (sizeof(a)/sizeof(*a))
typedef struct {const RedactorFrame*f;unsigned index,pass,fail;} Check;
static bool report(void*user,const char*key,Mat4 m,Color c,float em){
    Check*a=user;assert(a->index<(unsigned)a->f->count);const RedactorPart*p=a->f->parts+a->index++;
    float d=0;for(int k=0;k<16;k++)d=fmaxf(d,fabsf(m.m[k]-p->matrix[k]));
    bool ok=d<.002f&&!strcmp(key,p->key)&&fabsf(c.r-p->color[0])<.0001f&&fabsf(c.g-p->color[1])<.0001f&&fabsf(c.b-p->color[2])<.0001f&&fabsf(c.a-p->color[3])<.0001f&&fabsf(em-p->emission)<.0001f;
    if(!ok&&a->fail<2)fprintf(stderr,"attack%d stage%d part%u %s/%s matrix diff %.4f emission %.4f/%.4f\n",a->f->attack,a->f->stage,a->index-1,key,p->key,d,em,p->emission);
    a->pass+=ok;a->fail+=!ok;return true;
}
static uint64_t mesh_hash(const Mesh*m){
    uint64_t h=UINT64_C(0xcbf29ce484222325);
    for(size_t k=0;k<m->count;k++){
        const Vertex*v=m->v+k;
        float f[]={v->position.x,v->position.y,v->position.z,v->normal.x,v->normal.y,v->normal.z,v->color.r,v->color.g,v->color.b,v->color.a};
        for(int j=0;j<10;j++){uint32_t w;memcpy(&w,f+j,4);h=(h^w)*UINT64_C(0x100000001b3);}
    }
    return h;
}
static const AttackKind attacks[]={ATTACK_SLASH,ATTACK_SLAM,ATTACK_CHARGE,ATTACK_EDICT,ATTACK_ANNULUS,ATTACK_FAN,ATTACK_SUMMON};
int main(void){
    assert(leaf_reference_open("assets/reference-sculpts.lmf6"));
    unsigned geometry_ok=0;
    for(unsigned i=0;i<COUNT(geometry);i++){
        const RedactorGeometry*p=geometry+i;const Mesh*m=beast_redactor_source_mesh(p->key,false);
        assert(m&&m->count);uint64_t hash=mesh_hash(m);bool ok=m->count==p->vertices&&hash==p->hash;
        if(!ok)fprintf(stderr,"%s vertices %zu/%zu hash %016llx/%016llx\n",p->key,m->count,p->vertices,(unsigned long long)hash,(unsigned long long)p->hash);
        geometry_ok+=ok;assert(beast_redactor_source_mesh(p->key,true)==m);
    }
    const char*special[]={"closing-parenthesis","organic-hand-l","beast-filigree"};
    for(unsigned j=0;j<COUNT(special);j++){
        Mesh source={0};assert(leaf_reference_mesh(special[j],&source));
        const Mesh*m=beast_redactor_source_mesh(special[j],false);assert(m&&m->count==source.count&&mesh_hash(m)==mesh_hash(&source));mesh_free(&source);
    }
    unsigned matched=0,total=0,full=0;
    for(unsigned i=0;i<COUNT(frames);i++){
        const RedactorFrame*f=frames+i;Check check={.f=f};
        FoePose p={.clock=f->clock,.distance=f->dist,.walk=f->walk,.crouch=f->cr,.lunge=f->lu,.stun=f->st,.flash=f->fl,.dying=f->dying,.emerge=1};
        beast_source_part_sink(report,&check);
        assert(beast_source_art_attack(NULL,REDACTOR,(ModelRoot){V3(0,0,0),0,1},p,f->stage,attacks[f->attack],false,false));
        assert(check.index==(unsigned)f->count);matched+=check.pass;total+=f->count;full+=!check.fail;
    }
    unsigned phase_ok=0,phase_channels=0;
    Game*g=calloc(1,sizeof *g);Terrain*t=calloc(1,sizeof *t);assert(g&&t);
    t->reference_grid=true;g->terrain=t;g->mode=STORY;g->creature_count=1;
    Creature*subject=g->creatures;subject->species=REDACTOR;subject->seed=777;
    for(unsigned i=0;i<COUNT(phases);i++){
        const RedactorPhase*f=phases+i;g->time=f->now;subject->alive=f->phase!=BOSS_DYING;
        subject->phase=f->dist*4;subject->gape=f->phase==BOSS_GAPING?1:0;
        g->source_boss[0]=(SourceBossRuntime){.seed=777,.id=42,.phase=f->phase,.at=f->at,.duration=f->duration,.called_at=f->step};
        g->source_foe_life[0]=(SourceFoeLife){.seed=777,.born=f->born,.born_valid=true,.dead_at=f->at,.dying=!subject->alive,.gape_until=f->hit+1.f};
        FoePose p=beast_redactor_pose(g,subject,FoePose_rest());
        float got[]={p.walk,p.crouch,p.lunge,p.recover,p.stun,p.flash,p.dying,p.emerge,p.gape,p.guard,p.distance,p.clock};
        bool same=true;
        for(unsigned k=0;k<COUNT(got);k++){
            bool match=fabsf(got[k]-f->look[k])<.0001f;phase_channels+=match;same&=match;
            if(!match)fprintf(stderr,"phase%d sample%u channel%u %.6f/%.6f\n",f->phase,i,k,got[k],f->look[k]);
        }
        phase_ok+=same;
    }
    printf("Redactor authoritative phase replay: %u/%zu exact phase samples, %u/%zu source channels.\n",phase_ok,COUNT(phases),phase_channels,COUNT(phases)*12);
    free(g);free(t);
    beast_source_part_sink(NULL,NULL);
    Mesh high={0},low={0},opaque={0},glow={0};Creature c={.species=REDACTOR,.combat_stage=2,.attack_kind=ATTACK_EDICT,.alive=true};
    ModelRoot root={V3(3,4,5),.4f,1};FoePose pose={.clock=1,.walk=0,.crouch=.7f,.lunge=.3f,.emerge=1,.flash=.2f};
    assert(beast_source_art_attack(&high,REDACTOR,root,pose,3,ATTACK_EDICT,false,false));
    assert(beast_source_art_attack(&low,REDACTOR,root,pose,3,ATTACK_EDICT,true,false));
    assert(high.count>low.count&&low.count>2000&&!high.failed&&!low.failed);
    beast_model_render_pose(&opaque,&c,root,pose,true);beast_imp_glow_extract(&opaque,0,&glow);
    const Mesh*glyph=beast_redactor_source_mesh("closing-parenthesis",false);
    assert(glyph&&glow.count==glyph->count&&opaque.count+glow.count==low.count);
    printf("R39 Redactor: %u/%zu source mesh triangle-stream hashes; %u/%u original part transforms, mesh keys, color and emission; %u/%zu complete poses. High %zu / source-low %zu triangles. Additive sigil %zu triangles.\n",
        geometry_ok,COUNT(geometry),matched,total,full,COUNT(frames),high.count/3,low.count/3,glow.count/3);
    mesh_free(&high);mesh_free(&low);mesh_free(&opaque);mesh_free(&glow);beast_models_destroy();model_wildlife_cache_destroy();game_sculpt_destroy();leaf_reference_close();
    return full!=COUNT(frames)||geometry_ok!=COUNT(geometry)||phase_ok!=COUNT(phases);
}
