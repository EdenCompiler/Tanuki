#include "mod_spell_ext.h"
#include "source_vfx.h"
#include "landmarks.h"
#include "community.h"
#include "gear.h"
#include "combat.h"
#include "soundscape.h"
#include "elemental.h"
#include "magic.h"
#include "encounters.h"
#include "water_magic.h"
#include "kinetics.h"
#include "matter_props.h"
#include "mandala.h"
#include "objects.h"
#include "bestiary.h"
#include "deeds.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
/* A bounded lexer shared by two intentionally different surface grammars.
   No dynamic code, eval, file/network access, recursion from user programs. */
typedef struct {
    const char *p;
    char word[64];
    int line, col, token_line, token_col;
    SpellError *err;
    Spell *program;
    bool bad;
} Lexer;
static bool fail(Lexer *l, const char *s) {
    if (!l->bad) {
        l->bad = true;
        l->err->line = l->token_line;
        l->err->column = l->token_col;
        snprintf(l->err->message, sizeof l->err->message, "%s", s);
    }
    return false;
}
static void advance(Lexer *l) {
    if (*l->p == '\n') {
        l->line++;
        l->col = 1;
    } else
        l->col++;
    if (*l->p)
        l->p++;
}
static void next(Lexer *l) {
    while (*l->p) {
        if (isspace((unsigned char)*l->p)) {
            advance(l);
            continue;
        }
        if (l->p[0] == '/' && l->p[1] == '/') {
            while (*l->p && *l->p != '\n')
                advance(l);
            continue;
        }
        break;
    }
    l->token_line = l->line;
    l->token_col = l->col;
    int n = 0;
    char c = *l->p;
    l->word[0] = 0;
    if (!c)
        return;
    if (strchr("{}();,.:=<>!+*/%&|", c) || (c == '-' && !isdigit((unsigned char)l->p[1]))) {
        l->word[n++] = c;
        advance(l);
        if ((strchr("=<>!+-", c) && *l->p == '=') ||
            ((c == '&' || c == '|') && *l->p == c)) {
            l->word[n++] = *l->p;
            advance(l);
        }
    } else if (isdigit((unsigned char)c) || c == '-') {
        if (c == '-') {
            l->word[n++] = c;
            advance(l);
        }
        while (isdigit((unsigned char)*l->p) || *l->p == '.') {
            if (n >= 62) {
                fail(l, "Number too long");
                break;
            }
            l->word[n++] = *l->p;
            advance(l);
        }
    } else if (isalpha((unsigned char)c) || c == '_') {
        while (isalnum((unsigned char)*l->p) || *l->p == '_' || *l->p == '-') {
            if (n >= 62) {
                fail(l, "Word too long");
                break;
            }
            l->word[n++] = (char)tolower((unsigned char)*l->p);
            advance(l);
        }
    } else {
        l->word[n++] = c;
        advance(l);
        fail(l, "Invalid symbol");
    }
    l->word[n] = 0;
}
static bool is(Lexer *l, const char *s) {
    return !strcmp(l->word, s);
}
static bool eat(Lexer *l, const char *s) {
    if (!is(l, s))
        return false;
    next(l);
    return true;
}
static bool need(Lexer *l, const char *s) {
    if (eat(l, s))
        return true;
    char b[96];
    snprintf(b, sizeof b, "Expected '%s'", s);
    return fail(l, b);
}
static int enumword(Lexer *l, const char *const *values, int n) {
    for (int i = 0; i < n; i++)
        if (is(l, values[i])) {
            next(l);
            return i;
        }
    fail(l, "Unexpected typed operand");
    return -1;
}
static float number(Lexer *l, float lo, float hi, bool integer) {
    char *end;
    float v = strtof(l->word, &end);
    if (end == l->word || *end || !isfinite(v) || v < lo || v > hi || (integer && v != floorf(v))) {
        fail(l, "Number outside allowed range");
        return 0;
    }
    next(l);
    return v;
}
static Instruction *emit(Lexer *l, Spell *s, SpellOp op) {
    if (s->count >= SPELL_MAX_OPS) {
        fail(l, "Spell instruction budget exceeded");
        return NULL;
    }
    Instruction *i = &s->ops[s->count++];
    *i = (Instruction){.op = op};
    return i;
}
static const char *const sources[] = {"wind", "ink"}, *const shapes[] = {"disc", "ring", "beam"},
                         *const flows[] = {"attract", "repel", "orbit", "jet", "updraft"},
                         *const elements[] = {"fire", "water", "cold", "charge"};
static bool compile_loom(Lexer *l, Spell *s, Field *preview) {
    Field f = {0};
    bool warp = false;
    struct {Lexer first;int remaining;} loops[4];int depth=0,fuel=4096;
    while(l->word[0]&&!l->bad){
        if(--fuel<=0)return fail(l,"Loom expansion budget exceeded");
        if(eat(l,"repeat")){
            if(warp||depth>=4)return fail(l,"Finish the warp before opening a repeat (4 nested maximum)");
            int count=(int)number(l,1,12,true);if(l->bad)return false;
            loops[depth].first=*l;loops[depth].remaining=count;depth++;continue;
        }else if(eat(l,"end")){
            if(warp||!depth)return fail(l,"END closes a repeat containing bound warps");
            if(--loops[depth-1].remaining>0)*l=loops[depth-1].first;else depth--;
            continue;
        }else if (eat(l,"warp")) {
            if (warp)
                return fail(l, "Bind the current warp first");
            f = (Field){.pos = {0, 0, 0},
                        .source = NATURAL,
                        .flow = REPEL,
                        .shape = DISC,
                        .power = 1,
                        .life = 1,
                        .active = true};
            f.pos.z = number(l, 0, 8, true);
            f.radius = number(l, 1, 6, true);
            f.height = number(l, 1, 6, true);
            warp = true;
        } else if (eat(l, "thread")) {
            if (!warp)
                return fail(l, "Begin with warp");
            f.source = enumword(l, sources, 2);
        } else if (eat(l, "form")) {
            if (!warp)
                return fail(l, "Begin with warp");
            f.shape = enumword(l, shapes, 3);
        } else if (eat(l, "flow")) {
            if (!warp)
                return fail(l, "Begin with warp");
            f.flow = enumword(l, flows, 5);
            f.power = number(l, 1, 8, true);
        } else if (eat(l, "hold")) {
            if (!warp)
                return fail(l, "Begin with warp");
            f.life = number(l, 1, 5, true);
        } else if (eat(l, "slide")) {
            if (!warp)
                return fail(l, "Begin with warp");
            f.speed = number(l, 0, 16, true);
        } else if (eat(l, "bind")) {
            if (!warp)
                return fail(l, "No warp to bind");
            Instruction *i = emit(l, s, OP_BIND);
            if (!i)
                return false;
            i->field = f;
            warp = false;
        } else if (eat(l, "dye")) {
            if (warp)
                return fail(l, "Bind before dyeing");
            Instruction *i = emit(l, s, OP_DYE);
            if (!i)
                return false;
            i->args[0] = enumword(l, sources, 2);
            i->args[1] = 1 + enumword(l, elements, 4);
        } else if (eat(l, "shift")) {
            if (warp)
                return fail(l, "Bind before shifting");
            Instruction *i = emit(l, s, OP_SHIFT);
            if (!i)
                return false;
            i->args[0] = number(l, 0, 8, true);
            i->args[1] = number(l, -180, 180, true);
        } else if (eat(l, "turn")) {
            if (warp)
                return fail(l, "Bind before turning");
            Instruction *i = emit(l, s, OP_TURN);
            if (!i)
                return false;
            i->args[0] = number(l, -180, 180, true);
        } else if (eat(l, "cast-off")) {
            if (warp)
                return fail(l, "Bind before launching");
            Instruction *i = emit(l, s, OP_CAST_OFF);
            if (!i)
                return false;
            i->args[0] = number(l, 0, 16, true);
            i->args[1] = number(l, -180, 180, true);
        } else if (eat(l, "seal")) {
            if (warp)
                return fail(l, "Bind before sealing a gaping head");
            if (!emit(l, s, OP_CLOSE_GAPE))
                return false;
        } else if (eat(l, "cut")) {
            if (warp)
                return fail(l, "Bind before cutting");
            if (!emit(l, s, OP_CUT))
                return false;
        } else
            return fail(l, "Unknown Loom instruction");
        if(preview&&!l->bad&&f.active)*preview=f;
    }
    return !l->bad && (!depth||fail(l,"Finish the repeat with END")) && (!warp || fail(l, "Finish the warp with bind")) &&
           (s->count > 0 || fail(l, "Write a Loom instruction"));
}
/* Use the exact same parser for the live partial warp and the real cast.
   Incomplete operands leave the most recent valid instruction's shape. */
bool spell_loom_preview_spec(const char *source,Field *preview) {
    memset(preview,0,sizeof *preview);
    if(!source||strlen(source)>=SPELL_MAX_SOURCE)return false;
    Spell scratch={.school=LOOM};SpellError error={0};
    Lexer l={.p=source,.line=1,.col=1,.err=&error};
    next(&l);(void)compile_loom(&l,&scratch,preview);
    return preview->active;
}
static int ref_index(const Spell *s,const char *name){if(s)for(int i=0;i<s->ref_count;i++)if(!strcmp(s->ref_names[i],name))return i;return -1;}
static int ref_slot(Lexer *l,Spell *s){
    if(s->ref_count>=SPELL_REFS||!isalpha((unsigned char)l->word[0])||strlen(l->word)>=24||ref_index(s,l->word)>=0){fail(l,"Invalid, duplicate or excessive subject binding");return -1;}
    for(int i=0;i<s->local_count;i++)if(is(l,s->local_names[i])){fail(l,"Binding name already used");return -1;}
    int k=s->ref_count++;strcpy(s->ref_names[k],l->word);next(l);return k;
}
static int subject_ref_index(Subject subject){int i=(int)subject-SUB_REF_FIRST;return i>=0&&i<SPELL_REFS?i:-1;}
static int subject_word(Lexer *l) {
    static const char *const names[] = {
        "self", "nearest-foe", "air", "nearest-object", "nearest-lantern", "nearest-sprout",
        "all-foes", "nearest-wisp", "all-lanterns", "all-sprouts", "all-objects", "all-wisps",
        "current", "weakest-foe", "strongest-foe", "nearest-natural", "all-natural", "nearest-wet", "all-wet", "nearest-frozen", "all-frozen", "nearest-stunned", "nearest-tree", "all-trees", "nearest-moth", "all-moths"
    };
    int ref=ref_index(l->program,l->word);if(ref>=0){next(l);return SUB_REF_FIRST+ref;}
    return enumword(l,names,sizeof names/sizeof *names);
}
static bool group_subject(Subject s) {
    return s == SUB_ALL_FOES || s == SUB_ALL_WISPS || s == SUB_ALL_OBJECTS ||
           s == SUB_ALL_LANTERNS || s == SUB_ALL_SPROUTS || s==SUB_ALL_TREES || s==SUB_ALL_MOTHS || s==SUB_ALL_NATURAL || s==SUB_ALL_WET || s==SUB_ALL_FROZEN;
}
static int property_word(Lexer *l) {
    static const char *const props[] = {"health",
                                        "ink",
                                        "wind",
                                        "temperature",
                                        "humidity",
                                        "gravity",
                                        "mass",
                                        "friction",
                                        "momentum",
                                        "lit",
                                        "growth",
                                        "pressure",
                                        "harmony",
                                        "wetness",
                                        "heat",
                                        "rooting",
                                        "signature",
                                        "frost-state",
                                        "fracture",
                                        "conduction",
                                        "lift",
                                        "impulse",
                                        "pulse",
                                        "protection",
                                        "reflection",
                                        "mending",
                                        "material-state",
                                        "range-to",
                                        "windup-state",
                                        "vorticity",
                                        "color-state",
                                        "pigments",
                                        "heart-limit",
                                        "ambient-pressure",
                                        "ambient-humidity",
                                        "ambient-temperature",
                                        "ambient-shear",
                                        "height-above-ground",
                                        "vortex-active", "water-depth", "current-speed", "water-near", "side-momentum", "buoyancy", "integrity", "tempest", "monsoon", "guard-state", "piercing", "chain", "flare",
                                        "gravity-percent", "mass-percent", "friction-percent",
                                        "humidity-percent", "ambient-humidity-percent", "air-pressure",
                                        "air-temperature", "air-shear", "radial-momentum", "lift-momentum",
                                        "field-count","field-radius","field-height","field-power","field-life","field-speed","field-yaw","field-element","field-energy","field-shape","field-flow"};
    static const struct {
        const char *name;
        Property p;
    } aliases[] = {{"radiance", PROP_LIT},
                   {"vigor", PROP_HEALTH},
                   {"ink-level", PROP_INK},
                   {"wind-shear", PROP_WIND},
                   {"inertial-mass", PROP_MASS}, {"wind-material", PROP_MATERIAL_STATE}};
    for (unsigned k = 0; k < sizeof aliases / sizeof *aliases; k++)
        if (eat(l, aliases[k].name)) return aliases[k].p;
    return enumword(l, props, sizeof props / sizeof *props);
}
static bool target_prop(Lexer *l,Instruction *i){
    int t=subject_word(l);if(t<0||!need(l,"."))return false;
    int p=property_word(l);if(p<0)return false;
    i->target=(Subject)t;i->property=(Property)p;return true;
}
static bool append_expr(Lexer *l, Expression *e, ExpressionWord word) {
    if (e->count >= EXPR_MAX)
        return fail(l, "Expression budget exceeded");
    e->words[e->count++] = word;
    return true;
}
static int local_word(const Lexer *l, const Spell *s) {
    for (int k = 0; k < s->local_count; ++k)
        if (!strcmp(l->word, s->local_names[k]))
            return k;
    return -1;
}
static int numeric_function_index(const Spell *s,const char *name){
    for(int k=0;k<s->function_count;k++)if(!s->functions[k].anonymous&&!strcmp(s->functions[k].name,name))return k;
    return -1;
}
enum { CAP_LOCAL, CAP_PARAMETER, CAP_FREE };
static int lexical_capture(Spell *s,int index,const char *name){
    NumericFunction *fn=s->functions+index;
    if(!fn->anonymous)return -1;
    for(int k=0;k<fn->capture_count;k++)if(!strcmp(fn->captures[k].name,name))return k;
    if(fn->capture_count>=SPELL_LOCALS)return -1;
    int slot=-1,kind=CAP_LOCAL;
    if(fn->parent>=0){
        NumericFunction *parent=s->functions+fn->parent;
        for(int k=0;k<parent->arity;k++)if(!strcmp(parent->params[k],name)){slot=k;kind=CAP_PARAMETER;break;}
        if(slot<0){slot=lexical_capture(s,fn->parent,name);kind=CAP_FREE;}
    }else for(int k=0;k<s->local_count;k++)if(!strcmp(s->local_names[k],name)){slot=k;break;}
    if(slot<0)return -1;
    int k=fn->capture_count++;strcpy(fn->captures[k].name,name);fn->captures[k].kind=kind;fn->captures[k].index=slot;return k;
}
typedef struct {const char *name;uint8_t op,min,max;} ValueBuiltin;
static const ValueBuiltin value_builtins[]={
 {"list",EX_MAKE_LIST,0,12},{"range",EX_RANGE,1,2},{"length",EX_LENGTH,1,1},
 {"first",EX_FIRST,1,1},{"last",EX_LAST,1,1},{"nth",EX_NTH,2,2},{"rest",EX_REST,1,1},
 {"take",EX_TAKE,2,2},{"drop",EX_DROP,2,2},{"reverse",EX_REVERSE,1,1},
 {"append",EX_APPEND,2,2},{"cons",EX_CONS,2,2},{"empty",EX_EMPTY,1,1},
 {"member",EX_MEMBER,2,2},{"sum",EX_SUM,1,1},{"map",EX_MAP,2,2},
 {"filter",EX_FILTER,2,2},{"find",EX_FIND,2,2},{"any",EX_ANY,2,2},{"all",EX_ALL,2,2},
 {"fold",EX_FOLD,3,3},{"sort-by",EX_SORT,2,2},{"call",EX_INVOKE,1,4},
 {"not",EX_NOT,1,1},{"even",EX_EVEN,1,1},{"odd",EX_ODD,1,1},{"zero",EX_ZERO,1,1}
};
static int value_builtin(const char *name){
    for(unsigned k=0;k<sizeof value_builtins/sizeof *value_builtins;k++)if(!strcmp(name,value_builtins[k].name))return k;
    return -1;
}
static bool call_follows(const Lexer *l){const char *p=l->p;while(isspace((unsigned char)*p))p++;return *p=='(';}
static bool parse_expr(Lexer *l, Spell *s, Expression *e, int min_precedence, int depth) {
    if (depth > 8)
        return fail(l, "Expression nesting limit");
    if (eat(l, "(")) {
        if (!parse_expr(l, s, e, 0, depth + 1) || !need(l, ")"))
            return false;
    } else if (eat(l, "read")) {
        
        Instruction target = {0};
        if (!target_prop(l, &target))
            return false;
        if (!append_expr(l, e,
                         (ExpressionWord){
                             .op = EX_READ, .subject = target.target, .property = target.property}))
            return false;
    } else if (eat(l, "count")) {
        
        int subject = subject_word(l);
        if (subject < 0 || !group_subject((Subject)subject))
            return fail(l, "Count requires a subject group");
        if (!append_expr(l, e, (ExpressionWord){.op = EX_COUNT, .subject = subject}))
            return false;
    } else if (is(l, "total") || is(l, "lowest") || is(l, "highest")) {
        
        ExpressionOp op = is(l, "total") ? EX_TOTAL : is(l, "lowest") ? EX_LOWEST : EX_HIGHEST;
        next(l);
        Instruction group = {0};
        if (!target_prop(l, &group) || !group_subject(group.target))
            return fail(l, "A summary requires group.property");
        if (!append_expr(l, e, (ExpressionWord){.op = op, .subject = group.target,
                                                .property = group.property}))
            return false;
    } else if(is(l,"any-of")||is(l,"all-of")||is(l,"count-if")||is(l,"sum-of")||is(l,"fold-of")){
        
        ExpressionOp op=is(l,"any-of")?EX_ANY_OF:is(l,"all-of")?EX_ALL_OF:is(l,"count-if")?EX_COUNT_IF:is(l,"sum-of")?EX_SUM_OF:EX_FOLD_OF;
        next(l);if(!need(l,"("))return false;int fn=numeric_function_index(s,l->word);
        if(fn<0||s->functions[fn].arity!=(op==EX_FOLD_OF?2:1))return fail(l,"Choose a previously defined matching numeric function");
        next(l);if(!need(l,","))return false;
        if(op==EX_FOLD_OF&&(!parse_expr(l,s,e,0,depth+1)||!need(l,",")))return false;
        Instruction group={0};if(!need(l,"read")||!target_prop(l,&group)||!group_subject(group.target)||!need(l,")"))return fail(l,"Expected a property of a subject group");
        if(!append_expr(l,e,(ExpressionWord){.op=op,.local=fn,.subject=group.target,.property=group.property}))return false;
    } else if(eat(l,"nothing")){
        if(!append_expr(l,e,(ExpressionWord){.op=EX_NOTHING}))return false;
    } else if(eat(l,"if-value")){
        if(!need(l,"(")||!parse_expr(l,s,e,0,depth+1)||!need(l,","))return false;
        int cond=e->count;if(!append_expr(l,e,(ExpressionWord){.op=EX_BRANCH_FALSE})||
          !parse_expr(l,s,e,0,depth+1)||!need(l,","))return false;
        int jump=e->count;if(!append_expr(l,e,(ExpressionWord){.op=EX_EXPR_JUMP}))return false;
        e->words[cond].local=e->count;
        if(!parse_expr(l,s,e,0,depth+1)||!need(l,")"))return false;
        e->words[jump].local=e->count;
    } else if(is(l,"lambda")||is(l,"lambda0")||is(l,"lambda2")||is(l,"lambda3")){
        int arity=is(l,"lambda0")?0:is(l,"lambda2")?2:is(l,"lambda3")?3:1;next(l);
        if(s->function_count>=SPELL_FUNCTIONS||!need(l,"("))return fail(l,"Too many callable definitions");
        int prior=s->function_building,index=s->function_count++;
        NumericFunction *fn=s->functions+index;fn->anonymous=true;fn->parent=prior?(int8_t)(prior-1):-1;fn->arity=arity;
        for(int k=0;k<arity;k++){
            if(!isalpha((unsigned char)l->word[0])||strlen(l->word)>=24)return fail(l,"Lambda parameter needs a name");
            for(int j=0;j<k;j++)if(!strcmp(fn->params[j],l->word))return fail(l,"Duplicate lambda parameter");
            strcpy(fn->params[k],l->word);next(l);if(!need(l,","))return false;
        }
        s->function_building=index+1;
        if(!parse_expr(l,s,&fn->body,0,depth+1)||!need(l,")"))return false;
        s->function_building=prior;
        if(!append_expr(l,e,(ExpressionWord){.op=EX_CLOSURE,.local=index}))return false;
    } else if(is(l,"nearest-field")||is(l,"last-field")){
        bool last=is(l,"last-field");next(l);if(!need(l,"(")||!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=last?EX_LAST_FIELD:EX_NEAREST_FIELD}))return false;
    } else if(eat(l,"effect-value")){
        if(!need(l,"("))return false;int k=0;while(k<s->word_count&&strcmp(l->word,s->word_names[k]))k++;
        if(k>=s->word_count)return fail(l,"Unknown effect word");
        next(l);if(!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=EX_EFFECT_VALUE,.local=k}))return false;
    } else if(eat(l,"page-value")){
        if(!need(l,"(")||!parse_expr(l,s,e,0,depth+1))return false;
        int argc=0;while(eat(l,",")){if(argc>=2||!parse_expr(l,s,e,0,depth+1))return fail(l,"At most two effect arguments");argc++;}
        if(!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=EX_MAKE_PAGE,.local=argc}))return false;
    } else if(eat(l,"has-field")){
        if(!need(l,"(")||!parse_expr(l,s,e,0,depth+1)||!need(l,","))return false;
        int field=property_word(l);if(field<0||!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=EX_HAS_FIELD,.property=field}))return false;
    } else if(eat(l,"is-kind")){
        if(!need(l,"(")||!parse_expr(l,s,e,0,depth+1)||!need(l,","))return false;
        static const char *const kinds[]={"lantern","sprout","stone","log","water","ember","arcane-stone","invention","crate","barrel","pot","withered-tree","foe","natural","object","self","air","imp","shell","spitter","dash","redactor","head","kakko","comma","tilde","dagger","ampersand","wisp","moth","fox","deer","wolf","human","tanuki","serpent"};
        int kind=enumword(l,kinds,sizeof kinds/sizeof *kinds);
        if(kind<0||!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=EX_IS_KIND,.local=kind}))return false;
    } else if(eat(l,"function-value")){
        if(!need(l,"("))return false;int fn=numeric_function_index(s,l->word);
        if(fn<0)return fail(l,"Unknown function name");next(l);
        if(!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=EX_FN_VALUE,.local=fn}))return false;
    } else if(is(l,"subjects")||is(l,"subject")){
        bool many=is(l,"subjects");next(l);if(!need(l,"("))return false;
        int target=subject_word(l);if(target<0||group_subject(target)!=many||!need(l,")"))return fail(l,"Select a matching single subject or group");
        if(!append_expr(l,e,(ExpressionWord){.op=many?EX_SUBJECTS:EX_REF_VALUE,.subject=target}))return false;
    } else if(eat(l,"value-of")){
        if(!need(l,"(")||!parse_expr(l,s,e,0,depth+1)||!need(l,","))return false;
        int field=property_word(l);if(field<0||!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=EX_VALUE_OF,.property=field}))return false;
    } else if(value_builtin(l->word)>=0&&call_follows(l)){
        const ValueBuiltin *b=&value_builtins[value_builtin(l->word)];next(l);
        if(!need(l,"("))return false;
        int argc=0;if(!eat(l,")")){
            do{if(argc>=b->max||!parse_expr(l,s,e,0,depth+1))return fail(l,"Too many collection arguments");argc++;}while(eat(l,","));
            if(!need(l,")"))return false;
        }
        if(argc<b->min)return fail(l,"Not enough collection arguments");
        if(!append_expr(l,e,(ExpressionWord){.op=b->op,.local=argc}))return false;
    } else if(numeric_function_index(s,l->word)>=0){
        int fn=numeric_function_index(s,l->word),arity=s->functions[fn].arity;next(l);
        if(!need(l,"("))return false;
        for(int k=0;k<arity;k++)if((k&&!need(l,","))||!parse_expr(l,s,e,0,depth+1))return false;
        if(!need(l,")")||!append_expr(l,e,(ExpressionWord){.op=EX_FUNCTION,.local=fn}))return false;
    } else {
        static const char *const names[] = {"abs", "sqrt", "floor", "round", "min", "max"};
        static const ExpressionOp ops[] = {EX_ABS, EX_SQRT, EX_FLOOR, EX_ROUND, EX_MIN, EX_MAX};
        int op = -1;
        for (int k = 0; k < 6; ++k)
            if (eat(l, names[k])) { op = k; break; }
        if (op >= 0) {
            if (!need(l, "(") || !parse_expr(l, s, e, 0, depth+1))
                return false;
            if (op >= 4 && (!need(l, ",") || !parse_expr(l, s, e, 0, depth+1)))
                return false;
            if (!need(l, ")") || !append_expr(l, e, (ExpressionWord){.op = ops[op]}))
                return false;
        } else if (is(l, "true") || is(l, "false")) {
            float v = is(l, "true") ? 1 : 0;
            next(l);
            if (!append_expr(l, e, (ExpressionWord){.op = EX_LITERAL, .value = v}))
                return false;
        } else {
            char *end;
            float n = strtof(l->word, &end);
            if (end != l->word && !*end) {
                if (!isfinite(n) || fabsf(n) > 2000)
                    return fail(l, "Literal outside expression range");
                next(l);
                if (!append_expr(l, e, (ExpressionWord){.op = EX_LITERAL, .value = n}))
                    return false;
            } else {
                if(s->function_building){
                    const NumericFunction *fn=&s->functions[s->function_building-1];
                    int param=0;while(param<fn->arity&&strcmp(l->word,fn->params[param]))param++;
                    if(param==fn->arity){
                        int capture=lexical_capture(s,s->function_building-1,l->word);
                        if(capture<0)return fail(l,"Unknown numeric function parameter");
                        next(l);if(!append_expr(l,e,(ExpressionWord){.op=EX_FREE,.local=capture}))return false;
                    }else{next(l);if(!append_expr(l,e,(ExpressionWord){.op=EX_PARAM,.local=param}))return false;}
                    goto expression_tail;
                }
                int k = local_word(l, s);
                if (k < 0)
                    return fail(l, "Expected a number, local or world query");
                next(l);
                if (!append_expr(l, e, (ExpressionWord){.op = EX_LOCAL, .local = k}))
                    return false;
            }
        }
    }
