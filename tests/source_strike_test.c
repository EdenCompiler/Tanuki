#include "../Tanuki/bestiary.h"
#include "../Tanuki/encounters.h"
#include "../Tanuki/combat.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void step(Game *g,Creature *c,float dt){
    Vec3 move;float speed;g->time+=dt;assert(beast_step(g,c,dt,&move,&speed));
}
static Creature *foe(Game *g,Species species,AttackKind kind,Vec3 pos,Vec3 target){
    g->creature_count=0;g->hero.hp=100;g->hero.dodge=0;
    g->hero.body.pos=target;g->combat.invulnerable_until=0;g->hero.ward_until=g->hero.mirror_until=-1;
    Creature *c=game_spawn(g,species,pos,true,false,-1);assert(c);
    c->attack_kind=kind;c->attack=.01f;c->attack_duration=beast_source_move(species).windup;
    c->recover=0;c->aim=V3(0,0,1);c->tele_origin=c->body.pos;
    return c;
}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,37,TANUKI,ARENA);g->trial.phase=TRIAL_FIGHT;
    Creature *c=foe(g,IMP,ATTACK_SLASH,V3(0,0,0),V3(0,0,4.5f));
    step(g,c,.01f);assert(c->attack<0&&g->hero.hp==100&&fabsf(c->body.pos.z)<.001f);
    step(g,c,.10f);assert(g->hero.hp==100&&fabsf(c->body.pos.z-1.2f)<.02f);
    step(g,c,.15f);assert(g->hero.hp<100&&fabsf(c->body.pos.z-3)<.02f);
    float hp=g->hero.hp;g->combat.invulnerable_until=0;
    step(g,c,.09f);assert(c->attack==0&&g->hero.hp==hp&&fabsf(c->body.pos.z-3.84f)<.03f);
    assert(fabsf(c->recover-.9f)<.001f);
    printf("Imp traveled 3.84m in .32s, one swept contact.\n");
    c=foe(g,COMMA,ATTACK_SLASH,V3(0,0,0),V3(0,0,1));
    g->hero.dodge=.4f;step(g,c,.01f);step(g,c,.14f);g->hero.dodge=0;
    step(g,c,.14f);assert(g->hero.hp==100&&c->attack==0);
    c=foe(g,SHELL,ATTACK_SLAM,V3(0,0,0),V3(0,0,2.0f));c->shield=true;
    step(g,c,.01f);assert(c->attack<0&&!c->shield&&g->hero.hp==100);
    step(g,c,.10f);assert(g->hero.hp==100);
    step(g,c,.02f);assert(g->hero.hp<100);hp=g->hero.hp;
    step(g,c,.13f);assert(c->attack==0&&g->hero.hp==hp);
    printf("Shell slam contacts at .46 of its .25s strike.\n");
    c=foe(g,DASH,ATTACK_CHARGE,V3(0,0,12.8f),V3(-5,0,10));
    step(g,c,.01f);step(g,c,.15f);
    assert(c->attack==0&&c->rooting>0&&c->recover==2.4f&&c->body.pos.z<=14.06f&&g->hero.hp==100);
    printf("Dash stopped on real ring boundary, stunned 2.4s.\n");
    c=foe(g,DAGGER,ATTACK_CHARGE,V3(0,0,-8),V3(5,0,0));
    step(g,c,.01f);step(g,c,.20f);assert(fabsf(c->body.pos.z+3.8f)<.02f&&g->hero.hp==100);
    printf("Dagger travels at 21m/s without a phantom lane hit.\n");
    c=foe(g,OPEN_PARENTHESIS,ATTACK_BITE,V3(0,0,0),V3(0,0,4));
    step(g,c,.01f);assert(c->attack<0&&g->hero.hp==100);
    step(g,c,.10f);assert(g->hero.hp==100);step(g,c,.03f);assert(g->hero.hp<100);
    step(g,c,.20f);assert(c->attack==0&&c->recover>=3.6f);
    c=foe(g,SPITTER,ATTACK_FAN,V3(0,0,0),V3(0,0,8));memset(g->shots,0,sizeof g->shots);
    step(g,c,.02f);assert(c->attack==0&&c->recover>1);
    bool blob=false;for(int k=0;k<MAX_PROJECTILES;k++)if(g->shots[k].active){
        blob=true;assert(fabsf(vlen(g->shots[k].vel)-9.5f)<.01f&&g->shots[k].life==3.5f&&g->shots[k].pos.z>.89f);
    }assert(blob);
    printf("Head bite uses .40 of its .3s strike; Spitter fires source 9.5m/s, 3.5s blob.\n");
    c=foe(g,IMP,ATTACK_SLASH,V3(0,0,0),V3(0,0,4.5f));step(g,c,.01f);step(g,c,.05f);
    assert(game_save(g,"build/source-strike-save.bin")&&game_load(g,t,"build/source-strike-save.bin"));
    assert(g->creatures[0].attack<0&&g->rival_strikes[0].active);
    remove("build/source-strike-save.bin");
    /* Original Lisp single-imp 30 Hz trace, world-local coordinates.
       Isolate the first naturally spawned foe at frame 68, like the oracle. */
    game_init(g,t,37,TANUKI,WAVES);trial_start(g,TRIAL_SIEGE,TRIAL_NORMAL,1);
    for(int n=0;n<255;n++){
        game_step(g,(MoveInput){0},1.f/30);
        if(n==68){g->creatures[1].alive=false;g->creatures[2].alive=false;}
        Creature *imp=&g->creatures[0];
        if(n==156){assert(imp->attack>0&&fabsf(imp->body.pos.z+3.6002f)<.003f);}
        if(n==172){assert(imp->attack<0&&fabsf(imp->body.pos.z+3.6002f)<.003f);}
        if(n==174){assert(g->hero.hp==90&&fabsf(imp->body.pos.z+4.4002f)<.003f);}
        if(n==176)assert(fabsf(g->time-5.8667f)<.001f); /* one held frame */
        if(n==183){assert(imp->recover>.89f&&fabsf(imp->body.pos.z+7.2002f)<.003f&&fabsf(g->hero.body.pos.z+6.8654f)<.003f);}
        if(n==211)assert(imp->recover==0&&imp->attack==0&&fabsf(g->hero.body.pos.z+6.9410f)<.003f);
        if(n==229)assert(g->hero.hp==80&&imp->attack<0);
        if(n==239){assert(imp->recover>.89f&&fabsf(imp->body.pos.z+3.6002f)<.003f&&fabsf(g->hero.body.pos.z+6.9410f)<.003f);}
    }
    assert(game_save(g,"build/source-imp-phase.bin")&&game_load(g,t,"build/source-imp-phase.bin"));
    assert(g->creatures[0].recover>0&&fabsf(g->trial_phase_at[0]-7.9333f)<.001f);
    remove("build/source-imp-phase.bin");
    /* Explicit player stun remains independent of normal recovery. */
    g->creatures[0].recover=3;
    game_step(g,(MoveInput){0},1.f/30);
    assert(g->creatures[0].recover>2.95f&&!g->trial_natural_recover[0]);
    printf("Original 30Hz imp oracle: two strikes, exactly matching contact ticks, HP, path, recovery and centered hit.\n");
    free(t);free(g);
}
