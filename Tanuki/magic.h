#ifndef TANUKI_MAGIC_H
#define TANUKI_MAGIC_H
#include "world.h"
#define SPELL_MAX_OPS 64
#define SPELL_MAX_SOURCE GAME_SPELL_SOURCE
#define SPELL_PAGE_COUNT 16
#define SPELL_SLOT_COUNT 5
typedef enum {
    OP_BIND,
    OP_DYE,
    OP_SHIFT,
    OP_TURN,
    OP_CAST_OFF,
    OP_CUT,
    OP_REWRITE,
    OP_DRAFT,
    OP_CONJURE_STORM,
    OP_COMMIT,
    OP_INSPECT,
    OP_IF,
    OP_EMIT,
    OP_LAY,
    OP_SHOVE,
    OP_CLOSE_GAPE,
    OP_ECHO,
    OP_END_ECHO,
    OP_WORD,
    OP_CALL,
    OP_RETURN,
    OP_MEND,
    OP_WARD,
    OP_TRAVEL,
    OP_LET,
    OP_REPEAT,
    OP_END_REPEAT,
    OP_CONJURE_BOULDER, OP_EACH, OP_END_EACH, OP_WHILE, OP_END_WHILE, OP_JUMP, OP_REPORT, OP_DRAW_WATER, OP_HUM, OP_CAPTURE_REF, OP_CAPTURE_VALUE, OP_EACH_VALUE, OP_END_EACH_VALUE, OP_PERFORM,
    OP_WARP_BEGIN, OP_WARP_THREAD, OP_WARP_FORM, OP_WARP_FLOW, OP_WARP_HOLD, OP_WARP_SLIDE, OP_WARP_BIND
} SpellOp;
typedef enum {
    SUB_SELF,
    SUB_FOE,
    SUB_AIR,
    SUB_OBJECT,
    SUB_LANTERN,
    SUB_SPROUT,
    SUB_ALL_FOES,
    SUB_WISP,
    SUB_ALL_LANTERNS,
    SUB_ALL_SPROUTS,
    SUB_ALL_OBJECTS,
    SUB_ALL_WISPS, SUB_CURRENT, SUB_WEAKEST, SUB_STRONGEST, SUB_NATURAL, SUB_ALL_NATURAL, SUB_NEAREST_WET, SUB_ALL_WET, SUB_NEAREST_FROZEN, SUB_ALL_FROZEN, SUB_NEAREST_STUNNED, SUB_TREE, SUB_ALL_TREES, SUB_MOTH, SUB_ALL_MOTHS, SUB_REF_FIRST=64
} Subject;
typedef enum {
    PROP_HEALTH,
    PROP_INK,
    PROP_WIND,
    PROP_TEMPERATURE,
    PROP_HUMIDITY,
    PROP_GRAVITY,
    PROP_MASS,
    PROP_FRICTION,
    PROP_MOMENTUM,
    PROP_LIT,
    PROP_GROWTH,
    PROP_PRESSURE,
    PROP_HARMONY,
    PROP_WETNESS,
    PROP_HEAT,
    PROP_ROOTING,
    PROP_SIGNATURE,
    PROP_FROST,
    PROP_FRACTURE,
    PROP_CONDUCTION,
    PROP_LIFT,
    PROP_IMPULSE,
    PROP_PULSE,
    PROP_PROTECTION,
    PROP_REFLECTION,
    PROP_MENDING,
    PROP_MATERIAL_STATE,
    PROP_RANGE,
    PROP_WINDUP,
    PROP_VORTICITY,
    PROP_COLOR,
    PROP_PIGMENTS,
    PROP_HEART_LIMIT,
    PROP_AMBIENT_PRESSURE,
    PROP_AMBIENT_HUMIDITY,
    PROP_AMBIENT_TEMPERATURE,
    PROP_AMBIENT_SHEAR,
    PROP_HEIGHT,
    PROP_VORTEX_ACTIVE, PROP_WATER_DEPTH, PROP_CURRENT_SPEED, PROP_WATER_NEAR, PROP_SIDE_MOMENTUM, PROP_BUOYANCY, PROP_INTEGRITY, PROP_TEMPEST, PROP_MONSOON, PROP_GUARD_STATE, PROP_PIERCING, PROP_CHAIN, PROP_FLARE,
    PROP_GRAVITY_PERCENT, PROP_MASS_PERCENT, PROP_FRICTION_PERCENT,
    PROP_HUMIDITY_PERCENT, PROP_AMBIENT_HUMIDITY_PERCENT, PROP_AIR_PRESSURE,
    PROP_AIR_TEMPERATURE, PROP_AIR_SHEAR, PROP_RADIAL_MOMENTUM, PROP_LIFT_MOMENTUM,
    PROP_FIELD_COUNT, PROP_FIELD_RADIUS, PROP_FIELD_HEIGHT, PROP_FIELD_POWER, PROP_FIELD_LIFE, PROP_FIELD_SPEED, PROP_FIELD_YAW, PROP_FIELD_ELEMENT, PROP_FIELD_ENERGY, PROP_FIELD_SHAPE, PROP_FIELD_FLOW
} Property;
typedef enum { TRAVEL_TIDEWALK, TRAVEL_WINDSTEP, TRAVEL_SEEKPATH } TravelSpell;
#define TRAVEL_CACHE_COUNT 7
typedef struct {
    const char *name, *hint;
    float x, z;
} TravelCache;
extern const TravelCache magic_travel_caches[TRAVEL_CACHE_COUNT];
bool magic_travel_master(const Game *g);
bool magic_travel_tide(const Game *g);
bool magic_travel_wind(const Game *g);
bool magic_travel_blocks(const Game *g,Vec3 from,Vec3 to,float next_y,bool grounded,bool jumping);
float magic_travel_jump(const Game *game);
void magic_travel_glide(Game *game, bool jump_held, float dt);
void magic_travel_safe_restore(Game *game);
bool magic_travel_land(Game *game, Vec3 previous);
typedef enum { SET, ADD, SUBTRACT } Rewrite;
typedef enum { LESS, GREATER, EQUAL, LEQ, GEQ, NEQ } Comparison;
#define EXPR_MAX 24
#define SPELL_LOCALS 12
#define SPELL_REVISIONS 8
#define SPELL_REFS 12
#define SPELL_WORDS 8
#define SPELL_FUNCTIONS 8
#define FUNCTION_PARAMS 3
typedef enum {
    EX_LITERAL, EX_LOCAL, EX_READ, EX_ADD, EX_SUB, EX_MUL, EX_DIV,
    EX_ABS, EX_SQRT, EX_FLOOR, EX_ROUND, EX_MOD, EX_MIN, EX_MAX,
    EX_LESS, EX_GREATER, EX_EQUAL, EX_LEQ, EX_GEQ, EX_NEQ,
    EX_COUNT, EX_TOTAL, EX_LOWEST, EX_HIGHEST, EX_SKIP_FALSE, EX_SKIP_TRUE, EX_PARAM, EX_FUNCTION,
    EX_ANY_OF, EX_ALL_OF, EX_COUNT_IF, EX_SUM_OF, EX_FOLD_OF,
    EX_MAKE_LIST, EX_RANGE, EX_LENGTH, EX_FIRST, EX_LAST, EX_NTH, EX_REST, EX_TAKE, EX_DROP,
    EX_REVERSE, EX_APPEND, EX_CONS, EX_EMPTY, EX_MEMBER, EX_SUM, EX_MAP, EX_FILTER,
    EX_FIND, EX_ANY, EX_ALL, EX_FOLD, EX_SORT, EX_FN_VALUE, EX_INVOKE, EX_NOTHING,
    EX_SUBJECTS, EX_REF_VALUE, EX_VALUE_OF, EX_NOT, EX_EVEN, EX_ODD, EX_ZERO,
    EX_BRANCH_FALSE, EX_EXPR_JUMP, EX_CLOSURE, EX_FREE, EX_EFFECT_VALUE, EX_MAKE_PAGE, EX_HAS_FIELD, EX_IS_KIND, EX_NEAREST_FIELD, EX_LAST_FIELD
} ExpressionOp;
typedef struct {
    uint8_t op, subject, property, local;
    float value;
} ExpressionWord;
typedef struct {
    uint8_t count;
    ExpressionWord words[EXPR_MAX];
} Expression;
typedef struct {
    SpellOp op;
    Field field;
    Subject target;
    Property property;
    Rewrite rewrite;
    Comparison compare;
    float args[3];
    int skip;
    Expression expressions[3];
} Instruction;
typedef struct {
    char name[24], params[FUNCTION_PARAMS][24];
    uint8_t arity, capture_count;
    int8_t parent;
    bool anonymous;
    struct {char name[24];uint8_t kind,index;} captures[SPELL_LOCALS];
    Expression body;
} NumericFunction;
typedef struct {
    School school;
    int count;
    Instruction ops[SPELL_MAX_OPS];
    char name[48];
    int local_count;
    char local_names[SPELL_LOCALS][24];
    int ref_count;
    char ref_names[SPELL_REFS][24];
    int revision_count;
    char revision_names[SPELL_REVISIONS][24];
    int word_count;
    char word_names[SPELL_WORDS][24];
    int word_entry[SPELL_WORDS];
    uint8_t word_parameter[SPELL_WORDS], word_arity[SPELL_WORDS];
    uint8_t function_count, function_building;
    bool programmable_loom;
    NumericFunction functions[SPELL_FUNCTIONS];
} Spell;
typedef struct {
    int line, column;
    char message[144];
} SpellError;
/* Each school persists three branch tiers and practice counters independently. */
typedef enum {
    SKILL_INVALID,
    SKILL_LEARNED,
    SKILL_PREREQUISITE,
    SKILL_RANK_LOCKED,
    SKILL_PRACTICE_LOCKED,
    SKILL_POINTS_LOCKED,
    SKILL_AVAILABLE
} SkillState;
typedef struct {
    const char *name;
    int capacity,paid_budget,shot_cap,damage_cap,heal_cap;
    float reach,windup,recovery,combat_regen;
} GlyphRank;
const GlyphRank *magic_rank_data(int rank);
const char *magic_rank_name(const Game *game);
unsigned magic_progression_score(const Game *game);
void magic_progression_step(Game *game);
void magic_promote(Game *game,int rank);
float magic_ink_regen_rate(const Game *game,bool combat);
bool magic_combat_threat(const Game *game);
float magic_cooldown_remaining(const Game *game);
bool magic_supply_ready(const Game *game);
void magic_supply_used(Game *game);
float magic_cast_windup(const Game *game);
float magic_cast_windup_for(const Game *game,School school);
float magic_cast_recovery(const Game *game);
const char *magic_skill_name(School school, int branch, int tier);
int magic_skill_points(const Game *game, School school);
SkillState magic_skill_state(const Game *game, School school, int branch, int tier);
bool magic_skill_unlock(Game *game, School school, int branch, int tier);
bool magic_protect_at(Game *g,Creature *attacker,Vec3 source,float radius);
bool magic_protect(Game *game, Creature *attacker);
void magic_atmosphere_refresh(Game *game);
void magic_teach_slots(Game *game);
bool magic_specialize(Game *game, School school, int branch);
int spell_page_put(Hero *hero, const char *name, School school, const char *source,
                   bool replace, SpellError *error);