expression_tail:
    for (;;) {
        ExpressionOp op;
        int precedence;
        if (is(l, "||") || is(l, "&&")) {
            op = is(l, "||") ? EX_SKIP_TRUE : EX_SKIP_FALSE;
            precedence = is(l, "||") ? 0 : 1;
        } else if (is(l, "+") || is(l, "-")) {
            op = is(l, "+") ? EX_ADD : EX_SUB;
            precedence = 3;
        } else if (is(l, "*") || is(l, "/") || is(l, "%")) {
            op = is(l, "*") ? EX_MUL : is(l, "/") ? EX_DIV : EX_MOD;
            precedence = 4;
        } else {
            static const char *const compare[] = {"<", ">", "==", "<=", ">=", "!="};
            int k = 0;
            while (k < 6 && !is(l, compare[k]))
                ++k;
            if (k == 6)
                break;
            op = EX_LESS + k;
            precedence = 2;
        }
        if (precedence < min_precedence)
            break;
        next(l);
        if (op == EX_SKIP_TRUE || op == EX_SKIP_FALSE) {
            int at = e->count;
            if (!append_expr(l, e, (ExpressionWord){.op = op}) ||
                !parse_expr(l, s, e, precedence + 1, depth + 1))
                return false;
            e->words[at].local = e->count;
        } else if (!parse_expr(l, s, e, precedence + 1, depth + 1) ||
                   !append_expr(l, e, (ExpressionWord){.op = op}))
            return false;
    }
    return true;
}
static bool loom_operands(Lexer *l,Spell *s,Instruction *i,int count,const float *lo,const float *hi){
    bool paren=eat(l,"(");
    for(int k=0;k<count;k++){
        if(paren){
            if((k&&!need(l,","))||!parse_expr(l,s,&i->expressions[k],0,0))return false;
        }else i->args[k]=number(l,lo[k],hi[k],true);
    }
    return !l->bad&&(!paren||need(l,")"));
}
static bool compile_loom_clause(Lexer *l,Spell *s){
    SpellOp op;int n=0;float lo[3]={0,0,0},hi[3]={0,0,0};
    if(eat(l,"loom-warp")){op=OP_WARP_BEGIN;n=3;lo[1]=lo[2]=1;hi[0]=8;hi[1]=hi[2]=6;}
    else if(eat(l,"loom-thread"))op=OP_WARP_THREAD;
    else if(eat(l,"loom-form"))op=OP_WARP_FORM;
    else if(eat(l,"loom-flow")){op=OP_WARP_FLOW;n=1;lo[0]=1;hi[0]=8;}
    else if(eat(l,"loom-hold")){op=OP_WARP_HOLD;n=1;lo[0]=1;hi[0]=5;}
    else if(eat(l,"loom-slide")){op=OP_WARP_SLIDE;n=1;hi[0]=16;}
    else if(eat(l,"loom-bind"))op=OP_WARP_BIND;
    else if(eat(l,"loom-dye"))op=OP_DYE;
    else if(eat(l,"loom-shift")){op=OP_SHIFT;n=2;hi[0]=8;lo[1]=-180;hi[1]=180;}
    else if(eat(l,"loom-turn")){op=OP_TURN;n=1;lo[0]=-180;hi[0]=180;}
    else if(eat(l,"loom-launch")){op=OP_CAST_OFF;n=2;hi[0]=16;lo[1]=-180;hi[1]=180;}
    else if(eat(l,"loom-cut"))op=OP_CUT;
    else if(eat(l,"loom-seal"))op=OP_CLOSE_GAPE;
    else return fail(l,"Unknown Loom clause");
    Instruction *i=emit(l,s,op);if(!i)return false;
    if(op==OP_WARP_THREAD)i->field.source=enumword(l,sources,2);
    if(op==OP_WARP_FORM)i->field.shape=enumword(l,shapes,3);
    if(op==OP_WARP_FLOW)i->field.flow=enumword(l,flows,5);
    if(op==OP_DYE){i->args[0]=enumword(l,sources,2);i->args[1]=1+enumword(l,elements,4);}
    if(n&&!loom_operands(l,s,i,n,lo,hi))return false;
    if(eat(l,"on")){
        if(op!=OP_DYE&&op!=OP_SHIFT&&op!=OP_TURN&&op!=OP_CAST_OFF&&op!=OP_CUT)return fail(l,"Only field operations accept ON");
        if(!need(l,"(")||!parse_expr(l,s,&i->expressions[2],0,0)||!need(l,")"))return false;
    }
    return !l->bad&&need(l,";");
}
static bool mandala_block(Lexer *l, Spell *s, int depth) {
    if (depth > 6)
        return fail(l, "Nesting limit exceeded");
    if (!need(l, "{"))
        return false;
    while (l->word[0] && !is(l, "}") && !l->bad) {
        if(!strncmp(l->word,"loom-",5)){
            if(!s->programmable_loom||!compile_loom_clause(l,s))return fail(l,"Loom clauses require a WEAVE page");
        }else if(eat(l,"function")){
            if(depth||s->function_count>=SPELL_FUNCTIONS||!isalpha((unsigned char)l->word[0])||strlen(l->word)>=24||
               numeric_function_index(s,l->word)>=0||local_word(l,s)>=0||ref_index(s,l->word)>=0)
                return fail(l,"Choose a unique top-level numeric function name");
            NumericFunction *fn=&s->functions[s->function_count];
            static const char *const reserved[]={"abs","sqrt","floor","round","min","max","read","count","total","lowest","highest","true","false","any-of","all-of","count-if","sum-of","fold-of","nothing","if-value","function-value","subjects","subject","value-of","lambda","lambda0","lambda2","lambda3"};
            for(unsigned k=0;k<sizeof reserved/sizeof *reserved;k++)if(is(l,reserved[k]))return fail(l,"Function name is reserved");
            if(value_builtin(l->word)>=0)return fail(l,"Function name is reserved");
            strcpy(fn->name,l->word);next(l);
            if(!need(l,"("))return false;
            if(!eat(l,")")){
                do{
                    if(fn->arity>=FUNCTION_PARAMS||!isalpha((unsigned char)l->word[0])||strlen(l->word)>=24)return fail(l,"At most three named parameters");
                    for(int k=0;k<fn->arity;k++)if(!strcmp(l->word,fn->params[k]))return fail(l,"Duplicate parameter");
                    for(unsigned k=0;k<sizeof reserved/sizeof *reserved;k++)if(is(l,reserved[k]))return fail(l,"Parameter name is reserved");
                    if(value_builtin(l->word)>=0||numeric_function_index(s,l->word)>=0||!strcmp(l->word,fn->name))return fail(l,"Parameter collides with function name");
                    strcpy(fn->params[fn->arity++],l->word);next(l);
                }while(eat(l,","));
                if(!need(l,")"))return false;
            }
            fn->parent=-1;s->function_building=++s->function_count;
            if(!need(l,"=")||!parse_expr(l,s,&fn->body,0,0)||!need(l,";"))return false;
            s->function_building=0;
        } else if(eat(l,"choose")){
            Instruction *i=emit(l,s,OP_CAPTURE_VALUE);if(!i)return false;
            int k=ref_slot(l,s);if(k<0||!need(l,"=")||!parse_expr(l,s,&i->expressions[0],0,0)||!need(l,";"))return false;
            i->args[0]=k;
        } else if(eat(l,"capture")){
            Instruction *i=emit(l,s,OP_CAPTURE_REF);if(!i)return false;
            if(!isalpha((unsigned char)l->word[0])||strlen(l->word)>=24||ref_index(s,l->word)>=0)return fail(l,"Choose a new subject name");
            char name[24];strcpy(name,l->word);next(l);
            if(!need(l,"="))return false;int subject=subject_word(l);if(subject<0||group_subject(subject)||!need(l,";"))return fail(l,"Binding needs one entity, not a group");
            if(s->ref_count>=SPELL_REFS)return fail(l,"Too many named subjects");
            for(int k=0;k<s->local_count;k++)if(!strcmp(name,s->local_names[k]))return fail(l,"Binding name already used");
            i->args[0]=s->ref_count;strcpy(s->ref_names[s->ref_count++],name);i->target=(Subject)subject;
        } else if (eat(l, "let")) {
            Instruction *i = emit(l, s, OP_LET);
            if (!i)
                return false;
            if (!isalpha((unsigned char)l->word[0]) || strlen(l->word) >= 24 ||
                s->local_count >= SPELL_LOCALS || ref_index(s,l->word)>=0 || numeric_function_index(s,l->word)>=0)
                return fail(l, "Invalid or excessive locals");
            for (int j = 0; j < s->local_count; j++)
                if (is(l, s->local_names[j]))
                    return fail(l, "Local already declared");
            char name[24];
            strcpy(name, l->word);
            next(l);
            if (!need(l, "=") || !parse_expr(l, s, &i->expressions[0], 0, 0) || !need(l, ";"))
                return false;
            i->args[0] = s->local_count;
            strcpy(s->local_names[s->local_count++], name);
        } else if (eat(l, "set")) {
            Instruction *i = emit(l, s, OP_LET);
            int k = local_word(l, s);
            if (!i || k < 0)
                return fail(l, "Set needs a previously declared local");
            i->args[0] = k;
            next(l);
            if (!need(l, "=") || !parse_expr(l, s, &i->expressions[0], 0, 0) || !need(l, ";"))
                return false;
        } else if (eat(l, "report")) {
            Instruction *i = emit(l, s, OP_REPORT);
            if (!i || !parse_expr(l, s, &i->expressions[0], 0, 0) || !need(l, ";"))
                return false;
        } else if(eat(l,"values")){
            int at=s->count;Instruction *i=emit(l,s,OP_EACH_VALUE);
            if(!i||s->local_count>=SPELL_LOCALS||!isalpha((unsigned char)l->word[0])||strlen(l->word)>=24||
                local_word(l,s)>=0||ref_index(s,l->word)>=0||numeric_function_index(s,l->word)>=0)return fail(l,"Choose a new collection loop variable");
            char name[24];strcpy(name,l->word);next(l);
            if(!need(l,"=")||!need(l,"(")||!parse_expr(l,s,&i->expressions[0],0,0)||!need(l,")"))return false;
            int slot=s->local_count++;strcpy(s->local_names[slot],name);i->args[0]=slot;
            if(!mandala_block(l,s,depth+1))return false;
            Instruction *end=emit(l,s,OP_END_EACH_VALUE);if(!end)return false;end->skip=at;i->skip=s->count;
        } else if (is(l, "each") || is(l, "while")) {
            bool each = is(l, "each");
            next(l);
            int at = s->count;
            Instruction *i = emit(l, s, each ? OP_EACH : OP_WHILE);
            if (!i)
                return false;
            if (each) {
                int group = subject_word(l);
                if (group < 0 || !group_subject((Subject)group))
                    return fail(l, "Each expects a subject group; while expects (condition)");
                i->target = group;i->args[0]=-1;i->args[1]=0;
                if(eat(l,"as")){int k=ref_slot(l,s);if(k<0)return false;i->args[0]=k;}
                if(eat(l,"order")){
                    /* Reuse the typed property parser by reading the field
                       after the group; sorting is an immutable view. */
                    if(!need(l,"by"))return false;
                    Instruction query={0};if(!target_prop(l,&query)||query.target!=(Subject)group)return fail(l,"Order requires group.property");
                    i->property=query.property;i->args[1]=eat(l,"descending")?-1:1;
                    if(i->args[1]>0)eat(l,"ascending");
                }
            } else if (!need(l, "(") || !parse_expr(l, s, &i->expressions[0], 0, 0) ||
                       !need(l, ")"))
                return false;
            if (!mandala_block(l, s, depth + 1))
                return false;
            Instruction *end = emit(l, s, each ? OP_END_EACH : OP_END_WHILE);
            if (!end)
                return false;
            end->skip = at;
            i->skip = s->count;
        } else if (eat(l, "repeat")) {
            int at = s->count;
            Instruction *i = emit(l, s, OP_REPEAT);
            if (!i)
                return false;
            if(eat(l,"(")){
                if(!parse_expr(l,s,&i->expressions[0],0,0)||!need(l,")"))return false;
            }else i->args[0] = number(l, 1, 20, true);
            if (!mandala_block(l, s, depth + 1))
                return false;
            Instruction *end = emit(l, s, OP_END_REPEAT);
            if (!end)
                return false;
            end->skip = at;
            i->skip = s->count;
        } else if (eat(l, "word")) {
            Instruction *def = emit(l, s, OP_WORD);
            if (!def)
                return false;
            if (depth != 0 || !isalpha((unsigned char)l->word[0]) || strlen(l->word) >= 24 ||
                s->word_count >= SPELL_WORDS)
                return fail(l, "Define up to eight named words at the top of a seal");
            for (int j = 0; j < s->word_count; ++j)
                if (is(l, s->word_names[j]))
                    return fail(l, "Word already declared");
            char name[24];
            strcpy(name, l->word);
            next(l);
            int parameters = s->local_count, arity = 0;
            if (eat(l, "(") && !eat(l, ")")) {
                do {
                    if (arity >= 2 || s->local_count >= SPELL_LOCALS ||
                        !isalpha((unsigned char)l->word[0]) || strlen(l->word) >= 24 ||
                        local_word(l, s) >= 0)
                        return fail(l, "A word accepts at most two uniquely named parameters");
                    strcpy(s->local_names[s->local_count++], l->word);
                    ++arity;
                    next(l);
                } while (eat(l, ","));
                if (!need(l, ")"))
                    return false;
            }
            int entry = s->count;
            /* Declare only after parsing the body: no forward references,
               direct recursion or cycles can enter the executable graph. */
            if (!mandala_block(l, s, depth + 1) || !emit(l, s, OP_RETURN))
                return false;
            def->skip = s->count;
            s->word_entry[s->word_count] = entry;
            s->word_parameter[s->word_count] = parameters;
            s->word_arity[s->word_count] = arity;
            strcpy(s->word_names[s->word_count++], name);
        } else if(eat(l,"perform")){
            Instruction *i=emit(l,s,OP_PERFORM);
            if(!i||!parse_expr(l,s,&i->expressions[0],0,0)||!need(l,";"))return false;
        } else if (eat(l, "use")) {
            Instruction *i = emit(l, s, OP_CALL);
            if (!i)
                return false;
            int j;
            for (j = 0; j < s->word_count; ++j)
                if (is(l, s->word_names[j]))
                    break;
            if (j == s->word_count)
                return fail(l, "Use needs a previously defined word");
            i->skip = s->word_entry[j];
            i->args[0] = s->word_parameter[j];
            i->args[1] = s->word_arity[j];
            next(l);
            if (s->word_arity[j] || is(l, "(")) {
                if (!need(l, "("))
                    return false;
                for (int k = 0; k < s->word_arity[j]; ++k)
                    if ((k > 0 && !need(l, ",")) ||
                        !parse_expr(l, s, &i->expressions[k], 0, 0))
                        return false;
                if (!need(l, ")"))
                    return false;
            }
            if (!need(l, ";"))
                return false;
        } else if (eat(l, "draft")) {
            Instruction *i = emit(l, s, OP_DRAFT);
            if (!i)
                return false;
            if (!isalpha((unsigned char)l->word[0]) || strlen(l->word) >= 24 ||
                s->revision_count >= SPELL_REVISIONS)
                return fail(l, "Invalid or excessive revision names");
            for (int j = 0; j < s->revision_count; ++j)
                if (is(l, s->revision_names[j]))
                    return fail(l, "Revision already declared");
            i->args[1] = s->revision_count;
            strcpy(s->revision_names[s->revision_count++], l->word);
            next(l);
            if (!need(l, "for") || !target_prop(l, i))
                return false;
            if (i->target == SUB_ALL_FOES || i->target == SUB_ALL_OBJECTS ||
                i->target == SUB_ALL_LANTERNS || i->target == SUB_ALL_SPROUTS ||
                i->target == SUB_ALL_WISPS || i->target==SUB_ALL_TREES||i->target==SUB_ALL_MOTHS)
                return fail(l, "Drafts capture one subject; use rewrite for groups");
            if (!need(l, "=") || !parse_expr(l, s, &i->expressions[0], 0, 0) || !need(l, ";"))
                return false;
        } else if (eat(l, "commit")) {
            Instruction *i = emit(l, s, OP_COMMIT);
            if (!i)
                return false;
            int j;
            for (j = 0; j < s->revision_count; ++j)
                if (is(l, s->revision_names[j]))
                    break;
            if (j == s->revision_count)
                return fail(l, "Commit needs a previously declared draft");
            i->args[1] = j;
            next(l);
            if (!need(l, ";"))
                return false;
        } else if (eat(l, "rewrite")) {
            Instruction *i = emit(l, s, OP_REWRITE);
            if (!i || !target_prop(l, i))
                return false;
            static const char *const ops[] = {"=", "+=", "-="};
            int r = enumword(l, ops, 3);
            if (r < 0)
                return false;
            i->rewrite = (Rewrite)r;
            if (!parse_expr(l, s, &i->expressions[0], 0, 0))
                return false;
            if (!need(l, ";"))
                return false;
        } else if (eat(l, "inspect")) {
            Instruction *i = emit(l, s, OP_INSPECT);
            if (!i || !target_prop(l, i) || !need(l, ";"))
                return false;
        } else if (eat(l, "when")) {
            Instruction *i = emit(l, s, OP_IF);
            if (!i)
                return false;
            if (eat(l, "(")) {
                if (!parse_expr(l, s, &i->expressions[0], 0, 0) || !need(l, ")"))
                    return false;
                i->args[2] = 1; /* Expression, not the original implicit property comparison. */
            } else {
                static const char *const cmp[] = {"<", ">", "==", "<=", ">=", "!="};
                if (!target_prop(l, i))
                    return false;
                int c = enumword(l, cmp, 6);
                if (c < 0 || !parse_expr(l, s, &i->expressions[0], 3, 0))
                    return false;
                i->compare = c;
            }
            if (!mandala_block(l, s, depth + 1))
                return false;
            if (eat(l, "else")) {
                Instruction *jump = emit(l, s, OP_JUMP);
                if (!jump)
                    return false;
                i->skip = s->count;
                if (!mandala_block(l, s, depth + 1))
                    return false;
                jump->skip = s->count;
            } else
                i->skip = s->count;
        } else if (eat(l, "conjure")) {
            static const char *const forms[] = {"vortex", "boulder"};
            int form = enumword(l, forms, 2);
            if (form < 0 || !emit(l, s, form ? OP_CONJURE_BOULDER : OP_CONJURE_STORM) ||
                !need(l, ";"))
                return false;
        } else if (eat(l, "echo")) {
            if (!emit(l, s, OP_ECHO) || !mandala_block(l, s, depth + 1) ||
                !emit(l, s, OP_END_ECHO))
                return false;
        } else if (eat(l, "close")) {
            if (!emit(l, s, OP_CLOSE_GAPE) || !need(l, "nearest-gaping") || !need(l, ";"))
                return false;
        } else if(eat(l,"hum")){
            Instruction *i=emit(l,s,OP_HUM);if(!i)return false;
            if(eat(l,"all-lanterns"))i->target=SUB_ALL_LANTERNS;
            else if(need(l,"nearest-lantern"))i->target=SUB_LANTERN;else return false;
            if(!need(l,";"))return false;
        } else if(eat(l,"lure")){
            Instruction *i=emit(l,s,OP_REWRITE);if(!i)return false;
            if(eat(l,"all-moths"))i->target=SUB_ALL_MOTHS;
            else if(need(l,"nearest-moth"))i->target=SUB_MOTH;else return false;
            i->property=PROP_HARMONY;i->args[0]=1;
            if(!need(l,";"))return false;
        } else if (eat(l, "calm")) {
            Instruction *i = emit(l, s, OP_REWRITE);
            if (!i)
                return false;
            if (eat(l, "all-wisps"))
                i->target = SUB_ALL_WISPS;
            else if (need(l, "nearest-wisp"))
                i->target = SUB_WISP;
            else
                return false;
            if (!need(l, ";"))
                return false;
            i->property = PROP_HARMONY;
            i->args[0] = 1;
        } else if (eat(l, "shove")) {
            Instruction *i = emit(l, s, OP_SHOVE);
            static const char *const directions[] = {"east", "west", "north", "south"};
            if (!i)
                return false;
            i->args[1] = eat(l, "all") ? 1 : 0;
            int direction = enumword(l, directions, 4);
            if (direction < 0 || !need(l, ";"))
                return false;
            i->args[0] = direction;
        } else if (eat(l, "lay")) {
            Instruction *i = emit(l, s, OP_LAY);
            if (!i)
                return false;
            int element = enumword(l, elements, 4);
            if (element < 0)
                return false;
            i->args[0] = 1 + element;
            if (!need(l, ";"))
                return false;
        } else if (eat(l,"draw")) {
            Instruction *i=emit(l,s,OP_DRAW_WATER);
            if(!i||!need(l,"water")||!parse_expr(l,s,&i->expressions[0],0,0)||
               !parse_expr(l,s,&i->expressions[1],0,0)||!need(l,";"))return false;
            i->args[0]=WATER;
        } else if (eat(l, "emit")) {
            Instruction *i = emit(l, s, OP_EMIT);
            if (!i)
                return false;
            i->args[0] = eat(l, "ink") ? NONE : 1 + enumword(l, elements, 4);
            if (!parse_expr(l, s, &i->expressions[0], 0, 0) ||
                !parse_expr(l, s, &i->expressions[1], 0, 0))
                return false;
            if (!need(l, ";"))
                return false;
        } else if (eat(l, "travel")) {
            Instruction *i = emit(l, s, OP_TRAVEL);
            static const char *const travel[] = {"tidewalk", "windstep", "seekpath"};
            int kind = enumword(l, travel, 3);
            if (!i || kind < 0 || !need(l, ";"))
                return false;
            i->args[0] = kind;
        } else if (eat(l, "mend")) {
            Instruction *i = emit(l, s, OP_MEND);
            if (!i)
                return false;
            if (!parse_expr(l, s, &i->expressions[0], 0, 0))
                return false;
            if (!need(l, ";"))
                return false;
        } else if (eat(l, "ward")) {
            Instruction *i = emit(l, s, OP_WARD);
            if (!i)
                return false;
            if (!parse_expr(l, s, &i->expressions[0], 0, 0))
                return false;
            if (!need(l, ";"))
                return false;
        } else
            return fail(l, "Unknown seal clause; use rewrite, draft, commit, inspect, when, emit, lay or travel");
    }
    return need(l, "}");
}
static bool compile_seal_or_loom(School school, const char *src, Spell *out, SpellError *err,bool programmable) {
    *err = (SpellError){0};
    *out = (Spell){.school = school};
    if (!src || (school != MANDALA && school != LOOM)) {
        snprintf(err->message, sizeof err->message, "Invalid spell language or source");
        return false;
    }
    Lexer l = {.p = src, .line = 1, .col = 1, .err = err,.program=out};
    next(&l);
    if (school == LOOM&&!programmable) {
        snprintf(out->name, sizeof out->name, "Loom");
        return compile_loom(&l, out, NULL);
    }
    out->programmable_loom=school==LOOM&&programmable;
    if (!need(&l, "seal"))
        return false;
    if (!is(&l, "{")) {
        if (!isalpha((unsigned char)l.word[0]))
            return fail(&l, "Name a seal");
        snprintf(out->name, sizeof out->name, "%.47s", l.word);
        next(&l);
    } else
        snprintf(out->name, sizeof out->name, "Mandala");
    if(!mandala_block(&l,out,0))return false;
    if(l.word[0])return fail(&l,"Unexpected text after seal");
    if(out->programmable_loom)for(int k=0;k<out->count;k++)switch(out->ops[k].op){
        case OP_REWRITE:case OP_DRAFT:case OP_COMMIT:case OP_EMIT:case OP_DRAW_WATER:case OP_LAY:
        case OP_SHOVE:case OP_MEND:case OP_WARD:case OP_TRAVEL:case OP_CONJURE_STORM:case OP_CONJURE_BOULDER:
        case OP_HUM:return fail(&l,"Mandala world edits cannot be performed by a Loom page");
        default:break;
    }
    return out->count>0||out->function_count>0||fail(&l,"The seal is empty");
}
bool spell_compile(School school,const char *src,Spell *out,SpellError *err) {
    if(!src||strlen(src)>=SPELL_MAX_SOURCE) {
        *out=(Spell){.school=school};*err=(SpellError){0};
        snprintf(err->message,sizeof err->message,"Source exceeds 2047 bytes or is absent");return false;
    }
    if((school==LOOM&&!loom_program_source(src))||(school==MANDALA&&mandala_legacy(src)))return compile_seal_or_loom(school,src,out,err,false);
    MandalaLowered lowered;
    if(!(school==LOOM?loom_program_lower(src,&lowered,err):mandala_lower(src,&lowered,err))){*out=(Spell){.school=school};return false;}
    bool ok=compile_seal_or_loom(school,lowered.text,out,err,school==LOOM);
    if(!ok)mandala_remap_error(src,&lowered,err);
    return ok;
}
/* Archived native definition pages are reusable modules. Only declarations
   may be imported: never execute a library page's top-level gameplay effects. */
