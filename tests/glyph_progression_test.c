#include "../Tanuki/magic.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/encounters.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
static bool cast(Game *g,const char *src){Spell s;SpellError e;assert(spell_compile(MANDALA,src,&s,&e));return spell_cast(g,&s,&e);}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    assert(g->hero.rank==1&&g->hero.ink==4&&g->hero.max_ink==4);
    const float regen[]={.12f,.14f,.16f,.18f,.20f},recovery[]={.82f,.70f,.60f,.50f,.42f};
    for(int i=1;i<=5;i++){const GlyphRank *r=magic_rank_data(i);assert(r->capacity==i+3&&r->combat_regen==regen[i-1]&&r->recovery==recovery[i-1]);}
    g->hero.xp=999;magic_progression_step(g);assert(g->hero.rank==1);
    g->hero.body.pos=V3(0,0,0);Creature *c=game_spawn(g,IMP,V3(0,0,3),true,false,-1);assert(c&&magic_combat_threat(g));
    assert(fabsf(magic_ink_regen_rate(g,true)-.12f)<.001f);
    Spell s;SpellError e;SpellPreview p;assert(spell_compile(MANDALA,"seal Bolt { emit ink 1 16; }",&s,&e));
    assert(spell_preview(g,&s,&p,&e)&&p.ink_cost==1&&!g->glyph_clock.paid);
    assert(spell_cast(g,&s,&e)&&g->hero.ink==3&&fabsf(magic_cooldown_remaining(g)-.82f)<.001f);
    assert(magic_ink_regen_rate(g,true)==0&&magic_ink_regen_rate(g,false)==.4f);
    assert(g->shots[0].power<=4&&g->shots[0].life<=9.f/16);
    g->time=.9f;assert(!magic_cooldown_remaining(g)&&!magic_ink_regen_rate(g,true));
    g->time=1.51f;assert(magic_ink_regen_rate(g,true)==.12f);
    /* Every threshold has an earned contributor, never casting or XP. */
    g->shrine_solved=1;magic_progression_step(g);assert(g->hero.rank==2&&g->hero.ink==5&&g->hero.spell_slots[3][0]);
    g->lore_found=31;magic_progression_step(g);assert(g->hero.rank==3&&g->hero.ink==6&&g->hero.spell_slots[1][0]);
    g->deeds.foes=27;magic_progression_step(g);assert(g->hero.rank==4&&g->hero.ink==7);
    g->deeds.foes=66;magic_progression_step(g);assert(g->hero.rank==5&&g->hero.ink==8);
    g->hero.ink=0;g->hero.pots=2;assert(gear_use(g,true)&&fabsf(g->hero.ink-5.2f)<.001f);
    assert(!gear_use(g,true)&&g->hero.pots==1);g->time+=1.26f;assert(gear_use(g,true)&&g->hero.ink==8);
    assert(game_save(g,"build/glyph-save.bin")&&game_load(g,t,"build/glyph-save.bin"));assert(!magic_supply_ready(g)&&g->glyph_clock.paid);remove("build/glyph-save.bin");
    game_init(g,t,12345678,TANUKI,SANDBOX);assert(g->hero.rank==5);float ink=g->hero.ink;assert(cast(g,"seal Free { emit ink 3 16; }")&&g->hero.ink==ink&&!magic_cooldown_remaining(g));
    trial_start(g,TRIAL_GAUNTLET,TRIAL_NORMAL,0);assert(g->hero.max_ink==12);
    puts("Source Glyphcraft: 4–8 capacity, five rank rows, earned milestones, 1.5s combat regen delay, simulated recovery and supply, preview isolation, saved clocks, sandbox/trial separation.");
    free(t);free(g);
}
