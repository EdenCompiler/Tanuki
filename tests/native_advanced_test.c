#include "../Tanuki/magic.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/landmarks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void run(Game *g,School school,const char *source,bool want){
    Spell s;SpellError e;bool ok=spell_compile(school,source,&s,&e);
    if(!ok){fprintf(stderr,"compile error: %s\n%s\n",e.message,source);abort();}
    ok=spell_cast(g,&s,&e);
    if(ok!=want){fprintf(stderr,"cast result: %d, expected %d: %s\n%s\n",ok,want,e.message,source);abort();}
}
static void setup(Game *g,Terrain *t){
    game_init(g,t,0,TANUKI,STORY);g->hero.rank=5;g->hero.ink=g->hero.max_ink=20;g->object_count=3;g->creature_count=0;
    Vec3 p=g->hero.body.pos;
    for(int j=0;j<3;j++){g->objects[j]=(WorldObject){.active=true,.kind=OBJECT_LANTERN,.body={.pos=vadd(p,V3(j+1,0,0)),.mass=5,.radius=.2f}};}
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    setup(g,t);
    run(g,MANDALA,"inscribe Stable\nbind target to nearest-lantern\nradiance of target becomes 1\nradiance of target becomes 1\nbind next to nearest-lantern\nradiance of next becomes 1",true);
    assert(g->objects[0].radiance==1&&g->objects[1].radiance==1&&g->objects[2].radiance==0&&g->hero.ink==20);
    setup(g,t);
    run(g,MANDALA,"inscribe Stale\nbind target to nearest-lantern\nforesee change for radiance of target as 1\nradiance of target becomes 1\naffirm change",false);
    assert(g->hero.ink==20&&g->objects[0].radiance==0);
    setup(g,t);
    g->objects[1].radiance=1;
    run(g,MANDALA,"inscribe Select\nfor each lamp in all-lanterns where radiance of lamp equals 0\n radiance of lamp becomes 1\nend",true);
    assert(g->objects[0].radiance==1&&g->objects[1].radiance==1&&g->objects[2].radiance==1&&g->hero.ink==20);
    setup(g,t);
    Vec3 p=g->hero.body.pos;
    for(int i=0;i<3;i++){Creature *c=game_spawn(g,i==0?SHELL:i==1?IMP:COMMA,vadd(p,V3(i+1,0,0)),true,false,-1);assert(c);}
    g->hero.hp=100.f/source_hero_hearts(g);
    run(g,MANDALA,"inscribe Sorted\nremember last as 0\nfor each foe in all-foes ordered by vigor descending\n change last to vigor of foe\nend\nvigor of self becomes last",true);
    assert(fabsf(g->hero.hp*source_hero_hearts(g)/100.f-3)<.01f);
    setup(g,t);
    run(g,MANDALA,"inscribe Nested\nbind first to nearest-lantern\nfor each lamp in all-lanterns\n when radiance of first equals 0\n  radiance of first becomes 1\n end\nend",true);
    assert(g->hero.ink==20&&g->objects[0].radiance==1&&g->objects[1].radiance==0);
    setup(g,t);
    run(g,MANDALA,"inscribe Escaped\nfor each lamp in all-lanterns\n say radiance of lamp\nend\nradiance of lamp becomes 1",false);
    assert(g->hero.ink==20);
    setup(g,t);Spell s;SpellError err;
    assert(spell_compile(LOOM,"repeat 2 warp 1 1 2 thread wind form disc flow repel 1 hold 1 bind end",&s,&err)&&s.count==2);
    assert(spell_cast(g,&s,&err));
    unsigned active=0;for(int j=0;j<MAX_FIELDS;j++)active+=g->fields[j].active;assert(active==2);
    assert(!spell_compile(LOOM,"repeat 2 warp 1 1 2 end",&s,&err));assert(!spell_compile(LOOM,"repeat 2 cut",&s,&err));
    char share[SPELL_MAX_SOURCE+32],decoded[SPELL_MAX_SOURCE];School school;
    assert(spell_share_encode(MANDALA,"inscribe Native\nbind foe to nearest-foe",share)&&!strncmp(share,"ASL1:",5));
    assert(spell_share_decode(share,&school,decoded)&&school==MANDALA);
    assert(!spell_share_decode("TQ1 ( rewrite self impulse 1 )",&school,decoded));
    puts("Native language: stable entity binding, transactional revisions, named filtered/ordered iteration, bounded Loom repeats, native ASL1 sharing.");
    free(g);free(t);reference_terrain_close();
}