static bool library_error(SpellError *e,const char *msg){*e=(SpellError){0};snprintf(e->message,sizeof e->message,"%s",msg);return false;}
bool spell_is_library(const Spell *s){
    for(int k=0;k<s->count;){
        if(s->ops[k].op!=OP_WORD||s->ops[k].skip<=k||s->ops[k].skip>s->count)return false;
        k=s->ops[k].skip;
    }
    return s->function_count||s->word_count;
}
static bool library_name_matches(const char *name,const char *p,size_t n){
    if(strlen(name)!=n)return false;
    for(size_t k=0;k<n;k++)if(tolower((unsigned char)name[k])!=tolower((unsigned char)p[k]))return false;
    return true;
}
static bool library_append(char out[SPELL_MAX_SOURCE],size_t *used,const char *p,size_t n,SpellError *e){
    if(*used+n>=SPELL_MAX_SOURCE)return library_error(e,"Imported spell exceeds native source budget");
    memcpy(out+*used,p,n);*used+=n;out[*used]=0;return true;
}
static bool library_expand(const Hero *hero,School school,const char *source,char out[SPELL_MAX_SOURCE],size_t *used,
    unsigned active,unsigned *included,int depth,bool strip_header,SpellError *e,const ModSpellExtRegistry *mods,uint32_t mod_active,uint64_t *mod_included){
    if(depth>4)return library_error(e,"Library import nesting exceeds four");
    for(const char *p=source;*p;){
        const char *end=strchr(p,'\n');if(!end)end=p+strlen(p);
        const char *a=p;while(a<end&&isspace((unsigned char)*a))a++;
        const char *word_end=a;while(word_end<end&&!isspace((unsigned char)*word_end))word_end++;
        if(library_name_matches("import",a,word_end-a)){
            const char *name=word_end;while(name<end&&isspace((unsigned char)*name))name++;
            const char *tail=end;while(tail>name&&isspace((unsigned char)tail[-1]))tail--;
            if(memchr(name,'.',(size_t)(tail-name))){
                int library=mod_spell_ext_find(mods,mod_active,school,name,(size_t)(tail-name));
                if(library<0)return library_error(e,"Imported mod library is inactive, missing or uses the wrong school");
                uint64_t bit=UINT64_C(1)<<library;
                if(!(*mod_included&bit)){
                    *mod_included|=bit;
                    if(!library_expand(hero,school,mods->libraries[library].source,out,used,active,included,depth+1,true,e,mods,mod_active,mod_included))return false;
                }
                p=*end?end+1:end;continue;
            }
            int slot=-1;for(int k=0;hero&&k<SPELL_PAGE_COUNT;k++)
                if(hero->spell_page_school[k]==school&&hero->spell_page_names[k][0]&&library_name_matches(hero->spell_page_names[k],name,tail-name)){slot=k;break;}
            if(slot<0)return library_error(e,"Imported archive page was not found");
            unsigned bit=1u<<slot;
            if(active&bit)return library_error(e,"Circular spell library import");
            if(!(*included&bit)){
                char module[SPELL_MAX_SOURCE]={0};size_t m=0;unsigned nested=0;uint64_t nested_mod=0;
                if(!library_expand(hero,school,hero->spell_pages[slot],module,&m,active|bit,&nested,depth+1,false,e,mods,mod_active,&nested_mod))return false;
                Spell check;
                if(!spell_compile(school,module,&check,e))return false;
                if(!spell_is_library(&check))return library_error(e,"Imported archive pages may only define functions or effect words");
                if(!library_expand(hero,school,hero->spell_pages[slot],out,used,active|bit,included,depth+1,true,e,mods,mod_active,mod_included))return false;
                *included|=bit;
            }
        }else if(!(strip_header&&library_name_matches(school==LOOM?"weave":"inscribe",a,word_end-a))){
            if(!library_append(out,used,p,end-p,e)||!library_append(out,used,"\n",1,e))return false;
        }
        p=*end?end+1:end;
    }
    return true;
}
static _Thread_local const ModSpellExtRegistry *spell_mod_registry;
static _Thread_local uint32_t spell_mod_active;
void spell_mod_library_context(const ModSpellExtRegistry *mods,uint32_t active){spell_mod_registry=mods;spell_mod_active=active;}
bool spell_compile_with_mod_library(const Hero *hero,School school,const char *source,const ModSpellExtRegistry *mods,uint32_t mod_active,Spell *out,SpellError *e){
    if(!source||mandala_legacy(source)||(school==LOOM&&!loom_program_source(source)))return spell_compile(school,source,out,e);
    bool imports=false;
    for(const char *p=source;*p;){while(*p&&isspace((unsigned char)*p))p++;const char *word=p;while(*word&&!isspace((unsigned char)*word))word++;if(library_name_matches("import",p,word-p)){imports=true;break;}const char *end=strchr(p,'\n');if(!end)break;p=end+1;}
    if(!imports)return spell_compile(school,source,out,e);
    char expanded[SPELL_MAX_SOURCE]={0};size_t used=0;unsigned included=0;uint64_t mod_included=0;
    if(!library_expand(hero,school,source,expanded,&used,0,&included,0,false,e,mods,mod_active,&mod_included))return false;
    return spell_compile(school,expanded,out,e);
}
bool spell_compile_with_library(const Hero *hero,School school,const char *source,Spell *out,SpellError *e){
    return spell_compile_with_mod_library(hero,school,source,spell_mod_registry,spell_mod_active,out,e);
}
/* Native source repair corresponds to the original close-rings/drop-stray
   restarts. It only repairs structure, not an invalid or unaffordable effect. */
bool spell_repair_source(School school,const char *source,char repaired[SPELL_MAX_SOURCE]){
    if(!source||strlen(source)>=SPELL_MAX_SOURCE)return false;
    bool advanced=school==MANDALA?!mandala_legacy(source):loom_program_source(source);
    size_t used=0;int depth=0,paren=0;bool changed=false;
    if(advanced){
        for(const char *p=source;*p;){
            const char *end=strchr(p,'\n');if(!end)end=p+strlen(p);
            const char *a=p;while(a<end&&isspace((unsigned char)*a))a++;
            const char *w=a;while(w<end&&isalpha((unsigned char)*w))w++;
            bool close=library_name_matches("end",a,w-a);
            if(close&&depth==0){changed=true;p=*end?end+1:end;continue;}
            if(close)depth--;
            else if(library_name_matches("when",a,w-a)||library_name_matches("while",a,w-a)||library_name_matches("repeat",a,w-a)||
                    library_name_matches("for",a,w-a)||library_name_matches("word",a,w-a)||library_name_matches("echo",a,w-a))depth++;
            for(const char *q=p;q<end;q++){
                if(*q=='/'&&q+1<end&&q[1]=='/'){while(q<end){if(used+1>=SPELL_MAX_SOURCE)return false;repaired[used++]=*q++;}break;}
                if(*q=='(')paren++;else if(*q==')'){if(!paren){changed=true;continue;}paren--;}
                if(used+1>=SPELL_MAX_SOURCE)return false;repaired[used++]=*q;
            }
            /* Unclosed arithmetic parentheses at end of a native statement. */
            while(paren>0){if(used+1>=SPELL_MAX_SOURCE)return false;repaired[used++]=')';paren--;changed=true;}
            if(used+1>=SPELL_MAX_SOURCE)return false;repaired[used++]='\n';p=*end?end+1:end;
        }
        while(depth-->0){if(used+4>=SPELL_MAX_SOURCE)return false;memcpy(repaired+used,"end\n",4);used+=4;changed=true;}
    }else if(school==MANDALA){
        for(const char *p=source;*p;p++){
            if(*p=='{')depth++;else if(*p=='}'){if(!depth){changed=true;continue;}depth--;}
            if(used+1>=SPELL_MAX_SOURCE)return false;repaired[used++]=*p;
        }
        while(depth-->0){if(used+1>=SPELL_MAX_SOURCE)return false;repaired[used++]='}';changed=true;}
    }else return false; /* legacy Loom compact pages use typed operands, not rings */
    repaired[used]=0;if(!changed)return false;
    Spell check;SpellError e;return spell_compile(school,repaired,&check,&e);
}
static bool runtime_error(SpellError *e, const char *s) {
    snprintf(e->message, sizeof e->message, "%s", s);
    return false;
}
static bool school_valid(School school) {
    return school == MANDALA || school == LOOM;
}
static bool source_magic(const Game *g){return g->terrain&&g->terrain->reference_grid&&g->mode==STORY;}
/* The isolated source Lantern Accord uses legacy, unranked Glyphcraft. */
static bool source_accord_magic(const Game *g){return source_magic(g)&&g->pilgrimage.enabled&&g->pilgrimage.accord;}
static bool skill_sandbox(const Game *game) {
    return game->mode != STORY;
}
static int spell_rank(const Game *game) {
    return skill_sandbox(game)||source_accord_magic(game) ? 5 : (int)clampf(game->hero.rank, 1, 5);
}
/* Direct copy of the source magic-progression.lisp rank data. HP
 * remains in the C game's native scaled units; brush quantities are not
 * scaled. The same table feeds the compiler, HUD and simulation. */
static const GlyphRank glyph_ranks[5] = {
    {"Novice",     4,1,1,1,0,9,   .48f,.82f,.12f},
    {"Apprentice", 5,2,2,2,2,10,  .42f,.70f,.14f},
    {"Scribe",     6,2,2,3,2,11.5f,.36f,.60f,.16f},
    {"Moonwright", 7,3,3,4,2,13,  .30f,.50f,.18f},
    {"Covenant",   8,4,4,5,3,14,  .26f,.42f,.20f}
};
const GlyphRank *magic_rank_data(int rank){return &glyph_ranks[(int)clampf(rank,1,5)-1];}
static const GlyphRank *glyph_rank(const Game *game){return magic_rank_data(spell_rank(game));}
static unsigned count_bits(uint32_t bits){unsigned n=0;while(bits){bits&=bits-1;n++;}return n;}
unsigned magic_progression_score(const Game *g){
    unsigned score=3*count_bits(g->shrine_solved)+landmarks_lore_count(g)+g->deeds.foes/3;
    for(int i=0;i<TOWN_COUNT;i++)score+=g->towns[i].trust>=25;
    return score;
}
void magic_promote(Game *g,int rank){
    if(g->mode!=STORY||source_accord_magic(g)||rank<=g->hero.rank||rank>5)return;
    Hero *h=&g->hero;
    /* Keep optional C-port relic/mod brush upgrades, not XP inflation. */
    float extra=fmaxf(0,h->max_ink-magic_rank_data(h->rank)->capacity);
    h->rank=rank;
    h->max_ink=magic_rank_data(rank)->capacity+(source_magic(g)?
        ((rank>=4&&g->elemental_reward)?1:0)+(rank==5?2*g->source_shop_bought[1]:0):extra);
    h->ink=h->max_ink;h->hp=100;
    magic_teach_slots(g);char note[96];snprintf(note,sizeof note,"Glyphcraft rank %d: %s! Brush capacity %.0f.",rank,magic_rank_data(rank)->name,h->max_ink);
    game_history(g,note);game_notice(g,note);
}
void magic_progression_step(Game *g){
    if(g->mode!=STORY||source_accord_magic(g))return;
    unsigned score=magic_progression_score(g);
    int rank=score>=30?5:score>=17?4:score>=8?3:score>=3?2:1;
    if(g->pilgrimage.enabled&&!g->pilgrimage.accord&&!g->pilgrimage.witness){
        unsigned n=g->pilgrimage.stage;rank=n>=22?5:n>=13?4:n>=7?3:n>=3?2:1;
    }
    magic_promote(g,rank);
}
bool magic_combat_threat(const Game *g){
    if(trial_active(g))return !trial_finished(g);
    if(source_magic(g)&&((g->ring_started&~g->ring_cleared)||(g->pilgrimage.started&&!g->pilgrimage.accomplished)))return true;
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];
        if(c->alive&&c->hostile&&c->gape<=0&&xzdist(c->body.pos,g->hero.body.pos)<16)return true;
    }
    return false;
}
float magic_ink_regen_rate(const Game *g,bool combat){
    float gear=gear_stats(&g->hero).regen;
    if(g->mode!=STORY||source_accord_magic(g))return .35f+gear;
    if(combat){
        if(g->glyph_clock.paid&&g->time-g->glyph_clock.spent_at<1.5f)return 0;
        return glyph_rank(g)->combat_regen+fminf(.08f,gear);
    }
    return .40f+fminf(.18f,gear);
}
float magic_cooldown_remaining(const Game *g){return g->mode==STORY&&!source_accord_magic(g)?fmaxf(0,g->glyph_clock.ready_at-g->time):0;}
bool magic_supply_ready(const Game *g){return g->mode!=STORY||source_accord_magic(g)||g->time>=g->glyph_clock.supply_at;}
void magic_supply_used(Game *g){if(g->mode==STORY&&!source_accord_magic(g))g->glyph_clock.supply_at=g->time+1.25f;}
const char *magic_rank_name(const Game *game) {
    return glyph_rank(game)->name;
}
float magic_cast_windup_for(const Game *game,School school) {
    const Hero *h = &game->hero;
    int storm = school == MANDALA && h->specialization[MANDALA] == 1 ?
                    (int)clampf(h->skill_tier[MANDALA][0], 0, fmaxf(0,spell_rank(game)-2)) : 0;
    return game->mode == STORY&&!source_accord_magic(game) ? glyph_rank(game)->windup * (1 - .04f * storm) : 0;
}
float magic_cast_windup(const Game *game){return magic_cast_windup_for(game,game->hero.school);}
float magic_cast_recovery(const Game *game) {
    return game->mode == STORY&&!source_accord_magic(game) ? glyph_rank(game)->recovery : 0;
}
static const char *const skill_names[2][3][3] = {
    {{"Spark Clause", "Thunder Script", "Storm Seal"},
     {"Sheltering Ink", "Guardian Clause", "Unbroken Seal"},
     {"Fine Nib", "Silver Stroke", "Moon Reservoir"}},
    {{"Warp Anchor", "Steady Heddle", "Enduring Canvas"},
     {"First Shuttle", "Flying Weft", "Swift Lattice"},
     {"Spare Thread", "Ink Recycler", "Alchemist's Skein"}}};
static const int practice_thresholds[3] = {0, 4, 10};

const char *magic_skill_name(School school, int branch, int tier) {
    if (!school_valid(school) || branch < 1 || branch > 3 || tier < 1 || tier > 3)
        return NULL;
    return skill_names[school][branch - 1][tier - 1];
}
int magic_skill_points(const Game *game, School school) {
    if (!school_valid(school))
        return 0;
    int points = skill_sandbox(game) ? 9 : (int)fmaxf(0, spell_rank(game) - 2);
    for (int branch = 0; branch < 3; ++branch) {
        int practice = game->hero.skill_practice[school][branch];
        if (!skill_sandbox(game))
            points += (practice >= 4) + (practice >= 10);
        points -= game->hero.skill_tier[school][branch];
    }
    return points > 0 ? points : 0;
}
SkillState magic_skill_state(const Game *game, School school, int branch, int tier) {
    if (!magic_skill_name(school, branch, tier))
        return SKILL_INVALID;
    int current = game->hero.skill_tier[school][branch - 1];
    if (current >= tier)
        return SKILL_LEARNED;
    if (current + 1 != tier)
        return SKILL_PREREQUISITE;
    if (!skill_sandbox(game) && spell_rank(game) < tier + 2)
        return SKILL_RANK_LOCKED;
    if (!skill_sandbox(game) &&
        game->hero.skill_practice[school][branch - 1] < practice_thresholds[tier - 1])
        return SKILL_PRACTICE_LOCKED;
    return magic_skill_points(game, school) ? SKILL_AVAILABLE : SKILL_POINTS_LOCKED;
}
bool magic_specialize(Game *game, School school, int branch) {
    if (!school_valid(school) || branch < 0 || branch > 3 ||
        (branch != 0 && spell_rank(game) < 3))
        return false;
    game->hero.school = school;
    game->hero.specialization[school] = branch;
    return true;
}
bool magic_skill_unlock(Game *game, School school, int branch, int tier) {
    if (magic_skill_state(game, school, branch, tier) != SKILL_AVAILABLE ||
        !magic_specialize(game, school, branch))
        return false;
    game->hero.skill_tier[school][branch - 1] = (uint8_t)tier;
    return true;
}

bool magic_protect_at(Game *g,Creature *attacker,Vec3 source,float radius){
    Hero *h=&g->hero;
    if(h->ward_until>g->time){
        if(g->mode==STORY){h->ward_until=0;h->dodge=fmaxf(h->dodge,.25f);}
        combat_defence_event(g,false);game_notice(g,"Ward absorbed the blow.");return true;
    }
    if(h->mirror_until>g->time){
        if(g->mode==STORY)h->mirror_until=0;
        h->dodge=fmaxf(h->dodge,.8f);
        /* Reflect the same impact region, never an arbitrary remote foe.
           The source damage is two hearts and knockback six. */
        (void)attacker;
        for(int i=0;i<g->creature_count;i++){
            Creature *c=&g->creatures[i];
            if(!c->alive||!c->hostile||c->gape>0||xzdist(c->body.pos,source)>radius+1)continue;
            Vec3 d=vsub(c->body.pos,h->body.pos);d.y=0;
            if(!c->boss_anchored&&c->species!=SHELL&&vlen(d)>.01f)c->body.velocity=vadd(c->body.velocity,vmul(vunit(d),6));
            game_damage_status(g,c,8,DAMAGE_PIERCE);
        }
        combat_defence_event(g,true);game_notice(g,"Mirror reflected the blow.");return true;
    }
    return false;
}
bool magic_protect(Game *g,Creature *attacker){
    return magic_protect_at(g,attacker,attacker?attacker->body.pos:g->hero.body.pos,1.7f);
}

typedef struct {
    School school;
    int branch, mastery, paid_words;
    bool attacked, supported, woven, moving;
} CastPractice;
static bool pay(Game *g, CastPractice *practice, float cost, SpellError *e) {
    if (cost <= 0)
        return true;
    if (g->mode == STORY && !source_accord_magic(g)&&practice->paid_words >= glyph_rank(g)->paid_budget)
        return runtime_error(e, "Too many paid glyphs for this rank; split the program");
    practice->paid_words++;
    if (g->mode == TRAINING || (g->mode == SANDBOX &&
                               (!g->creative.initialized || g->creative.infinite_ink)))
        return true;
    if (practice->branch == 3 && practice->mastery > 0) {
        const float discounts[2][3] = {{.85f, .78f, .70f}, {.90f, .85f, .80f}};
        cost *= discounts[practice->school][practice->mastery - 1];
    }
    if (g->hero.ink + .00001f < cost)
        return runtime_error(e, "Not enough Ink");
    g->hero.ink = fmaxf(0, g->hero.ink - cost);
    if(g->mode==STORY){g->glyph_clock.paid=true;g->glyph_clock.spent_at=g->time;}
    return true;
}
static AirCell *air_cell(Game *g, bool create) {
    int x = (int)floorf(g->hero.body.pos.x / 24);
    int z = (int)floorf(g->hero.body.pos.z / 24);
    AirCell *available = NULL, *oldest = NULL;
    for (int i = 0; i < MAX_AIR_CELLS; ++i) {
        AirCell *cell = &g->air_cells[i];
        if (!cell->active || g->time - cell->edited_at >= 30) {
            cell->active = false;
            if (!available)
                available = cell;
        } else {
            if (cell->x == x && cell->z == z)
                return cell;
            if (!oldest || cell->edited_at < oldest->edited_at)
                oldest = cell;
        }
    }
    if (!create)
        return NULL;
    AirCell *cell = available ? available : oldest;
    *cell = (AirCell){.x = (int16_t)x, .z = (int16_t)z, .edited_at = g->time, .active = true};
    return cell;
}
void magic_atmosphere_refresh(Game *g) {
    AirCell *cell = air_cell(g, false);
    float decay = cell ? expf(-.045f * fmaxf(0, g->time - cell->edited_at)) : 0;
    g->pressure = g->ambient_pressure + (cell ? roundf(cell->pressure * decay) : 0);
    g->humidity = g->ambient_humidity + (cell ? roundf(cell->humidity * 100 * decay) * .01f : 0);
    g->temperature = g->ambient_temperature + (cell ? roundf(cell->temperature * decay) : 0);
    g->wind = g->ambient_wind + (cell ? roundf(cell->wind * decay) : 0);
}
static float air_energy(const Game *g) {
    float drop = g->ambient_pressure - g->pressure, heat = g->temperature - g->ambient_temperature;
    if (drop < 12 || g->humidity < .55f || g->wind < 12)
        return 0;
    return clampf((drop / 20) * fminf(1.3f, g->humidity / .70f) *
                  clampf((heat + 6) / 10, .05f, 1.3f) * (g->wind / 15), 0, 1);
}
static bool air_vortex_active(const Game *g) {
    for (int k = 0; k < MAX_FIELDS; ++k)
        if (g->fields[k].active && g->fields[k].atmospheric)
            return true;
    return false;
}
static Field *air_vortex_slot(Game *g) {
    if (air_vortex_active(g) || (g->mode != SANDBOX && g->time < g->air_vortex_ready))
        return NULL;
    for (int k = 0; k < MAX_FIELDS; ++k)
        if (!g->fields[k].active)
            return &g->fields[k];
    return NULL;
}
static void air_vortex_create(Game *g, Field *f, bool arcane, float strength) {
    float yaw = g->hero.yaw;
    Vec3 pos = vadd(g->hero.body.pos, V3(4 * sinf(yaw), 0, 4 * cosf(yaw)));
    pos.y = water_magic_height(g->terrain,pos.x,pos.z);
    *f = (Field){.pos = pos, .radius = arcane ? 5.7f : 4.7f, .height = 5,
                 .power = 4 * fminf(strength, arcane ? 1.f : .65f),
                 .life = arcane ? 5.5f : 4.5f, .yaw = yaw + .7f,
                 .source = arcane ? ARCANE : NATURAL, .flow = ORBIT, .shape = DISC,
                 .active = true, .atmospheric = true};
    weave_begin(g,f,spell_rank(g));g->field_dose_time[f-g->fields]=0;g->source_field_reported[f-g->fields]=0;
    g->air_vortex_ready = g->time + 12;
    game_burst(g, pos, arcane ? RGB(.75f, .50f, .94f) : RGB(.50f, .76f, .88f), 22);
    game_notice(g, arcane ? "Conjured an arcane vortex." : "A natural vortex formed from the atmosphere.");
}
static void air_record_edit(Game *g) {
    AirCell *cell = air_cell(g, true);
    float energy = air_energy(g);
    Field *vortex = energy >= .4f ? air_vortex_slot(g) : NULL;
    cell->pressure = g->pressure - g->ambient_pressure;
    cell->humidity = g->humidity - g->ambient_humidity;
    cell->temperature = g->temperature - g->ambient_temperature;
    cell->wind = g->wind - g->ambient_wind;
    cell->edited_at = g->time;
    if (vortex) {
        air_vortex_create(g, vortex, false, energy);
        /* The pressure and heat are consumed; editing the same cell can't
           repeatedly harvest the same stored instability. */
        cell->active = false;
        magic_atmosphere_refresh(g);
    }
}

