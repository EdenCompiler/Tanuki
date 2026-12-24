#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/climate.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {Species species;int mode,hp,mon;} DifficultyFoe;
typedef struct {int mode,guard,damage,hp;} DifficultyHit;
typedef struct {int mode,rank;float clock;int combat,spent;float ink;} DifficultyRegen;
#include "fixtures/r39_difficulty.h"
static void clear_gear(Game *g){g->hero.owned_gear=0;memset(g->hero.equipped,0,sizeof g->hero.equipped);}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.body.pos=V3(0,terrain_height(t,0,8),8);g->time=10;
    unsigned foes=0,hits=0,regens=0;
    for(size_t i=0;i<sizeof difficulty_foes/sizeof *difficulty_foes;i++){
        const DifficultyFoe *q=difficulty_foes+i;game_set_adventure_difficulty(g,q->mode);
        Creature *c=game_spawn(g,q->species,V3(0,0,11),true,false,-1);assert(c);
        float scale=source_foe_scale(g,c);assert(fabsf(c->max_hp/scale-q->hp)<.001f);
        assert(source_foe_max_hearts(g,c->species)==q->hp&&c->hp==c->max_hp);
        memset(g->source_rewards,0,sizeof g->source_rewards);gear_source_rewards(g,c);int mon=0;
        for(int j=0;j<MAX_SOURCE_REWARDS;j++)if(g->source_rewards[j].active&&g->source_rewards[j].kind==REWARD_MON)mon+=g->source_rewards[j].amount;
        assert(mon==q->mon);
        /* Ordinary damage still removes one heart, not a larger percentage
           of a harder difficulty's larger pool. */
        c->shield=false;c->attack=0;c->recover=0;c->rooting=0;c->combat_stage=2;
        if(c->species!=REDACTOR){game_damage_status(g,c,4,DAMAGE_PIERCE);assert(fabsf(c->hp/scale-(q->hp-1))<.001f);}
        c->alive=false;foes++;
    }
    for(size_t i=0;i<sizeof difficulty_hits/sizeof *difficulty_hits;i++){
        const DifficultyHit *q=difficulty_hits+i;game_set_adventure_difficulty(g,q->mode);
        g->hero.rank=1;g->hero.hp=100;g->hero.ward_until=g->hero.mirror_until=g->hero.dodge=0;
        clear_gear(g);if(q->guard&1){g->hero.owned_gear|=1u<<JADE_CHARM;assert(gear_equip(g,JADE_CHARM));}
        if(q->guard&2){g->hero.owned_gear|=1u<<WARDEN_WRAP;assert(gear_equip(g,WARDEN_WRAP));}
        g->combat=(CombatRuntime){0};g->time=20+i;
        assert(combat_receive_source_projectile(g,g->hero.body.pos,q->damage));
        float hp=g->hero.hp*source_hero_hearts(g)/100.f;
        if(fabsf(hp-q->hp)>.001f){fprintf(stderr,"hit mode %d guard %d damage %d: %.4f != %d\n",q->mode,q->guard,q->damage,hp,q->hp);return 1;}hits++;
    }
    game_set_adventure_difficulty(g,2);
    Creature *saved=game_spawn(g,IMP,V3(0,0,10),true,false,-1);assert(saved);
    float saved_scale=source_foe_scale(g,saved),saved_hp=saved->max_hp;int saved_mon=source_foe_reward_mon(g,saved,3);
    game_set_adventure_difficulty(g,0);assert(source_foe_scale(g,saved)==saved_scale&&saved->max_hp==saved_hp&&source_foe_reward_mon(g,saved,3)==saved_mon);
    saved->alive=false;
    clear_gear(g);
    for(size_t i=0;i<sizeof difficulty_regen/sizeof *difficulty_regen;i++){
        const DifficultyRegen *q=difficulty_regen+i;game_set_adventure_difficulty(g,q->mode);g->time=q->clock;g->hero.rank=q->rank;
        g->glyph_clock.paid=true;g->glyph_clock.spent_at=g->time-(q->spent?.5f:3.f);
        float ink=.1f*magic_ink_regen_rate(g,q->combat)*source_difficulty_factor(g,ADVENTURE_REGEN)*moon_ink_factor(g->time);
        assert(fabsf(ink-q->ink)<.00001f);regens++;
    }
    /* Integrated time-step regen uses the same factor, and the setting
       lives in the save rather than the mutable global menu defaults. */
    game_init(g,t,0,TANUKI,STORY);game_set_adventure_difficulty(g,2);
    g->hero.ink=0;g->time=0;game_step(g,(MoveInput){0},.05f);
    assert(fabsf(g->hero.ink-.05f*.4f*.7f*moon_ink_factor(g->time))<.001f);
    assert(game_save(g,"build/r39-difficulty.dat"));game_set_adventure_difficulty(g,0);assert(game_load(g,t,"build/r39-difficulty.dat"));assert(game_adventure_difficulty(g)==2);
    struct {char magic[8];uint32_t version,seed,size;} old={{'T','A','N','U','K','I','C',0},54,g->seed,offsetof(Game,source_adventure_difficulty)};
    FILE *f=fopen("build/r39-difficulty-old.dat","wb");assert(f&&fwrite(&old,sizeof old,1,f)==1&&fwrite(g,old.size,1,f)==1);fclose(f);
    assert(game_load(g,t,"build/r39-difficulty-old.dat")&&game_adventure_difficulty(g)==1);
    remove("build/r39-difficulty.dat");remove("build/r39-difficulty-old.dat");
    printf("%u original foe/coin scalings, %u guarded hit outcomes, %u regeneration states; source difficulty persisted and v54 migrates to Normal.\n",foes,hits,regens);
    free(g);free(t);reference_terrain_close();
}
