#include "Tanuki/rivals.h"
#include "Tanuki/encounters.h"
#include "Tanuki/combat.h"
#include <assert.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
static void step(Game *g,Creature *c,float dt){Vec3 desired;float speed;g->time+=dt;assert(beast_step(g,c,dt,&desired,&speed));}
static void arm(Game *g,Creature *c,AttackKind k,Vec3 target){
    c->attack_kind=k;c->attack=.01f;c->attack_duration=rival_move(k).windup;c->recover=0;
    c->tele_origin=target;c->aim=V3(0,0,1);
    g->combat.invulnerable_until=0;g->hero.dodge=0;g->hero.hp=60;
}
int main(void){
    Game *g=calloc(1,sizeof(*g));Terrain *t=malloc(sizeof(*t));assert(g&&t);
    game_init(g,t,37,TANUKI,ARENA);trial_start(g,TRIAL_GAMA,TRIAL_NORMAL,0);
    g->trial.phase=TRIAL_FIGHT;g->creature_count=0;
    Creature *c=game_spawn(g,RIVAL_GAMA,V3(0,0,0),true,false,-1);assert(c);
    Vec3 start=c->body.pos,land=V3(0,terrain_height(t,0,5),5);
    g->hero.body.pos=land;
    arm(g,c,ATTACK_LEAP,land);step(g,c,.02f);
    assert(c->attack<0&&g->hero.hp==60&&xzdist(c->body.pos,start)<.2f);
    step(g,c,.24f);assert(c->body.pos.y-terrain_height(t,c->body.pos.x,c->body.pos.z)>2.9f&&g->hero.hp==60);
    step(g,c,.25f);assert(c->attack==0&&c->recover>1&&xzdist(c->body.pos,land)<.01f&&g->hero.hp<60);
    assert(fabsf(c->body.pos.y-terrain_height(t,0,5))<.01f);
    c->body.pos=start;g->hero.body.pos=land;
    arm(g,c,ATTACK_CHARGE,start);step(g,c,.02f);assert(g->hero.hp==60);
    step(g,c,.16f);assert(g->hero.hp==60&&c->body.pos.z>2);
    step(g,c,.16f);assert(g->hero.hp<60&&c->body.pos.z>4.5f);
    step(g,c,.14f);assert(c->attack==0&&c->recover>1);
    c->species=RIVAL_FUKURO;c->body.pos=start;g->hero.body.pos=land;
    arm(g,c,ATTACK_RAIN,land);step(g,c,.02f);assert(g->rival_strikes[0].pulses==0&&g->hero.hp==60);
    step(g,c,.13f);assert(g->rival_strikes[0].pulses==1&&g->hero.hp<60);
    step(g,c,.14f);assert(g->rival_strikes[0].pulses==2);
    step(g,c,.14f);assert(g->rival_strikes[0].pulses==3);
    step(g,c,.14f);assert(c->attack==0);
    c->body.pos=start;g->hero.body.pos=start;arm(g,c,ATTACK_NOVA,start);step(g,c,.02f);assert(g->hero.hp<60);
    step(g,c,.22f);
    arm(g,c,ATTACK_NOVA,start);g->hero.dodge=.3f;step(g,c,.02f);assert(g->hero.hp==60);
    assert(rival_move(ATTACK_FAN).far==22&&rival_move(ATTACK_CHARGE).near==3);
    Vec3 p=rival_ring_clamp(V3(20,0,8),1.35f);assert(hypotf(p.x,p.z)<13.651f);
    arm(g,c,ATTACK_RAIN,land);step(g,c,.02f);step(g,c,.14f);
    assert(game_save(g,"build/rival-save.bin")&&game_load(g,t,"build/rival-save.bin"));
    assert(g->rival_strikes[0].active&&g->rival_strikes[0].pulses==1);
    remove("build/rival-save.bin");
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},25,g->seed,(uint32_t)offsetof(Game,rival_strikes)};
    FILE *f=fopen("build/rival-old.bin","wb");assert(f);
    assert(fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1&&fclose(f)==0);
    assert(game_load(g,t,"build/rival-old.bin")&&!g->rival_strikes[0].active);
    remove("build/rival-old.bin");
    free(t);free(g);puts("PASS: leap has 3m arc and landing contact; lunge hits only on swept movement, three rain pillars, full nova and dodge.");
}