static Field *nearest_field(Game *g) {
    Field *best = NULL;
    float reach = 14;
    for (int k = 0; k < MAX_FIELDS; k++) {
        Field *f = &g->fields[k];
        float d = xzdist(f->pos, g->hero.body.pos);
        if (f->active && !f->atmospheric && d <= reach) {
            best = f;
            reach = d;
        }
    }
    return best;
}
static bool loom_run_on(Game *g, const Instruction *i, CastPractice *practice, SpellError *e,Field *selected) {
    Hero *h = &g->hero;
    int rank = spell_rank(g);
    if (i->op == OP_CLOSE_GAPE) {
        if (!beast_close_gaping(g, glyph_rank(g)->reach))
            return runtime_error(e, "No gaping head within brush reach");
        return pay(g, practice, 1, e);
    }
    if (i->op == OP_BIND) {
        Field f = i->field;
        bool ink = f.source == ARCANE;
        float dist = f.pos.z;
        int maxpower = ink        ? (rank >= 5   ? 8
                                     : rank == 4 ? 5
                                     : rank == 3 ? 3
                                                 : rank)
                       : rank < 4 ? rank
                                  : 4;
        if (ink && rank < 3)
            return runtime_error(e, "Pure Ink fields require rank 3");
        if ((f.shape != DISC && rank < 3) ||
            dist > (ink ? fminf(8, rank + 3) : fminf(6, rank + 1)) ||
            f.radius > fminf(ink ? 6 : 5, rank + 1) || f.power > maxpower ||
            f.life > fminf(ink ? 5 : 4, rank) || f.height > fminf(6, rank + 1) ||
            f.speed > (ink ? 16 : fminf(12, 7 + rank)) || dist + f.radius > glyph_rank(g)->reach)
            return runtime_error(e, "Field exceeds your rank, dimensions or brush reach");
        Field *slot = NULL;
        for (int k = 0; k < MAX_FIELDS; k++)
            if (!g->fields[k].active) {
                slot = &g->fields[k];
                break;
            }
        if (!slot)
            return runtime_error(e, "Only three active fields may coexist");
        float cost=weave_price_native(&f);
        if (!pay(g, practice, cost, e))
            return false;
        if (practice->branch == 1)
            f.life *= 1 + .1f * practice->mastery;
        if (practice->branch == 2)
            f.speed = fminf(ink ? 16 : fminf(12, 7 + rank), f.speed * (1 + (source_magic(g)?(float[]){0,.07f,.13f,.20f}[practice->mastery]:.067f*practice->mastery)));
        if (!ink)
            f.power = fminf(f.power, clampf(1 + floorf(g->wind / 4), 1, 4));
        f.pos = vadd(h->body.pos, V3(sinf(h->yaw) * dist, 0, cosf(h->yaw) * dist));
        f.pos.y = water_magic_height(g->terrain,f.pos.x,f.pos.z);
        f.yaw = h->yaw;
        *slot=f;weave_begin(g,slot,rank);
        g->field_dose_time[slot-g->fields]=0;g->source_field_reported[slot-g->fields]=0;
        practice->woven = true;
        practice->moving |= f.speed > 0;
        game_notice(g, ink ? "Wove an arcane field." : "Borrowed the natural wind.");
        if(source_magic(g))community_source_field_witness(g,slot,&h->body.pos);
        return true;
    }
    Field *f = selected?selected:nearest_field(g);
    if (!f)
        return runtime_error(e, "No active field within brush reach");
    if (rank < 2 && i->op != OP_CUT)
        return runtime_error(e, "Dyeing, shifting, turning and launching require rank 2");
    if (i->op == OP_DYE) {
        Element element = (Element)i->args[1];
        bool ink = i->args[0] == ARCANE;
        int element_rank = element == COLD || element == CHARGE ? 4 : 2;
        if (rank < element_rank || (ink && rank < 3))
            return runtime_error(e, "This thread or element is locked at your rank");
        int patch = -1;
        float borrowed = 0;
        if (!ink) {
            for (int k = 0; k < MAX_DOSES; k++)
                if (g->doses[k].life > 0 && g->doses[k].element == element &&
                    field_contains_world(g,f,g->doses[k].pos)) {
                    patch = k;
                    break;
                }
            if (patch < 0)
                borrowed = object_forage_matter(g, f, element);
            if(patch<0&&!borrowed&&element==WATER)borrowed=water_field_borrow(g,f);
            if (patch < 0 && !borrowed)
                return runtime_error(e, "No matching natural matter inside the field");
        }
        if (!pay(g, practice, ink ? (element == CHARGE ? 4 : 3) : 1, e))
            return false;
        float duration=ink?(source_magic(g)?3.5f:3):patch>=0?g->doses[patch].life:borrowed;
        if (patch >= 0)
            g->doses[patch].life = 0;
        field_deposit_matter(g,f,element,duration);
        return true;
    }
    if (i->op == OP_CUT) {
        f->active=false;g->weave_runtime[f-g->fields].initialized=false;g->field_dose_time[f-g->fields]=0;g->source_field_reported[f-g->fields]=0;
        return true;
    }
    if (i->op == OP_TURN) {
        if (!pay(g, practice, 1, e))
            return false;
        f->yaw = h->yaw + i->args[0] * LEAF_PI / 180;
        return true;
    }
    if (i->op == OP_SHIFT) {
        float d = i->args[0], a = h->yaw + i->args[1] * LEAF_PI / 180;
        if (d > (f->source == ARCANE ? 8 : 6) || d + f->radius > glyph_rank(g)->reach)
            return runtime_error(e, "Moved field exceeds reach");
        if (!pay(g, practice, f->source == ARCANE ? 2 : 1, e))
            return false;
        f->pos = vadd(h->body.pos, V3(sinf(a) * d, 0, cosf(a) * d));
        f->pos.y = water_magic_height(g->terrain,f->pos.x,f->pos.z);
        return true;
    }
    if (i->op == OP_CAST_OFF) {
        int born_rank=g->weave_runtime[f-g->fields].initialized?g->weave_runtime[f-g->fields].rank:rank;
        float speed_limit=f->source==ARCANE?16:fminf(12,born_rank+7);
        if (i->args[0] > speed_limit)
            return runtime_error(e, "Launch speed exceeds this field's source limit");
        if (!pay(g, practice, f->source == ARCANE ? 2 : 1, e))
            return false;
        f->speed = i->args[0];weave_launched(g,f);
        practice->moving |= f->speed > 0;
        f->yaw = h->yaw + i->args[1] * LEAF_PI / 180;
        return true;
    }
    return runtime_error(e, "Invalid Loom bytecode");
}
typedef struct {
    float value, *slot;
    Body *body;
    Creature *creature;
    WorldObject *object;
    bool valid, write;
} PropertyRef;
static bool loom_run(Game *g,const Instruction *i,CastPractice *practice,SpellError *e){return loom_run_on(g,i,practice,e,NULL);}

static PropertyRef prop_value(float value) {
    return (PropertyRef){.value = value, .valid = true};
}
static PropertyRef prop_slot(float *slot, Body *b, Creature *c, WorldObject *o) {
    return (PropertyRef){.value = *slot,
                         .slot = slot,
                         .body = b,
                         .creature = c,
                         .object = o,
                         .valid = true,
                         .write = true};
}
typedef struct {
    Creature *creature;
    WorldObject *object;
} Candidate;
enum { ASL_GROUP_LIMIT = 12, ASL_LOOP_LIMIT = 12, ASL_BINDING_DEPTH = 6 };
/* Every group uses the same reach, predicates and deterministic slot order. */
static int candidates(Game *g, Subject subject, Candidate out[ASL_GROUP_LIMIT + 1]) {
    int n = 0;
    float reach = glyph_rank(g)->reach;
    if (subject == SUB_ALL_FOES || subject == SUB_ALL_WISPS||subject==SUB_ALL_MOTHS||subject==SUB_ALL_WET||subject==SUB_ALL_FROZEN) {
        for (int i = 0; i < g->creature_count; ++i) {
            Creature *c = &g->creatures[i];
            bool match = subject == SUB_ALL_FOES ? c->hostile : subject==SUB_ALL_WET?c->hostile&&elemental_wet(g,c):subject==SUB_ALL_FROZEN?c->hostile&&elemental_frozen(g,c):
                         subject==SUB_ALL_MOTHS?c->species==MOTH_SPIRIT:(c->species == WISP || c->species == GLASS_WISP);
            if (c->alive && match && xzdist(c->body.pos, g->hero.body.pos) <= reach) {
                out[n++] = (Candidate){.creature = c};
                if (n > ASL_GROUP_LIMIT)
                    break;
            }
        }
    } else {
        for (int i = 0; i < g->object_count; ++i) {
            WorldObject *o = &g->objects[i];
            bool match = subject==SUB_ALL_NATURAL?kinetic_natural(o):subject == SUB_ALL_OBJECTS ? o->movable :
                         o->kind == (subject == SUB_ALL_LANTERNS ? OBJECT_LANTERN : subject==SUB_ALL_TREES?OBJECT_WITHERED:OBJECT_SPROUT);
            if (o->active && match && xzdist(o->body.pos, g->hero.body.pos) <= reach) {
                out[n++] = (Candidate){.object = o};
                if (n > ASL_GROUP_LIMIT)
                    break;
            }
        }
    }
    return n;
}
static PropertyRef property(Game *g, Subject t, Property p, Creature *forced, WorldObject *chosen) {
    Hero *h = &g->hero;
    Body *b = NULL;
    Creature *c = forced;
    WorldObject *o = chosen;
    float reach = glyph_rank(g)->reach;
    if (t == SUB_CURRENT) {
        if (c)
            t = SUB_FOE;
        else if (o)
            t = SUB_OBJECT;
        else
            return (PropertyRef){0};
    }
    if(t==SUB_NEAREST_WET||t==SUB_NEAREST_FROZEN||t==SUB_NEAREST_STUNNED){
        float d=reach;
        if(!c)for(int i=0;i<g->creature_count;i++){
            Creature *q=&g->creatures[i];float r=xzdist(q->body.pos,h->body.pos);
            if(q->alive&&q->hostile&&r<d&&(t==SUB_NEAREST_WET?elemental_wet(g,q):t==SUB_NEAREST_FROZEN?elemental_frozen(g,q):q->rooting>0||elemental_frozen(g,q))){c=q;d=r;}
        }
        if(!c)return (PropertyRef){0};
        t=SUB_FOE;
    }
    if(t==SUB_ALL_WET||t==SUB_ALL_FROZEN)t=SUB_ALL_FOES;
    if (t == SUB_WEAKEST || t == SUB_STRONGEST) {
        if (!c)
            for (int k = 0; k < g->creature_count; ++k) {
                Creature *q = &g->creatures[k];
                if (q->alive && q->hostile && xzdist(q->body.pos, h->body.pos) <= reach &&
                    (!c || (t == SUB_WEAKEST ? q->hp < c->hp : q->hp > c->hp)))
                    c = q;
            }
        if (!c)
            return (PropertyRef){0};
        t = SUB_FOE;
    }
    if (t == SUB_AIR || t == SUB_SELF) {
        switch (p) {
        case PROP_AIR_SHEAR: return (PropertyRef){.value=roundf(g->wind),.slot=&g->wind,.valid=true,.write=true};
        case PROP_WIND:
            return prop_slot(&g->wind, NULL, NULL, NULL);
        case PROP_AIR_TEMPERATURE: return (PropertyRef){.value=roundf(g->temperature),.slot=&g->temperature,.valid=true,.write=true};
        case PROP_TEMPERATURE:
            return prop_slot(&g->temperature, NULL, NULL, NULL);
        case PROP_HUMIDITY_PERCENT: {PropertyRef r=prop_slot(&g->humidity,NULL,NULL,NULL);r.value=roundf(100*g->humidity);return r;}
        case PROP_AMBIENT_HUMIDITY_PERCENT: return prop_value(roundf(100*g->ambient_humidity));
        case PROP_HUMIDITY:
            return prop_slot(&g->humidity, NULL, NULL, NULL);
        case PROP_AIR_PRESSURE: return (PropertyRef){.value=roundf(g->pressure),.slot=&g->pressure,.valid=true,.write=true};
        case PROP_PRESSURE:
            return prop_slot(&g->pressure, NULL, NULL, NULL);
        case PROP_AMBIENT_PRESSURE:
            return prop_value(g->ambient_pressure);
        case PROP_AMBIENT_TEMPERATURE:
            return prop_value(g->ambient_temperature);
        case PROP_AMBIENT_HUMIDITY:
            return prop_value(g->ambient_humidity);
        case PROP_AMBIENT_SHEAR:
            return prop_value(g->ambient_wind);
        case PROP_VORTICITY:
            return prop_value(roundf(100 * air_energy(g)));
        case PROP_VORTEX_ACTIVE:
            return prop_value(air_vortex_active(g) ? 1 : 0);
        case PROP_FIELD_COUNT:{int count=0;for(int k=0;k<MAX_FIELDS;k++)count+=g->fields[k].active&&!g->fields[k].atmospheric;return prop_value(count);}
        case PROP_MATERIAL_STATE:
            if(t==SUB_AIR){
                for(int i=0;i<MAX_FIELDS;i++)
                    if(g->fields[i].active&&g->fields[i].atmospheric)return prop_value(g->fields[i].element);
                return prop_value(NONE);
            }
            break;
        default:
            break;
        }
        if (t == SUB_AIR)
            return p == PROP_GRAVITY ? prop_slot(&g->gravity, NULL, NULL, NULL) : (PropertyRef){0};
    }
    if (t == SUB_SELF) {
        b = &h->body;
        switch (p) {
        case PROP_HEALTH:
            if(source_magic(g)){PropertyRef r=prop_slot(&h->hp,b,NULL,NULL);r.value=roundf(h->hp*source_hero_hearts(g)/100.f);return r;}
            return prop_slot(&h->hp, b, NULL, NULL);
        case PROP_INK:
            return prop_value(h->ink);
        case PROP_HEART_LIMIT:
            return prop_value(source_magic(g)?source_hero_hearts(g):100);
        case PROP_WATER_DEPTH:return prop_value(water_sample(g->terrain,h->body.pos.x,h->body.pos.z).depth);
        case PROP_CURRENT_SPEED:return prop_value(vlen(water_sample(g->terrain,h->body.pos.x,h->body.pos.z).current));
        case PROP_WATER_NEAR:return prop_value(water_source_near(g,h->body.pos,fminf(6,reach),NULL)?1:0);
        case PROP_PIGMENTS:
            return prop_value(g->colours);
        case PROP_PROTECTION:
        case PROP_REFLECTION:
            return (PropertyRef){.value = (p == PROP_PROTECTION ? h->ward_until : h->mirror_until) >
                                          g->time, .body = b, .valid = true, .write = true};
        case PROP_IMPULSE:
        case PROP_PULSE:
        case PROP_MENDING:
            return (PropertyRef){.valid = true, .write = true, .body = b};
        default:
            break;
        }
    } else if (t == SUB_FOE || t == SUB_ALL_FOES || t == SUB_WISP || t == SUB_ALL_WISPS || t==SUB_MOTH || t==SUB_ALL_MOTHS) {
        if (!c) {
            if (t == SUB_WISP || t == SUB_ALL_WISPS || t==SUB_MOTH || t==SUB_ALL_MOTHS) {
                float d = reach;
                for (int k = 0; k < g->creature_count; k++) {
                    Creature *q = &g->creatures[k];
                    float r = xzdist(q->body.pos, h->body.pos);
                    if (q->alive && ((t==SUB_MOTH||t==SUB_ALL_MOTHS)?q->species==MOTH_SPIRIT:(q->species == WISP || q->species == GLASS_WISP)) &&
                        q->harmony < 1 && r < d) {
                        c = q;
                        d = r;
                    }
                }
            } else
                c = game_nearest_foe(g, reach);
        }
        if (!c)
            return (PropertyRef){0};
        b = &c->body;
        switch (p) {
        case PROP_HEALTH:
            if(source_magic(g)&&source_foe_hit_hearts(g,c->species)>0){PropertyRef r=prop_slot(&c->hp,b,c,NULL);r.value=roundf(c->hp/source_foe_scale(g,c));return r;}
            return prop_slot(&c->hp, b, c, NULL);
        case PROP_HARMONY:
            return c->species == WISP || c->species == GLASS_WISP || c->species==MOTH_SPIRIT
                       ? prop_slot(&c->harmony, b, c, NULL) : (PropertyRef){0};
        case PROP_HEAT:
            return prop_slot(&c->heat, b, c, NULL);
        case PROP_WETNESS:
            return prop_slot(&c->wetness, b, c, NULL);
        case PROP_ROOTING:
            return prop_slot(&c->rooting, b, c, NULL);
        case PROP_SIGNATURE:
            return prop_slot(&c->signature, b, c, NULL);
        case PROP_FROST:
            return prop_slot(&c->frost_state, b, c, NULL);
        case PROP_CHAIN:
        case PROP_FLARE:
        case PROP_PIERCING:
        case PROP_FRACTURE:
        case PROP_CONDUCTION:
        case PROP_TEMPEST:
        case PROP_MONSOON:
            return (PropertyRef){.valid = true, .write = true, .body = b, .creature = c};
        case PROP_GUARD_STATE:
            return prop_value(c->shield?1:0);
        case PROP_WINDUP:
            return prop_value(c->attack > 0 ? 1 : 0);
        case PROP_MATERIAL_STATE:
            return prop_value(c->element);
        default:
            break;
        }
    } else {
        int type = t == SUB_LANTERN || t == SUB_ALL_LANTERNS ? OBJECT_LANTERN
                   : t == SUB_TREE || t==SUB_ALL_TREES ? OBJECT_WITHERED : t == SUB_SPROUT || t == SUB_ALL_SPROUTS ? OBJECT_SPROUT
                                                             : -2;
        if(!o&&t==SUB_NATURAL){
            for(int k=0;k<g->object_count;k++){WorldObject *q=&g->objects[k];float d=xzdist(q->body.pos,h->body.pos);
                if(kinetic_natural(q)&&d<reach){o=q;reach=d;}}
        }else if (!o && (t == SUB_LANTERN || t == SUB_SPROUT || t==SUB_TREE)) {
            for (int k = 0; k < g->object_count; ++k) {
                WorldObject *q = &g->objects[k];
                if (!q->active || q->kind != (ObjectKind)type ||
                    (t == SUB_LANTERN ? q->radiance >= 1 : q->growth >= 1))
                    continue;
                float d = xzdist(q->body.pos, h->body.pos);
                if (d < reach) {
                    o = q;
                    reach = d;
                }
            }
        } else if (!o)
            o = objects_nearest(g, type, reach);
        if (!o)
            return (PropertyRef){0};
        b = &o->body;
        if (p == PROP_LIT && o->kind == OBJECT_LANTERN)
            return prop_slot(&o->radiance, b, NULL, o);
        if (p == PROP_GROWTH && (o->kind == OBJECT_SPROUT || o->kind==OBJECT_WITHERED))
            return prop_slot(&o->growth, b, NULL, o);
        if (p == PROP_MATERIAL_STATE)return prop_value(o->element);
        if(p==PROP_INTEGRITY)return prop_value(o->integrity);
        if(p==PROP_BUOYANCY){const MatterShape *shape=matter_shape(o->kind);return shape?prop_value(shape->displacement): (PropertyRef){0};}

        if (!o->movable)
            return (PropertyRef){0};
    }
    if (!b)
        return (PropertyRef){0};
    switch (p) {
    case PROP_GRAVITY_PERCENT: case PROP_MASS_PERCENT: case PROP_FRICTION_PERCENT:
    case PROP_RADIAL_MOMENTUM: case PROP_LIFT_MOMENTUM: {
        if(c && (source_foe_poise(g,c)||c->boss_anchored||c->gape>0||c->species==REDACTOR||
                 c->species==OPEN_PARENTHESIS||c->species==KAKKO_BODY)) return (PropertyRef){0};
        if((p==PROP_GRAVITY_PERCENT && c)||(p==PROP_LIFT_MOMENTUM && !o)) return (PropertyRef){0};
        if(o && !o->movable) return (PropertyRef){0};
        float value=100;
        if(p==PROP_GRAVITY_PERCENT && b->gravity_time>0) value=100*b->gravity_scale;
        if(p==PROP_MASS_PERCENT && b->mass_time>0) value=100*b->mass/fmaxf(.05f,b->base_mass);
        if(p==PROP_FRICTION_PERCENT && b->friction_time>0) value=100*b->friction/fmaxf(.001f,b->base_friction);
        if(p==PROP_RADIAL_MOMENTUM||p==PROP_LIFT_MOMENTUM)
            value=source_physics_active(g)?source_kinetic_read(g,b,p==PROP_LIFT_MOMENTUM):kinetic_read(g,b,false,p==PROP_LIFT_MOMENTUM);
        return (PropertyRef){.value=roundf(value),.body=b,.creature=c,.object=o,.valid=true,.write=true};
    }
    case PROP_GRAVITY:
        if (b->gravity_scale <= 0)
            b->gravity_scale = 1;
        return prop_slot(&b->gravity_scale, b, c, o);
    case PROP_MASS:
        return prop_slot(&b->mass, b, c, o);
    case PROP_FRICTION:
        return prop_slot(&b->friction, b, c, o);
    case PROP_MOMENTUM:case PROP_SIDE_MOMENTUM:case PROP_LIFT:
        return (PropertyRef){.value=kinetic_read(g,b,p==PROP_SIDE_MOMENTUM,p==PROP_LIFT),.body=b,.creature=c,.object=o,.valid=true,.write=true};
    case PROP_RANGE:
        return prop_value(xzdist(b->pos, h->body.pos));
    case PROP_HEIGHT:
        return prop_value(b->pos.y - terrain_height(g->terrain, b->pos.x, b->pos.z));
    case PROP_COLOR:
        return prop_value(g->colours ? 1 : 0);
    default:
        return (PropertyRef){0};
    }
}
/* Named subjects are resolved once and retained for this transaction.
   A pointer is never serialized; creature seeds prevent slot reuse from
   changing the reference's identity. */
