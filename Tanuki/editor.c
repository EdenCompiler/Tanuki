#include "editor.h"
#include "mandala.h"
#include <string.h>
#include <stdio.h>

void editor_history_reset(EditorHistory *h) {
    memset(h, 0, sizeof *h);
}

void editor_snapshot(EditorSnapshot *s, School school, const char *text, size_t caret) {
    s->school = school;
    snprintf(s->source, sizeof s->source, "%s", text);
    size_t n = strlen(s->source);
    s->caret = caret < n ? caret : n;
}

static void push(EditorSnapshot *stack, unsigned *count, const EditorSnapshot *entry) {
    if (*count == EDITOR_HISTORY_LIMIT) {
        memmove(stack, stack + 1, (EDITOR_HISTORY_LIMIT - 1) * sizeof *stack);
        --*count;
    }
    stack[(*count)++] = *entry;
}

bool editor_history_record(EditorHistory *h, const EditorSnapshot *before, School school,
                           const char *text) {
    if (before->school == school && strcmp(before->source, text) == 0)
        return false;
    push(h->undo, &h->undo_count, before);
    h->redo_count = 0;
    return true;
}

bool editor_history_undo(EditorHistory *h, const EditorSnapshot *current, EditorSnapshot *out) {
    if (!h->undo_count)
        return false;
    push(h->redo, &h->redo_count, current);
    *out = h->undo[--h->undo_count];
    return true;
}

bool editor_history_redo(EditorHistory *h, const EditorSnapshot *current, EditorSnapshot *out) {
    if (!h->redo_count)
        return false;
    push(h->undo, &h->undo_count, current);
    *out = h->redo[--h->redo_count];
    return true;
}

size_t editor_line_start(const char *text, size_t caret) {
    size_t n = strlen(text);
    if (caret > n)
        caret = n;
    while (caret && text[caret - 1] != '\n')
        --caret;
    return caret;
}

size_t editor_line_end(const char *text, size_t caret) {
    size_t n = strlen(text);
    if (caret > n)
        caret = n;
    while (caret < n && text[caret] != '\n')
        ++caret;
    return caret;
}

size_t editor_vertical(const char *text, size_t caret, int direction) {
    size_t start = editor_line_start(text, caret);
    size_t column = caret - start;
    size_t end = editor_line_end(text, caret);
    if (direction < 0) {
        if (!start)
            return start;
        end = start - 1;
        start = editor_line_start(text, end);
    } else {
        if (!text[end])
            return end;
        start = end + 1;
        end = editor_line_end(text, start);
    }
    return start + (column < end - start ? column : end - start);
}

/* Soft-wrap at a word boundary where possible; only a token longer than
   the pane is split. The same byte ranges drive rendering, mouse and caret. */
static size_t visual_end(const char *text,size_t start,unsigned width) {
    size_t end=start,last_space=0;
    if(!width)width=1;
    while(text[end]&&text[end]!='\n'&&end-start<width) {
        if(text[end]==' '||text[end]=='\t')last_space=end+1;
        ++end;
    }
    if(text[end]&&text[end]!='\n'&&last_space>start&&text[end]!=' ')return last_space;
    return end;
}
bool editor_visual_line(const char *text,unsigned row,unsigned width,size_t *start,size_t *length) {
    size_t at=0;
    for(unsigned r=0;;++r) {
        size_t end=visual_end(text,at,width);
        if(r==row){*start=at;*length=end-at;return true;}
        if(!text[end])return false;
        at=end+(text[end]=='\n');
    }
}
void editor_visual_coords(const char *text,size_t caret,unsigned width,unsigned *row,unsigned *col) {
    size_t n=strlen(text),at=0; if(caret>n)caret=n;
    *row=*col=0;
    for(;;) {
        size_t end=visual_end(text,at,width);
        if(caret<end||(caret==end&&(!text[end]||text[end]=='\n'))){*col=(unsigned)(caret-at);return;}
        if(!text[end]){*col=(unsigned)(end-at);return;}
        at=end+(text[end]=='\n');++*row;
    }
}
size_t editor_visual_position(const char *text,unsigned row,unsigned col,unsigned width) {
    size_t start,n;
    if(!editor_visual_line(text,row,width,&start,&n))return strlen(text);
    return start+(col<n?col:n);
}

/* The palette is data, not a second spell interpreter. Runtime validity
   always comes from spell_compile and the transactional trial caster. */
