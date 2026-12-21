#include "../Tanuki/tactics.h"
#include "../Tanuki/bestiary.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,ARENA);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    float y=terrain_height(t,0,0);g->hero.body.pos=V3(0,y,0);
    Creature *foes[6];
    for(int i=0;i<4;i++){float a=i*LEAF_TAU/4;foes[i]=game_spawn(g,IMP,V3(2.5f*sinf(a),y,2.5f*cosf(a)),true,false,-1);assert(foes[i]);}
    foes[4]=game_spawn(g,SPITTER,V3(4.8f,y,4.8f),true,false,-1);
    foes[5]=game_spawn(g,SPITTER,V3(-4.8f,y,-4.8f),true,false,-1);
    tactics_plan(g);
    int melee=0,ranged=0;bool initial[4]={0};int slotmask=0;
    for(int i=0;i<6;i++){
        bool p=tactics_permitted(g,foes[i]);
        if(i<4){initial[i]=p;melee+=p;if(!p){int slot=g->tactics[foes[i]-g->creatures].ring_slot;assert(slot>=0&&!(slotmask&(1<<slot)));slotmask|=1<<slot;}}
        else ranged+=p;
    }
    assert(melee==2&&ranged==1);
    for(int i=0;i<4;i++)if(initial[i])tactics_committed(g,foes[i]);
    g->time+=4;tactics_plan(g);
    int new_turns=0;for(int i=0;i<4;i++)if(!initial[i]&&tactics_permitted(g,foes[i]))new_turns++;
    assert(new_turns==2);
    // Existing commitment reserves one budget; a second is still allowed.
    foes[0]->attack=.5f;tactics_plan(g);
    int permitted=0;for(int i=1;i<4;i++)permitted+=tactics_permitted(g,foes[i]);assert(permitted==1);
    // A nearby ally directly in the firing lane forces repositioning.
    foes[0]->body.pos=V3(2.4f,y,2.4f);
    assert(!tactics_fire_lane(g,foes[4]));
    foes[0]->body.pos=V3(0,y,2.5f);assert(tactics_fire_lane(g,foes[4]));
    Creature *boss=game_spawn(g,REDACTOR,V3(0,y,-9),true,false,-1);assert(boss&&tactics_permitted(g,boss));
    assert(game_save(g,"build/tactics-save.bin")&&game_load(g,t,"build/tactics-save.bin"));
    assert(!g->tactics_ready);
    printf("Tactics: two melee/one ranged, distinct flank reservations, fair rotation to both waiting foes, friendly obstruction and independent boss.\n");
    remove("build/tactics-save.bin");free(t);free(g);
}