typedef struct {Candidate candidate;Subject target;uint32_t seed;bool valid;} SubjectRef;
static bool reference_alive(const Game *g,const SubjectRef *r){
    if(!r->valid)return false;
    if(r->candidate.creature){Creature *c=r->candidate.creature;return c->alive&&c->seed==r->seed&&xzdist(c->body.pos,g->hero.body.pos)<=glyph_rank(g)->reach;}
    if(r->candidate.object){WorldObject *o=r->candidate.object;return o->active&&xzdist(o->body.pos,g->hero.body.pos)<=glyph_rank(g)->reach;}
    return r->target==SUB_SELF||r->target==SUB_AIR;
}
static SubjectRef reference_capture(Game *g,Subject subject,Candidate current,const SubjectRef refs[SPELL_REFS]){
    int index=subject_ref_index(subject);
    if(index>=0)return reference_alive(g,&refs[index])?refs[index]:(SubjectRef){0};
    if(subject==SUB_SELF||subject==SUB_AIR)return (SubjectRef){.target=subject,.valid=true};
    if(subject==SUB_CURRENT){return (SubjectRef){.candidate=current,.target=SUB_CURRENT,.seed=current.creature?current.creature->seed:0,.valid=current.creature||current.object};}
    Property selector=subject==SUB_LANTERN?PROP_LIT:subject==SUB_SPROUT||subject==SUB_TREE?PROP_GROWTH:subject==SUB_WISP||subject==SUB_MOTH?PROP_HARMONY:subject==SUB_OBJECT||subject==SUB_NATURAL?PROP_INTEGRITY:PROP_HEALTH;
    PropertyRef p=property(g,subject,selector,NULL,NULL);
    return (SubjectRef){.candidate={p.creature,p.object},.target=subject,.seed=p.creature?p.creature->seed:0,.valid=p.valid&&(p.creature||p.object)};
}
static PropertyRef referenced_property(Game *g,Subject subject,Property field,Candidate current,const SubjectRef refs[SPELL_REFS]){
    int index=subject_ref_index(subject);
    if(index>=0){
        const SubjectRef *r=refs+index;if(!reference_alive(g,r))return (PropertyRef){0};
        return property(g,r->target,field,r->candidate.creature,r->candidate.object);
    }
    Candidate b=subject==SUB_CURRENT?current:(Candidate){0};
    if((b.creature&&!b.creature->alive)||(b.object&&!b.object->active))return (PropertyRef){0};
    return property(g,subject,field,b.creature,b.object);
}
static int field_rank(Property p) {
    switch (p) {
    case PROP_LIT:
    case PROP_HARMONY:
    case PROP_IMPULSE:
    case PROP_HEALTH:
        return 1;
    case PROP_GROWTH:
    case PROP_PULSE:
    case PROP_MENDING:
    case PROP_GRAVITY_PERCENT:
    case PROP_GRAVITY:
        return 2;
    case PROP_MASS_PERCENT: case PROP_FRICTION_PERCENT: case PROP_LIFT_MOMENTUM:
    case PROP_MASS:
    case PROP_FRICTION:
    case PROP_LIFT:
    case PROP_WETNESS:
    case PROP_HEAT:
    case PROP_PIERCING:
    case PROP_ROOTING:
    case PROP_SIGNATURE:
    case PROP_PROTECTION:
        return 3;
    case PROP_RADIAL_MOMENTUM: case PROP_HUMIDITY_PERCENT: case PROP_AIR_PRESSURE: case PROP_AIR_TEMPERATURE: case PROP_AIR_SHEAR:
    case PROP_MOMENTUM:case PROP_SIDE_MOMENTUM:
    case PROP_FROST:
    case PROP_FRACTURE:
    case PROP_CONDUCTION:
    case PROP_TEMPEST:
    case PROP_PRESSURE:
    case PROP_HUMIDITY:
    case PROP_TEMPERATURE:
    case PROP_WIND:
        return 4;
    case PROP_CHAIN:
    case PROP_FLARE:
    case PROP_MONSOON:
    case PROP_REFLECTION:
        return 5;
    default:
        return 1;
    }
}
static bool compares(float a, float b, Comparison c) {
    switch (c) {
    case LESS:
        return a < b;
    case GREATER:
        return a > b;
    case EQUAL:
        return fabsf(a - b) < .001f;
    case LEQ:
        return a <= b;
    case GEQ:
        return a >= b;
    case NEQ:
        return fabsf(a - b) >= .001f;
    }
    return false;
}
static bool rewrite_one(Game *g, const Instruction *i, PropertyRef ref, CastPractice *practice, bool validate_only,
                        SpellError *e) {
    if (!ref.valid || !ref.write)
        return runtime_error(e, "This property is read-only or has no subject");
    Hero *h = &g->hero;
    int rank = spell_rank(g);
    if (rank < field_rank(i->property))
        return runtime_error(e, "This world clause is locked at your rank");
    float old = ref.value,
          new = i->rewrite == SET   ? i->args[0]
                : i->rewrite == ADD ? old + i->args[0]
                                    : old - i->args[0],
          change = fabsf(new - old), cost = 1 + ceilf(change * .25f);
    Creature *c = ref.creature;
    Body *b = ref.body;
    WorldObject *o = ref.object;
    Property p = i->property;
    /* Strict source-law clauses coexist with legacy native units. All
       values are validated before any ink or world state is changed. */
    if(p>=PROP_GRAVITY_PERCENT && p<=PROP_LIFT_MOMENTUM && p!=PROP_AMBIENT_HUMIDITY_PERCENT){
        float lo=0,hi=0,price=1,seconds=0;
        int field=-1;
        switch(p){
        case PROP_GRAVITY_PERCENT: lo=65;hi=140;price=2;seconds=8;field=0;break;
        case PROP_MASS_PERCENT: lo=60;hi=160;price=3;seconds=6;field=1;break;
        case PROP_FRICTION_PERCENT: lo=30;hi=160;price=2;seconds=6;field=2;break;
        case PROP_RADIAL_MOMENTUM:lo=-8;hi=8;price=3;break;
        case PROP_LIFT_MOMENTUM:lo=0;hi=6;price=3;break;
        case PROP_HUMIDITY_PERCENT:lo=fmaxf(10,roundf(g->ambient_humidity*100)-25);hi=fminf(95,roundf(g->ambient_humidity*100)+20);break;
        case PROP_AIR_PRESSURE:lo=fmaxf(980,roundf(g->ambient_pressure)-24);hi=fminf(1035,roundf(g->ambient_pressure)+16);break;
        case PROP_AIR_TEMPERATURE:lo=roundf(g->ambient_temperature)-6;hi=roundf(g->ambient_temperature)+6;break;
        case PROP_AIR_SHEAR:lo=0;hi=fminf(20,roundf(g->ambient_wind)+8);break;
        default: return runtime_error(e,"Read-only atmospheric clause");
        }
        if(!isfinite(new)||new!=floorf(new)||new<lo||new>hi){
            char msg[100];snprintf(msg,sizeof msg,"Physical clause accepts whole values %.0f to %.0f.",(double)lo,(double)hi);
            return runtime_error(e,msg);
        }
        if(validate_only||new==old)return true;
        if(b&&kinetic_natural(o))price=fmaxf(1,price-1);
        if(!pay(g,practice,price,e))return false;
        if(field>=0){
            float base=field==0?1:field==1?(b->mass_time>0?b->base_mass:b->mass):
                     (b->friction_time>0?b->base_friction:b->friction);
            if(source_physics_active(g))source_kinetic_override(g,b,field,base*new*.01f,seconds);
            else body_override(b,field,base*new*.01f,seconds);
        }else if(b){
            if(source_physics_active(g))source_kinetic_set(g,b,new,p==PROP_LIFT_MOMENTUM);
            else if(p==PROP_LIFT_MOMENTUM)kinetic_set(g,b,new,false,true);
            else {
                Vec3 axis=kinetic_axis(g,b,false);
                float v=new/fmaxf(.2f,b->mass);
                b->velocity.x=axis.x*v;b->velocity.z=axis.z*v;
            }
        }else{
            *ref.slot=p==PROP_HUMIDITY_PERCENT?new*.01f:new;
            air_record_edit(g);
        }
        if(b)game_burst(g,vadd(b->pos,V3(0,.35f,0)),RGB(.77f,.66f,.39f),6);
        return true;
    }
    switch (p) {
    case PROP_HEALTH:
        if(source_magic(g)&&c&&source_foe_hit_hearts(g,c->species)>0){
            if(rank<3||new>old||new<0||change>glyph_rank(g)->damage_cap||new!=floorf(new))return runtime_error(e,"VIGOR may only remove rank-bounded whole hearts from foes.");
            cost=5;break;
        }
        if(source_magic(g)&&!c){
            if(rank<2||new<old||new>source_hero_hearts(g)||change>glyph_rank(g)->heal_cap||new!=floorf(new))return runtime_error(e,"VIGOR may only restore rank-bounded whole hearts.");
            cost=rank<4?3:4;break;
        }
        if (rank < (c ? 3 : 2))
            return runtime_error(e, "This vigor edit is locked at your rank");
        if (change > (g->mode==STORY?(c?4*glyph_rank(g)->damage_cap:10*glyph_rank(g)->heal_cap):rank*5) || (!c && new < old) || (c && new > old))
            return runtime_error(e, "Vigor may mend self or damage a foe within rank");
        cost = g->mode==STORY?(c?5:(rank<4?3:4)):cost+2+ceilf(change*.7f);
        new = clampf(new, 0, c ? c->max_hp : 100);
        break;
    case PROP_GRAVITY:
        new = clampf(new, .65f, 1.40f);
        cost = 2;
        break;
    case PROP_MASS:
        if (!b)
            return runtime_error(e, "Mass requires a mobile body");
        new = clampf(new, .2f, 8);
        cost = 3;
        break;
    case PROP_FRICTION:
        new = clampf(new, .1f, 15);
        cost = 2;
        break;
    case PROP_MOMENTUM:case PROP_SIDE_MOMENTUM:
        new = clampf(new, -8, 8);
        cost = 3;
        break;
    case PROP_LIFT:
        new = clampf(new, 0, 6);
        cost = 3;
        break;
    case PROP_WIND:
        new = clampf(new, 0, fminf(20, g->ambient_wind + 8));
        cost = 1;
        break;
    case PROP_TEMPERATURE:
        new = clampf(new, g->ambient_temperature - 6, g->ambient_temperature + 6);
        cost = 1;
        break;
    case PROP_HUMIDITY:
        new = clampf(new, fmaxf(0, g->ambient_humidity - .3f), fminf(1, g->ambient_humidity + .3f));
        cost = 1;
        break;
    case PROP_PRESSURE:
        new = clampf(new, g->ambient_pressure - 24, g->ambient_pressure + 16);
        cost = 1;
        break;
    case PROP_LIT:
    case PROP_GROWTH:
    case PROP_HARMONY:
        if (new != 1)
            return runtime_error(e, "This clause accepts 1 only; existing writing cannot be erased");
        /* Traditional shrine words change only existing prepared objects. */
        cost = 0;
        break;
    case PROP_WETNESS:
    case PROP_HEAT:
    case PROP_ROOTING:
    case PROP_SIGNATURE:
    case PROP_FROST:
    case PROP_FRACTURE:
    case PROP_CONDUCTION:
    case PROP_TEMPEST:
    case PROP_MONSOON:
        if(p==PROP_TEMPEST&&!elemental_tempest_available(g))return runtime_error(e,"Tempest requires three elemental reactions");
        if (new != 0 && new != 1)
            return runtime_error(e, "Element clauses accept 0 or 1");
        if(p==PROP_MONSOON&&(new!=1||group_subject(i->target)||!c||c->gape>0))
            return runtime_error(e,"Monsoon requires one closed, living foe and value 1");
        cost = p == PROP_MONSOON ? 6 : p == PROP_TEMPEST ? 8 : p==PROP_CONDUCTION?5:p==PROP_WETNESS?2:(p==PROP_SIGNATURE||(source_magic(g)&&p==PROP_ROOTING))?3:(p==PROP_HEAT||p==PROP_FROST)?3:4;
        break;
    case PROP_CHAIN:
    case PROP_FLARE:
    case PROP_PIERCING:
    case PROP_IMPULSE:
    case PROP_PULSE:
    case PROP_PROTECTION:
    case PROP_REFLECTION:
        if (new != 1)
            return runtime_error(e, "An event is emitted by rewriting to 1");
        cost = p==PROP_CHAIN||p==PROP_FLARE?6:p == PROP_IMPULSE ? (source_magic(g)?1:2) : p == PROP_PULSE ? (source_magic(g)?2:3) : p == PROP_PROTECTION ? 4 : 5;
        break;
    case PROP_MENDING:
        if(source_magic(g)&&new!=1)return runtime_error(e,"MENDING is an event: rewrite to 1.");
        if (new < 1 || new > (g->mode==STORY?10*glyph_rank(g)->heal_cap:rank*5))
            return runtime_error(e, "Mending exceeds rank");
        cost = g->mode==STORY?(rank<4?3:4):3+ceilf(new*.5f);
        break;
    default:
        return runtime_error(e, "This clause does not support rewriting");
    }
    if(trial_active(g)){
        if(p==PROP_ROOTING||p==PROP_REFLECTION||p==PROP_SIGNATURE)cost=3;
        if(p==PROP_PROTECTION)cost=2;
        if(p==PROP_MENDING&&new<=20)cost=2;
    }
    bool kinetic=p==PROP_GRAVITY||p==PROP_MASS||p==PROP_FRICTION||p==PROP_MOMENTUM||p==PROP_SIDE_MOMENTUM||p==PROP_LIFT;
    if(kinetic&&kinetic_natural(o))cost=fmaxf(1,cost-1);
    if (validate_only || ((ref.slot||kinetic) && fabsf(new - old) < .0001f && !(c&&new==1&&(p==PROP_WETNESS||p==PROP_HEAT||p==PROP_FROST||p==PROP_SIGNATURE||(trial_active(g)&&p==PROP_ROOTING)))))
        return true;
    if (!pay(g, practice, cost, e))
        return false;
    practice->attacked |= (p == PROP_HEALTH && c) || p == PROP_IMPULSE || (p == PROP_PULSE&&!source_magic(g)) ||
                          p == PROP_CHAIN || p == PROP_FLARE || p == PROP_PIERCING || p == PROP_FRACTURE || p == PROP_CONDUCTION || p==PROP_TEMPEST;
    practice->supported |= (p == PROP_HEALTH && !c) || p == PROP_MENDING ||
                           p == PROP_PROTECTION || p == PROP_REFLECTION;
    if(source_magic(g)&&p==PROP_HEALTH&&!c){h->hp=fminf(100,h->hp+100.f*change/source_hero_hearts(g));return true;}
    if(p==PROP_HEALTH&&c&&source_magic(g)&&source_foe_hit_hearts(g,c->species)>0){
        float power=4*(3+gear_stats(h).spell+(practice->branch==1?practice->mastery:0))+source_might_bonus(g);
        game_damage_status_limit(g,c,fminf(power,4*glyph_rank(g)->damage_cap),DAMAGE_PIERCE,4*change);
        return true;
    }
    if (p == PROP_HEALTH && c) {
        /* Direct vigor revision is paid sure-hit magic, not a blocked strike. */
        bool shield=c->shield;c->shield=false;
        game_damage(g, c, old - new+source_might_bonus(g));
        if(c->alive)c->shield=shield;
        return true;
    }
    if(p==PROP_MOMENTUM||p==PROP_SIDE_MOMENTUM||p==PROP_LIFT){
        kinetic_set(g,b,new,p==PROP_SIDE_MOMENTUM,p==PROP_LIFT);
        game_burst(g,vadd(b->pos,V3(0,.35f,0)),RGB(.77f,.66f,.39f),6);
        return true;
    }
    if (p == PROP_GRAVITY && b) {
        body_override(b, 0, new, 8);
        return true;
    }
    if (p == PROP_MASS || p == PROP_FRICTION) {
        body_override(b, p == PROP_MASS ? 1 : 2, new, 6);
        return true;
    }
    if (p == PROP_WIND || p == PROP_TEMPERATURE || p == PROP_HUMIDITY || p == PROP_PRESSURE) {
        *ref.slot = new;
        air_record_edit(g);
        return true;
    }
    if (p == PROP_IMPULSE) {
        if(source_magic(g)){
            int slot=-1;for(int k=0;k<MAX_PROJECTILES;k++)if(!g->shots[k].active){slot=k;break;}
            if(slot<0)return runtime_error(e,"No room for another projectile");
            float power=12.f+(practice->branch==1?8.f*practice->mastery:0);
            game_shoot(g,NONE,power,13.5f);
            g->shots[slot].power=fminf(g->shots[slot].power,4.f*glyph_rank(g)->shot_cap);
        }
        else game_shoot(g, CHARGE, 4, 14);
        return true;
    }
    if (p == PROP_PULSE) {
        if(source_magic(g)){Vec3 point=vadd(h->body.pos,V3(0,.12f,0));source_vfx_emit(g,SV_SHOCK,SV_MOON,point,point,3.2f,.65f,0);}
        for (int k = 0; k < g->creature_count; k++) {
            Creature *q = &g->creatures[k];
            if(source_magic(g)){
                if(q->alive&&q->hostile&&q->gape<=0&&xzdist(q->body.pos,h->body.pos)<=3.2f){
                    practice->attacked=true;
                    (void)game_damage_status(g,q,rank==2?4:8,DAMAGE_GUARD);
                }
            }else if (q->alive && q->hostile && xzdist(q->body.pos, h->body.pos) < 3)
                game_damage(g, q, 4+source_might_bonus(g));
        }
        return true;
    }
    if (p == PROP_MENDING) {
        if(source_magic(g)){Vec3 point=vadd(h->body.pos,V3(0,1,0));source_vfx_emit(g,SV_HEAL,SV_LEAF,point,point,1,.6f,0);}
        sound_emit(g,LEAF_CUE_HEAL,h->body.pos,.68f,false);
        h->hp = fminf(trial_active(g)?g->trial.health_limit:100, h->hp + (source_magic(g)?100.f*glyph_rank(g)->heal_cap/source_hero_hearts(g):new));
        return true;
    }
    if (p == PROP_PROTECTION || p == PROP_REFLECTION) {
        if(source_magic(g)){Vec3 point=vadd(h->body.pos,V3(0,1,0));source_vfx_emit(g,SV_DOME,p==PROP_REFLECTION?SV_MIRROR:SV_GOLD,point,point,1,.6f,0);}
        sound_emit(g,LEAF_CUE_WARD,h->body.pos,.68f,false);
        float bonus = practice->branch == 2 ? practice->mastery * .2f : 0;
        if (p == PROP_REFLECTION)
            h->mirror_until = g->time + (g->mode==STORY?2.5f:8) + bonus;
        else
            h->ward_until = g->time + (g->mode==STORY?(rank==5?2.6f:1.65f):6) + bonus;
        return true;
    }
    if(c&&p==PROP_SIGNATURE&&new==0){g->status_clocks[c-g->creatures].mark_until=0;c->signature=0;return true;}
    if (c && new == 1) {
        switch (p) {
        case PROP_HARMONY:
            c->hostile = false;
            c->harmony = 1;
            game_notice(g,c->species==MOTH_SPIRIT?"The moth has settled.":"The restless wisp has been calmed.");
            return true;
        case PROP_WETNESS:
            world_apply_element(g,c,WATER,2);
            return true;
        case PROP_HEAT:
            world_apply_element(g,c,FIRE,3);
            return true;
        case PROP_FROST:
            world_apply_element(g,c,COLD,3);
            return true;
        case PROP_MONSOON:
            elemental_monsoon(g,c);
            return true;
        case PROP_CONDUCTION:case PROP_TEMPEST:
            elemental_surge(g,c,p==PROP_TEMPEST,true,4);
            return true;
        case PROP_CHAIN: elemental_chain(g,c);return true;
        case PROP_FLARE: elemental_flare(g,c);return true;
        case PROP_PIERCING: {
            if(source_magic(g)){
                float power=4*(3+gear_stats(h).spell+(practice->branch==1?practice->mastery:0))+source_might_bonus(g);
                game_damage_status(g,c,fminf(power,4*glyph_rank(g)->damage_cap),DAMAGE_PIERCE);
                if(c->alive&&!source_foe_poise(g,c)){
                    Vec3 dir=vsub(c->body.pos,h->body.pos);dir.y=0;
                    if(vlen(dir)>.01f)c->body.velocity=vadd(c->body.velocity,vmul(vunit(dir),2.f));
                }
                Vec3 point=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_PILLAR,SV_MOON,point,point,1.2f,.7f,0);
                game_burst(g,c->body.pos,RGB(.95f,.73f,.55f),14);return true;
            }
            bool shield=c->shield;c->shield=false;
            game_damage(g,c,g->mode==STORY?4.f*glyph_rank(g)->damage_cap+source_might_bonus(g):3.f*rank);
            if(c->alive)c->shield=shield;
            game_burst(g,c->body.pos,RGB(.95f,.85f,.55f),14);
            return true;
        }
        case PROP_FRACTURE:
            if(trial_active(g)&&c->rooting>0){
                bool shield=c->shield;c->shield=false;game_damage(g,c,20);if(c->alive)c->shield=shield;
            }
            elemental_shatter(g,c);
            return true;
        case PROP_ROOTING:
            if(source_magic(g)){
                Vec3 point=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_SIGIL,SV_MOON,point,point,1.2f,.7f,0);
                float stun=(float[]){.45f,.70f,1,1.35f,1.7f}[rank-1];
                if(source_foe_poise(g,c))stun=.45f;
                if(!(c->species==REDACTOR&&c->attack!=0)){
                    c->attack=0;c->shield=false;c->recover=fmaxf(c->recover,stun);c->status_time=stun;c->rooting=1;
                }
                return true;
            }
            if(trial_active(g)){c->attack=0;c->recover=fmaxf(c->recover,3);}
            /* fall through */
        case PROP_SIGNATURE:
            if(p==PROP_SIGNATURE){
                elemental_mark(g,c);if(source_magic(g)){Vec3 point=vadd(c->body.pos,V3(0,.72f,0));source_vfx_emit(g,SV_SIGIL,SV_GOLD,point,point,1.2f,.7f,0);}game_burst(g,c->body.pos,RGB(.95f,.73f,.30f),12);return true;
            }
            c->status_time = 3;
            break;
        default:
            break;
        }
    }
    if(c&&new==0&&(p==PROP_WETNESS||p==PROP_HEAT||p==PROP_FROST)){
        ElementalMemory *m=&g->elemental[c-g->creatures];
        if(m->initialized&&m->seed==c->seed){
            if(p==PROP_WETNESS)m->wet_until=0;
            if(p==PROP_HEAT)m->burn_until=0;
            if(p==PROP_FROST){m->frozen_until=0;c->rooting=0;if(c->element==ICE)c->element=NONE;}
        }
    }
    if (ref.slot)
        *ref.slot = new;
    if (o && (p == PROP_LIT || p == PROP_GROWTH) && new > old) {
        h->xp += 2;
        game_burst(g, o->body.pos, RGB(.85f, .84f, .35f), 7);
        game_notice(g, p == PROP_LIT ? "Lantern restored." : o->kind==OBJECT_WITHERED?"A withered tree blossoms. Praise!":"A dormant sprout blooms.");
    }
    return true;
}
/* Script values are transaction-local. Lists are immutable and arena-owned;
   world references retain identity/reach checks, never persistent pointers. */
typedef enum { VAL_NUMBER, VAL_LIST, VAL_FUNCTION, VAL_REFERENCE, VAL_NOTHING, VAL_CLOSURE, VAL_EFFECT, VAL_PAGE, VAL_FIELD } ValueKind;
typedef struct {float number;uint16_t handle;uint8_t kind;} ScriptValue;
enum { VALUE_LIST_LIMIT=200, VALUE_ALLOC_LIMIT=128, VALUE_REF_LIMIT=256 };
typedef struct {int count;ScriptValue item[];} ScriptList;
typedef struct {uint8_t function,count;ScriptValue capture[SPELL_LOCALS];} ScriptClosure;
typedef struct {uint8_t word,count;ScriptValue args[2];} ScriptPage;
typedef struct {ScriptList *lists[VALUE_ALLOC_LIMIT];int list_count,ref_count,closure_count,page_count;SubjectRef ref[VALUE_REF_LIMIT];ScriptClosure closures[64];ScriptPage pages[64];uint16_t field_epoch[MAX_FIELDS];int last_field;
    SpellRecovery *recovery;uint32_t event,statement;uint8_t statement_op;
} ValueArena;
static const SpellRestartDecision *restart_event(ValueArena *arena,uint32_t *event){
    *event=0;if(!arena->recovery)return NULL;*event=++arena->event;
    for(int k=0;k<arena->recovery->count;k++)if(arena->recovery->decisions[k].event==*event)return &arena->recovery->decisions[k];
    return NULL;
}
static void recovery_fault(SpellRecovery *r,uint32_t event,bool expression,uint8_t op,const SpellError *e){
    if(!r||r->fault_event||!event)return;
    r->fault_event=event;r->expression=expression;r->fault_op=op;
    r->recoverable=!strstr(e->message,"budget exhausted")&&!strstr(e->message,"nesting limit")&&!strstr(e->message,"Unclosed")&&!strstr(e->message,"Bad ")&&!strstr(e->message,"Invalid restart")&&r->attempts<32;
    snprintf(r->message,sizeof r->message,"%s",e->message);
}
bool spell_recovery_choose(SpellRecovery *r,SpellRestart choice,float value){
    if(!r||!r->fault_event||!r->recoverable||r->attempts>=32||choice>SPELL_SUBSTITUTE_SELF)return false;
    if(choice==SPELL_SUBSTITUTE_NUMBER&&(!isfinite(value)||fabsf(value)>10000))return false;
    if((choice==SPELL_SUBSTITUTE_NUMBER||choice==SPELL_SUBSTITUTE_SELF)&&!r->expression)return false;
    if(choice!=SPELL_RETRY){
        /* A statement skip may supersede earlier repairs within that statement. */
        while(r->count&&r->decisions[r->count-1].event>=r->fault_event)r->count--;
        if(r->count>=32)return false;
        r->decisions[r->count++]=(SpellRestartDecision){r->fault_event,(uint8_t)choice,value};
    }
    r->attempts++;r->fault_event=0;r->recoverable=false;return true;
}

static ScriptValue number_value(float n){return (ScriptValue){.number=n};}
static ScriptValue nothing_value(void){return (ScriptValue){.kind=VAL_NOTHING};}
static bool value_truth(const ValueArena *a,ScriptValue v){
    return v.kind==VAL_NUMBER?v.number!=0:v.kind==VAL_NOTHING?false:v.kind==VAL_LIST?a->lists[v.handle]->count!=0:true;
}
static bool value_number(ScriptValue v,float *out,SpellError *err){
    if(v.kind!=VAL_NUMBER)return runtime_error(err,"A number is required here");
    *out=v.number;return true;
}
static bool value_list(ValueArena *a,const ScriptValue *items,int n,ScriptValue *out,SpellError *err){
    if(n<0||n>VALUE_LIST_LIMIT||a->list_count>=VALUE_ALLOC_LIMIT)return runtime_error(err,"Collection size or allocation budget exhausted");
    if(!n){*out=nothing_value();return true;}
    ScriptList *p=malloc(sizeof *p+(size_t)n*sizeof *items);
    if(!p)return runtime_error(err,"Cannot allocate spell collection");
    p->count=n;memcpy(p->item,items,(size_t)n*sizeof *items);
    *out=(ScriptValue){.kind=VAL_LIST,.handle=(uint16_t)a->list_count};a->lists[a->list_count++]=p;return true;
}
static bool list_items(ValueArena *a,ScriptValue *v,const ScriptValue **items,int *count,bool singleton,SpellError *err){
    if(v->kind==VAL_NOTHING){*items=NULL;*count=0;return true;}
    if(v->kind==VAL_LIST&&v->handle<a->list_count){*items=a->lists[v->handle]->item;*count=a->lists[v->handle]->count;return true;}
    if(singleton||v->kind==VAL_REFERENCE){*items=v;*count=1;return true;}
    return runtime_error(err,"A collection is required here");
}
static bool value_reference(ValueArena *a,SubjectRef r,ScriptValue *out,SpellError *err){
    if(!r.valid){*out=nothing_value();return true;}
    for(int k=0;k<a->ref_count;k++)if(a->ref[k].candidate.creature==r.candidate.creature&&a->ref[k].candidate.object==r.candidate.object&&a->ref[k].seed==r.seed&&a->ref[k].target==r.target){
        *out=(ScriptValue){.kind=VAL_REFERENCE,.handle=(uint16_t)k};return true;
    }
    if(a->ref_count>=VALUE_REF_LIMIT)return runtime_error(err,"World reference budget exhausted");
    a->ref[a->ref_count]=r;*out=(ScriptValue){.kind=VAL_REFERENCE,.handle=(uint16_t)a->ref_count++};return true;
}
static bool value_equal(ValueArena *a,ScriptValue x,ScriptValue y,int depth,int *fuel){
    if(--*fuel<0||depth>24||x.kind!=y.kind)return false;
    if(x.kind==VAL_NUMBER)return fabsf(x.number-y.number)<.001f;
    if(x.kind==VAL_NOTHING)return true;
    if(x.kind==VAL_FIELD)return x.handle==y.handle&&x.number==y.number;
    if(x.kind==VAL_REFERENCE){SubjectRef *p=a->ref+x.handle,*q=a->ref+y.handle;return p->candidate.creature==q->candidate.creature&&p->candidate.object==q->candidate.object&&p->seed==q->seed&&(!p->candidate.creature&&!p->candidate.object?p->target==q->target:true);}
    if(x.handle==y.handle)return true;
    if(x.kind!=VAL_LIST)return false;
    ScriptList *p=a->lists[x.handle],*q=a->lists[y.handle];if(p->count!=q->count)return false;
    for(int k=0;k<p->count;k++)if(!value_equal(a,p->item[k],q->item[k],depth+1,fuel))return false;
    return true;
}
static int expression_operands(const Spell *s,ExpressionWord w){
    switch(w.op){
    case EX_ADD:case EX_SUB:case EX_MUL:case EX_DIV:case EX_MOD:case EX_MIN:case EX_MAX:
    case EX_LESS:case EX_GREATER:case EX_EQUAL:case EX_LEQ:case EX_GEQ:case EX_NEQ:return 2;
    case EX_ABS:case EX_SQRT:case EX_FLOOR:case EX_ROUND:case EX_VALUE_OF:case EX_HAS_FIELD:case EX_IS_KIND:return 1;
    case EX_FUNCTION:return w.local<s->function_count?s->functions[w.local].arity:0;
    case EX_FOLD_OF:return 1;
    case EX_MAKE_PAGE:return w.local+1;
    default:if(w.op>=EX_MAKE_LIST&&w.op<=EX_ZERO)return w.local;return 0;
    }
}
static bool evaluate_inner(Game *g,const Spell *s,const Expression *x,const ScriptValue *locals,const bool *defined,
    Candidate current,const SubjectRef refs[SPELL_REFS],ScriptValue *out,SpellError *err,
    const ScriptValue *params,int param_count,int depth,int *fuel,ValueArena *arena,const ScriptClosure *closure);
