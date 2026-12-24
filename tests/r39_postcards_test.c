#include "../Tanuki/magic.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/landmarks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{const char *code;int ok;} LexCase;
typedef struct{const char *code;int rank,ok;float cost,heal;int import_ok;} CastCase;
#include "fixtures/r39_postcards.h"
int main(void){
    unsigned lex=0,casts=0,imports=0;for(size_t j=0;j<sizeof lex_cases/sizeof *lex_cases;j++){
        const LexCase *q=lex_cases+j;bool ok=spell_tq1_validate(q->code);
        if(ok!=q->ok){fprintf(stderr,"Lexical difference: %s (%d vs %d)\n",q->code,ok,q->ok);return 1;}lex++;}
    char big[8200];strcpy(big,"TQ1 ");memset(big+4,'(',33);memset(big+37,')',33);big[70]=0;assert(!spell_tq1_validate(big));
    strcpy(big,"TQ1 ");for(int k=0;k<257;k++){big[4+2*k]='1';big[5+2*k]=' ';}big[518]=0;assert(!spell_tq1_validate(big));
    memset(big,'a',8193);big[8193]=0;assert(!spell_tq1_validate(big));
    assert(reference_terrain_open("assets/reference-terrain.ltg"));Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    for(size_t j=0;j<sizeof cast_cases/sizeof *cast_cases;j++){
        const CastCase *q=cast_cases+j;
        g->hero.rank=q->rank;g->hero.max_ink=g->hero.ink=20;g->hero.hp=100.f/source_hero_hearts(g);
        g->glyph_clock.paid=false;g->glyph_clock.ready_at=0;g->hero.ward_until=g->hero.mirror_until=0;
        memset(g->shots,0,sizeof g->shots);memset(g->fields,0,sizeof g->fields);
        char decoded[SPELL_MAX_SOURCE],roundtrip[SPELL_MAX_SOURCE+32];School school;SpellError e;Spell spell;
        assert(spell_share_decode(q->code,&school,decoded)&&school==MANDALA);assert(spell_share_encode(school,decoded,roundtrip)&&!strcmp(roundtrip,decoded));
        bool imported=spell_share_import(g,q->code,&school,decoded,&e);
        if(imported!=q->import_ok){fprintf(stderr,"import rank %d: %s expected %d got %d (%s)\n",q->rank,q->code,q->import_ok,imported,e.message);return 1;}imports++;
        if(!imported)continue;
        assert(spell_compile(school,decoded,&spell,&e));SpellPreview preview;
        bool ok=spell_preview(g,&spell,&preview,&e);
        if(ok!=q->ok||(ok&&fabsf(preview.ink_cost-q->cost)>.001f)){fprintf(stderr,"cast rank %d: %s expected %d/%f got %d/%f (%s)\n",q->rank,q->code,q->ok,q->cost,ok,preview.ink_cost,e.message);return 1;}
        if(ok){assert(spell_cast(g,&spell,&e));assert(fabsf(g->hero.ink-(20-q->cost))<.001f);assert(fabsf(g->hero.hp*source_hero_hearts(g)/100.f-(1+q->heal))<.01f);}casts++;
    }
    char decoded[SPELL_MAX_SOURCE],out[SPELL_MAX_SOURCE+32];School school;SpellError err;
    g->hero.rank=1;assert(!spell_share_import(g,"TQ1 warp 1 1 2 thread ink form ring flow jet 1 hold 1 bind",&school,decoded,&err));
    assert(spell_share_import(g,"TQ1 warp 1 1 2 thread wind form disc flow jet 1 hold 1 slide 8 bind",&school,decoded,&err)&&school==LOOM);
    assert(spell_share_portable(LOOM,"warp 1 1 2 thread wind form disc flow jet 1 hold 1 slide 8 bind",out)&&!strncmp(out,"TQ1 ",4));
    assert(spell_share_portable(MANDALA,"inscribe Lantern\nradiance of nearest-lantern becomes 1",out)&&!strncmp(out,"TQ1 ",4));
    printf("%u source lexical decisions, %u import decisions, %u permitted original VM comparison casts.\n",lex,imports,casts);
    free(t);free(g);reference_terrain_close();
}
