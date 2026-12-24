#include "../Tanuki/intro.h"
#include "../Tanuki/camera.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Leaf/mesh_bank.h"
#include "../Tanuki/hero_models.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {float time;int shot;float u,age,fov,fade,bars,title;Vec3 eye,target;const char *subtitle;
    Vec3 hero;float yaw;Vec3 cho,lamp;float pose[16];} IntroOracle;
#include "fixtures/r39_intro.h"
static unsigned errors;
static void check(float a,float b,float tol,const char *name,float time){
    if(fabsf(a-b)>tol){fprintf(stderr,"intro %.3f %s: %.5f vs %.5f\n",time,name,a,b);errors++;}
}
static void vec(Vec3 a,Vec3 b,const char *name,float time){
    check(a.x,b.x,.005f,name,time);check(a.y,b.y,.08f,name,time);check(a.z,b.z,.005f,name,time);
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    assert(leaf_reference_open("assets/reference-sculpts.lmf6"));
    Game *g=calloc(1,sizeof *g),*before=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&before&&t);
    game_init(g,t,0,TANUKI,STORY);*before=*g;
    for(unsigned i=0;i<sizeof intro_oracle/sizeof *intro_oracle;i++){
        const IntroOracle *q=&intro_oracle[i];IntroFrame f;intro_frame(g,q->time,&f);
        assert(f.shot==q->shot);
        check(f.progress,q->u,.001f,"progress",q->time);check(f.age,q->age,.001f,"age",q->time);
        check(f.fov,q->fov,.001f,"lens",q->time);check(f.fade,q->fade,.001f,"fade",q->time);
        check(f.bars,q->bars,.001f,"bars",q->time);check(f.title_alpha,q->title,.001f,"title",q->time);
        vec(f.eye,q->eye,"eye",q->time);vec(f.target,q->target,"target",q->time);
        assert((!f.subtitle&&!q->subtitle)||(f.subtitle&&q->subtitle&&!strcmp(f.subtitle,q->subtitle)));
        IntroActor actor=intro_hero(g,&f),cho=intro_cho(g,&f);
        vec(actor.position,q->hero,"hero",q->time);check(actor.yaw,q->yaw,.001f,"yaw",q->time);
        vec(cho.position,q->cho,"cho",q->time);
        vec(intro_trade_lamp_position(g,&f),q->lamp,"trade-lamp",q->time);
        PokoPose p=actor.pose;
        float actual[]={p.bob,p.pitch,p.roll,p.head_pitch,p.head_yaw,p.blink,p.mouth,p.ear_back,p.knee_fl,p.knee_fr,p.knee_bl,p.knee_br,p.tail_curl,p.tail_pitch,p.tail_wag,p.glow};
        for(int k=0;k<16;k++)check(actual[k],q->pose[k],.001f,"pose",q->time);
        assert(f.atmosphere.density>.0039f&&f.atmosphere.density<.0091f);
        IntroLight ls[MAX_OBJECTS];LeafEmitter emit[3];
        assert(intro_lights(g,&f,ls,MAX_OBJECTS)<=MAX_OBJECTS);
        assert(intro_emitters(g,&f,emit)>=1&&emit[0].count==45);
    }
    assert(!memcmp(g,before,sizeof *g));
    IntroFrame f;intro_frame(g,INTRO_DURATION,&f);intro_finish(g);
    struct IntroHandoff h=intro_handoff(g);
    check(g->hero.body.pos.x,0,.001f,"end player x",33);check(g->hero.body.pos.z,8,.001f,"end player z",33);
    check(g->hero.yaw,atan2f(5,-5),.001f,"end player yaw",33);vec(h.eye,f.eye,"end rig eye",33);vec(h.target,f.target,"end rig target",33);
    assert(g->time==before->time);
    printf("%zu original R39 cinematic source snapshots, including 16 scripted pose channels: %u differences.\n",sizeof intro_oracle/sizeof *intro_oracle,errors);
    free(g);free(before);free(t);reference_terrain_close();reference_scenery_close();leaf_reference_close();hero_models_destroy();
    return errors?1:0;
}