#include <ctype.h>
#define FORM(n,d) {n,d,GLYPH_FORM,0}
#define VERB(n,d,a) {n,d,GLYPH_VERB,a}
#define NOUN(n,d) {n,d,GLYPH_NOUN,0}
#define NUM(n) {n,"Numeric operand; the compiler checks its range.",GLYPH_NUMBER,0}
static const GlyphEntry covenant[] = {
    FORM("inscribe","Name a magical page. Then start a new line: inscribe Dawn"),
    NOUN("radiance","Lamp radiance. Try radiance of nearest-lantern becomes 1."),
    FORM("of","Link a property to a subject: mass of nearest-foe."),
    VERB("becomes","Set a property to an expression: radiance of nearest-lantern becomes 1.",0),
    VERB("rises","Increase a property: mass of nearest-foe rises by 2.",0),
    VERB("falls","Decrease a property: heat of nearest-foe falls by 1.",0),
    FORM("by","Introduce an amount after rises or falls."),
    VERB("send","Send an element with strength across a distance: send fire with 2 across 16.",0),
    VERB("draw","Draw nearby physical water: draw water with 2 across 12. Cheaper and weaker than send.",0),
    FORM("with","Introduce the strength of a sent element."),
    FORM("across","Introduce the range of a sent element."),
    VERB("restore","Restore health with ink: restore 5.",0),
    VERB("shelter","Prepare a protective ward: shelter 1.",0),
    VERB("ask","Read a physical clause: ask radiance of nearest-lantern.",0),
    VERB("say","Report an expression: say count all-foes.",0),
    FORM("when","Begin a conditional clause: when health of nearest-foe below 6."),
    FORM("otherwise","Begin the alternative branch of a WHEN."),
    FORM("end","Close the current nested clause, not the whole page."),
    FORM("below","Compare two expressions (<)."),
    FORM("above","Compare two expressions (>)."),
    FORM("equals","Compare two expressions for equality."),
    FORM("differs","Compare two expressions for inequality."),
    FORM("at-most","Compare less than or equal."),
    FORM("at-least","Compare greater than or equal."),
    FORM("and","Both conditions must hold."),
    FORM("or","At least one condition must hold."),
    FORM("remember","Name a value: remember strength as 3 + 2."),
    FORM("as","Give a remembered value or revision its expression."),
    FORM("change","Update a remembered value: change strength to 2."),
    FORM("to","Give a changed value its expression."),
    FORM("repeat","Repeat a bounded clause: repeat 3 times. Finish with end."),
    FORM("times","Marks the number of repetitions."),
    FORM("while","Repeat while a condition holds; runtime budget still applies."),
    FORM("for","Prepare a revision or iterate with for each."),
    FORM("each","Visit a named member: for each foe in all-foes."),
    FORM("bind","Capture one world subject: bind target to nearest-foe."),
    FORM("where","Filter a named loop: where health of foe below 4."),
    FORM("ordered","Order a loop by a readable field (rank 4)."),
    FORM("ascending","Visit lowest values first."),
    FORM("descending","Visit highest values first."),
    FORM("echo","Run the enclosed clause at the Moon Pool. End it with end."),
    FORM("word","Declare a reusable word, optionally with up to two parameters. End it with end."),
    FORM("define","Define a numeric function: define double(n) as n * 2. Rank 3."),
    FORM("any-of","True if any group property matches a numeric predicate. Rank 4."),
    FORM("all-of","True if every group property matches a predicate. Rank 4."),
    FORM("count-if","Count group property values matching a predicate."),
    FORM("sum-of","Sum the values produced by a unary function."),
    FORM("fold-of","Combine a group with an initial number and binary function."),
    FORM("lambda","Anonymous lexical closure: lambda(x,x + 1)."),
    FORM("lambda2","Two-parameter closure: lambda2(a,b,a + b)."),
    FORM("function-value","Get a callable named function."),
    FORM("call","Call a function value with arguments."),
    FORM("list","Create an immutable collection."),
    FORM("range","Create up to 200 consecutive whole numbers."),
    FORM("filter","Retain elements passing a predicate."),
    FORM("map","Apply a callable to every element."),
    FORM("fold","Reduce a list using a callable and initial value."),
    FORM("sort-by","Stable sort a collection by callable key."),
    FORM("find","Find the first item matching a predicate."),
    FORM("subjects","Capture a list of world references."),
    FORM("value-of","Read a property of a captured world reference."),
    FORM("choose","Bind a live reference from a collection."),
    FORM("if-value","Lazy conditional expression."),
    FORM("length","Number of items in a collection."),
    FORM("first","First item in a collection."),
    FORM("nth","Item at a zero-based index."),
    FORM("nothing","Empty collection or absent value."),
    FORM("import","Import definitions from a named archived page."),
    FORM("effect-value","Get a callable effect word."),
    FORM("page-value","Prepare an effect with captured arguments."),
    FORM("perform","Execute a prepared page; can run inside echo."),
    FORM("is-kind","Check the type of a world reference."),
    FORM("has-field","Test a world reference's property value."),
    VERB("invoke","Invoke a previously declared word.",0),
    VERB("foresee","Prepare a revision: foresee breeze for wind of air as 3.",0),
    VERB("affirm","Apply a previously prepared revision: affirm breeze.",0),
    VERB("spread","Lay an elemental field at your feet.",0),
    VERB("walk","Use a learned traversal technique.",0),
    VERB("close","Close a vulnerable, gaping foe: close nearest-gaping.",0),
    VERB("summon","Manifest a vortex or boulder with ink.",0),
    VERB("push","Push bodies in a cardinal direction: push all east.",0),
    VERB("calm","Calm nearby wisps.",0), VERB("hum","Light a lantern and awaken sprouts within six paces.",0), VERB("lure","Call a meadow moth to rest.",0),
    FORM("read","Read a physical property inside an expression."),
    FORM("count","Count the members of a subject group."),
    FORM("total","Sum a group's property values."),
    FORM("lowest","Find the lowest property in a group."),
    FORM("highest","Find the highest property in a group."),
    FORM("(","Start an arithmetic expression."),FORM(")","End an arithmetic expression."),
    NOUN("self","The caster."), NOUN("nearest-lantern","Nearest lantern."),
    NOUN("nearest-sprout","Nearest growing plant."), NOUN("nearest-tree","Nearest withered tree."), NOUN("nearest-moth","Nearest wandering moth."), NOUN("all-moths","Every nearby moth."), NOUN("nearest-foe","Closest hostile creature."),
    NOUN("all-foes","All eligible nearby foes."), NOUN("nearest-object","Nearest physical object."),
    NOUN("air","Local atmosphere."), NOUN("nearest-wisp","Nearest wisp."),
    NOUN("all-lanterns","All nearby lanterns."), NOUN("all-sprouts","All nearby plants."), NOUN("all-trees","All nearby withered trees."),
    NOUN("all-objects","All nearby objects."), NOUN("all-wisps","All nearby wisps."),
    NOUN("current","Current subject in an iteration."), NOUN("weakest-foe","Weakest nearby foe."),
    NOUN("strongest-foe","Strongest nearby foe."),
    NOUN("health","Current health."),
    NOUN("ink","Ink or ink-level."), NOUN("mass","Inertial mass."), NOUN("gravity","Gravity multiplier."),
    NOUN("momentum","Body momentum."), NOUN("friction","Surface friction."), NOUN("wind","Local wind."),
    NOUN("temperature","Local temperature."), NOUN("humidity","Atmospheric humidity."),
    NOUN("pressure","Atmospheric pressure."),
    NOUN("gravity-percent","Gravity 65-140%; 2 ink, eight seconds."),
    NOUN("mass-percent","Baseline mass 60-160%; 3 ink, six seconds."),
    NOUN("friction-percent","Baseline traction 30-160%; 2 ink, six seconds."),
    NOUN("radial-momentum","Whole momentum -8 to 8; 3 ink."),
    NOUN("lift-momentum","Loose matter upward momentum 0-6; 3 ink."),
    NOUN("humidity-percent","Whole humidity percentage; local bounds; 1 ink."),
    NOUN("ambient-humidity-percent","Read baseline humidity 0-100."),
    NOUN("air-pressure","Whole pressure in hPa; local bounds; 1 ink."),
    NOUN("air-temperature","Whole temperature in degrees; local bounds; 1 ink."),
    NOUN("air-shear","Whole wind shear; local bounds; 1 ink."), NOUN("growth","Plant growth."),
    NOUN("wetness","Water saturation."), NOUN("heat","Heat state."),
    NOUN("frost-state","Freezing state."), NOUN("fracture","Fracture state."),
    NOUN("conduction","Electrical conduction; consumes wetness and chains."),NOUN("guard-state","Read whether the target is shielding."),NOUN("monsoon","Soak a foe and four nearby foes; 6 Ink."),NOUN("tempest","Master reaction: 8 Ink, chain through up to four soaked foes."),NOUN("nearest-wet","Nearest soaked foe."),NOUN("all-wet","Nearby soaked foes."),NOUN("nearest-frozen","Nearest frozen foe."),NOUN("nearest-stunned","Nearest rooted or frozen foe."),NOUN("piercing","Paid piercing strike; ignores ordinary guard."),NOUN("chain","Lightning leaps between four foes."),NOUN("flare","Burn a target and nearby foes."),NOUN("all-frozen","Nearby frozen foes."), NOUN("signature","Mark an entity."),
    NOUN("side-momentum","Signed perpendicular momentum in mass times metres per second."),NOUN("buoyancy","Read a loose body's maximum displaced mass."),NOUN("integrity","Read structural durability."),NOUN("nearest-natural","Nearest movable, non-shrine natural body."),NOUN("all-natural","Nearby natural bodies."),NOUN("impulse","Apply impulse."), NOUN("lift","Vertical force."), NOUN("vorticity","Local rotation."),
    NOUN("fire","Fire element."), NOUN("water","Water element."), NOUN("cold","Cold element."),
    NOUN("charge","Electrical element."), NOUN("tidewalk","Water traversal."),
    NOUN("windstep","Wind traversal."), NOUN("seekpath","Reveal paths."),
    NOUN("rooting","Immobilize or release a body."),NOUN("protection","Protection state."),
    NOUN("reflection","Reflection state."),NOUN("mending","Healing state."),
    NOUN("harmony","Wisp harmony."),NOUN("material-state","Material state (0 dry, 1 fire, 2 water, 3 cold, 4 charge, 5 steam, 6 ice, 7 conductive)."),NOUN("wind-material","Read the active atmospheric vortex material."),
    NOUN("water-depth","Read the water depth at self."),NOUN("current-speed","Read the current speed at self."),NOUN("water-near","Read whether natural water is within reach: 0 or 1."),
    NOUN("range-to","Distance to the subject."),NOUN("windup-state","Enemy wind-up state."),
    NOUN("color-state","Restored pigment state."),NOUN("pigments","Restored colours."),
    NOUN("heart-limit","Maximum hearts."),NOUN("ambient-pressure","Baseline atmospheric pressure."),
    NOUN("ambient-humidity","Baseline humidity."),NOUN("ambient-temperature","Baseline temperature."),
    NOUN("ambient-shear","Baseline wind shear."),NOUN("height-above-ground","Height over terrain."),
    NOUN("vortex-active","Vortex state."),NOUN("nearest-gaping","Vulnerable boss head."),
    NOUN("vortex","Summoned vortex."),NOUN("boulder","Summoned stone."),
    NOUN("east","East."),NOUN("west","West."),NOUN("north","North."),NOUN("south","South."),
    NOUN("all","All reachable bodies."),
    NUM("0"),NUM("1"),NUM("2"),NUM("3"),NUM("5")
};
static const GlyphEntry loom[] = {
    FORM("weave","Start a programmable Loom page: weave Name"),
    FORM("define","Declare a reusable function."),FORM("lambda","Create a lexical closure."),
    FORM("remember","Store a typed value."),FORM("change","Change a stored value."),
    FORM("when","Conditionally execute a weave."),FORM("otherwise","Alternative branch."),
    FORM("while","Bounded conditional loop."),FORM("for","Iterate a collection."),FORM("each","Visit each value."),
    FORM("from","Read an immutable collection."),FORM("word","Declare a reusable weave."),FORM("invoke","Invoke a weave."),
    FORM("import","Reuse an archived definition page."),FORM("say","Report a value."),
    FORM("range","Generate whole numbers."),FORM("list","Construct a collection."),
    FORM("map","Apply a callable."),FORM("filter","Select matching values."),FORM("fold","Reduce a collection."),
    FORM("find","First matching value."),FORM("any","Test whether any matches."),FORM("all","Test every value."),
    FORM("sort-by","Order by a callable."),FORM("function-value","Capture a callable."),FORM("call","Invoke a callable."),
    FORM("value-of","Read a field property."),FORM("if-value","Lazy conditional."),FORM("page-value","Prepare a weave page."),FORM("effect-value","Reference a weave word."),FORM("perform","Execute prepared page."),
    FORM("length","Collection length."),FORM("first","First value."),FORM("nth","Value at index."),FORM("sum","Sum a collection."),
    FORM("as","Name a value."),FORM("to","Set a value."),NOUN("air","Local atmosphere."),
    FORM("on","Select a captured field instead of the nearest one."),
    FORM("nearest-field","Return a live field reference."),
    FORM("last-field","Return the most recently woven field."),
    NOUN("field-count","Number of active ordinary fields."),
    NOUN("field-radius","Field radius."),NOUN("field-power","Force power."),NOUN("field-life","Remaining lifetime."),NOUN("field-height","Volume height."),NOUN("field-speed","Travel speed."),NOUN("field-yaw","Field heading."),NOUN("field-element","Active material."),NOUN("field-energy","Energy source."),NOUN("field-shape","Volume shape."),NOUN("field-flow","Flow mode."),
    VERB("repeat","Repeat a complete bound sequence, 1–12 times.",1),
    VERB("end","Close a Loom repeat block.",0),
    VERB("warp","Anchor a volume: distance, radius, height.",3),
    VERB("thread","Energy source: wind or ink.",1),
    VERB("form","Choose disc, ring or beam.",1),
    VERB("flow","Force direction and power: attract, repel, orbit, jet or updraft.",2),
    VERB("hold","Lifetime in seconds (1–5).",1),
    VERB("slide","Moving field speed; zero holds it still.",1),
    VERB("bind","Commit your woven volume to the world.",0),
    VERB("dye","Add material to nearest field: wind or ink, then element.",2),
    VERB("shift","Move nearest field: distance and angle.",2),
    VERB("turn","Turn nearest field by angle.",1),
    VERB("cast-off","Launch nearest field: speed and angle.",2),
    VERB("cut","Release nearest field.",0),
    VERB("seal","Close a vulnerable gaping foe.",0),
    NOUN("wind","Borrow environmental energy."), NOUN("ink","Manifest stronger arcane energy."),
    NOUN("disc","Circular field."), NOUN("ring","Hollow circular field."), NOUN("beam","Elongated field."),
    NOUN("attract","Pull bodies inward."), NOUN("repel","Push bodies away."),
    NOUN("orbit","Rotate bodies around the volume."), NOUN("jet","Move bodies in a direction."),
    NOUN("updraft","Lift bodies vertically."),
    NOUN("fire","Add fire."), NOUN("water","Add water."), NOUN("cold","Add cold."),
    NOUN("charge","Add electricity."),
    NUM("0"),NUM("1"),NUM("2"),NUM("3"),NUM("4"),NUM("5"),NUM("6"),NUM("8"),NUM("16"),
    NUM("-90"),NUM("45"),NUM("90"),NUM("180")
};
#undef FORM
#undef VERB
#undef NOUN
#undef NUM
static const GlyphEntry *entries(School s, size_t *n) {
    if(s==LOOM) {*n=sizeof loom/sizeof *loom;return loom;}
    *n=sizeof covenant/sizeof *covenant;return covenant;
}
const GlyphEntry *editor_glyph(School s,const char *word) {
    size_t n;const GlyphEntry *e=entries(s,&n);
    for(size_t i=0;i<n;++i) if(!strcmp(e[i].name,word)) return e+i;
    return NULL;
}
const char *editor_glyph_kind(GlyphKind k) {
    static const char *labels[]={"form","verb","noun","number","recipe","saved"};
    return (unsigned)k<sizeof labels/sizeof *labels?labels[k]:"";
}
static bool prefix_ci(const char *value,const char *query) {
    while(*query) if(!*value || tolower((unsigned char)*value++)!=tolower((unsigned char)*query++)) return false;
    return true;
}
/* Find the next Loom operand at a caret. Earlier commands do not affect
   autocomplete: only the current instruction and its argument position. */
