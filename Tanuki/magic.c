#include "landmarks.h"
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
static bool target_prop(Lexer *l, Instruction *i) {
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
                                        "air-temperature", "air-shear", "radial-momentum", "lift-momentum"};
    int t = subject_word(l);
    if (t < 0 || !need(l, "."))
        return false;
    static const struct {
        const char *name;
        Property p;
    } aliases[] = {{"radiance", PROP_LIT},
                   {"vigor", PROP_HEALTH},
                   {"ink-level", PROP_INK},
                   {"wind-shear", PROP_WIND},
                   {"inertial-mass", PROP_MASS}, {"wind-material", PROP_MATERIAL_STATE}};
    for (unsigned k = 0; k < sizeof aliases / sizeof *aliases; k++)
        if (eat(l, aliases[k].name)) {
            i->target = (Subject)t;
            i->property = aliases[k].p;
            return true;
        }
    int p = enumword(l, props, sizeof props / sizeof *props);
    if (p < 0)
        return false;
    i->target = (Subject)t;
    i->property = (Property)p;
    return true;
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
                int k = local_word(l, s);
                if (k < 0)
                    return fail(l, "Expected a number, local or world query");
                next(l);
                if (!append_expr(l, e, (ExpressionWord){.op = EX_LOCAL, .local = k}))
                    return false;
            }
        }
    }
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
static bool mandala_block(Lexer *l, Spell *s, int depth) {
    if (depth > 6)
        return fail(l, "Nesting limit exceeded");
    if (!need(l, "{"))
        return false;
    while (l->word[0] && !is(l, "}") && !l->bad) {
        if(eat(l,"capture")){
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
                s->local_count >= SPELL_LOCALS || ref_index(s,l->word)>=0)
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
            i->args[0] = number(l, 1, 12, true);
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
static bool compile_seal_or_loom(School school, const char *src, Spell *out, SpellError *err) {
    *err = (SpellError){0};
    *out = (Spell){.school = school};
    if (!src || (school != MANDALA && school != LOOM)) {
        snprintf(err->message, sizeof err->message, "Invalid spell language or source");
        return false;
    }
    Lexer l = {.p = src, .line = 1, .col = 1, .err = err,.program=out};
    next(&l);
    if (school == LOOM) {
        snprintf(out->name, sizeof out->name, "Loom");
        return compile_loom(&l, out, NULL);
    }
    if (!need(&l, "seal"))
        return false;
    if (!is(&l, "{")) {
        if (!isalpha((unsigned char)l.word[0]))
            return fail(&l, "Name a seal");
        snprintf(out->name, sizeof out->name, "%.47s", l.word);
        next(&l);
    } else
        snprintf(out->name, sizeof out->name, "Mandala");
    return mandala_block(&l, out, 0) && (!l.word[0] || fail(&l, "Unexpected text after seal")) &&
           (out->count > 0 || fail(&l, "The seal is empty"));
}
bool spell_compile(School school,const char *src,Spell *out,SpellError *err) {
    if(!src||strlen(src)>=SPELL_MAX_SOURCE) {
        *out=(Spell){.school=school};*err=(SpellError){0};
        snprintf(err->message,sizeof err->message,"Source exceeds 2047 bytes or is absent");return false;
    }
    if(school!=MANDALA||mandala_legacy(src))return compile_seal_or_loom(school,src,out,err);
    MandalaLowered lowered;
    if(!mandala_lower(src,&lowered,err)){*out=(Spell){.school=school};return false;}
    bool ok=compile_seal_or_loom(school,lowered.text,out,err);
    if(!ok)mandala_remap_error(src,&lowered,err);
    return ok;
}
static bool runtime_error(SpellError *e, const char *s) {
    snprintf(e->message, sizeof e->message, "%s", s);
    return false;
}
static bool school_valid(School school) {
    return school == MANDALA || school == LOOM;
}
static bool source_magic(const Game *g){return g->terrain&&g->terrain->reference_grid&&g->mode==STORY;}
static bool skill_sandbox(const Game *game) {
    return game->mode != STORY;
}
static int spell_rank(const Game *game) {
    return skill_sandbox(game) ? 5 : (int)clampf(game->hero.rank, 1, 5);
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
    if(g->mode!=STORY||rank<=g->hero.rank||rank>5)return;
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
    if(g->mode!=STORY)return;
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
    if(g->mode!=STORY)return .35f+gear;
    if(combat){
        if(g->glyph_clock.paid&&g->time-g->glyph_clock.spent_at<1.5f)return 0;
        return glyph_rank(g)->combat_regen+fminf(.08f,gear);
    }
    return .40f+fminf(.18f,gear);
}
float magic_cooldown_remaining(const Game *g){return g->mode==STORY?fmaxf(0,g->glyph_clock.ready_at-g->time):0;}
bool magic_supply_ready(const Game *g){return g->mode!=STORY||g->time>=g->glyph_clock.supply_at;}
void magic_supply_used(Game *g){if(g->mode==STORY)g->glyph_clock.supply_at=g->time+1.25f;}
const char *magic_rank_name(const Game *game) {
    return glyph_rank(game)->name;
}
float magic_cast_windup_for(const Game *game,School school) {
    const Hero *h = &game->hero;
    int storm = school == MANDALA && h->specialization[MANDALA] == 1 ?
                    (int)clampf(h->skill_tier[MANDALA][0], 0, fmaxf(0,spell_rank(game)-2)) : 0;
    return game->mode == STORY ? glyph_rank(game)->windup * (1 - .04f * storm) : 0;
}
float magic_cast_windup(const Game *game){return magic_cast_windup_for(game,game->hero.school);}
float magic_cast_recovery(const Game *game) {
    return game->mode == STORY ? glyph_rank(game)->recovery : 0;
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
    if (g->mode == STORY && practice->paid_words >= glyph_rank(g)->paid_budget)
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
    weave_begin(g,f,spell_rank(g));g->field_dose_time[f-g->fields]=0;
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
static bool loom_run(Game *g, const Instruction *i, CastPractice *practice, SpellError *e) {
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
        g->field_dose_time[slot-g->fields]=0;
        practice->woven = true;
        practice->moving |= f.speed > 0;
        game_notice(g, ink ? "Wove an arcane field." : "Borrowed the natural wind.");
        return true;
    }
    Field *f = nearest_field(g);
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
        float duration=ink?3:patch>=0?g->doses[patch].life:borrowed;
        if (patch >= 0)
            g->doses[patch].life = 0;
        field_deposit_matter(g,f,element,duration);
        return true;
    }
    if (i->op == OP_CUT) {
        f->active=false;g->weave_runtime[f-g->fields].initialized=false;g->field_dose_time[f-g->fields]=0;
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
        if(p==PROP_RADIAL_MOMENTUM||p==PROP_LIFT_MOMENTUM) value=kinetic_read(g,b,false,p==PROP_LIFT_MOMENTUM);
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
            body_override(b,field,base*new*.01f,seconds);
        }else if(b){
            if(p==PROP_LIFT_MOMENTUM)kinetic_set(g,b,new,false,true);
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
        sound_emit(g,LEAF_CUE_HEAL,h->body.pos,.68f,false);
        h->hp = fminf(trial_active(g)?g->trial.health_limit:100, h->hp + (source_magic(g)?100.f*glyph_rank(g)->heal_cap/source_hero_hearts(g):new));
        return true;
    }
    if (p == PROP_PROTECTION || p == PROP_REFLECTION) {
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
                elemental_mark(g,c);game_burst(g,c->body.pos,RGB(.95f,.73f,.30f),12);return true;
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
static bool evaluate(Game *g, const Expression *x, const float *locals, const bool *defined,
                     Candidate current,const SubjectRef refs[SPELL_REFS],float *out, SpellError *err) {
    float stack[EXPR_MAX];
    int count = 0;
    for (int i = 0; i < x->count; i++) {
        ExpressionWord w = x->words[i];
        float v = 0;
        switch (w.op) {
        case EX_SKIP_FALSE: case EX_SKIP_TRUE:
            if (count < 1 || w.local <= i || w.local > x->count)
                return runtime_error(err, "Bad expression branch");
            if ((stack[count-1] != 0) == (w.op == EX_SKIP_TRUE))
                i = w.local - 1;
            else
                --count;
            continue;
        case EX_LITERAL:
            v = w.value;
            break;
        case EX_LOCAL:
            if (w.local >= SPELL_LOCALS || !defined[w.local])
                return runtime_error(err, "Local has not been assigned");
            v = locals[w.local];
            break;
        case EX_READ: {
            PropertyRef p=referenced_property(g,(Subject)w.subject,(Property)w.property,current,refs);
            if (!p.valid)
                return runtime_error(err, "Cannot read missing property");
            v = p.value;
            break;
        }
        case EX_COUNT: case EX_TOTAL: case EX_LOWEST: case EX_HIGHEST: {
            Candidate available[ASL_GROUP_LIMIT + 1];
            int n = candidates(g, (Subject)w.subject, available);
            if (n > ASL_GROUP_LIMIT)
                return runtime_error(err, "A query may read at most twelve subjects");
            if (w.op == EX_COUNT) {
                v = (float)n;
                break;
            }
            if (!n && w.op != EX_TOTAL)
                return runtime_error(err, "Lowest/highest require a nonempty group");
            for (int k = 0; k < n; ++k) {
                PropertyRef p = property(g, (Subject)w.subject, (Property)w.property,
                                         available[k].creature, available[k].object);
                if (!p.valid)
                    return runtime_error(err, "A subject has no such property");
                if (w.op == EX_TOTAL)
                    v += p.value;
                else if (!k || (w.op == EX_LOWEST ? p.value < v : p.value > v))
                    v = p.value;
            }
            break;
        }
        case EX_ABS: case EX_SQRT: case EX_FLOOR: case EX_ROUND:
            if (count < 1)
                return runtime_error(err, "Bad unary expression");
            v = stack[--count];
            if (w.op == EX_SQRT && v < 0)
                return runtime_error(err, "Square root needs a non-negative value");
            v = w.op == EX_ABS ? fabsf(v) : w.op == EX_SQRT ? sqrtf(v) :
                w.op == EX_FLOOR ? floorf(v) : roundf(v);
            break;
        case EX_ADD: case EX_SUB: case EX_MUL: case EX_DIV: case EX_MOD:
        case EX_MIN: case EX_MAX:
        case EX_LESS: case EX_GREATER: case EX_EQUAL: case EX_LEQ: case EX_GEQ: case EX_NEQ: {
            if (count < 2)
                return runtime_error(err, "Bad expression stack");
            float b = stack[--count], a = stack[--count];
            if ((w.op == EX_DIV || w.op == EX_MOD) && fabsf(b) < .0001f)
                return runtime_error(err, "Division by zero");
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
            return runtime_error(err, "Invalid expression");
        }
        if (!isfinite(v) || fabsf(v) > 10000 || count >= EXPR_MAX)
            return runtime_error(err, "Expression exceeds numerical bounds");
        stack[count++] = v;
    }
    if (count != 1)
        return runtime_error(err, "Incomplete expression");
    *out = stack[0];
    return true;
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
    float values[2];
    bool defined[2];
} WordFrame;
static bool mandala_run(Game *g, const Spell *s, CastPractice *practice, SpellError *e) {
    float locals[SPELL_LOCALS] = {0};
    bool defined[SPELL_LOCALS] = {0};
    Revision revisions[SPELL_REVISIONS] = {0};
    SubjectRef refs[SPELL_REFS]={0};
    Vec3 echo_origin[MAX_ECHOES] = {0};
    int echo_visited[MAX_ECHOES], echo_depth = 0;
    WordFrame calls[SPELL_WORDS];
    int call_depth = 0;
    int loops[SPELL_MAX_OPS] = {0}, fuel = 600;
    EachFrame each[ASL_BINDING_DEPTH];
    int each_depth = 0;
    for (int pc = 0; pc < s->count; pc++) {
        if (--fuel < 0)
            return runtime_error(e, "Spell execution budget exhausted");
        Instruction instruction = s->ops[pc];
        Instruction *i = &instruction;
        Candidate current = each_depth ? each[each_depth-1].entries[each[each_depth-1].index] :
                                              (Candidate){0};
        if (i->op == OP_JUMP) {
            pc = i->skip - 1;
            continue;
        }
        if (i->op == OP_WHILE) {
            float condition;
            if (!evaluate(g, &i->expressions[0], locals, defined, current, refs, &condition, e))
                return false;
            if (condition == 0) {
                loops[pc] = 0;
                pc = i->skip - 1;
            } else if (++loops[pc] > ASL_LOOP_LIMIT)
                return runtime_error(e, "While exceeded twelve iterations");
            continue;
        }
        if (i->op == OP_END_WHILE) {
            pc = i->skip - 1;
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
        if (i->op == OP_CALL) {
            int first = (int)i->args[0], arity = (int)i->args[1];
            if (i->skip < 1 || i->skip >= pc || call_depth >= SPELL_WORDS ||
                first < 0 || arity < 0 || arity > 2 || first + arity > SPELL_LOCALS)
                return runtime_error(e, "Bad or excessive word call");
            WordFrame *call = &calls[call_depth++];
            *call = (WordFrame){.caller = pc, .first = first, .arity = arity};
            float argument[2] = {0};
            for (int k = 0; k < arity; ++k)
                if (!evaluate(g, &i->expressions[k], locals, defined, current, refs, &argument[k], e))
                    return false;
            for (int k = 0; k < arity; ++k) {
                call->values[k] = locals[first + k];
                call->defined[k] = defined[first + k];
                locals[first + k] = argument[k];
                defined[first + k] = true;
            }
            pc = i->skip - 1;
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
            if (!loops[pc])
                loops[pc] = (int)i->args[0];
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
        if(i->op==OP_CAPTURE_REF){
            int k=(int)i->args[0];if(k<0||k>=SPELL_REFS)return runtime_error(e,"Invalid subject slot");
            refs[k]=reference_capture(g,i->target,current,refs);
            if(!refs[k].valid)return runtime_error(e,"No subject within reach for this binding");
            continue;
        }
        if (i->op == OP_LET) {
            int k = (int)i->args[0];
            if (k < 0 || k >= SPELL_LOCALS ||
                !evaluate(g, &i->expressions[0], locals, defined, current, refs, &locals[k], e))
                return false;
            defined[k] = true;
            continue;
        }
        if (i->op == OP_EMIT || i->op == OP_DRAW_WATER) {
            if (!evaluate(g, &i->expressions[0], locals, defined, current, refs, &i->args[1], e) ||
                !evaluate(g, &i->expressions[1], locals, defined, current, refs, &i->args[2], e))
                return false;
            if (i->args[1] < 1 || i->args[1] > 8 || i->args[1] != floorf(i->args[1]) ||
                i->args[2] < 4 || i->args[2] > 24)
                return runtime_error(e, "Emission outside power/speed limits");
        } else if (i->expressions[0].count) {
            if (!evaluate(g, &i->expressions[0], locals, defined, current, refs, &i->args[0], e))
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
    return (echo_depth == 0 && call_depth == 0) || runtime_error(e, "Unclosed echo or word call");
}
static bool cast_transaction(const Game *game, Game *destination, const Spell *s, SpellError *e,
                             SpellPreview *preview) {
    *e = (SpellError){0};
    if (preview)
        *preview = (SpellPreview){0};
    if (!s || !school_valid(s->school) || s->count < 1 || s->count > SPELL_MAX_OPS)
        return runtime_error(e, "Invalid spell program");
    /* Transactional cast: no partial Ink charge or field mutation on failure. */
    Game trial = *game;
    trial.hero.school = s->school;
    CastPractice practice = {.school = s->school, .branch = trial.hero.specialization[s->school]};
    if (practice.branch >= 1 && practice.branch <= 3)
        practice.mastery = (int)clampf(trial.hero.skill_tier[s->school][practice.branch - 1], 0,
                                     clampf(spell_rank(&trial) - 2, 0, 3));
    bool threat = game->mode == STORY && magic_combat_threat(&trial);
    bool ok = true;
    if (s->school == LOOM) {
        for (int k = 0; k < s->count && ok; k++)
            ok = loom_run(&trial, &s->ops[k], &practice, e);
    } else
        ok = mandala_run(&trial, s, &practice, e);
    if (!ok)
        return false;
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
    bool ok=cast_transaction(game,game,spell,e,NULL);
    if(ok){game->foe_spell_seen_until=game->time+.7f;if(trial_active(game))++game->duel_stats.casts;}
    return ok;
}
bool spell_preview(const Game *game, const Spell *spell, SpellPreview *preview, SpellError *e) {
    return cast_transaction(game, NULL, spell, e, preview);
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
    if (!spell_compile(school, source, &s, e))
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
    if (*source && !spell_compile(school, source, &s, e))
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
    if (g->mode != STORY)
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
