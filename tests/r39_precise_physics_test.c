#include "../Leaf/physics.h"
#include "../Tanuki/kinetics.h"
#include "../Tanuki/matter_props.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/objects.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{float x,z,dx,dz,r,rx,rz;int hit;} SweepOracle;
typedef struct{float px,pz,m,f,dt,vx,vz,nx,nz;} DriftOracle;
typedef struct{int kind,mode;float mass,friction,gravity,x,y,z,px,pz,vy,dt,rx,ry,rz,rvx,rvy,rvz;} PropOracle;
typedef struct{int a,b;float bx,bz,ay,ap,bp,ax,az,rx,rz,avx,avz,bvx,bvz;} PairOracle;
typedef struct{int grounded,forward,run;float y,vx,vy,vz,oldx,oldz,mass,friction,gravity,dt,px,pz,rx,ry,rz,rvx,rvy,rvz;} PlayerOracle;
typedef struct{int mode;float x,z,mass,friction,px,pz,vx,vz,tx,tz,dt,r,rx,rz,rvx,rvz,rpx,rpz;} FoeOracle;
#include "fixtures/r39_precise_physics.h"
static const float circles[]={1.1f,0,.35f,2,.9f,.45f,-.9f,-1.2f,.5f};
static float ground(const void *ctx,float x,float z){
    int mode=*(const int*)ctx;return mode==1?.32f*x-.12f*z:mode==2?(x>.65f?1:0):mode==3?(x>.65f?-2:0):0;
}
static DiscSweep sweep(const void *ctx,Vec3 p,Vec3 d,float r){
    return leaf_sweep_disc_slide(p,d,r,circles,*(const int*)ctx==0?3:0);
}
static Vec3 resolve(const void *ctx,Vec3 p,float r){return leaf_resolve_circles(p,r,circles,*(const int*)ctx==0?3:0);}
static DiscSweep empty_sweep(const void *ctx,Vec3 p,Vec3 d,float r){(void)ctx;return leaf_sweep_disc_slide(p,d,r,NULL,0);}
static float max_error=0;static unsigned sample=0;
static void eq(float a,float b){float d=fabsf(a-b);max_error=fmaxf(d,max_error);if(d>.00015f){fprintf(stderr,"sample %u: %.8f != %.8f (error %g)\n",sample,a,b,d);abort();}}
int main(void){
    ObjectKind kinds[]={OBJECT_STONE,OBJECT_CRATE,OBJECT_BARREL,OBJECT_POT,OBJECT_ARCANE_STONE};
    for(size_t j=0;j<sizeof sweeps/sizeof *sweeps;j++,sample++){
        const SweepOracle *q=sweeps+j;DiscSweep r=leaf_sweep_disc_slide(V3(q->x,0,q->z),V3(q->dx,0,q->dz),q->r,circles,3);
        eq(r.pos.x,q->rx);eq(r.pos.z,q->rz);assert(r.hit==q->hit);
    }
    for(size_t j=0;j<sizeof drifts/sizeof *drifts;j++,sample++){
        const DriftOracle *q=drifts+j;Vec3 p=V3(q->px,0,q->pz),v=body_source_momentum_step(&p,q->m,q->f,q->dt);
        eq(v.x,q->vx);eq(v.z,q->vz);eq(p.x,q->nx);eq(p.z,q->nz);
    }
    for(size_t j=0;j<sizeof props/sizeof *props;j++,sample++){
        const PropOracle *q=props+j;const MatterShape *s=matter_shape(kinds[q->kind]);
        float m=s->mass*q->mass*.01f;Body b={.pos=V3(q->x,q->y+ground(&q->mode,q->x,q->z),q->z),
             .velocity=V3(q->px/m,q->vy,q->pz/m),.mass=m,.friction=s->friction*q->friction*.01f,.radius=s->radius,
             .gravity_scale=q->gravity*.01f,.gravity_time=100,.grounded=q->y==0};
        body_source_prop_step(&b,ground,sweep,&q->mode,q->dt,(SourcePropSpec){18,s->bounce,1,-1.2f,1782});
        eq(b.pos.x,q->rx);eq(b.pos.y,q->ry);eq(b.pos.z,q->rz);
        eq(b.velocity.x,q->rvx);eq(b.velocity.y,q->rvy);eq(b.velocity.z,q->rvz);
    }
    int mode=0;
    for(size_t j=0;j<sizeof pairs/sizeof *pairs;j++,sample++){
        const PairOracle *q=pairs+j;const MatterShape *ma=matter_shape(kinds[q->a]),*mb=matter_shape(kinds[q->b]);
        Body a={.pos=V3(0,q->ay,0),.mass=ma->mass,.radius=ma->radius,.velocity=V3(q->ap/ma->mass,0,0)};
        Body b={.pos=V3(q->bx,0,q->bz),.mass=mb->mass,.radius=mb->radius,.velocity=V3(q->bp/mb->mass,0,0)};
        body_source_pair(&a,&b,ground,empty_sweep,&mode,q->a==4?22:10,q->b==4?22:10);
        eq(a.pos.x,q->ax);eq(a.pos.z,q->az);eq(b.pos.x,q->rx);eq(b.pos.z,q->rz);
        eq(a.velocity.x,q->avx);eq(a.velocity.z,q->avz);eq(b.velocity.x,q->bvx);eq(b.velocity.z,q->bvz);
    }
    for(size_t j=0;j<sizeof players/sizeof *players;j++,sample++){
        const PlayerOracle *q=players+j;Vec3 momentum=V3(q->px,0,q->pz),drift=body_source_momentum_step(&momentum,q->mass,q->friction,q->dt);
        Vec3 vel=body_source_player_velocity(V3(q->vx,q->vy,q->vz),V3(q->oldx,0,q->oldz),V3(0,0,q->forward?-(q->run?11.5f:7.f):0),
                   q->grounded?(q->forward?19:26):7,q->mass,q->friction,q->grounded,drift,q->dt);
        Body b={.pos=V3(vel.x*q->dt,q->y,vel.z*q->dt),.velocity=V3(vel.x,q->vy,vel.z),.grounded=q->grounded};
        body_source_player_vertical(&b,q->y,0,26*q->gravity,false,false,q->dt);
        eq(b.pos.x,q->rx);eq(b.pos.y,q->ry);eq(b.pos.z,q->rz);eq(b.velocity.x,q->rvx);eq(b.velocity.y,q->rvy);eq(b.velocity.z,q->rvz);
    }
    for(size_t j=0;j<sizeof foes/sizeof *foes;j++,sample++){
        const FoeOracle *q=foes+j;Vec3 momentum=V3(q->px,0,q->pz);
        SourceFoeMotion v=body_source_foe_motion(V3(q->x,ground(&q->mode,q->x,q->z),q->z),V3(q->vx,0,q->vz),V3(q->tx,0,q->tz),&momentum,q->mass*.01f,q->friction*.01f,q->dt,q->r,true,ground,resolve,NULL,&q->mode);
        eq(v.pos.x,q->rx);eq(v.pos.z,q->rz);eq(v.drive.x,q->rvx);eq(v.drive.z,q->rvz);eq(momentum.x,q->rpx);eq(momentum.z,q->rpz);
    }
    Body b={.mass=2,.friction=1,.velocity=V3(3,4,0),.gravity_scale=1};
    body_source_override(&b,1,1,.1f,true);eq(b.velocity.x,6);eq(b.velocity.y,4);
    body_source_expire(&b,.11f,true);eq(b.mass,2);eq(b.velocity.x,3);eq(b.velocity.y,4);
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    assert(source_physics_active(g));g->hero.rank=5;g->hero.ink=g->hero.max_ink=20;
    g->hero.body.velocity=V3(0,0,7);g->hero.yaw=0;source_hero_clear_physics(g);
    Spell spell;SpellError error;
    assert(spell_compile(MANDALA,"inscribe Motion\nradial-momentum of self becomes 6\nmass-percent of self becomes 160",&spell,&error)&&spell_cast(g,&spell,&error));
    eq(g->source_hero_momentum.z,6);eq(g->hero.body.velocity.z,7);eq(g->hero.body.mass,1.6f);
    assert(game_save(g,"build/source-physics.dat")&&game_load(g,t,"build/source-physics.dat"));eq(g->source_hero_momentum.z,6);eq(g->hero.body.mass,1.6f);
    struct {char magic[8];uint32_t version,seed,size;} old={{'T','A','N','U','K','I','C',0},55,g->seed,offsetof(Game,source_hero_momentum)};
    FILE *file=fopen("build/source-physics-v55.dat","wb");assert(file&&fwrite(&old,sizeof old,1,file)==1&&fwrite(g,old.size,1,file)==1);fclose(file);
    assert(game_load(g,t,"build/source-physics-v55.dat"));eq(g->source_hero_momentum.z,0);eq(g->hero.body.mass,1.6f);
    remove("build/source-physics-v55.dat");remove("build/source-physics.dat");
    free(g);free(t);reference_terrain_close();
    printf("Precise R39 physics: %u executed source numerical comparisons; maximum component error %.8g. Source strict law state persisted.\n",sample,max_error);
}
