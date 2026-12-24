#include "../Tanuki/conquest.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>

static void fresh(Game *g,Terrain *t){
    game_init(g,t,0,TANUKI,STORY);
    conquest_enable(g);
    for(int j=0;j<TOWN_COUNT;j++){
        g->towns[j].army=18;g->towns[j].population=35;
        g->towns[j].food=40;g->towns[j].hunger=0;g->towns[j].trust=30;
    }
    for(int j=0;j<BORDER_FRONT_COUNT;j++)g->polity.fronts[j].truce=0;
    g->hero.coins=60;g->hero.ink=g->hero.max_ink=10;
    for(int j=0;j<TOWN_COUNT;j++)g->conquest.influence[j]=100;
}
static void step(Game *g,int n){
    for(int i=0;i<n;i++){g->time+=20;conquest_turn(g);assert(conquest_valid(g));}
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    fresh(g,t);assert(conquest_valid(g));assert(conquest_owner(g,V3(1700,0,1700))==0);
    const int site=TOWN_COUNT;
    FortressState *f=&g->conquest.sites[site];
    int old=f->owner;
    Vec3 at=conquest_position(g,site);
    assert(conquest_owner(g,at)==old);
    g->hero.body.pos=conquest_marker(g,site);
    assert(conquest_near(g,4)==site);
    assert(conquest_action(g,site,FORT_PLEDGE_CHALLENGER));
    int challenger=f->challenger;assert(challenger&&challenger!=old);
    assert(!conquest_start(g,site,challenger));
    assert(f->phase==FORT_MUSTER);
    step(g,2);assert(f->phase==FORT_WARD);
    /* Closed gate blocks player, side wall still blocks when opened. */
    Body body={.pos=V3(at.x,at.y,at.z+6.5f),.radius=.3f};
    body.pos.y=terrain_height(t,body.pos.x,body.pos.z);
    Vec3 prev=vadd(body.pos,V3(0,0,1.4f));
    conquest_resolve(g,&body,prev);assert(xzdist(body.pos,prev)<.01f);
    int before=f->ward;float ink=g->hero.ink;
    assert(conquest_action(g,site,FORT_CHANNEL));assert(g->hero.ink==ink-1);
    assert(!conquest_action(g,site,FORT_CHANNEL));step(g,1);assert(f->ward<before);
    /* Save a live contest and re-open its exact state. */
    ConquestState snapshot=g->conquest;
    assert(game_save(g,"build/conquest-v64.dat"));assert(game_load(g,t,"build/conquest-v64.dat"));
    assert(!memcmp(&snapshot,&g->conquest,sizeof snapshot));
    for(int k=0;k<24&&f->owner==old;k++){
        g->hero.ink=10;g->hero.body.pos=conquest_marker(g,site);
        if(f->phase==FORT_WARD||f->phase==FORT_CLAIM)assert(conquest_action(g,site,FORT_CHANNEL));
        step(g,1);
    }
    assert(f->owner==challenger&&f->captures==1&&conquest_owner(g,at)==challenger);
    assert(f->phase==FORT_OCCUPIED&&f->unrest>0);
    assert(!conquest_start(g,site,old));
    body.pos=V3(at.x,terrain_height(t,at.x,at.z+6.5f),at.z+6.5f);
    prev=vadd(body.pos,V3(0,0,1.4f));conquest_resolve(g,&body,prev);
    assert(xzdist(body.pos,prev)>1); /* breached/peace gate open */
    step(g,10);assert(f->unrest==0&&f->ward>=80);
    /* A separate player-mediated contest. */
    fresh(g,t);f=&g->conquest.sites[site];g->hero.body.pos=conquest_marker(g,site);
    assert(conquest_action(g,site,FORT_PLEDGE_CHALLENGER));
    int peace_owner=f->owner;assert(conquest_action(g,site,FORT_MEDIATE));assert(f->owner==peace_owner&&f->phase==FORT_PEACE&&g->conquest.treaties==1);
    assert(!conquest_start(g,site,challenger));
    /* Defense and recovery, then off-screen autonomous campaigns. */
    fresh(g,t);f=&g->conquest.sites[site];g->hero.body.pos=conquest_marker(g,site);
    assert(conquest_action(g,site,FORT_PLEDGE_CHALLENGER));step(g,2);
    assert(conquest_action(g,site,FORT_PLEDGE_KEEPER));before=f->ward;
    assert(conquest_action(g,site,FORT_RESTORE));step(g,1);assert(f->ward>=before);
    g->towns[f->challenger-1].destroyed=true;step(g,1);assert(f->phase==FORT_PEACE&&g->conquest.defended);
    fresh(g,t);g->hero.body.pos=V3(1600,0,1600);step(g,360);
    assert(g->conquest.captures>0);
    printf("360 autonomous turns: %u captures, %u holds, %u accords\n",g->conquest.captures,g->conquest.defended,g->conquest.treaties);
    Mesh mesh={0};conquest_models(&mesh,g,conquest_position(g,site),36);assert(mesh.count>0&&mesh.count<10000);mesh_free(&mesh);
    conquest_models(&mesh,g,V3(1600,0,1600),36);assert(mesh.count==0);mesh_free(&mesh);
    /* v63 migration: no conquest state until live app enables it. */
    typedef struct {char magic[8];uint32_t version,seed,size;} Header;
    Header h={{'T','A','N','U','K','I','C',0},63,g->seed,(uint32_t)offsetof(Game,conquest)};
    FILE *oldsave=fopen("build/conquest-v63.dat","wb");assert(oldsave);
    assert(fwrite(&h,sizeof h,1,oldsave)==1&&fwrite(g,h.size,1,oldsave)==1&&fclose(oldsave)==0);
    assert(game_load(g,t,"build/conquest-v63.dat"));assert(!g->conquest.enabled);
    conquest_enable(g);assert(conquest_valid(g)&&g->conquest.captures==0);
    free(t);free(g);puts("Conquest: capture, gate, player glyph, hold, accords, economy, streaming, map, save migration passed.");return 0;
}