static bool invoke_value(Game *g,const Spell *s,ScriptValue f,const ScriptValue *args,int n,const ScriptValue *locals,const bool *defined,
    Candidate current,const SubjectRef refs[SPELL_REFS],ScriptValue *out,SpellError *err,int depth,int *fuel,ValueArena *arena){
    if(spell_rank(g)<3||(f.kind!=VAL_FUNCTION&&f.kind!=VAL_CLOSURE))return runtime_error(err,"A callable function requires rank 3");
    const ScriptClosure *closure=NULL;int id=f.handle;
    if(f.kind==VAL_CLOSURE){if(id>=arena->closure_count)return runtime_error(err,"Invalid closure");closure=arena->closures+id;id=closure->function;}
    if(id>=s->function_count)return runtime_error(err,"Unknown function");
    const NumericFunction *fn=s->functions+id;
    if(n!=fn->arity)return runtime_error(err,"Incorrect function argument count");
    return evaluate_inner(g,s,&fn->body,locals,defined,current,refs,out,err,args,n,depth+1,fuel,arena,closure);
}
static bool collection_op(Game *g,const Spell *s,ExpressionWord w,ScriptValue *v,
    const ScriptValue *locals,const bool *defined,Candidate current,const SubjectRef refs[SPELL_REFS],
    ScriptValue *out,SpellError *err,int depth,int *fuel,ValueArena *arena){
    int rank=w.op==EX_NOT?1:w.op==EX_FIRST||w.op==EX_REST||w.op==EX_NTH||w.op==EX_MAP?2:
        w.op>=EX_FILTER&&w.op<=EX_SORT?4:3;
    if(spell_rank(g)<rank)return runtime_error(err,"Collection clause has not been unlocked");
    if(--*fuel<0)return runtime_error(err,"Collection execution budget exhausted");
    float n=0,m=0;const ScriptValue *items=NULL,*other=NULL;int count=0,more=0;
    ScriptValue result[VALUE_LIST_LIMIT];int used=0;
    switch(w.op){
    case EX_MAKE_LIST:return value_list(arena,v,w.local,out,err);
    case EX_NOT:*out=number_value(!value_truth(arena,v[0]));return true;
    case EX_EVEN:case EX_ODD:case EX_ZERO:
        if(!value_number(v[0],&n,err))return false;
        *out=number_value(w.op==EX_ZERO?n==0:(n==floorf(n)&&((fmodf(fabsf(n),2)!=0)==(w.op==EX_ODD))));return true;
    case EX_INVOKE:return invoke_value(g,s,v[0],v+1,w.local-1,locals,defined,current,refs,out,err,depth,fuel,arena);
    case EX_RANGE:
        if(!value_number(v[0],&n,err))return false;
        if(w.local==2){if(!value_number(v[1],&m,err))return false;}else{m=n;n=0;}
        if(n!=floorf(n)||m!=floorf(m)||m-n>VALUE_LIST_LIMIT)return runtime_error(err,"Range needs whole bounds and at most 200 items");
        for(int k=(int)n;k<(int)m;k++)result[used++]=number_value(k);
        return value_list(arena,result,used,out,err);
    case EX_NTH:case EX_TAKE:case EX_DROP:
        if(!value_number(v[0],&n,err)||n!=floorf(n)||n<0)return runtime_error(err,"Index must be a non-negative whole number");
        if(!list_items(arena,v+1,&items,&count,w.op==EX_NTH,err))return false;
        if(w.op==EX_NTH){*out=n<count?items[(int)n]:nothing_value();return true;}
        if(n>count)n=count;
        return w.op==EX_TAKE?value_list(arena,items,(int)n,out,err):value_list(arena,count?items+(int)n:NULL,count-(int)n,out,err);
    case EX_CONS:case EX_APPEND:case EX_MEMBER:
        if(!list_items(arena,v+1,&items,&count,false,err))return false;
        if(w.op==EX_MEMBER){
            bool found=false;for(int k=0;k<count;k++)if(value_equal(arena,v[0],items[k],0,fuel)){found=true;break;}
            if(*fuel<0)return runtime_error(err,"Collection comparison budget exhausted");
            *out=number_value(found);return true;
        }
        if(w.op==EX_CONS){if(count>=VALUE_LIST_LIMIT)return runtime_error(err,"Collection exceeds 200 items");result[used++]=v[0];}
        else {if(!list_items(arena,v,&other,&more,false,err)||more+count>VALUE_LIST_LIMIT)return runtime_error(err,"Collection exceeds 200 items");for(int k=0;k<more;k++)result[used++]=other[k];}
        for(int k=0;k<count;k++)result[used++]=items[k];
        return value_list(arena,result,used,out,err);
    case EX_MAP:case EX_FILTER:case EX_FIND:case EX_ANY:case EX_ALL:case EX_FOLD:case EX_SORT:{
        int collection=w.op==EX_FOLD?2:1;
        if(!list_items(arena,v+collection,&items,&count,true,err))return false;
        ScriptValue acc=w.op==EX_FOLD?v[1]:w.op==EX_ALL?number_value(1):w.op==EX_FIND?nothing_value():number_value(0);
        float keys[VALUE_LIST_LIMIT];
        for(int k=0;k<count;k++){
            if(--*fuel<0)return runtime_error(err,"Collection evaluation budget exhausted");
            ScriptValue args[]={w.op==EX_FOLD?acc:items[k],items[k]},got;
            if(!invoke_value(g,s,v[0],args,w.op==EX_FOLD?2:1,locals,defined,current,refs,&got,err,depth,fuel,arena))return false;
            bool yes=value_truth(arena,got);
            if(w.op==EX_MAP)result[used++]=got;
            else if(w.op==EX_FILTER){if(yes)result[used++]=items[k];}
            else if(w.op==EX_FIND&&yes){acc=items[k];break;}
            else if(w.op==EX_ANY&&yes){acc=number_value(1);break;}
            else if(w.op==EX_ALL&&!yes){acc=number_value(0);break;}
            else if(w.op==EX_FOLD)acc=got;
            else if(w.op==EX_SORT){if(!value_number(got,&n,err))return false;int j=used++;while(j>0&&keys[j-1]>n){keys[j]=keys[j-1];result[j]=result[j-1];j--;}keys[j]=n;result[j]=items[k];}
        }
        if(w.op==EX_MAP||w.op==EX_FILTER||w.op==EX_SORT)return value_list(arena,result,used,out,err);
        *out=acc;return true;
    }
    default:break;
    }
    if(!list_items(arena,v,&items,&count,w.op==EX_FIRST||w.op==EX_REST,err))return false;
    switch(w.op){
    case EX_LENGTH:*out=number_value(count);return true;
    case EX_EMPTY:*out=number_value(count==0);return true;
    case EX_FIRST:case EX_LAST:*out=count?items[w.op==EX_FIRST?0:count-1]:nothing_value();return true;
    case EX_REST:return value_list(arena,count?items+1:NULL,count?count-1:0,out,err);
    case EX_REVERSE:for(int k=count-1;k>=0;k--)result[used++]=items[k];return value_list(arena,result,used,out,err);
    case EX_SUM:
        for(int k=0;k<count;k++){if(!value_number(items[k],&m,err))return false;n+=m;}
        *out=number_value(n);return true;
    default:return runtime_error(err,"Unknown collection operation");
    }
}
static bool evaluate_inner(Game *g, const Spell *s, const Expression *x, const ScriptValue *locals, const bool *defined,
                     Candidate current,const SubjectRef refs[SPELL_REFS],ScriptValue *out, SpellError *err,
                     const ScriptValue *params,int param_count,int depth,int *fuel,ValueArena *arena,const ScriptClosure *closure) {
    if(depth>24)return runtime_error(err,"Numeric function nesting limit");
    ScriptValue stack[EXPR_MAX];
    int count = 0;
    for (int i = 0; i < x->count; i++) {
        ExpressionWord w = x->words[i];
        uint32_t here;const SpellRestartDecision *decision=restart_event(arena,&here);
        if(depth&&--*fuel<0){runtime_error(err,"Numeric function execution budget exhausted");goto expression_fault;}
        if(decision){
            int pop=expression_operands(s,w);
            if(pop>count||count-pop>=EXPR_MAX){runtime_error(err,"Invalid restart stack");goto expression_fault;}
            count-=pop;ScriptValue replacement=nothing_value();
            if(decision->choice==SPELL_SUBSTITUTE_NUMBER)replacement=number_value(decision->value);
            else if(decision->choice==SPELL_SUBSTITUTE_SELF){
                if(!value_reference(arena,reference_capture(g,SUB_SELF,current,refs),&replacement,err))goto expression_fault;
            }
            stack[count++]=replacement;continue;
        }
        float v = 0;ScriptValue typed=number_value(0);bool typed_result=false;
        switch (w.op) {
        case EX_SKIP_FALSE: case EX_SKIP_TRUE:
            if (count < 1 || w.local <= i || w.local > x->count)
                {runtime_error(err,"Bad expression branch");goto expression_fault;}
            if (value_truth(arena,stack[count-1]) == (w.op == EX_SKIP_TRUE))
                i = w.local - 1;
            else
                --count;
            continue;
        case EX_BRANCH_FALSE:
            if(count<1||w.local<=i||w.local>x->count){runtime_error(err,"Bad conditional branch");goto expression_fault;}
            if(!value_truth(arena,stack[--count]))i=w.local-1;continue;
        case EX_EXPR_JUMP:
            if(w.local<=i||w.local>x->count){runtime_error(err,"Bad expression jump");goto expression_fault;}
            i=w.local-1;continue;
        case EX_EFFECT_VALUE:
            if(spell_rank(g)<3||w.local>=s->word_count){runtime_error(err,"Effect values require rank 3");goto expression_fault;}
            typed=(ScriptValue){.kind=VAL_EFFECT,.handle=w.local};typed_result=true;break;
        case EX_MAKE_PAGE:{
            if(spell_rank(g)<3||count<w.local+1||arena->page_count>=64){runtime_error(err,"Page construction rank or allocation limit");goto expression_fault;}
            count-=w.local+1;ScriptValue effect=stack[count];
            if(effect.kind!=VAL_EFFECT||effect.handle>=s->word_count||s->word_arity[effect.handle]!=w.local){runtime_error(err,"Page needs a matching effect word and arguments");goto expression_fault;}
            ScriptPage *page=arena->pages+arena->page_count;page->word=effect.handle;page->count=w.local;
            for(int j=0;j<w.local;j++)page->args[j]=stack[count+1+j];
            typed=(ScriptValue){.kind=VAL_PAGE,.handle=(uint16_t)arena->page_count++};typed_result=true;break;
        }
        case EX_NEAREST_FIELD:case EX_LAST_FIELD:{
            Field *f=w.op==EX_NEAREST_FIELD?nearest_field(g):arena->last_field>=0?&g->fields[arena->last_field]:NULL;
            typed=f&&f->active?(ScriptValue){.kind=VAL_FIELD,.handle=(uint16_t)(f-g->fields),.number=arena->field_epoch[f-g->fields]}:nothing_value();
            typed_result=true;break;
        }
        case EX_HAS_FIELD:case EX_IS_KIND:{
            if(spell_rank(g)<4||count<1){runtime_error(err,"Subject predicates require rank 4");goto expression_fault;}
            ScriptValue ref=stack[--count];v=0;
            if(ref.kind!=VAL_REFERENCE||ref.handle>=arena->ref_count||!reference_alive(g,arena->ref+ref.handle))break;
            SubjectRef *r=arena->ref+ref.handle;Creature *c=r->candidate.creature;WorldObject *o=r->candidate.object;
            if(w.op==EX_HAS_FIELD){PropertyRef p=property(g,r->target,(Property)w.property,c,o);v=p.valid&&p.value!=0;break;}
            static const Species kinds[]={IMP,SHELL,SPITTER,DASH,REDACTOR,OPEN_PARENTHESIS,KAKKO_BODY,COMMA,TILDE,DAGGER,AMPERSAND,WISP,MOTH_SPIRIT,FOX,DEER,WOLF,HUMAN,TANUKI,SERPENT};
            if(w.local<12)v=o&&o->kind==(ObjectKind)w.local;
            else if(w.local==12)v=c&&c->hostile;
            else if(w.local==13)v=kinetic_natural(o);
            else if(w.local==14)v=o!=NULL;
            else if(w.local==15)v=r->target==SUB_SELF;
            else if(w.local==16)v=r->target==SUB_AIR;
            else if(w.local-17<sizeof kinds/sizeof *kinds)v=c&&c->species==kinds[w.local-17];
            break;
        }
        case EX_FREE:
            if(!closure||w.local>=closure->count){runtime_error(err,"Missing captured variable");goto expression_fault;}
            typed=closure->capture[w.local];typed_result=true;break;
        case EX_CLOSURE:{
            if(spell_rank(g)<3||w.local>=s->function_count||arena->closure_count>=64){runtime_error(err,"Closure rank or allocation limit");goto expression_fault;}
            const NumericFunction *fn=s->functions+w.local;ScriptClosure *made=arena->closures+arena->closure_count;
            made->function=w.local;made->count=fn->capture_count;
            for(int k=0;k<fn->capture_count;k++){
                int idx=fn->captures[k].index;
                switch(fn->captures[k].kind){
                case CAP_LOCAL:if(idx>=SPELL_LOCALS||!defined[idx]){runtime_error(err,"Local capture is not assigned");goto expression_fault;}made->capture[k]=locals[idx];break;
                case CAP_PARAMETER:if(!params||idx>=param_count){runtime_error(err,"Parameter capture is missing");goto expression_fault;}made->capture[k]=params[idx];break;
                case CAP_FREE:if(!closure||idx>=closure->count){runtime_error(err,"Outer capture is missing");goto expression_fault;}made->capture[k]=closure->capture[idx];break;
                default:{runtime_error(err,"Unknown capture");goto expression_fault;}
                }
            }
            typed=(ScriptValue){.kind=VAL_CLOSURE,.handle=(uint16_t)arena->closure_count++};typed_result=true;break;
        }
        case EX_NOTHING:typed=nothing_value();typed_result=true;break;
        case EX_FN_VALUE:
            if(spell_rank(g)<3||w.local>=s->function_count){runtime_error(err,"Functions require rank 3");goto expression_fault;}
            typed=(ScriptValue){.kind=VAL_FUNCTION,.handle=w.local};typed_result=true;break;
        case EX_REF_VALUE:
            if(!value_reference(arena,reference_capture(g,(Subject)w.subject,current,refs),&typed,err))goto expression_fault;
            typed_result=true;break;
        case EX_SUBJECTS:{
            Candidate group[ASL_GROUP_LIMIT+1];int n=candidates(g,(Subject)w.subject,group);
            if(n>ASL_GROUP_LIMIT){runtime_error(err,"A subject group may contain at most twelve subjects");goto expression_fault;}
            ScriptValue items[ASL_GROUP_LIMIT];
            for(int k=0;k<n;k++)if(!value_reference(arena,reference_capture(g,SUB_CURRENT,group[k],refs),items+k,err))goto expression_fault;
            if(!value_list(arena,items,n,&typed,err))goto expression_fault;typed_result=true;break;
        }
        case EX_VALUE_OF:{
            if(count<1){runtime_error(err,"Missing world reference");goto expression_fault;}
            ScriptValue ref=stack[--count];
            if(ref.kind==VAL_FIELD){
                if(ref.handle>=MAX_FIELDS||!g->fields[ref.handle].active||ref.number!=arena->field_epoch[ref.handle]){runtime_error(err,"Field reference has expired");goto expression_fault;}
                Field *f=&g->fields[ref.handle];
                switch(w.property){
                    case PROP_FIELD_RADIUS:v=f->radius;break;case PROP_FIELD_HEIGHT:v=f->height;break;
                    case PROP_FIELD_POWER:v=f->power;break;case PROP_FIELD_LIFE:v=f->life;break;
                    case PROP_FIELD_SPEED:v=f->speed;break;case PROP_FIELD_YAW:v=f->yaw*180/LEAF_PI;break;
                    case PROP_FIELD_ELEMENT:v=f->element;break;case PROP_FIELD_ENERGY:v=f->source;break;
                    case PROP_FIELD_SHAPE:v=f->shape;break;case PROP_FIELD_FLOW:v=f->flow;break;
                    default:{runtime_error(err,"Unknown field property");goto expression_fault;}
                }break;
            }
            if(ref.kind!=VAL_REFERENCE||ref.handle>=arena->ref_count||!reference_alive(g,arena->ref+ref.handle)){runtime_error(err,"World reference has expired");goto expression_fault;}
            SubjectRef *r=arena->ref+ref.handle;
            PropertyRef p=property(g,r->target,(Property)w.property,r->candidate.creature,r->candidate.object);
            if(!p.valid){runtime_error(err,"No readable property on this subject");goto expression_fault;}
            v=p.value;break;
        }
        case EX_PARAM:
            if(!params||w.local>=param_count){runtime_error(err,"Invalid numeric parameter");goto expression_fault;}
            typed=params[w.local];typed_result=true;break;
        case EX_FUNCTION: {
            if(spell_rank(g)<3||w.local>=s->function_count){runtime_error(err,"Numeric functions require rank 3");goto expression_fault;}
            const NumericFunction *fn=s->functions+w.local;
            if(count<fn->arity){runtime_error(err,"Missing numeric function arguments");goto expression_fault;}
            count-=fn->arity;
            if(!evaluate_inner(g,s,&fn->body,locals,defined,current,refs,&typed,err,stack+count,fn->arity,depth+1,fuel,arena,NULL))goto expression_fault;
            typed_result=true;break;
        }
        case EX_ANY_OF:case EX_ALL_OF:case EX_COUNT_IF:case EX_SUM_OF:case EX_FOLD_OF:{
            if(spell_rank(g)<4||w.local>=s->function_count){runtime_error(err,"Group functions require rank 4");goto expression_fault;}
            const NumericFunction *fn=s->functions+w.local;
            if(fn->arity!=(w.op==EX_FOLD_OF?2:1)){runtime_error(err,"Wrong group function arity");goto expression_fault;}
            Candidate group[ASL_GROUP_LIMIT+1];int n=candidates(g,(Subject)w.subject,group);
            if(n>ASL_GROUP_LIMIT){runtime_error(err,"Group functions support at most twelve subjects");goto expression_fault;}
            if(w.op==EX_FOLD_OF&&count<1){runtime_error(err,"Fold requires an initial value");goto expression_fault;}
            v=w.op==EX_ALL_OF?1:0;if(w.op==EX_FOLD_OF&&!value_number(stack[--count],&v,err))goto expression_fault;
            for(int j=0;j<n;j++){
                PropertyRef p=property(g,(Subject)w.subject,(Property)w.property,group[j].creature,group[j].object);
                if(!p.valid){runtime_error(err,"A subject has no such property");goto expression_fault;}
                ScriptValue args[2]={number_value(w.op==EX_FOLD_OF?v:p.value),number_value(p.value)},got;float result;
                if(!evaluate_inner(g,s,&fn->body,locals,defined,current,refs,&got,err,args,fn->arity,depth+1,fuel,arena,NULL)||!value_number(got,&result,err))goto expression_fault;
                if(w.op==EX_ANY_OF&&result!=0){v=1;break;}
                if(w.op==EX_ALL_OF&&result==0){v=0;break;}
                if(w.op==EX_COUNT_IF)v+=result!=0;
                if(w.op==EX_SUM_OF)v+=result;
                if(w.op==EX_FOLD_OF)v=result;
                if(!isfinite(v)||fabsf(v)>10000){runtime_error(err,"Group function exceeds numerical bounds");goto expression_fault;}
            }
            break;
        }
        case EX_LITERAL:
            v = w.value;
            break;
        case EX_LOCAL:
            if (w.local >= SPELL_LOCALS || !defined[w.local])
                {runtime_error(err,"Local has not been assigned");goto expression_fault;}
            typed = locals[w.local];typed_result=true;
            break;
        case EX_READ: {
            PropertyRef p=referenced_property(g,(Subject)w.subject,(Property)w.property,current,refs);
            if (!p.valid)
                {runtime_error(err,"Cannot read missing property");goto expression_fault;}
            v = p.value;
            break;
        }
        case EX_COUNT: case EX_TOTAL: case EX_LOWEST: case EX_HIGHEST: {
            Candidate available[ASL_GROUP_LIMIT + 1];
            int n = candidates(g, (Subject)w.subject, available);
            if (n > ASL_GROUP_LIMIT)
                {runtime_error(err,"A query may read at most twelve subjects");goto expression_fault;}
            if (w.op == EX_COUNT) {
                v = (float)n;
                break;
            }
            if (!n && w.op != EX_TOTAL)
                {runtime_error(err,"Lowest/highest require a nonempty group");goto expression_fault;}
            for (int k = 0; k < n; ++k) {
                PropertyRef p = property(g, (Subject)w.subject, (Property)w.property,
                                         available[k].creature, available[k].object);
                if (!p.valid)
                    {runtime_error(err,"A subject has no such property");goto expression_fault;}
                if (w.op == EX_TOTAL)
                    v += p.value;
                else if (!k || (w.op == EX_LOWEST ? p.value < v : p.value > v))
                    v = p.value;
            }
            break;
        }
        case EX_ABS: case EX_SQRT: case EX_FLOOR: case EX_ROUND:
            if (count < 1)
                {runtime_error(err,"Bad unary expression");goto expression_fault;}
            if(!value_number(stack[--count],&v,err))goto expression_fault;
            if (w.op == EX_SQRT && v < 0)
                {runtime_error(err,"Square root needs a non-negative value");goto expression_fault;}
            v = w.op == EX_ABS ? fabsf(v) : w.op == EX_SQRT ? sqrtf(v) :
                w.op == EX_FLOOR ? floorf(v) : roundf(v);
            break;
        case EX_ADD: case EX_SUB: case EX_MUL: case EX_DIV: case EX_MOD:
        case EX_MIN: case EX_MAX:
        case EX_LESS: case EX_GREATER: case EX_EQUAL: case EX_LEQ: case EX_GEQ: case EX_NEQ: {
            if (count < 2)
                {runtime_error(err,"Bad expression stack");goto expression_fault;}
            ScriptValue bv=stack[--count],av=stack[--count];
            if(w.op==EX_EQUAL||w.op==EX_NEQ){v=value_equal(arena,av,bv,0,fuel)==(w.op==EX_EQUAL);if(*fuel<0){runtime_error(err,"Comparison budget exhausted");goto expression_fault;}break;}
            float a,b;if(!value_number(av,&a,err)||!value_number(bv,&b,err))goto expression_fault;
            if ((w.op == EX_DIV || w.op == EX_MOD) && fabsf(b) < .0001f)
                {runtime_error(err,"Division by zero");goto expression_fault;}
            switch (w.op) {
            case EX_ADD: v = a + b; break;
            case EX_SUB: v = a - b; break;
            case EX_MUL: v = a * b; break;
            case EX_DIV: v = a / b; break;
            case EX_MOD: v = a - floorf(a / b) * b; break;
            case EX_MIN: v = fminf(a, b); break;
            case EX_MAX: v = fmaxf(a, b); break;
            default: v = compares(a, b, (Comparison)(w.op - EX_LESS)); break;
            }
            break;
        }
        default:
            if(w.op>=EX_MAKE_LIST&&w.op<=EX_ZERO){
                if(count<w.local){runtime_error(err,"Missing collection arguments");goto expression_fault;}
                count-=w.local;
                if(!collection_op(g,s,w,stack+count,locals,defined,current,refs,&typed,err,depth,fuel,arena))goto expression_fault;
                typed_result=true;break;
            }
            {runtime_error(err,"Invalid expression");goto expression_fault;}
        }
        if(!typed_result)typed=number_value(v);
        if ((typed.kind==VAL_NUMBER&&(!isfinite(typed.number)||fabsf(typed.number)>10000)) || count >= EXPR_MAX)
            {runtime_error(err,"Expression exceeds numerical bounds");goto expression_fault;}
        stack[count++] = typed;
        continue;
expression_fault:
        recovery_fault(arena->recovery,here,true,w.op,err);
        return false;
    }
    if (count != 1)
        return runtime_error(err, "Incomplete expression");
    *out = stack[0];
    return true;
}
static bool evaluate(Game *g,const Spell *s,const Expression *x,const ScriptValue *locals,const bool *defined,
                     Candidate current,const SubjectRef refs[SPELL_REFS],float *out,SpellError *err,int *fuel,ValueArena *arena){
    ScriptValue v;
    return evaluate_inner(g,s,x,locals,defined,current,refs,&v,err,NULL,0,0,fuel,arena,NULL)&&value_number(v,out,err);
}
const TravelCache magic_travel_caches[TRAVEL_CACHE_COUNT] = {
    {"Moon Islet", "A moonlit island surrounded by deep water. G casts TIDEWALK.", 0, 32},
    {"Wind Crag", "The steep crown requires a magical leap. R casts WINDSTEP, then run and jump.", 0, 65},
    {"Lost Stamp", "A forgotten stamp among the hills. Follow the golden guide.", -16, 62},
    {"Petalbrook's Lost Seal", "Search the southeast edge of Moonpetal Orchard.", -245, -155},
    {"Sunreed's Sunstone", "A high sandstone mesa southwest of Sunreed. Leap onto its crown.", 245, 145},
    {"Whitepine Star", "An icy crag beyond Whitepine. Windstep carries you onto the peak.", -5, 365},
    {"Lotus Pearl", "A deep pond in Lotus Fen. Walk on the water to its island.", 255, -258}
};
static bool travel_source(const Game *g) { return g->terrain && g->terrain->reference_grid && g->mode==STORY; }
static bool travel_open(const Game *g) {
    return (g->mode == STORY || g->mode == SANDBOX) &&
        !(g->ring_started & ~g->ring_cleared) && !g->pilgrimage.count;
}
static float travel_floor(const Game *g) { return travel_source(g)?-1.2f:WATER_LEVEL; }
static bool travel_dry(const Game *g, Vec3 p) {
    float y=terrain_height(g->terrain,p.x,p.z);
    return travel_source(g)?y>=-1.2f:y>WATER_LEVEL+.05f;
}
bool magic_travel_master(const Game *g) {
    return (g->hero.travel_found & 127u)==127u;
}
bool magic_travel_tide(const Game *g){return travel_open(g)&&g->time<g->hero.tidewalk_until;}
bool magic_travel_wind(const Game *g){return travel_open(g)&&g->time<g->hero.windstep_until;}
float magic_travel_jump(const Game *g) { return magic_travel_wind(g)?19.f:8.5f; }
void magic_travel_glide(Game *g, bool jump_held, float dt) {
    if (!magic_travel_wind(g) || !jump_held || g->hero.body.grounded || g->hero.body.velocity.y > 1) return;
    g->hero.body.velocity.y=fmaxf(-1.7f+26.f*dt,g->hero.body.velocity.y);
}
bool magic_travel_blocks(const Game *g,Vec3 from,Vec3 to,float next_y,bool grounded,bool jumping){
    if(!travel_source(g))return false;
    float h=terrain_height(g->terrain,to.x,to.z);
    if(!magic_travel_tide(g)&&h<-1.2f&&!water_ice_at(g,to))return true;
    const int crags[]={1,4,5};
    for(unsigned j=0;j<sizeof crags/sizeof *crags;j++){
        const TravelCache *c=magic_travel_caches+crags[j];
        float dx=to.x-c->x,dz=to.z-c->z;
        if(dx*dx+dz*dz<81.f)
            return h>next_y+.15f||(grounded&&!jumping&&h-terrain_height(g->terrain,from.x,from.z)>.005f+.82f*xzdist(from,to));
    }
    return false;
}
void magic_travel_safe_restore(Game *g){
    if(!source_physics_active(g)||!travel_open(g)||magic_travel_tide(g)||!g->hero.travel_has_bank)return;
    Hero *h=&g->hero;if(travel_dry(g,h->body.pos)||!travel_dry(g,h->travel_bank))return;
    h->body.pos=h->travel_bank;h->body.pos.y=terrain_height(g->terrain,h->body.pos.x,h->body.pos.z);
    h->body.velocity=V3(0,0,0);h->body.grounded=true;
    game_notice(g,"Tidewalk faded; the current carried you back to the bank.");
}
bool magic_travel_land(Game *g, Vec3 previous) {
    if (!travel_open(g)) return false;
    Hero *h=&g->hero;
    Vec3 pos=h->body.pos;
    bool dry=travel_dry(g,pos),walking=magic_travel_tide(g);
    if(walking){
        if(dry&&h->body.grounded){h->travel_bank=pos;h->travel_has_bank=true;}
        else if(!h->travel_has_bank&&travel_dry(g,previous)){h->travel_bank=previous;h->travel_has_bank=true;}
        if(!dry&&pos.y<=travel_floor(g)&&h->body.velocity.y<=0){
            h->body.pos.y=travel_floor(g);h->body.velocity.y=0;h->body.grounded=true;
        }
    }else if(h->travel_has_bank){
        if(!dry&&travel_dry(g,h->travel_bank)){
            h->body.pos=h->travel_bank;
            h->body.pos.y=terrain_height(g->terrain,h->body.pos.x,h->body.pos.z);
            h->body.velocity=V3(0,0,0);h->body.grounded=true;
            game_notice(g,"Tidewalk faded; the current carried you back to the bank.");
        }
        /* The source remembers its dry bank until the next traversal. */
        if(!travel_source(g))h->travel_has_bank=false;
    }
    if(h->body.grounded)for(int i=0;i<TRAVEL_CACHE_COUNT;i++){
        uint8_t bit=1u<<i;
        if(!(h->travel_known&bit)||(h->travel_found&bit))continue;
        const TravelCache *cache=magic_travel_caches+i;
        Vec3 point=V3(cache->x,0,cache->z);
        if(xzdist(h->body.pos,point)>=1.8f)continue;
        point.y=terrain_height(g->terrain,point.x,point.z);
        if(fabsf(h->body.pos.y-point.y)>=1.f)continue;
        h->travel_found|=bit;h->coins+=12;if(h->pots<9)h->pots++;
        if(travel_source(g)){
            g->deeds.praise++;h->gear_xp=(int)fminf(10000,h->gear_xp+2);
            h->materials[MOON_GLASS]=(int)fminf(99,h->materials[MOON_GLASS]+1);
            h->materials[INK_SHARD]=(int)fminf(99,h->materials[INK_SHARD]+2);
        }else h->gear_xp++;
        game_burst(g,point,RGB(.95f,.77f,.29f),20);
        char note[128];snprintf(note,sizeof note,"%s recovered! +12 mon, +1 ink pot%s.",cache->name,travel_source(g)?", +1 praise":"");
        game_notice_for(g,magic_travel_master(g)?"Wayfarer mastery! Tidewalk and Windstep now last 6 seconds longer.":note,6);
        game_history(g,note);
    }
    return walking&&!dry;
}
static bool travel_cast(Game *g, CastPractice *practice, TravelSpell kind, SpellError *e) {
    if(kind<TRAVEL_TIDEWALK||kind>TRAVEL_SEEKPATH)return runtime_error(e,"Invalid travel glyph");
    if(!travel_open(g))return runtime_error(e,"Travel magic cannot escape a sealed ink ring.");
    if(kind!=TRAVEL_SEEKPATH&&spell_rank(g)<4)return runtime_error(e,"Tidewalk and Windstep require rank 4");
    if(!pay(g,practice,kind==TRAVEL_SEEKPATH?1:2,e))return false;
    Hero *h=&g->hero;float bonus=magic_travel_master(g)?6.f:0.f;
    if(kind==TRAVEL_TIDEWALK){
        h->tidewalk_until=g->time+16+bonus;
        if(h->body.grounded&&travel_dry(g,h->body.pos)){h->travel_bank=h->body.pos;h->travel_has_bank=true;}
        game_notice(g,"Tidewalk: walk on the water.");
    }else if(kind==TRAVEL_WINDSTEP){
        h->windstep_until=g->time+14+bonus;
        game_notice(g,"Windstep: run, jump high, then hold SPACE to glide.");
    }else{
        int new_marks=0;
        for(int i=0;i<TRAVEL_CACHE_COUNT;i++){
            const TravelCache *c=magic_travel_caches+i;uint8_t bit=1u<<i;
            if((h->travel_found&bit)||xzdist(h->body.pos,V3(c->x,0,c->z))>90)continue;
            if(!(h->travel_known&bit))new_marks++;
            h->travel_known|=bit;
            if(travel_source(g))deeds_reveal_at(g,c->x,c->z);
        }
        char note[96]="No new hidden marks nearby. Revealed treasure stays on your map.";
        if(new_marks)snprintf(note,sizeof note,"Seekpath revealed %d new treasure marks. Check the map.",new_marks);
        game_notice(g,note);
    }
    return true;
}