static const GlyphEntry *loom_context(const char *source,size_t caret,unsigned *given) {
    const GlyphEntry *op=NULL;*given=0;
    size_t i=0,n=strlen(source);if(caret>n)caret=n;
    while(i<caret) {
        while(i<caret&&isspace((unsigned char)source[i])) ++i;
        if(i==caret)break;
        char word[64];size_t start=i;
        while(i<caret&&!isspace((unsigned char)source[i])) ++i;
        size_t count=i-start;if(count>63)count=63;
        memcpy(word,source+start,count);word[count]=0;
        const GlyphEntry *entry=editor_glyph(LOOM,word);
        if(entry&&entry->kind==GLYPH_VERB) {op=entry;*given=0;}
        else if(op&&*given<op->arity) ++*given;
    }
    return op&&*given<op->arity?op:NULL;
}
static bool listed(const char *word,const char *words) {
    size_t n=strlen(word);
    for(const char *p=words;*p;) {
        const char *end=strchr(p,' ');if(!end)end=p+strlen(p);
        if((size_t)(end-p)==n&&!strncmp(p,word,n))return true;
        p=*end?end+1:end;
    }
    return false;
}
/* Covenant suggestions follow the phrase rather than imposing a recipe.
   This is only a convenience filter for All; every category remains open. */