bool spell_page_remove(Hero *hero, int index);
bool spell_slot_put(Hero *hero, int slot, School school, const char *source, SpellError *error);
typedef struct {
    const char *name, *description, *source;
} SpellPattern;
const SpellPattern *spell_pattern(int index);
bool spell_loom_preview_spec(const char *source, Field *preview);
bool spell_compile(School school, const char *source, Spell *out, SpellError *err);
bool spell_is_library(const Spell *spell);
bool spell_compile_with_library(const Hero *hero,School school,const char *source,Spell *out,SpellError *err);
bool spell_cast(Game *game, const Spell *spell, SpellError *err);
typedef enum { SPELL_RETRY, SPELL_SKIP, SPELL_SUBSTITUTE_NUMBER, SPELL_SUBSTITUTE_SELF } SpellRestart;
typedef struct {uint32_t event;uint8_t choice;float value;} SpellRestartDecision;
typedef struct {
    SpellRestartDecision decisions[32];
    uint32_t fault_event;
    uint8_t count,attempts,fault_op;
    bool expression,recoverable;
    float pending_ink;
    char message[144];
} SpellRecovery;
bool spell_cast_recoverable(Game *game,const Spell *spell,SpellRecovery *state,SpellError *err);
bool spell_recovery_choose(SpellRecovery *state,SpellRestart choice,float value);
bool spell_repair_source(School school,const char *source,char repaired[SPELL_MAX_SOURCE]);
typedef struct {
    float ink_cost;
    int paid_words;
    char notice[160];
} SpellPreview;
bool spell_preview(const Game *game, const Spell *spell, SpellPreview *preview, SpellError *err);
const char *spell_recipe(School school, int index);
bool spell_share_encode(School school, const char *source, char out[SPELL_MAX_SOURCE + 32]);
bool spell_share_decode(const char *code, School *school, char out[SPELL_MAX_SOURCE]);
#endif
