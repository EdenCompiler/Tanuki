#include "../Tanuki/mandala.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Terrain terrain;
static Game game;
static Spell spell,other;
static SpellError err;
static void compile(const char *source) {
    if(!spell_compile(MANDALA,source,&spell,&err)){
        fprintf(stderr,"Mandala error at %d:%d: %s\n%s\n",err.line,err.column,err.message,source);
        assert(0);
    }
}
int main(void) {
    compile("inscribe Dawn\nradiance of nearest-lantern becomes 1");
    assert(spell.count==1&&spell.ops[0].op==OP_REWRITE&&spell.ops[0].property==PROP_LIT);
    compile("mass of nearest-foe rises by 2\nhealth of nearest-foe falls by 5");
    assert(spell.count==2&&spell.ops[0].rewrite==ADD&&spell.ops[1].rewrite==SUBTRACT);
    compile("inscribe Conditional\nwhen health of nearest-foe below 6\n  health of nearest-foe falls by 5\notherwise\n  shelter 1\nend");
    assert(spell.ops[0].op==OP_IF);
    compile("inscribe Weigh\nremember sum as 0\nfor each all-foes\n  change sum to sum + health of current\nend\nsay sum");
    compile("inscribe Echoes\nword flare(a, b)\n  send fire with a across b\nend\nrepeat 2 times\n  invoke flare(1, 10)\nend");
    compile("inscribe Storm\nforesee breeze for wind of air as 3\naffirm breeze\nsay total health of all-foes");
    compile("inscribe Counting\nremember n as 0\nwhile n below 3\n  change n to n + 1\nend\nsay n");
    assert(!spell_compile(MANDALA,"inscribe Bad\nwhen 1\nshelter 1",&spell,&err)&&strstr(err.message,"END"));
    assert(!spell_compile(MANDALA,"inscribe Bad\notherwise",&spell,&err)&&err.line==2);
    assert(!spell_compile(MANDALA,"inscribe Bad\nrestore 1; shelter 2",&spell,&err)&&err.line==2);
    assert(!spell_compile(MANDALA,"inscribe Bad\nsend fire with 2 across",&spell,&err)&&err.line==2);
    const char *invalid="inscribe Wrong\nradiance of nearest-lantern becomes missing";
    assert(!spell_compile(MANDALA,invalid,&spell,&err)&&err.line==2);
    assert(err.column==37); /* source map points at the actual value, not lowered C-like syntax */
    assert(!spell_compile(LOOM,"inscribe Wrong\nrestore 1",&spell,&err));
    compile("seal Legacy { emit ink 1 16; }");
    assert(spell_compile(MANDALA,"inscribe Bolt\nsend ink with 1 across 16",&other,&err));
    game_init(&game,&terrain,12345678,TANUKI,STORY);
    SpellPreview old,new;
    float ink=game.hero.ink;assert(spell_preview(&game,&spell,&old,&err));
    assert(spell_preview(&game,&other,&new,&err));
    assert(old.ink_cost==new.ink_cost&&old.paid_words==new.paid_words&&ink==game.hero.ink);
    assert(spell_cast(&game,&other,&err)&&game.hero.ink<ink);
    MandalaArt art;mandala_art("inscribe Dawn\nradiance of nearest-lantern becomes 1",49,&art);
    int children=0;for(int k=1;k<art.count;++k)children+=art.nodes[k].parent==art.root;
    assert(children==4&&art.root>0&&art.hot>=0); /* exact Lisp rewrite arity */
    mandala_art("inscribe Dawn\nwhen health of nearest-foe below 6\n  health of nearest-foe falls by 5\nend\nrestore 1",80,&art);
    assert(art.root==0);children=0;for(int k=1;k<art.count;++k)children+=art.nodes[k].parent==0;
    assert(children==3); /* implicit SEQ + two semantic forms */
    Field spec;assert(spell_loom_preview_spec("warp 2 2 2 thread ink form ring flow orbit 3 hold 4 bind",&spec));
    assert(spec.source==ARCANE&&spec.shape==RING&&spec.flow==ORBIT&&spec.power==3&&spec.life==4);
    assert(spell_loom_preview_spec("warp 2 2 2 thread",&spec)&&spec.radius==2&&spec.source==NATURAL);
    assert(!spell_loom_preview_spec("warp 2 -1 2",&spec));
    printf("Mandala: source-map diagnostic, clauses, branches, loops, words, drafts, legacy parity and identical cost verified.\n");
}