static bool stone_destination(Game *g, const WorldObject *stone, Vec3 direction, Vec3 *dest) {
    const Vec3 start = stone->body.pos;
    float previous_y = terrain_height(g->terrain, start.x, start.z);
    for (int i = 1; i <= 8; ++i) {
        Vec3 p = vadd(start, vmul(direction, .25f * i));
        p.y = terrain_height(g->terrain, p.x, p.z);
        if (p.y < WATER_LEVEL || fabsf(p.y - previous_y) > .45f ||
            xzdist(p, g->hero.body.pos) < stone->body.radius + .36f)
            return false;
        for (int j = 0; j < g->building_count; ++j) {
            const Building *b = &g->buildings[j];
            if (b->built && b->hp > 0 && b->role != FARM &&
                fabsf(p.x - b->pos.x) < b->width * .5f + .16f &&
                fabsf(p.z - b->pos.z) < b->length * .5f + .16f)
                return false;
        }
        for (int j = 0; j < g->object_count; ++j) {
            const WorldObject *o = &g->objects[j];
            if (o != stone && o->active && o->movable &&
                xzdist(o->body.pos, p) < stone->body.radius + o->body.radius)
                return false;
        }
        previous_y = p.y;
        *dest = p;
    }
    return true;
}
static const WorldObject *stone_plinth(const Game *g, const WorldObject *stone, Vec3 pos) {
    if (!stone->shrine&&!g->terrain->reference_grid)
        return NULL;
    for (int i = 0; i < g->object_count; ++i) {
        const WorldObject *o = &g->objects[i];
        if (o->active && o->kind == OBJECT_STONE && (g->terrain->reference_grid||o->shrine == stone->shrine) &&
            o->role == 1 && !o->movable && (g->terrain->reference_grid?xzdist(o->body.pos,pos)<.3f:xzdist(o->body.pos,pos)<=.65f))
            return o;
    }
    return NULL;
}
static bool shove_stones(Game *g, int direction, bool all, SpellError *e) {
    static const Vec3 directions[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    if (direction < 0 || direction >= 4)
        return runtime_error(e, "Invalid shove direction");
    int seen = 0, count = 0, settled = 0;
    Vec3 destinations[MAX_OBJECTS];
    WorldObject *stones[MAX_OBJECTS];
    WorldObject *nearest = NULL;
    if (!all) {
        float reach = glyph_rank(g)->reach;
        for (int i = 0; i < g->object_count; ++i) {
            WorldObject *o = &g->objects[i];
            float dist = xzdist(o->body.pos, g->hero.body.pos);
            if (o->active && o->movable && o->kind == OBJECT_STONE && dist < reach &&
                !stone_plinth(g, o, o->body.pos)) {
                nearest = o;
                reach = dist;
            }
        }
    }
    for (int i = 0; i < g->object_count; ++i) {
        WorldObject *o = &g->objects[i];
        if (!o->active || !o->movable || o->kind != OBJECT_STONE ||
            (all ? xzdist(o->body.pos, g->hero.body.pos) >= glyph_rank(g)->reach : o != nearest))
            continue;
        seen++;
        if (stone_plinth(g, o, o->body.pos)) {
            settled++;
            continue;
        }
        if (!stone_destination(g, o, directions[direction], &destinations[count]))
            continue;
        const WorldObject *plinth = stone_plinth(g, o, destinations[count]);
        if (plinth)
            destinations[count] = plinth->body.pos;
        stones[count++] = o;
    }
    if (!seen)
        return runtime_error(e, "No movable stone lies within brush reach");
    if (!count)
        return settled == seen || runtime_error(e, "The stone cannot move in that direction");
    for (int i = 0; i < count; ++i) {
        stones[i]->body.pos = destinations[i];
        stones[i]->body.velocity = V3(0, 0, 0);
        game_burst(g, destinations[i], RGB(.64f, .58f, .45f), 5);
    }
    game_notice(g, count == 1 ? "Moved one stone exactly two paces." : "Moved the stones two paces.");
    return true;
}

enum { MAX_ECHOES = 4 };
static WorldObject *echo_pool(Game *g, int depth, const int visited[MAX_ECHOES]) {
    WorldObject *best = NULL;
    float reach = glyph_rank(g)->reach;
    for (int i = 0; i < g->object_count; ++i) {
        WorldObject *o = &g->objects[i];
        if (!o->active || o->kind != OBJECT_WATER || !o->shrine)
            continue;
        bool old = false;
        for (int j = 0; j < depth; ++j)
            old |= visited[j] == i;
        float d = xzdist(o->body.pos, g->hero.body.pos);
        if (!old && d < reach) {
            best = o;
            reach = d;
        }
    }
    return best;
}

typedef struct {
    Subject target;
    Property property;
    Creature *creature;
    WorldObject *object;
    float before, after;
    bool defined;
} Revision;
typedef struct {
    Candidate entries[ASL_GROUP_LIMIT + 1];
    int count, index, pc, reference;
} EachFrame;
typedef struct {
    int caller, first, arity;
    ScriptValue values[2];
    bool defined[2];
} WordFrame;
static bool mandala_execute(Game *g, const Spell *s, CastPractice *practice, SpellError *e,ValueArena *arena) {
    ScriptValue locals[SPELL_LOCALS] = {0};
    bool defined[SPELL_LOCALS] = {0};
    Revision revisions[SPELL_REVISIONS] = {0};
    SubjectRef refs[SPELL_REFS]={0};
    Vec3 echo_origin[MAX_ECHOES] = {0};
    int echo_visited[MAX_ECHOES], echo_depth = 0;
    WordFrame calls[SPELL_WORDS];
    int call_depth = 0;
    int loops[SPELL_MAX_OPS] = {0}, fuel = 600, function_fuel=600;
    EachFrame each[ASL_BINDING_DEPTH];
    int each_depth = 0;Field warp={0};bool warp_open=false;
    struct {ScriptValue collection;int slot,pc,index,count;} value_each[ASL_BINDING_DEPTH];
    int value_depth=0;
    for (int pc = 0; pc < s->count; pc++) {
        if (--fuel < 0)
            return runtime_error(e, "Spell execution budget exhausted");
        Instruction instruction = s->ops[pc];
        Instruction *i = &instruction;
        uint32_t event;const SpellRestartDecision *decision=restart_event(arena,&event);
        arena->statement=event;arena->statement_op=i->op;
        if(decision){
            if(i->op==OP_WARP_BIND)warp_open=false;
            if(i->op==OP_WHILE||i->op==OP_EACH||i->op==OP_EACH_VALUE||i->op==OP_REPEAT||i->op==OP_IF)pc=i->skip-1;
            if(i->op==OP_ECHO){int nesting=1;while(nesting&&++pc<s->count){if(s->ops[pc].op==OP_ECHO)nesting++;else if(s->ops[pc].op==OP_END_ECHO)nesting--;}}
            continue;
        }
        Candidate current = each_depth ? each[each_depth-1].entries[each[each_depth-1].index] :
                                              (Candidate){0};
        if(s->programmable_loom&&(i->op>=OP_WARP_BEGIN||i->op==OP_DYE||i->op==OP_SHIFT||i->op==OP_TURN||i->op==OP_CAST_OFF||i->op==OP_CUT||i->op==OP_CLOSE_GAPE)){
            if(i->op!=OP_WARP_BEGIN&&i->op!=OP_WARP_BIND&&i->op>=OP_WARP_THREAD&&!warp_open)return runtime_error(e,"Begin with warp");
            int n=i->op==OP_WARP_BEGIN?3:i->op==OP_WARP_FLOW||i->op==OP_WARP_HOLD||i->op==OP_WARP_SLIDE||i->op==OP_TURN?1:i->op==OP_SHIFT||i->op==OP_CAST_OFF?2:0;
            for(int k=0;k<n;k++)if(i->expressions[k].count&&!evaluate(g,s,&i->expressions[k],locals,defined,current,refs,&i->args[k],e,&function_fuel,arena))return false;
            for(int k=0;k<n;k++)if(!isfinite(i->args[k])||i->args[k]!=floorf(i->args[k]))return runtime_error(e,"Loom operands need whole values");
            if(i->op==OP_WARP_BEGIN){
                if(warp_open||i->args[0]<0||i->args[0]>8||i->args[1]<1||i->args[1]>6||i->args[2]<1||i->args[2]>6)return runtime_error(e,"Warp dimensions invalid or previous warp unbound");
                warp=(Field){.pos={0,0,i->args[0]},.radius=i->args[1],.height=i->args[2],.source=NATURAL,.flow=REPEL,.shape=DISC,.power=1,.life=1,.active=true};warp_open=true;
            }else if(i->op==OP_WARP_THREAD)warp.source=i->field.source;
            else if(i->op==OP_WARP_FORM)warp.shape=i->field.shape;
            else if(i->op==OP_WARP_FLOW){if(i->args[0]<1||i->args[0]>8)return runtime_error(e,"Flow power must be 1 to 8");warp.flow=i->field.flow;warp.power=i->args[0];}
            else if(i->op==OP_WARP_HOLD){if(i->args[0]<1||i->args[0]>5)return runtime_error(e,"Hold must be 1 to 5");warp.life=i->args[0];}
            else if(i->op==OP_WARP_SLIDE){if(i->args[0]<0||i->args[0]>16)return runtime_error(e,"Slide must be 0 to 16");warp.speed=i->args[0];}
            else if(i->op==OP_WARP_BIND){
                if(!warp_open)return runtime_error(e,"No warp to bind");
                int slot=-1;for(int j=0;j<MAX_FIELDS;j++)if(!g->fields[j].active){slot=j;break;}
                Instruction bind={.op=OP_BIND,.field=warp};if(!loom_run(g,&bind,practice,e))return false;
                warp_open=false;if(slot>=0){arena->field_epoch[slot]++;arena->last_field=slot;}
            }else{
                if(warp_open)return runtime_error(e,"Bind current warp first");
                if((i->op==OP_SHIFT&&(i->args[0]<0||i->args[0]>8))||(i->op==OP_CAST_OFF&&(i->args[0]<0||i->args[0]>16))||
                   ((i->op==OP_SHIFT||i->op==OP_CAST_OFF)&&fabsf(i->args[1])>180)||(i->op==OP_TURN&&fabsf(i->args[0])>180))return runtime_error(e,"Field operation outside native bounds");
                Field *f=NULL;
                if(i->expressions[2].count){ScriptValue value;
                    if(!evaluate_inner(g,s,&i->expressions[2],locals,defined,current,refs,&value,e,NULL,0,0,&function_fuel,arena,NULL))return false;
                    if(value.kind!=VAL_FIELD||value.handle>=MAX_FIELDS||!g->fields[value.handle].active||arena->field_epoch[value.handle]!=value.number)return runtime_error(e,"Field reference has expired");
                    f=&g->fields[value.handle];
                }else f=nearest_field(g);
                if(!loom_run_on(g,i,practice,e,f))return false;
                if(i->op==OP_CUT&&f){arena->field_epoch[f-g->fields]++;if(arena->last_field==f-g->fields)arena->last_field=-1;}
            }
            continue;
        }
        if (i->op == OP_JUMP) {
            pc = i->skip - 1;
            continue;
        }
        if (i->op == OP_WHILE) {
            ScriptValue condition;
            if(!evaluate_inner(g,s,&i->expressions[0],locals,defined,current,refs,&condition,e,NULL,0,0,&function_fuel,arena,NULL))return false;
            if (!value_truth(arena,condition)) {
                loops[pc] = 0;
                pc = i->skip - 1;
            } else if (++loops[pc] > 30)
                return runtime_error(e, "While exceeded thirty iterations");
            continue;
        }
        if (i->op == OP_END_WHILE) {
            pc = i->skip - 1;
            continue;
        }
        if(i->op==OP_EACH_VALUE){
            if(spell_rank(g)<2||value_depth>=ASL_BINDING_DEPTH)return runtime_error(e,"Collection iteration rank or nesting limit");
            ScriptValue value;const ScriptValue *items;int count,slot=(int)i->args[0];
            if(slot<0||slot>=SPELL_LOCALS||!evaluate_inner(g,s,&i->expressions[0],locals,defined,current,refs,&value,e,NULL,0,0,&function_fuel,arena,NULL)||!list_items(arena,&value,&items,&count,true,e))return false;
            if(!count){pc=i->skip-1;continue;}
            value_each[value_depth].collection=value;value_each[value_depth].slot=slot;value_each[value_depth].pc=pc;value_each[value_depth].index=0;value_each[value_depth].count=count;value_depth++;
            locals[slot]=items[0];defined[slot]=true;continue;
        }
        if(i->op==OP_END_EACH_VALUE){
            if(!value_depth||value_each[value_depth-1].pc!=i->skip)return runtime_error(e,"Invalid collection loop");
            int v=value_depth-1,slot=value_each[v].slot;
            if(++value_each[v].index<value_each[v].count){
                const ScriptValue *items;int count;
                if(!list_items(arena,&value_each[v].collection,&items,&count,true,e))return false;
                locals[slot]=items[value_each[v].index];pc=value_each[v].pc;
            }else{defined[slot]=false;value_depth--;}
            continue;
        }
        if (i->op == OP_EACH) {
            if (each_depth >= ASL_BINDING_DEPTH)
                return runtime_error(e, "Too many nested subject iterations");
            EachFrame *frame = &each[each_depth];
            frame->count = candidates(g, i->target, frame->entries);
            if (frame->count > ASL_GROUP_LIMIT)
                return runtime_error(e, "Each may visit at most twelve subjects");
            if (!frame->count)
                pc = i->skip - 1;
            else {
                frame->index=0;frame->pc=pc;frame->reference=(int)i->args[0];
                if(i->args[1]!=0){
                    if(spell_rank(g)<4)return runtime_error(e,"Ordered iteration unlocks at rank 4");
                    float values[ASL_GROUP_LIMIT+1];for(int k=0;k<frame->count;k++){
                        PropertyRef ref=property(g,i->target,i->property,frame->entries[k].creature,frame->entries[k].object);
                        if(!ref.valid)return runtime_error(e,"Ordering field is not readable");values[k]=ref.value;}
                    for(int k=1;k<frame->count;k++){Candidate item=frame->entries[k];float value=values[k];int j=k;
                        while(j>0&&(i->args[1]>0?values[j-1]>value:values[j-1]<value)){values[j]=values[j-1];frame->entries[j]=frame->entries[j-1];j--;}
                        values[j]=value;frame->entries[j]=item;}
                }
                if(frame->reference>=0&&frame->reference<SPELL_REFS)refs[frame->reference]=reference_capture(g,SUB_CURRENT,frame->entries[0],refs);
                ++each_depth;
            }
            continue;
        }
        if (i->op == OP_END_EACH) {
            if (!each_depth || each[each_depth-1].pc != i->skip)
                return runtime_error(e, "Bad each frame");
            EachFrame *frame = &each[each_depth-1];
            if(++frame->index<frame->count){
                if(frame->reference>=0&&frame->reference<SPELL_REFS)refs[frame->reference]=reference_capture(g,SUB_CURRENT,frame->entries[frame->index],refs);
                pc=frame->pc;
            }else{
                if(frame->reference>=0&&frame->reference<SPELL_REFS)refs[frame->reference]=(SubjectRef){0};
                --each_depth;
            }
            continue;
        }
        if (i->op == OP_WORD) {
            if (i->skip <= pc || i->skip > s->count)
                return runtime_error(e, "Bad word definition bounds");
            pc = i->skip - 1;
            continue;
        }
        if (i->op == OP_CALL || i->op==OP_PERFORM) {
            int first = (int)i->args[0], arity = (int)i->args[1],entry=i->skip;
            ScriptValue argument[2] = {0};
            if(i->op==OP_PERFORM){
                ScriptValue value;if(!evaluate_inner(g,s,&i->expressions[0],locals,defined,current,refs,&value,e,NULL,0,0,&function_fuel,arena,NULL))return false;
                if(spell_rank(g)<3)return runtime_error(e,"Prepared pages require rank 3");
                int word=-1;
                if(value.kind==VAL_PAGE&&value.handle<arena->page_count){
                    ScriptPage *page=arena->pages+value.handle;word=page->word;
                    for(int k=0;k<page->count;k++)argument[k]=page->args[k];
                }else if(value.kind==VAL_EFFECT&&value.handle<s->word_count&&s->word_arity[value.handle]==0)word=value.handle;
                if(word<0||word>=s->word_count)return runtime_error(e,"Perform needs a prepared page or zero-argument effect");
                entry=s->word_entry[word];first=s->word_parameter[word];arity=s->word_arity[word];
            }else for(int k=0;k<arity;k++)if(!evaluate_inner(g,s,&i->expressions[k],locals,defined,current,refs,&argument[k],e,NULL,0,0,&function_fuel,arena,NULL))return false;
            if (entry < 1 || entry >= pc || call_depth >= SPELL_WORDS ||
                first < 0 || arity < 0 || arity > 2 || first + arity > SPELL_LOCALS)
                return runtime_error(e, "Bad or excessive word call");
            WordFrame *call = &calls[call_depth++];
            *call = (WordFrame){.caller = pc, .first = first, .arity = arity};
            for (int k = 0; k < arity; ++k) {
                call->values[k] = locals[first + k];
                call->defined[k] = defined[first + k];
                locals[first + k] = argument[k];
                defined[first + k] = true;
            }
            pc = entry - 1;
            continue;
        }
        if (i->op == OP_RETURN) {
            if (call_depth <= 0)
                return runtime_error(e, "Return without a word call");
            WordFrame *call = &calls[--call_depth];
            for (int k = 0; k < call->arity; ++k) {
                locals[call->first + k] = call->values[k];
                defined[call->first + k] = call->defined[k];
            }
            pc = call->caller;
            continue;
        }
        if (i->op == OP_ECHO) {
            if (echo_depth >= MAX_ECHOES)
                return runtime_error(e, "A leaf can echo through at most four Moon Pools");
            WorldObject *pool = echo_pool(g, echo_depth, echo_visited);
            if (!pool)
                return runtime_error(e, "No new Moon Pool in reach to carry the echo");
            echo_origin[echo_depth] = g->hero.body.pos;
            echo_visited[echo_depth++] = (int)(pool - g->objects);
            g->hero.body.pos = pool->body.pos;
            game_burst(g, pool->body.pos, RGB(.66f, .77f, .93f), 12);
            magic_atmosphere_refresh(g);
            continue;
        }
        if (i->op == OP_END_ECHO) {
            if (echo_depth <= 0)
                return runtime_error(e, "Invalid echo block");
            g->hero.body.pos = echo_origin[--echo_depth];
            magic_atmosphere_refresh(g);
            continue;
        }
        if (i->op == OP_REPEAT) {
            if (!loops[pc]){
                float n=i->args[0];
                if(i->expressions[0].count&&!evaluate(g,s,&i->expressions[0],locals,defined,current,refs,&n,e,&function_fuel,arena))return false;
                if(n!=floorf(n)||n<0||n>20)return runtime_error(e,"Repeat accepts 0 to 20 whole iterations");
                if(n==0){pc=i->skip-1;continue;}loops[pc]=(int)n;
            }
            continue;
        }
        if (i->op == OP_END_REPEAT) {
            int at = i->skip;
            if (at < 0 || at >= pc)
                return runtime_error(e, "Bad repeat bytecode");
            if (--loops[at] > 0)
                pc = at;
            else
                loops[at] = 0;
            continue;
        }
        if(i->op==OP_CAPTURE_VALUE){
            int k=(int)i->args[0];ScriptValue value;
            if(k<0||k>=SPELL_REFS||!evaluate_inner(g,s,&i->expressions[0],locals,defined,current,refs,&value,e,NULL,0,0,&function_fuel,arena,NULL))return false;
            if(value.kind!=VAL_REFERENCE||value.handle>=arena->ref_count||!reference_alive(g,arena->ref+value.handle))return runtime_error(e,"Choose needs a live world reference");
            refs[k]=arena->ref[value.handle];continue;
        }
        if(i->op==OP_REPORT){
            ScriptValue value;
            if(!evaluate_inner(g,s,&i->expressions[0],locals,defined,current,refs,&value,e,NULL,0,0,&function_fuel,arena,NULL))return false;
            char msg[128];
            if(value.kind==VAL_NUMBER)snprintf(msg,sizeof msg,"Computed: %.4g",(double)value.number);
            else if(value.kind==VAL_LIST)snprintf(msg,sizeof msg,"Collection: %d items",arena->lists[value.handle]->count);
            else if(value.kind==VAL_FUNCTION)snprintf(msg,sizeof msg,"Function: %s",s->functions[value.handle].name);
            else if(value.kind==VAL_REFERENCE)snprintf(msg,sizeof msg,"World reference");
            else if(value.kind==VAL_CLOSURE)snprintf(msg,sizeof msg,"Closure: %u captured values",arena->closures[value.handle].count);
            else if(value.kind==VAL_EFFECT)snprintf(msg,sizeof msg,"Effect: %s",s->word_names[value.handle]);
            else if(value.kind==VAL_PAGE)snprintf(msg,sizeof msg,"Prepared page: %s",s->word_names[arena->pages[value.handle].word]);
            else snprintf(msg,sizeof msg,"Nothing");
            game_notice(g,msg);continue;
        }
        if(i->op==OP_CAPTURE_REF){
            int k=(int)i->args[0];if(k<0||k>=SPELL_REFS)return runtime_error(e,"Invalid subject slot");
            refs[k]=reference_capture(g,i->target,current,refs);
            if(!refs[k].valid)return runtime_error(e,"No subject within reach for this binding");
            continue;
        }
        if (i->op == OP_LET) {
            int k = (int)i->args[0];
            if (k < 0 || k >= SPELL_LOCALS ||
                !evaluate_inner(g,s,&i->expressions[0],locals,defined,current,refs,&locals[k],e,NULL,0,0,&function_fuel,arena,NULL))
                return false;
            defined[k] = true;
            continue;
        }
        if (i->op == OP_EMIT || i->op == OP_DRAW_WATER) {
            if (!evaluate(g, s, &i->expressions[0], locals, defined, current, refs, &i->args[1], e, &function_fuel,arena) ||
                !evaluate(g, s, &i->expressions[1], locals, defined, current, refs, &i->args[2], e, &function_fuel,arena))
                return false;
            if (i->args[1] < 1 || i->args[1] > 8 || i->args[1] != floorf(i->args[1]) ||
                i->args[2] < 4 || i->args[2] > 24)
                return runtime_error(e, "Emission outside power/speed limits");
        } else if(i->op==OP_IF&&i->expressions[0].count){
            ScriptValue condition;
            if(!evaluate_inner(g,s,&i->expressions[0],locals,defined,current,refs,&condition,e,NULL,0,0,&function_fuel,arena,NULL))return false;
            i->args[0]=value_truth(arena,condition);
        } else if (i->expressions[0].count) {
            if (!evaluate(g, s, &i->expressions[0], locals, defined, current, refs, &i->args[0], e, &function_fuel,arena))
                return false;
            if (i->op != OP_REPORT && i->op != OP_IF && fabsf(i->args[0]) > 2000)
                return runtime_error(e, "Effect value outside allowed range");
        }
        PropertyRef ref = {0};
        if ((i->op == OP_IF && !i->args[2]) || i->op == OP_INSPECT || i->op == OP_DRAFT ||
            (i->op == OP_REWRITE && !group_subject(i->target)))
            ref=referenced_property(g,i->target,i->property,current,refs);
        if (i->op == OP_IF) {
            if (!i->args[2] && !ref.valid)
                return runtime_error(e, "Condition has no readable property");
            if (i->args[2] ? i->args[0] == 0 : !compares(ref.value, i->args[0], i->compare))
                pc = i->skip - 1;
        } else if (i->op == OP_REPORT) {
            char message[72];
            snprintf(message, sizeof message, "Computed: %.4g", (double)i->args[0]);
            game_notice(g, message);
        } else if (i->op == OP_INSPECT) {
            if (!ref.valid)
                return runtime_error(e, "No readable property");
            char msg[80];
            snprintf(msg, sizeof msg, "Observed property: %.2f", (double)ref.value);
            game_notice(g, msg);
        } else if (i->op == OP_DRAFT) {
            int index = (int)i->args[1];
            if (index < 0 || index >= SPELL_REVISIONS)
                return runtime_error(e, "Bad revision slot");
            if (!rewrite_one(g, i, ref, practice, true, e))
                return false;
            int bound=subject_ref_index(i->target);Subject stable=bound>=0?refs[bound].target:i->target;
            revisions[index] = (Revision){stable, i->property, ref.creature, ref.object,
                                         ref.value, i->args[0], true};
        } else if (i->op == OP_COMMIT) {
            int index = (int)i->args[1];
            if (index < 0 || index >= SPELL_REVISIONS || !revisions[index].defined)
                return runtime_error(e, "Draft was not reached before commit");
            Revision r = revisions[index];
            if ((r.creature && (!r.creature->alive||xzdist(r.creature->body.pos,g->hero.body.pos)>glyph_rank(g)->reach)) || (r.object && (!r.object->active||xzdist(r.object->body.pos,g->hero.body.pos)>glyph_rank(g)->reach)))
                return runtime_error(e, "Revision subject is no longer available");
            ref = property(g, r.target, r.property, r.creature, r.object);
            if (!ref.valid || fabsf(ref.value - r.before) > .00001f)
                return runtime_error(e, "Revision is stale; draft again before committing");
            i->target = r.target;
            i->property = r.property;
            i->rewrite = SET;
            i->args[0] = r.after;
            if (!rewrite_one(g, i, ref, practice, false, e))
                return false;
            revisions[index].defined = false;
        } else if (i->op == OP_REWRITE) {
            if (group_subject(i->target)) {
                Candidate group[ASL_GROUP_LIMIT + 1];
                int count = candidates(g, i->target, group);
                if (!count || count > ASL_GROUP_LIMIT)
                    return runtime_error(e, "A group rewrite needs one to twelve subjects");
                for (int k = 0; k < count; ++k)
                    if (!rewrite_one(g, i, property(g, i->target, i->property,
                                                    group[k].creature, group[k].object),
                                     practice, false, e))
                        return false;
            } else if (!rewrite_one(g, i, ref, practice, false, e))
                return false;
        } else if(i->op==OP_HUM){
            bool selected=false;float reach=glyph_rank(g)->reach,best=reach;int nearest=-1;
            if(i->target==SUB_LANTERN)for(int k=0;k<g->object_count;k++){
                WorldObject *o=&g->objects[k];float d=xzdist(o->body.pos,g->hero.body.pos);
                if(o->active&&o->kind==OBJECT_LANTERN&&o->radiance<1&&d<best){nearest=k;best=d;}
            }
            for(int k=0;k<g->object_count;k++){
                WorldObject *lamp=&g->objects[k];
                if(!lamp->active||lamp->kind!=OBJECT_LANTERN||
                   (i->target==SUB_LANTERN?k!=nearest:xzdist(lamp->body.pos,g->hero.body.pos)>reach))continue;
                selected=true;lamp->radiance=1;
                for(int j=0;j<g->object_count;j++){
                    WorldObject *sprout=&g->objects[j];
                    if(sprout->active&&sprout->kind==OBJECT_SPROUT&&sprout->growth<1&&xzdist(sprout->body.pos,lamp->body.pos)<=6){
                        sprout->growth=1;game_burst(g,sprout->body.pos,RGB(.85f,.84f,.35f),7);
                    }
                }
            }
            if(!selected)return runtime_error(e,"No lantern within brush reach");
            game_notice(g,"The lantern hums and nearby sprouts awaken.");
        } else if (i->op == OP_CLOSE_GAPE) {
            if (!beast_close_gaping(g, glyph_rank(g)->reach))
                return runtime_error(e, "No gaping head within brush reach");
            if (!pay(g, practice, 1, e))
                return false;
        } else if (i->op == OP_CONJURE_STORM) {
            if (spell_rank(g) < 5)
                return runtime_error(e, "Arcane vortex conjuration requires rank 5");
            Field *vortex = air_vortex_slot(g);
            if (!vortex)
                return runtime_error(e, "The atmosphere is recovering or all field slots are occupied");
            if (!pay(g, practice, 6, e))
                return false;
            air_vortex_create(g, vortex, true, 1);
        } else if (i->op == OP_CONJURE_BOULDER) {
            if (spell_rank(g) < 5)
                return runtime_error(e, "Arcane boulder conjuration requires rank 5");
            if (!objects_can_conjure(g))
                return runtime_error(e, "An arcane boulder is already active or there is no space");
            if (!pay(g, practice, 6, e))
                return false;
            object_conjure_boulder(g);
        } else if (i->op == OP_SHOVE) {
            if (!shove_stones(g, (int)i->args[0], i->args[1] != 0, e))
                return false;
        } else if (i->op == OP_LAY) {
            Element element = (Element)i->args[0];
            int needed = element == COLD || element == CHARGE ? 4 : 2;
            if (spell_rank(g) < needed)
                return runtime_error(e, "This elemental lay is locked at your rank");
            if(source_magic(g)){
                if(!game_source_lay(g,element,false))return runtime_error(e,"No room for another projectile");
                if(!pay(g,practice,element==CHARGE?3:2,e))return false;
                game_source_lay(g,element,true);game_notice(g,"Elemental dose sent to the ground.");continue;
            }
            Vec3 p = vadd(g->hero.body.pos, V3(2 * sinf(g->hero.yaw), 0, 2 * cosf(g->hero.yaw)));
            p.y = terrain_height(g->terrain, p.x, p.z);
            if (!world_deposit_matter(g, p, element, false))
                return runtime_error(e, "Too many active elemental deposits");
            if (!pay(g, practice, element == CHARGE ? 3 : 2, e))
                return false;
            world_deposit_matter(g, p, element, true);
            game_notice(g, "Elemental matter laid on the ground.");
        } else if(i->op==OP_DRAW_WATER){
            Vec3 source;
            if(spell_rank(g)<2||i->args[1]>fminf(3,spell_rank(g))||i->args[2]>16)
                return runtime_error(e,"Drawn water requires rank 2; power 1–3 and speed 4–16");
            if(!water_source_near(g,g->hero.body.pos,fminf(6,glyph_rank(g)->reach),&source))
                return runtime_error(e,"No physical water within brush reach");
            bool room=false;for(int k=0;k<MAX_PROJECTILES;k++)room|=!g->shots[k].active;
            if(!room)return runtime_error(e,"No room for another projectile");
            if(!pay(g,practice,1+i->args[1],e))return false;
            game_burst(g,vadd(source,V3(0,.12f,0)),RGB(.34f,.75f,.97f),12);
            game_shoot(g,WATER,i->args[1]*1.5f,i->args[2]);practice->attacked=true;
            game_notice(g,"Drew existing water into a light projectile.");
        } else if (i->op == OP_EMIT) {
            Element element = (Element)i->args[0];
            int needed = element == NONE ? 1 : (element == COLD || element == CHARGE ? 4 : 2);
            if (spell_rank(g) < needed)
                return runtime_error(e, "This projectile element is locked at your rank");
            if (i->args[1] > spell_rank(g) * 2)
                return runtime_error(e, "Emission power exceeds rank");
            if (!pay(g, practice, element == NONE ? i->args[1] : 3 + i->args[1] * 2, e))
                return false;
            float bonus = practice->branch == 1 ? practice->mastery : 0;
            game_shoot(g, element,
                       fminf(spell_rank(g) * 6, i->args[1] * 3 + bonus), i->args[2]);
            practice->attacked = true;
        } else if (i->op == OP_TRAVEL) {
            if (!travel_cast(g, practice, (TravelSpell)i->args[0], e))
                return false;
        } else if (i->op == OP_MEND) {
            if (spell_rank(g) < 2)
                return runtime_error(e, "Mending requires rank 2");
            float heal_cap=g->mode==STORY?10*glyph_rank(g)->heal_cap:spell_rank(g)*5;
            if (i->args[0] < 1 || i->args[0] > heal_cap)
                return runtime_error(e, "Mending exceeds rank");
            if (!pay(g, practice, g->mode==STORY?(spell_rank(g)<4?3:4):2+ceilf(i->args[0]*.7f), e))
                return false;
            float bonus = practice->branch == 2 ? practice->mastery : 0;
            sound_emit(g,LEAF_CUE_HEAL,g->hero.body.pos,.68f,false);
            g->hero.hp = fminf(100, g->hero.hp + fminf(heal_cap,i->args[0]+bonus));
            practice->supported = true;
        } else if (i->op == OP_WARD) {
            if (spell_rank(g) < 3)
                return runtime_error(e, "Wards require rank 3");
            if (i->args[0] < 1 || i->args[0] > 5 || i->args[0] > spell_rank(g))
                return runtime_error(e, "Ward duration exceeds rank");
            if (!pay(g, practice, g->mode==STORY?4:2+i->args[0], e))
                return false;
            float bonus = practice->branch == 2 ? practice->mastery * .2f : 0;
            sound_emit(g,LEAF_CUE_WARD,g->hero.body.pos,.68f,false);
            g->hero.ward_until = g->time + fminf(i->args[0],g->mode==STORY?(spell_rank(g)==5?2.6f:1.65f):6) + bonus;
            practice->supported = true;
        } else
            return runtime_error(e, "Invalid Mandala bytecode");
    }
    return (echo_depth == 0 && call_depth == 0 && !warp_open) || runtime_error(e, "Unclosed echo, warp or word call");
}
static bool mandala_run(Game *g,const Spell *s,CastPractice *practice,SpellError *e,SpellRecovery *recovery){
    ValueArena arena={.last_field=-1,.recovery=recovery};bool ok=mandala_execute(g,s,practice,e,&arena);
    if(!ok)recovery_fault(recovery,arena.statement,false,arena.statement_op,e);
    for(int k=0;k<arena.list_count;k++)free(arena.lists[k]);
    return ok;
}
static bool cast_transaction(const Game *game, Game *destination, const Spell *s, SpellError *e,
                             SpellPreview *preview,SpellRecovery *recovery) {
    *e = (SpellError){0};
    if(recovery){recovery->fault_event=0;recovery->recoverable=false;recovery->pending_ink=0;}
    if (preview)
        *preview = (SpellPreview){0};
    if (!s || !school_valid(s->school) || s->count > SPELL_MAX_OPS || s->count<0)
        return runtime_error(e, "Invalid spell program");
    if(spell_is_library(s)){
        if(preview){snprintf(preview->notice,sizeof preview->notice,"Definition page: archive it to reuse its functions");return true;}
        if(spell_rank(game)<3)return runtime_error(e,"Reusable definitions require rank 3");
        if(destination)game_notice(destination,"Definition page ready to archive.");
        return true;
    }
    if(s->count<1)return runtime_error(e,"Invalid spell program");
    /* The source public-cast law is triggered at valid cast initiation, even
       if the VM subsequently blots. Restarts are the same cast, not another
       public offense. Ghost previews never charge reputation. */
    if(destination&&(!recovery||!recovery->attempts))
        community_source_public_magic(destination,destination->hero.body.pos);
    /* Transactional native spell execution: no partial Ink or field mutation on failure. */
    Game trial = *game;
    trial.hero.school = s->school;
    CastPractice practice = {.school = s->school, .branch = trial.hero.specialization[s->school]};
    if (practice.branch >= 1 && practice.branch <= 3)
        practice.mastery = (int)clampf(trial.hero.skill_tier[s->school][practice.branch - 1], 0,
                                     clampf(spell_rank(&trial) - 2, 0, 3));
    bool threat = game->mode == STORY && magic_combat_threat(&trial);
    bool ok = true;
    if (s->school == LOOM&&!s->programmable_loom) {
        ValueArena arena={.recovery=recovery,.last_field=-1};
        for (int k=0;k<s->count&&ok;k++){
            uint32_t event;const SpellRestartDecision *choice=restart_event(&arena,&event);
            if(choice)continue;
            ok=loom_run(&trial,&s->ops[k],&practice,e);
            if(!ok)recovery_fault(recovery,event,false,s->ops[k].op,e);
        }
    } else ok=mandala_run(&trial,s,&practice,e,recovery);
    if(!ok){if(recovery)recovery->pending_ink=fmaxf(0,game->hero.ink-trial.hero.ink);return false;}
    if (practice.paid_words > 0) {
        if(trial.mode==STORY)trial.glyph_clock.ready_at=trial.time+magic_cast_recovery(&trial);
        trial.hero.school_xp[s->school]++;
        bool matching = practice.branch > 0 && practice.branch <= 3;
        if (practice.branch == 1)
            matching = s->school == LOOM ? practice.woven : practice.attacked;
        if (practice.branch == 2)
            matching = s->school == LOOM ? practice.woven && practice.moving : practice.supported;
        if(source_magic(&trial)&&s->school==LOOM&&(practice.branch==1||practice.branch==2)){
            bool changed=memcmp(trial.fields,game->fields,sizeof trial.fields)!=0;
            bool active=false,moving=false;
            for(int j=0;j<MAX_FIELDS;j++)if(trial.fields[j].active){active=true;if(trial.fields[j].speed>0)moving=true;break;}
            matching=changed&&active&&(practice.branch==1||moving);
        }
        if (threat && matching) {
            uint8_t *xp = &trial.hero.skill_practice[s->school][practice.branch - 1];
            if (*xp < 10 && (++*xp == 4 || *xp == 10))
                game_notice(&trial, "Practice earned a point for this school.");
        }
    }
    if (preview) {
        preview->ink_cost = fmaxf(0, game->hero.ink - trial.hero.ink);
        preview->paid_words = practice.paid_words;
        if (strcmp(game->notice, trial.notice))
            snprintf(preview->notice, sizeof preview->notice, "%s", trial.notice);
    }
    if (destination) {
        *destination = trial;
        sound_emit(destination,s->school==LOOM?LEAF_CUE_WIND:LEAF_CUE_CAST,destination->hero.body.pos,.48f,false);
        game_burst(destination, vadd(destination->hero.body.pos, V3(0, .9f, 0)),
                   s->school == LOOM ? RGB(.37f, .90f, .75f) : RGB(.98f, .75f, .25f), 16);
        deeds_note(destination, DEED_EVENT_CAST, 0);
    }
    return true;
}
bool spell_cast(Game *game, const Spell *spell, SpellError *e) {
    bool ok=cast_transaction(game,game,spell,e,NULL,NULL);
    if(ok){game->foe_spell_seen_until=game->time+.7f;if(trial_active(game))++game->duel_stats.casts;}
    return ok;
}
bool spell_cast_recoverable(Game *game,const Spell *spell,SpellRecovery *state,SpellError *e){
    if(!state)return spell_cast(game,spell,e);
    bool ok=cast_transaction(game,game,spell,e,NULL,state);
    if(ok){game->foe_spell_seen_until=game->time+.7f;if(trial_active(game))++game->duel_stats.casts;}
    return ok;
}
bool spell_preview(const Game *game, const Spell *spell, SpellPreview *preview, SpellError *e) {
    return cast_transaction(game, NULL, spell, e, preview,NULL);
}

const char *spell_recipe(School school, int n) {
    static const char *const mandala[] = {
        "inscribe MoonBolt\nsend ink with 1 across 16",
        "inscribe Mend\nrestore 5",
        "inscribe Lantern\nradiance of nearest-lantern becomes 1",
        "inscribe Weight\nmass of nearest-foe rises by 2",
        "inscribe Judgment\nwhen health of nearest-foe below 6\n  health of nearest-foe falls by 5\nend",
        "inscribe Ward\nshelter 1"};
    static const char *const loom[] = {
        "warp 2 2 2\nthread wind\nform disc\nflow orbit 1\nhold 1\nbind",
        "warp 3 3 3\nthread ink\nform disc\nflow orbit 3\nhold 3\nbind\ndye ink fire",
        "warp 1 1 2\nthread wind\nform disc\nflow jet 1\nhold 1\nslide 8\nbind",
        "dye wind fire",
        "shift 3 45",
        "cut"};
    return school == LOOM ? loom[(unsigned)n % 6] : mandala[(unsigned)n % 6];
}

const SpellPattern *spell_pattern(int index) {
    static const SpellPattern patterns[] = {
        {"Moonlance", "Mark a foe, then strike through its guard.",
         "inscribe Moonlance\nsignature of nearest-foe becomes 1\nhealth of nearest-foe falls by 5"},
        {"Rainglass", "Drench, freeze and shatter the nearest foe.",
         "inscribe Rainglass\nwetness of nearest-foe becomes 1\nfrost-state of nearest-foe becomes 1\nfracture of nearest-foe becomes 1"},
        {"Thunder Bath", "Soak foes, then conduct lightning through them.",
         "inscribe ThunderBath\nwetness of all-foes becomes 1\nconduction of all-foes becomes 1"},
        {"Hearth Ward", "Raise a ward, then restore hearts.",
         "inscribe HearthWard\nshelter 1\nrestore 5"},
        {"Ember Veil", "Ignite, then release scalding steam.",
         "inscribe EmberVeil\nheat of nearest-foe becomes 1\nwetness of nearest-foe becomes 1"},
        {"Wind Compass", "Leap with Windstep, then reveal nearby secrets.",
         "inscribe WindCompass\nwalk windstep\nwalk seekpath"}
    };
    return index >= 0 && index < (int)(sizeof patterns / sizeof *patterns) ? &patterns[index] : NULL;
}
static bool page_name_valid(const char *name) {
    size_t len = name ? strlen(name) : 0;
    if (!len || len > 24)
        return false;
    bool letter_or_digit = false;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (isalnum(c))
            letter_or_digit = true;
        else if (c != ' ' && c != '-' && c != '_')
            return false;
    }
    return letter_or_digit;
}
static bool page_name_equal(const char *a, const char *b) {
    while (*a && *b)
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++))
            return false;
    return *a == *b;
}
int spell_page_put(Hero *h, const char *name, School school, const char *source, bool replace,
                   SpellError *e) {
    Spell s;
    *e = (SpellError){0};
    if (!page_name_valid(name)) {
        runtime_error(e, "Name the spell with 1-24 letters, numbers, spaces, hyphens or underscores");
        return -1;
    }
    if (!source || !school_valid(school)) {
        runtime_error(e, "Invalid spell language or source");
        return -1;
    }
    if (!spell_compile_with_library(h,school, source, &s, e))
        return -1;
    int open = -1;
    for (int i = 0; i < SPELL_PAGE_COUNT; ++i) {
        if (!h->spell_page_names[i][0]) {
            if (open < 0)
                open = i;
        } else if (page_name_equal(name, h->spell_page_names[i])) {
            if (!replace && (h->spell_page_school[i] != school || strcmp(source, h->spell_pages[i]))) {
                runtime_error(e, "That name is already used; confirm replacement");
                return -1;
            }
            open = i;
            break;
        }
    }
    if (open < 0) {
        runtime_error(e, "All 16 archive pages are occupied");
        return -1;
    }
    memmove(h->spell_page_names[open], name, strlen(name) + 1);
    memmove(h->spell_pages[open], source, strlen(source) + 1);
    h->spell_page_school[open] = (uint8_t)school;
    return open;
}
bool spell_page_remove(Hero *h, int index) {
    if (index < 0 || index >= SPELL_PAGE_COUNT || !h->spell_page_names[index][0])
        return false;
    h->spell_page_names[index][0] = 0;
    h->spell_pages[index][0] = 0;
    h->spell_page_school[index] = MANDALA;
    return true;
}
bool spell_slot_put(Hero *h, int slot, School school, const char *source, SpellError *e) {
    *e = (SpellError){0};
    if (slot < 0 || slot >= SPELL_SLOT_COUNT || !source || !school_valid(school))
        return runtime_error(e, "Invalid spell slot");
    Spell s;
    if (*source && !spell_compile_with_library(h,school, source, &s, e))
        return false;
    memmove(h->spell_slots[slot], source, strlen(source) + 1);
    h->spell_slot_school[slot] = (uint8_t)school;
    return true;
}

