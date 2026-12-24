#include "../Tanuki/mod_api.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct {const char *text;bool quoted;} Token;
typedef struct {const Token *tokens;unsigned cursor;char current[SPELL_MAX_SOURCE],diagnostic[160];bool quote;} Mock;
static void lex(void *context){Mock *m=context;const Token *t=&m->tokens[m->cursor++];snprintf(m->current,sizeof m->current,"%s",t->text);m->quote=t->quoted;}
static bool fail(void *context,const char *error){Mock *m=context;snprintf(m->diagnostic,sizeof m->diagnostic,"%s",error);return false;}
static bool parse(ModSpellExtRegistry *r,const char *mod,int owner,const char *name,const char *school,const char *source){
    Token tokens[]={{name,0},{"{",0},{"school",0},{"=",0},{school,0},{";",0},{"source",0},{"=",0},{source,1},{";",0},{"}",0},{"",0}};
    Mock m={.tokens=tokens};lex(&m);ModExtParser p={&m,m.current,&m.quote,lex,fail};
    return mod_spell_ext_parse(r,mod,owner,&p);
}
int main(void){
    static ModSpellExtRegistry reg;static Game g;static Terrain terrain;Spell spell,flat;SpellError e;
    assert(parse(&reg,"moon",0,"flare","mandala","inscribe Flare\nword spark(a,b)\n send ink with a across b\nend"));
    assert(parse(&reg,"moon",0,"geometry","loom","weave Geometry\ndefine side(n) as n + 1"));
    assert(parse(&reg,"math",1,"range","mandala","inscribe Range\ndefine reach(n) as n + 4"));
    assert(!parse(&reg,"moon",0,"flare","mandala","inscribe Duplicate\ndefine side(n) as n"));
    assert(!parse(&reg,"moon",0,"unsafe","mandala","inscribe Unsafe\nrestore 1"));
    assert(!parse(&reg,"moon",0,"unsafe","loom","weave Unsafe\nwarp 1 1 1\nbind"));
    assert(reg.count==3);
    const char *program="inscribe Caller\nimport moon.flare\nimport math.range\nimport Moon.Flare\ninvoke spark(1,reach(12))";
    assert(!spell_compile_with_mod_library(NULL,MANDALA,program,&reg,1,&spell,&e));
    assert(!spell_compile_with_mod_library(NULL,LOOM,"weave Wrong\nimport moon.flare\nwarp 1 1 1\nbind",&reg,1,&spell,&e));
    assert(!spell_compile_with_mod_library(NULL,MANDALA,"inscribe Missing\nimport absent.name\nrestore 1",&reg,3,&spell,&e));
    if(!spell_compile_with_mod_library(NULL,MANDALA,program,&reg,3,&spell,&e)){fprintf(stderr,"compile %s\n",e.message);return 2;}
    assert(spell_compile(MANDALA,"inscribe Flat\nsend ink with 1 across 16",&flat,&e));
    game_init(&g,&terrain,12345678,TANUKI,STORY);g.hero.rank=5;g.hero.ink=g.hero.max_ink=30;
    SpellPreview imported,plain;
    assert(spell_preview(&g,&spell,&imported,&e)&&spell_preview(&g,&flat,&plain,&e));
    assert(imported.ink_cost==plain.ink_cost&&plain.ink_cost>0&&g.hero.ink==30);
    if(!spell_cast(&g,&spell,&e)){fprintf(stderr,"cast %s\n",e.message);return 2;}
    assert(g.hero.ink<30);
    spell_mod_library_context(&reg,3);
    assert(spell_page_put(&g.hero,"Imported",MANDALA,program,false,&e)>=0);
    assert(spell_slot_put(&g.hero,0,MANDALA,program,&e));
    spell_mod_library_context(&reg,0);
    assert(!spell_compile_with_library(&g.hero,MANDALA,g.hero.spell_slots[0],&spell,&e));
    spell_mod_library_context(&reg,3);
    assert(spell_compile_with_library(&g.hero,MANDALA,g.hero.spell_slots[0],&spell,&e));
    assert(spell_compile_with_mod_library(&g.hero,LOOM,"weave Caller\nimport moon.geometry\nwarp (1,side(2),2)\nbind",&reg,3,&spell,&e));
    memset(g.fields,0,sizeof g.fields);g.hero.ink=30;
    assert(spell_cast(&g,&spell,&e)&&g.fields[0].active&&g.fields[0].radius==3&&g.hero.ink<30);
    spell_mod_library_context(NULL,0);
    /* Exercise the public ModC parser, transaction and dependency gate,
       including the forward-reference library declared after its spell. */
    ModRegistry *registry=calloc(1,sizeof *registry);assert(registry);
    char diagnostic[160];
    const char *base="mod moonlib { api = 7; subsystem spells { spell flare { school = mandala; source = \"inscribe Flare\\nimport moonlib.effects\\ninvoke spark(1,16)\"; } library effects { school = mandala; source = \"inscribe Effects\\nword spark(a,b)\\n send ink with a across b\\nend\"; } } }";
    if(!mod_compile(registry,base,diagnostic)){fprintf(stderr,"ModC registration: %s\n",diagnostic);return 2;}
    assert(registry->spell_extensions.count==1&&registry->spell_count==1);
    const char *no_dep="mod stranger { api = 7; subsystem spells { spell theft { school = mandala; source = \"inscribe Theft\\nimport moonlib.effects\\ninvoke spark(1,16)\"; } } }";
    assert(!mod_compile(registry,no_dep,diagnostic)&&registry->count==1&&registry->spell_count==1);
    const char *with_dep="mod ally { api = 7; requires = \"moonlib\"; subsystem spells { spell shared { school = mandala; source = \"inscribe Shared\\nimport moonlib.effects\\ninvoke spark(1,16)\"; } } }";
    if(!mod_compile(registry,with_dep,diagnostic)){fprintf(stderr,"Dependency registration: %s\n",diagnostic);return 2;}
    registry->mods[0].enabled=false;
    assert(!spell_compile_with_mod_library(NULL,MANDALA,registry->spells[0].source,&registry->spell_extensions,mod_active_mask(registry),&spell,&e));
    free(registry);
    printf("API7 native spell library: Mandala effect word + function, Loom field function, paid cast, archive/slot binding, inactive and wrong-school rejection, duplicate import deduplication.\n");
}
