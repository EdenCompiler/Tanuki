#include "../Tanuki/elemental.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/journal.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool cast(Game *g,const char *src){
    Spell s;SpellError e;assert(spell_compile(MANDALA,src,&s,&e));
    return spell_cast(g,&s,&e);
}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;g->hero.body.pos=V3(0,0,0);
    Creature *a=game_spawn(g,SHELL,V3(0,0,2),true,false,-1),*b=game_spawn(g,IMP,V3(0,0,5),true,false,-1);assert(a&&b);a->hp=a->max_hp=60;b->hp=b->max_hp=60;
    assert(!cast(g,"inscribe Locked\ntempest of nearest-foe becomes 1")&&g->hero.ink==100);
    assert(cast(g,"inscribe Rain\nwetness of nearest-foe becomes 1"));
    assert(elemental_wet(g,a)&&a->hp==60&&g->hero.ink==98);
    g->time=6.9f;assert(elemental_wet(g,a));g->time=7.01f;elemental_tick(g,a,.02f);assert(!elemental_wet(g,a));
    assert(cast(g,"inscribe Ice\nwetness of nearest-foe becomes 1\nfrost-state of nearest-wet becomes 1"));
    assert(elemental_frozen(g,a)&&!elemental_wet(g,a)&&(g->reactions&REACTION_FREEZE));
    assert(cast(g,"inscribe Crack\nfracture of nearest-frozen becomes 1"));
    assert(!elemental_frozen(g,a)&&(g->reactions&REACTION_FRACTURE)&&a->hp<60);
    assert(cast(g,"inscribe Link\nwetness of all-foes becomes 1\nconduction of nearest-wet becomes 1"));
    assert(!elemental_wet(g,a)&&!elemental_wet(g,b)&&g->reactions&REACTION_CONDUCTION);
    assert(elemental_mastery(g)==3&&g->hero.max_ink==101&&g->elemental_reward&&b->hp<60);
    assert(cast(g,"inscribe Storm\nwetness of all-foes becomes 1\ntempest of nearest-wet becomes 1"));
    assert(g->hero.max_ink==101);
    assert(cast(g,"inscribe Mist\nheat of nearest-foe becomes 1\nwetness of nearest-foe becomes 1"));
    assert(g->reactions==15&&!elemental_wet(g,a)&&a->heat==0);
    JournalEntry e;assert(journal_entry(g,NULL,JOURNAL_MAGIC,10,&e)&&e.complete&&strstr(e.title,"Tempest"));
    assert(game_save(g,"build/elemental-save.bin")&&game_load(g,t,"build/elemental-save.bin"));
    assert(g->reactions==15&&g->hero.max_ink==101);
    printf("Elemental parity: seven-second wetness, 2.8-second freeze, consumed fracture/chain, four discoveries and one-time Tempest unlock saved.\n");
    remove("build/elemental-save.bin");free(g);free(t);
}