void magic_teach_slots(Game *g) {
    static const struct {
        int rank, slot;
        School school;
        const char *source;
    } lessons[] = {
        {1, 0, MANDALA, "inscribe Lantern\nradiance of nearest-lantern becomes 1"},
        {1, 2, LOOM, "warp 1 1 2 thread wind form disc flow jet 1 hold 1 slide 8 bind"},
        {3, 1, MANDALA, "inscribe Sprout\ngrowth of nearest-sprout becomes 1"},
        {2, 3, LOOM, "warp 0 2 2 thread wind form disc flow repel 2 hold 2 bind"},
        {3, 4, MANDALA, "inscribe Mending\nmending of self becomes 1"}
    };
    if (g->mode != STORY||source_accord_magic(g))
        return;
    for (size_t k = 0; k < sizeof lessons / sizeof *lessons; ++k) {
        int slot = lessons[k].slot;
        int needed=lessons[k].rank;
        if(g->pilgrimage.enabled&&!g->pilgrimage.accord&&!g->pilgrimage.witness&&(slot==1||slot==4))needed=2;
        if (spell_rank(g) >= needed && !g->hero.spell_slots[slot][0]) {
            SpellError e;
            spell_slot_put(&g->hero, slot, lessons[k].school, !source_magic(g)&&slot==4?"inscribe Mending\nmending of self becomes 5":lessons[k].source, &e);
        }
    }
}

static uint32_t share_hash(const char *s) {
    uint32_t h = 2166136261u;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h;
}
bool spell_share_encode(School school, const char *source, char out[SPELL_MAX_SOURCE + 32]) {
    if (strlen(source) >= SPELL_MAX_SOURCE)
        return false;
    snprintf(out, SPELL_MAX_SOURCE + 32, "%s%08x:%s",
             school == LOOM ? "LOOM1:" : "ASL1:", share_hash(source), source);
    return true;
}
bool spell_share_decode(const char *code, School *school, char out[SPELL_MAX_SOURCE]) {
    const char *p;
    if (!strncmp(code, "LOOM1:", 6)) {
        *school = LOOM;
        p = code + 6;
    } else if (!strncmp(code, "ASL1:", 5)) {
        *school = MANDALA;
        p = code + 5;
    } else {
        return false;
    }
    if (strlen(p) < 9 || p[8] != ':')
        return false;
    char hash[9];
    memcpy(hash, p, 8);
    hash[8] = 0;
    char *end;
    unsigned long value = strtoul(hash, &end, 16);
    if (*end || strlen(p + 9) >= SPELL_MAX_SOURCE || share_hash(p + 9) != (uint32_t)value)
        return false;
    snprintf(out, SPELL_MAX_SOURCE, "%s", p + 9);
    return true;
}
