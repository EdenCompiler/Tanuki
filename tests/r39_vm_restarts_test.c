#include "../Tanuki/magic.h"
#include "../Tanuki/reference_terrain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int energy,shape,flow,distance,radius,height,power,life,speed;} LoomOracle;
#include "fixtures/r39_language_restarts.h"
static void notice_is(Game *g,int n){char expected[80];snprintf(expected,sizeof expected,"Computed: %d",n);assert(!strcmp(g->notice,expected));}
static void compile(School school,const char *src,Spell *s){SpellError e;if(!spell_compile(school,src,s,&e)){fprintf(stderr,"%s: %s\n",src,e.message);abort();}}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    g->hero.rank=5;g->hero.hp=50;g->hero.ink=g->hero.max_ink=20;g->creature_count=0;g->object_count=0;
    Spell s;SpellError e;SpellRecovery r={0};
    compile(MANDALA,"inscribe Warmup\nsay 0",&s);assert(spell_cast(g,&s,&e));
    compile(MANDALA,"inscribe Retry\ngravity-percent of self becomes 65\nremember n as 3 + 1 / 0\nsay n",&s);
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&r.recoverable&&r.expression&&strstr(r.message,"Division"));
    uint32_t event=r.fault_event;assert(g->hero.ink==20&&g->hero.body.gravity_scale==1&&r.pending_ink==2);
    assert(spell_recovery_choose(&r,SPELL_RETRY,0)&&!spell_cast_recoverable(g,&s,&r,&e)&&r.fault_event==event);
    assert(spell_recovery_choose(&r,SPELL_SUBSTITUTE_NUMBER,7)&&spell_cast_recoverable(g,&s,&r,&e));
    assert(g->hero.ink==18&&fabsf(g->hero.body.gravity_scale-.65f)<.001f);notice_is(g,restart_values[0]);
    r=(SpellRecovery){0};
    compile(MANDALA,"inscribe Skip\nremember items as list(3,1 / 0,4)\nsay empty(nth(1,items))",&s);
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&r.expression);
    assert(spell_recovery_choose(&r,SPELL_SKIP,0)&&spell_cast_recoverable(g,&s,&r,&e) );notice_is(g,restart_values[1]);
    r=(SpellRecovery){0};compile(MANDALA,"inscribe Self\nremember items as list(3,1 / 0)\nsay is-kind(nth(1,items),self)",&s);
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&r.expression);
    assert(spell_recovery_choose(&r,SPELL_SUBSTITUTE_SELF,0)&&spell_cast_recoverable(g,&s,&r,&e) );notice_is(g,restart_values[2]);
    r=(SpellRecovery){0};
    compile(MANDALA,"inscribe Nested\ndefine inner(n) as n / 0\ndefine outer(n) as inner(n) + 2\nsay outer(9)",&s);
    assert(!spell_cast_recoverable(g,&s,&r,&e));
    assert(spell_recovery_choose(&r,SPELL_SUBSTITUTE_NUMBER,5)&&spell_cast_recoverable(g,&s,&r,&e) );notice_is(g,restart_values[3]);
    r=(SpellRecovery){0};
    compile(MANDALA,"inscribe Multiple\nremember a as 1 / 0\nremember b as 2 / 0\nsay a + b",&s);
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&spell_recovery_choose(&r,SPELL_SUBSTITUTE_NUMBER,3));
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&spell_recovery_choose(&r,SPELL_SUBSTITUTE_NUMBER,4));
    assert(spell_cast_recoverable(g,&s,&r,&e) );notice_is(g,restart_values[4]);
    r=(SpellRecovery){0};
    compile(MANDALA,"inscribe SkipEffect\nmass-percent of self becomes 190\nsay 42",&s);
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&r.recoverable&&!r.expression);
    assert(!spell_recovery_choose(&r,SPELL_SUBSTITUTE_NUMBER,1));
    assert(spell_recovery_choose(&r,SPELL_SKIP,0)&&spell_cast_recoverable(g,&s,&r,&e)&&!strcmp(g->notice,"Computed: 42"));
    g->hero.ink=20;memset(g->fields,0,sizeof g->fields);r=(SpellRecovery){0};
    compile(LOOM,"weave Restart\nwarp (1,1,2)\nbind\nremember field as last-field()\ncast-off (20,0) on field\nturn (45) on field",&s);
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&!r.expression&&r.recoverable&&!g->fields[0].active&&g->hero.ink==20);
    assert(spell_recovery_choose(&r,SPELL_SKIP,0)&&spell_cast_recoverable(g,&s,&r,&e)&&g->fields[0].active);
    unsigned active=0;for(int j=0;j<MAX_FIELDS;j++)active+=g->fields[j].active;assert(active==1);
    r=(SpellRecovery){0};compile(LOOM,"warp 1 1 1 bind dye wind charge",&s);
    /* No natural charge patch: skip second instruction and commit only the first. */
    assert(!spell_cast_recoverable(g,&s,&r,&e)&&r.recoverable&&!r.expression);
    assert(spell_recovery_choose(&r,SPELL_SKIP,0)&&spell_cast_recoverable(g,&s,&r,&e));
    char fixed[SPELL_MAX_SOURCE];
    assert(spell_repair_source(MANDALA,"inscribe Repair\nwhen true\n say 7",fixed)&&strstr(fixed,"end"));
    assert(spell_repair_source(MANDALA,"inscribe Repair\nend\nsay (3 + 4",fixed)&&strstr(fixed,"4)"));
    assert(!spell_repair_source(MANDALA,"inscribe Wrong\nsay nonsense",fixed));
    assert(!spell_repair_source(LOOM,"weave Wrong\nwarp 1 1 1",fixed));
    assert(spell_repair_source(LOOM,"weave Repair\nrepeat 2\n warp 1 1 1\n bind",fixed));
    puts("VM restart: five actual source VM values, retry, skip-nothing, numeric/self substitution, nested continuation, repeated errors, atomic Loom/ASL, structural repair.");
    free(g);free(t);reference_terrain_close();
}
