#include "../Tanuki/patterns.h"
#include "../Tanuki/elemental.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static bool cast(Game *g,const char *source){
    Spell s;SpellError e;assert(spell_compile(MANDALA,source,&s,&e));return spell_cast(g,&s,&e);
}
int main(void){
    int count=spell_catalogue_count();
    for(int i=0;i<count;i++){
        School school;SpellPattern p=spell_catalogue(i,&school);Spell s;SpellError e;
        if(!spell_compile(school,p.source,&s,&e)){fprintf(stderr,"%s: %s\n",p.name,e.message);return 1;}
    }
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;g->hero.body.pos=V3(0,0,0);
    Creature *foes[7];for(int i=0;i<7;i++){foes[i]=game_spawn(g,IMP,V3(0,0,2+i),true,false,-1);assert(foes[i]);foes[i]->hp=foes[i]->max_hp=60;}
    float before=g->hero.ink;
    const char *monsoon="inscribe Monsoon\nmonsoon of nearest-foe becomes 1";
    Spell s;SpellError e;SpellPreview preview;assert(spell_compile(MANDALA,monsoon,&s,&e));
    assert(spell_preview(g,&s,&preview,&e)&&preview.ink_cost==6&&g->hero.ink==before);
    assert(!elemental_wet(g,foes[0]));
    assert(cast(g,monsoon)&&g->hero.ink==before-6);
    for(int i=0;i<7;i++)assert(elemental_wet(g,foes[i])==(i<5));
    foes[0]->shield=true;before=g->hero.ink;
    assert(cast(g,"inscribe Guard\nwhen guard-state of nearest-foe equals 0\n impulse of self becomes 1\nend")&&g->hero.ink==before);
    foes[0]->recover=0;
    assert(cast(g,"inscribe Piercing\nwhen guard-state of nearest-foe equals 1\n health of nearest-foe falls by 2\nend")&&foes[0]->hp==58&&foes[0]->shield);
    foes[0]->shield=false;before=g->hero.ink;
    assert(cast(g,"inscribe Guard\nwhen guard-state of nearest-foe equals 0\n impulse of self becomes 1\nend")&&g->hero.ink<before);
    printf("%d authored patterns compile; Monsoon reaches exactly five foes for six Ink; guard clauses branch.\n",count);
    free(t); free(g);
}
