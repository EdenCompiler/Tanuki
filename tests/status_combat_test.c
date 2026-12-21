#include "../Tanuki/elemental.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/encounters.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static bool cast(Game *g,const char *src){Spell s;SpellError e;assert(spell_compile(MANDALA,src,&s,&e));return spell_cast(g,&s,&e);}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;g->hero.body.pos=V3(0,0,0);
    Creature *a=game_spawn(g,SHELL,V3(0,0,3),true,false,-1),*b=game_spawn(g,IMP,V3(1,0,3),true,false,-1),*far=game_spawn(g,SPITTER,V3(0,0,10),true,false,-1);assert(a&&b&&far);
    a->hp=a->max_hp=100;b->hp=b->max_hp=100;far->hp=far->max_hp=100;
    assert(cast(g,"inscribe Mark\nsignature of nearest-foe becomes 1"));
    assert(elemental_marked(g,a));a->shield=true;
    assert(game_damage_status(g,a,4,DAMAGE_GUARD)==0&&a->hp==100);
    assert(g->combat.impacts[(g->combat.next_impact-1)%COMBAT_IMPACT_LIMIT].kind==COMBAT_LABEL_BLOCK);
    assert(game_damage_status(g,a,4,DAMAGE_PIERCE)==12&&a->hp==88);
    assert(cast(g,"inscribe Flame\nheat of nearest-foe becomes 1"));
    g->time=.99f;elemental_tick(g,a,.01f);assert(a->hp==88);
    g->time=1.01f;elemental_tick(g,a,.02f);assert(a->hp==84&&a->shield&&elemental_marked(g,a));
    elemental_contact(g,a,FIRE,3);g->time=2.02f;elemental_tick(g,a,.01f);assert(a->hp==80);
    assert(game_damage_status(g,a,.25f,DAMAGE_FIELD|DAMAGE_PIERCE)==.25f);
    g->time=3.03f;elemental_tick(g,a,.01f);assert(fabsf(a->hp-75.75f)<.001f);
    g->time=4.04f;elemental_tick(g,a,.01f);assert(fabsf(a->hp-71.75f)<.001f);
    g->time=5.05f;elemental_tick(g,a,.01f);assert(!elemental_marked(g,a)&&!elemental_burning(g,a));
    assert(cast(g,"inscribe Ward\nprotection of self becomes 1"));
    assert(cast(g,"inscribe Mirror\nreflection of self becomes 1"));
    float hp=g->hero.hp,ap=a->hp,bp=b->hp,fp=far->hp;
    assert(!combat_receive(g,a,a->body.pos,12)&&g->hero.hp==hp&&g->hero.ward_until<=g->time&&g->hero.mirror_until>g->time);
    g->hero.dodge=0;g->time+=.26f;
    assert(!combat_receive(g,a,a->body.pos,12)&&g->hero.hp==hp&&g->hero.mirror_until<=g->time);
    assert(a->hp==ap-8&&b->hp==bp-8&&far->hp==fp&&b->body.velocity.z>0);
    /* Unbalanced trial uses the original time-window rather than one hit. */
    g->mode=ARENA;g->trial.phase=TRIAL_FIGHT;g->hero.dodge=0;
    assert(cast(g,"inscribe Ward\nprotection of self becomes 1"));float until=g->hero.ward_until;
    assert(fabsf(until-g->time-6)<.001f);
    assert(!combat_receive(g,a,a->body.pos,12)&&g->hero.ward_until==until);
    g->time+=.6f;assert(!combat_receive(g,a,a->body.pos,12)&&g->hero.ward_until==until);
    /* Old versions and new save layout can keep the independent clocks. */
    elemental_mark(g,b);elemental_contact(g,b,FIRE,3);float due=g->status_clocks[b-g->creatures].burn_next;
    assert(game_save(g,"build/status-save.bin")&&game_load(g,t,"build/status-save.bin"));
    assert(g->status_clocks[b-g->creatures].burn_next==due&&elemental_marked(g,b));remove("build/status-save.bin");
    printf("Source status mechanics: guard blocks, +8 scaled mark, discrete +4 fire beats, no continuous mark amplification; ward priority, area mirror, practice windows, saved clocks.\n");
    free(t);free(g);
}