static const char *covenant_choices(const char *source,size_t caret) {
    size_t n=strlen(source);if(caret>n)caret=n;
    size_t start=caret;while(start&&source[start-1]!='\n')--start;
    char line[256];size_t len=caret-start;if(len>=sizeof line)return NULL;
    memcpy(line,source+start,len);line[len]=0;
    char a[64]={0},b[64]={0},c[64]={0},d[64]={0},e[64]={0};
    int words=sscanf(line,"%63s %63s %63s %63s %63s",a,b,c,d,e);
    if(words==2&&!strcmp(b,"of"))return "self nearest-lantern nearest-sprout nearest-foe air nearest-object nearest-wisp all-foes all-lanterns all-sprouts all-objects all-wisps current weakest-foe strongest-foe nearest-natural all-natural nearest-wet all-wet nearest-frozen all-frozen nearest-stunned nearest-tree all-trees nearest-moth all-moths";
    if(words==3&&!strcmp(b,"of"))return "becomes rises falls";
    if(words==4&&!strcmp(b,"of")&&(!strcmp(d,"rises")||!strcmp(d,"falls")))return "by";
    if(words==2&&(!strcmp(a,"send")||!strcmp(a,"draw")))return "with";
    if(words==1&&!strcmp(a,"draw"))return "water";
    if(words==1&&!strcmp(a,"send"))return "ink fire water cold charge";
    return NULL;
}
int editor_palette(School school,PaletteTab tab,const char *source,size_t caret,
                   const char *query,const GlyphEntry **out,int capacity) {
    size_t n;const GlyphEntry *e=entries(school,&n);
    unsigned given=0;const GlyphEntry *op=school==LOOM&&!loom_program_source(source)&&tab==PALETTE_ALL&&!*query?loom_context(source,caret,&given):NULL;
    const char *choices=school==MANDALA&&tab==PALETTE_ALL&&!*query?covenant_choices(source,caret):NULL;
    if(op) {
        if(!strcmp(op->name,"thread")||(!strcmp(op->name,"dye")&&!given))choices="wind ink";
        else if(!strcmp(op->name,"form"))choices="disc ring beam";
        else if(!strcmp(op->name,"flow")&&!given)choices="attract repel orbit jet updraft";
        else if(!strcmp(op->name,"dye"))choices="fire water cold charge";
        else if(!strcmp(op->name,"repeat"))choices="1 2 3 4 6 8 12";
        else if(!strcmp(op->name,"warp"))choices=given==0?"0 1 2 3 4 5 6 8":"1 2 3 4 5 6";
        else if(!strcmp(op->name,"hold"))choices="1 2 3 4 5";
        else if(!strcmp(op->name,"flow"))choices="1 2 3 4 5 6 8";
        else if(!strcmp(op->name,"slide")||(!strcmp(op->name,"cast-off")&&!given))choices="0 1 2 3 4 5 6 8 16";
        else if(!strcmp(op->name,"shift")&&!given)choices="0 1 2 3 4 5 6 8";
        else choices="-90 0 45 90 180";
    }
    int count=0;
    for(size_t i=0;i<n&&count<capacity;++i) {
        bool allowed=tab==PALETTE_ALL|| (tab==PALETTE_FORMS&&e[i].kind==GLYPH_FORM)||
            (tab==PALETTE_VERBS&&e[i].kind==GLYPH_VERB)||(tab==PALETTE_NOUNS&&(e[i].kind==GLYPH_NOUN||e[i].kind==GLYPH_NUMBER));
        if(!allowed||!prefix_ci(e[i].name,query))continue;
        if(choices&&!listed(e[i].name,choices))continue;
        if(school==LOOM&&tab==PALETTE_ALL&&!*query&&!op&&e[i].kind!=GLYPH_VERB)continue;
        out[count++]=e+i;
    }
    return count;
}
unsigned editor_token_count(const char *source) {
    unsigned n=0;
    while(*source) {
        if(isspace((unsigned char)*source)){++source;continue;}
        ++n;
        if(isalnum((unsigned char)*source)||*source=='_'||*source=='-')
            while(isalnum((unsigned char)*source)||*source=='_'||*source=='-')++source;
        else ++source;
    }
    return n;
}
