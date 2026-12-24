#include "../Tanuki/foe_ai.h"
#include "../Tanuki/combat.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
 Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,12345678,TANUKI,ARENA);
 for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
 Creature*c=game_spawn(g,ARCHIVE_WARDEN,V3(0,0,0),true,false,-1);assert(c);
 g->hero.body.pos=V3(0,terrain_height(t,0,-4),-4);
 foe_ai_feedback(g,c,ATTACK_SLASH,FOE_MISS);foe_ai_feedback(g,c,ATTACK_SLASH,FOE_MISS);
 assert(foe_ai_attack_value(g,c,ATTACK_SLASH)<-.65f);
 foe_ai_feedback(g,c,ATTACK_SLAM,FOE_HIT);assert(foe_ai_attack_value(g,c,ATTACK_SLAM)>0);
 g->combat.rolling=true;
 foe_ai_observe(g,c,false);assert(foe_ai_habit(g,c,FOE_ROLL)==0);
 for(int i=0;i<4;i++){g->time+=1;foe_ai_observe(g,c,true);}
 assert(foe_ai_habit(g,c,FOE_ROLL)>2&&foe_ai_bias(g,c,ATTACK_EDICT)>0);
 c->attack=c->recover=0;assert(foe_ai_reposition(g,c,ATTACK_SLASH,true));
 assert(foe_ai_memory(g,c)->repositions==1);g->time+=1;assert(!foe_ai_reposition(g,c,ATTACK_SLASH,true));
 uint32_t token=foe_ai_volley_begin(g,c,ATTACK_FAN);assert(token);
 unsigned before=foe_ai_memory(g,c)->experiences;
 foe_ai_tag_shot(g,0,c,token);foe_ai_tag_shot(g,1,c,token);
 foe_ai_shot_done(g,0,FOE_MISS);assert(foe_ai_memory(g,c)->experiences==before);
 foe_ai_shot_done(g,1,FOE_HIT);assert(foe_ai_memory(g,c)->experiences==before+1);
 foe_ai_shot_done(g,1,FOE_HIT);assert(foe_ai_memory(g,c)->experiences==before+1);
 assert(foe_ai_attack_value(g,c,ATTACK_FAN)>0);
 assert(game_save(g,"build/foe-mind-save.bin")&&game_load(g,t,"build/foe-mind-save.bin"));
 assert(foe_ai_memory(g,c)->experiences==before+1);
 remove("build/foe-mind-save.bin");
 c->seed++;assert(!foe_ai_memory(g,c));
 printf("Foe intelligence: hit/miss scores, observed roll habits, flank cooldown, one result per volley, save and reuse.\n");
 free(g);free(t);
}
