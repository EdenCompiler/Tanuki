#include "combat.h"
#include "magic.h"
#include "encounters.h"
#include "sculpts.h"
#include "../Leaf/surface.h"
#include "bestiary.h"
#include "rivals.h"
#include "../Leaf/architecture.h"
#include "../Leaf/fxgeo.h"
#include "../Leaf/particles.h"
#include "../Leaf/forge.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    Species species;
    uint8_t count;
} Group;
typedef struct {
    Group groups[3];
} Wave;
typedef struct {
    const char *name, *description;
    unsigned waves;
    float limit;
    const Wave *order;
} Profile;

#define W1(a, n)                                                                                   \
    {                                                                                              \
        {                                                                                          \
            {                                                                                      \
                a, n                                                                               \
            }                                                                                      \
        }                                                                                          \
    }
#define W2(a, n, b, m)                                                                             \
    {                                                                                              \
        {                                                                                          \
            {a, n}, {                                                                              \
                b, m                                                                               \
            }                                                                                      \
        }                                                                                          \
    }
#define W3(a, n, b, m, c, l)                                                                       \
    {                                                                                              \
        {                                                                                          \
            {a, n}, {b, m}, {                                                                      \
                c, l                                                                               \
            }                                                                                      \
        }                                                                                          \
    }
static const Wave gauntlet[] = {W1(IMP, 2), W2(BRIAR_MAW, 1, LANTERN_MOTH, 1),
                                W2(PAPER_MANTIS, 1, IMP, 2), W2(GLASS_WISP, 1, SHELL, 1),
                                W2(OPEN_PARENTHESIS, 1, SPITTER, 1)};
static const Wave rush[] = {W1(IMP, 3), W2(SHELL, 1, SPITTER, 2), W3(DASH, 1, IMP, 2, SPITTER, 1)};
static const Wave circuit[] = {W1(RIVAL_GAMA, 1), W1(RIVAL_KON, 1), W1(RIVAL_FUKURO, 1),
                               W1(RIVAL_DARUMA, 1)};
static const Wave siege[] = {W1(IMP, 3),
                             W2(SPITTER, 2, IMP, 2),
                             W2(SHELL, 2, LANTERN_MOTH, 2),
                             W3(PAPER_MANTIS, 2, BRIAR_MAW, 1, IMP, 2),
                             W2(RIVAL_GAMA, 1, SPITTER, 2),
                             W3(GLASS_WISP, 2, DASH, 2, IMP, 1),
                             W3(SHELL, 2, PAPER_MANTIS, 2, SPITTER, 2),
                             W3(BRIAR_MAW, 2, LANTERN_MOTH, 2, DASH, 2),
                             W3(OPEN_PARENTHESIS, 1, GLASS_WISP, 2, SPITTER, 3),
                             W3(RIVAL_DARUMA, 1, OPEN_PARENTHESIS, 1, SHELL, 2)};
static const Profile profiles[TRIAL_COUNT] = {
    {"Lantern Gauntlet", "Five increasingly mixed waves.", 5, 0, gauntlet},
    {"Moon Rush", "Clear three waves in 90 seconds.", 3, 90, rush},
    {"Rival Circuit", "Face Gama, Kon, Fukuro and Daruma.", 4, 0, circuit},
    {"Endless Ink", "Survive rotating waves and every fifth Open Parenthesis.", 0, 0, NULL},
    {"Ink Siege", "Ten waves. Supplies arrive every third wave.", 10, 0, siege},
    {"Gama", "Duel the Toad Scribe.", 1, 0, &circuit[0]},
    {"Kon", "Duel the Fox Merchant.", 1, 0, &circuit[1]},
    {"Fukuro", "Duel the Owl Professor.", 1, 0, &circuit[2]},
    {"Daruma", "Duel the Wishing Doll.", 1, 0, &circuit[3]},
};
static const char *const difficulty_names[] = {"Gentle", "Normal", "Fierce"};
static const char *const phase_names[] = {"Ready",   "Fight",  "Intermission", "Round End",
                                          "Victory", "Fallen", "Time Expired"};
static const char *const medal_names[] = {"None", "Bronze", "Silver", "Gold"};
static const char *const preset_names[] = {"Weave Architect", "Storm Scribe", "Foxfire",
                                           "Tide Weaver", "Moon Guard"};

/* Mandala programs use ASL. Loom recipes retain their unchanged grammar.
 * Presets are translations into the currently available native operations. */
static const char *const asl[TRIAL_PRESETS][TRIAL_SLOTS] = {
    {"inscribe NaturalPulse\nwind of air rises by 3", "inscribe FireThrow\nsend fire with 1 across 16",
     "inscribe InkBeam\nsend ink with 6 across 21", "inscribe Mend\nmending of self becomes 20",
     "inscribe Seal\nclose nearest-gaping"},
    {"inscribe Strike\npiercing of nearest-foe becomes 1", "inscribe Chain\nchain of nearest-foe becomes 1",
     "inscribe Gust\nmomentum of nearest-foe becomes 8", "inscribe Mend\nmending of self becomes 20",
     "inscribe Seal\nclose nearest-gaping"},
    {"inscribe Strike\npiercing of nearest-foe becomes 1", "inscribe Kindle\nheat of nearest-foe becomes 1",
     "inscribe Flare\nflare of nearest-foe becomes 1", "inscribe Mark\nsignature of nearest-foe becomes 1",
     "inscribe Seal\nclose nearest-gaping"},
    {"inscribe Monsoon\nmonsoon of nearest-foe becomes 1", "inscribe Rime\nfrost-state of nearest-foe becomes 1",
     "inscribe Surge\nconduction of nearest-foe becomes 1", "inscribe Shatter\nfracture of nearest-stunned becomes 1",
     "inscribe Seal\nclose nearest-gaping"},
    {"inscribe Strike\npiercing of nearest-foe becomes 1", "inscribe Snare\nrooting of nearest-foe becomes 1",
     "inscribe Shatter\nfracture of nearest-stunned becomes 1", "inscribe Ward\nprotection of self becomes 1",
     "inscribe Seal\nclose nearest-gaping"}};
/* Field compositions stay in the distinct C-native Loom language. The
 * original Weave Architect loadout is consequently a mixed-school book. */
static const char *const loom[TRIAL_PRESETS][TRIAL_SLOTS] = {
    {"warp 1 1 1 thread wind form disc flow jet 1 slide 8 hold 1 bind",
     "warp 3 3 3 thread wind form disc flow orbit 3 hold 4 bind dye ink fire",
     "warp 4 4 4 thread ink form beam flow jet 6 hold 3 bind", "shift 4 0", "seal"},
    {"warp 4 2 3 thread ink form beam flow jet 2 hold 4 bind dye ink charge",
     "warp 4 3 3 thread ink form disc flow orbit 2 hold 4 bind dye ink charge",
     "warp 3 3 3 thread wind form disc flow repel 3 hold 4 bind", "turn 50", "seal"},
    {"warp 4 2 2 thread ink form beam flow jet 2 hold 4 bind dye ink fire",
     "warp 2 2 2 thread ink form disc flow attract 2 hold 4 bind dye ink fire",
     "warp 3 3 3 thread ink form ring flow orbit 2 hold 5 bind dye ink fire", "cast-off 8 0",
     "seal"},
    {"warp 4 3 3 thread ink form disc flow orbit 2 hold 5 bind dye ink water",
     "warp 4 2 3 thread ink form beam flow jet 2 hold 4 bind dye ink cold",
     "warp 3 3 2 thread ink form disc flow repel 2 hold 4 bind dye ink charge", "turn 35", "seal"},
    {"warp 4 2 2 thread wind form beam flow jet 2 hold 4 bind",
     "warp 3 2 2 thread ink form disc flow attract 2 hold 5 bind",
     "warp 2 2 2 thread ink form disc flow orbit 2 hold 4 bind dye ink cold",
     "warp 0 3 3 thread wind form ring flow repel 2 hold 4 bind", "seal"}};
static const char *const preset_descriptions[]={
    "Natural pulses, elemental fields and pure-Ink geometry.",
    "Piercing lightning, force and healing.",
    "Burn groups, mark priority targets and finish heads.",
    "Soak crowds, freeze, conduct and fracture.",
    "Root targets, shatter their guard and ward yourself."};
const char *trial_preset_description(unsigned preset){return preset_descriptions[preset<5?preset:0];}
static School preset_school(unsigned preset,unsigned slot){return preset==0&&slot<3?LOOM:MANDALA;}
void trial_loadout_book(Game *g,unsigned preset){
    static const char *const names[5][5]={
        {"Natural Pulse","Fire Orbit","Ink Beam","Mend","Seal"},
        {"Strike","Chain","Gust","Mend","Seal"},
        {"Strike","Kindle","Flare","Mark","Seal"},
        {"Monsoon","Rime","Surge","Shatter","Seal"},
        {"Strike","Snare","Shatter","Ward","Seal"}};
    if(preset>=5)preset=0;
    memset(g->hero.spell_page_names,0,sizeof g->hero.spell_page_names);
    memset(g->hero.spell_pages,0,sizeof g->hero.spell_pages);
    for(unsigned i=0;i<5;i++){
        SpellError error={0};School school=preset_school(preset,i);
        const char *code=school==LOOM?loom[preset][i]:asl[preset][i];
        spell_slot_put(&g->hero,i,school,code,&error);
        spell_page_put(&g->hero,names[preset][i],school,code,true,&error);
    }
}
static const Profile *profile(TrialKind kind) {
    return &profiles[(unsigned)kind < TRIAL_COUNT ? kind : TRIAL_GAUNTLET];
}
const char *trial_name(TrialKind kind) {
    return profile(kind)->name;
}
const char *trial_description(TrialKind kind) {
    return profile(kind)->description;
}
const char *trial_preset_name(unsigned preset) {
    return preset_names[preset < TRIAL_PRESETS ? preset : 0];
}
const char *trial_preset_code(unsigned preset, School school, unsigned slot) {
    if (preset >= TRIAL_PRESETS || slot >= TRIAL_SLOTS)
        return "";
    return school == LOOM ? loom[preset][slot] : asl[preset][slot];
}
const char *trial_difficulty_name(TrialDifficulty difficulty) {
    return difficulty_names[(unsigned)difficulty < TRIAL_DIFFICULTIES ? difficulty : TRIAL_NORMAL];
}
const char *trial_phase_name(TrialPhase phase) {
    return (unsigned)phase < sizeof phase_names / sizeof phase_names[0] ? phase_names[phase] : "";
}
const char *trial_medal_name(unsigned medal) {
    return medal_names[medal < sizeof medal_names / sizeof medal_names[0] ? medal : 0];
}
unsigned trial_total(TrialKind kind) {
    return profile(kind)->waves;
}
float trial_time_left(const Game *g) {
    float limit = profile((TrialKind)g->trial.kind)->limit;
    return limit > 0 ? fmaxf(0, limit - g->trial.elapsed) : -1;
}
bool trial_active(const Game *g) {
    return g->mode == ARENA || g->mode == WAVES;
}
bool trial_can_act(const Game *g) {
    return !trial_active(g) || g->trial.phase == TRIAL_FIGHT;
}
bool trial_finished(const Game *g) {
    return trial_active(g) && g->trial.phase >= TRIAL_WON;
}
float trial_enemy_damage(const Game *g) {
    return !trial_active(g)                      ? 1.0f
           : g->trial.difficulty == TRIAL_GENTLE ? .5f
           : g->trial.difficulty == TRIAL_FIERCE ? 1.5f
                                                 : 1.0f;
}
float trial_enemy_timing(const Game *g) {
    (void)g;
    return 1.0f; /* R9 difficulty changes vitality, damage and ink, not warnings. */
}
float trial_ink_regen(const Game *g) {
    return !trial_active(g)                      ? 1.0f
           : g->trial.difficulty == TRIAL_GENTLE ? 1.5f
           : g->trial.difficulty == TRIAL_FIERCE ? .7f
                                                 : 1.0f;
}
bool trial_rival_unlocked(const TrialScorebook *book, TrialKind kind) {
    if (kind != TRIAL_DARUMA)
        return true;
    for (unsigned i = TRIAL_GAMA; i < TRIAL_DARUMA; ++i) {
        bool won = false;
        for (unsigned d = 0; d < TRIAL_DIFFICULTIES; ++d)
            if (book->data[i][d].wins)
                won = true;
        if (!won)
            return false;
    }
    return true;
}
static bool duel(TrialKind kind) {
    return kind >= TRIAL_GAMA && kind <= TRIAL_DARUMA;
}
bool trial_is_duel(const Game *g) {return trial_active(g) && duel(g->trial.kind);}
static const char *const duel_defaults[5]={
        "inscribe Strike\npiercing of nearest-foe becomes 1",
        "inscribe Kindle\nheat of nearest-foe becomes 1",
        "inscribe Snare\nrooting of nearest-foe becomes 1",
        "inscribe Shatter\nfracture of nearest-stunned becomes 1",
        "inscribe Mirror\nreflection of self becomes 1"};
int trial_duel_stock_spell(School school,const char *source){
    if(school!=MANDALA||!source)return -1;
    for(int k=0;k<5;k++)if(!strcmp(source,duel_defaults[k]))return k;
    return -1;
}
bool trial_stock_info(const Game *g,School school,const char *source,TrialSpellInfo *out){
    static const TrialSpellInfo stock[5][5]={
        {{"Pulse","Natural",1,TRIAL_TARGET_NONE,TRIAL_HUE_LEAF},{"Fire Orbit","Burn",7,TRIAL_TARGET_NONE,TRIAL_HUE_FIRE},{"Ink Beam","Arcane",8,TRIAL_TARGET_NONE,TRIAL_HUE_MOON},{"Mend","Heal",2,TRIAL_TARGET_NONE,TRIAL_HUE_LEAF},{"Seal","Open head",1,TRIAL_TARGET_GAPING,TRIAL_HUE_MOON}},
        {{"Strike","Pierce",5,TRIAL_TARGET_FOE,TRIAL_HUE_MOON},{"Chain","Chain",6,TRIAL_TARGET_FOE,TRIAL_HUE_STORM},{"Gust","Push",3,TRIAL_TARGET_FOE,TRIAL_HUE_LEAF},{"Mend","Heal",2,TRIAL_TARGET_NONE,TRIAL_HUE_LEAF},{"Seal","Open head",1,TRIAL_TARGET_GAPING,TRIAL_HUE_MOON}},
        {{"Strike","Pierce",5,TRIAL_TARGET_FOE,TRIAL_HUE_MOON},{"Kindle","Burn",3,TRIAL_TARGET_FOE,TRIAL_HUE_FIRE},{"Flare","Area burn",6,TRIAL_TARGET_FOE,TRIAL_HUE_FIRE},{"Mark","Mark",3,TRIAL_TARGET_FOE,TRIAL_HUE_GOLD},{"Seal","Open head",1,TRIAL_TARGET_GAPING,TRIAL_HUE_MOON}},
        {{"Monsoon","Soak",6,TRIAL_TARGET_FOE,TRIAL_HUE_TIDE},{"Rime","Freeze",3,TRIAL_TARGET_FOE,TRIAL_HUE_FROST},{"Surge","Conduct",5,TRIAL_TARGET_FOE,TRIAL_HUE_STORM},{"Shatter","Stunned",4,TRIAL_TARGET_STUNNED,TRIAL_HUE_FROST},{"Seal","Open head",1,TRIAL_TARGET_GAPING,TRIAL_HUE_MOON}},
        {{"Strike","Pierce",5,TRIAL_TARGET_FOE,TRIAL_HUE_MOON},{"Snare","Root",3,TRIAL_TARGET_FOE,TRIAL_HUE_LEAF},{"Shatter","Stunned",4,TRIAL_TARGET_STUNNED,TRIAL_HUE_FROST},{"Ward","Shield",2,TRIAL_TARGET_NONE,TRIAL_HUE_GOLD},{"Seal","Open head",1,TRIAL_TARGET_GAPING,TRIAL_HUE_MOON}}};
    if(!source||!out||!trial_active(g))return false;
    int duel_spell=trial_duel_stock_spell(school,source);
    if(duel_spell==4){*out=(TrialSpellInfo){"Mirror","Reflect",3,TRIAL_TARGET_NONE,TRIAL_HUE_MOON};return true;}
    for(unsigned p=0;p<5;p++)for(unsigned k=0;k<5;k++){
        School sc=preset_school(p,k);
        if(sc==school&&!strcmp(source,sc==LOOM?loom[p][k]:asl[p][k])){*out=stock[p][k];return true;}
    }
    return false;
}
bool trial_spell_target(const Game *g,TrialTarget target){
    if(target==TRIAL_TARGET_NONE)return true;
    for(int j=0;j<g->creature_count;j++){
        const Creature *c=&g->creatures[j];
        if(!c->alive||!c->hostile||xzdist(c->body.pos,g->hero.body.pos)>14)continue;
        if(target==TRIAL_TARGET_FOE||(target==TRIAL_TARGET_GAPING&&c->gape>0)||
            (target==TRIAL_TARGET_STUNNED&&(c->rooting>0||c->frost_state>0)))return true;
    }
    return false;
}
void trial_duel_book(Game *g, const Hero *previous) {
    bool has=false;
    if(previous)for(int i=0;i<5;i++)has|=previous->spell_slots[i][0]!=0;
    for(int i=0;i<5;i++){
        if(has){
            memcpy(g->hero.spell_slots[i],previous->spell_slots[i],sizeof g->hero.spell_slots[i]);
            g->hero.spell_slot_school[i]=previous->spell_slot_school[i];
        }else{
            SpellError error={0};spell_slot_put(&g->hero,i,MANDALA,duel_defaults[i],&error);
        }
    }
}
TrialRecord trial_duel_record(const TrialScorebook *book, TrialKind kind){
    TrialRecord total={0};
    if(!duel(kind))return total;
    for(unsigned d=0;d<TRIAL_DIFFICULTIES;d++){
        TrialRecord r=book->data[kind][d];total.runs+=r.runs;total.wins+=r.wins;total.flawless|=r.flawless;
        if(r.wins&&(!total.best_time||r.best_time<total.best_time))total.best_time=r.best_time;
    }return total;
}
static Wave wave_for(TrialKind kind, unsigned wave) {
    const Profile *p = profile(kind);
    if (p->order)
        return wave <= p->waves ? p->order[wave - 1] : (Wave){0};
    if (wave % 5 == 0) {
        return (Wave)W3(OPEN_PARENTHESIS, wave >= 15 ? 2 : 1, SPITTER, wave >= 10 ? 3 : 2, IMP,
                        wave >= 10 ? 3 : wave / 3);
    }
    unsigned count = wave > 10 ? 7 : 2 + wave / 2;
    unsigned specialists = count >= 6 ? 3 : count / 2;
    const Species rotating[] = {DASH, IMP, SHELL, SPITTER};
    Species type = rotating[wave % 4];
    return type == IMP ? (Wave)W1(IMP, count)
                       : (Wave)W2(type, specialists, IMP, count - specialists);
}
static void clear_ring(Game *g) {
    g->creature_count = 0;
    memset(g->life_journey,0,sizeof g->life_journey);g->cold_count=0;g->cold_stream_at=0;
    memset(g->trial_birth,0,sizeof g->trial_birth);
    memset(g->trial_motor,0,sizeof g->trial_motor);
    memset(g->trial_phase_at,0,sizeof g->trial_phase_at);
    memset(g->trial_natural_recover,0,sizeof g->trial_natural_recover);
    g->trial_hurt_pending=g->trial_hurt_motion=false;
    memset(g->rival_strikes,0,sizeof g->rival_strikes);
    memset(g->shots, 0, sizeof g->shots);
    memset(g->fields, 0, sizeof g->fields);
    memset(g->doses, 0, sizeof g->doses);
    memset(g->particles,0,sizeof g->particles);
}
void trial_start(Game *g, TrialKind kind, TrialDifficulty difficulty, unsigned preset) {
    if ((unsigned)kind >= TRIAL_COUNT)
        kind = TRIAL_GAUNTLET;
    if ((unsigned)difficulty >= TRIAL_DIFFICULTIES)
        difficulty = TRIAL_NORMAL;
    if (preset >= TRIAL_PRESETS)
        preset = 0;
    clear_ring(g);
    g->mode = kind == TRIAL_SIEGE ? WAVES : ARENA;
    g->trial = (TrialRun){.kind = kind,
                          .difficulty = difficulty,
                          .preset = preset,
                          .phase = TRIAL_READY,
                          .remaining = duel(kind) ? 2.4f : 2.25f,
                          .health_limit = duel(kind) ? 60 : 100,
                          .flawless = true};
    g->hero.hp = g->trial.health_limit;
    g->hero.stamina = 100;
    g->hero.rank = 5;
    g->hero.ink = g->hero.max_ink = duel(kind) ? 8 : 12;
    g->hero.rice = g->hero.pots = duel(kind) ? 0 : 2;
    memset(&g->duel_stats,0,sizeof g->duel_stats);
    if(duel(kind))trial_duel_book(g,NULL);else trial_loadout_book(g,preset);
    combat_reset(g);
    g->hero.body.pos = V3(0, terrain_height(g->terrain, 0, -6), -6);
    g->hero.body.velocity = V3(0, 0, 0);
    g->hero.yaw = 0;
    g->hero.ward_until=g->hero.mirror_until=-1;
    g->wave = 1;
    g->defeated = 0;
    game_notice_for(g,"",0);
}
static Vec3 trial_spawn_point(const Game *g,unsigned index,unsigned count){
    float angle=count==1?LEAF_PI/2:LEAF_TAU*index/count+LEAF_PI/2+.35f*(g->wave-1);
    float radius=6+.5f*(index%2);
    return V3(cosf(angle)*radius,0,sinf(angle)*radius);
}
float trial_spawn_age(const Game *g,const Creature *c){
    if(!trial_active(g)||!c||c<g->creatures||c>=g->creatures+g->creature_count)return -1;
    int i=(int)(c-g->creatures);
    if(!g->trial_birth[i].active||g->trial_birth[i].seed!=c->seed)return -1;
    return fmaxf(0,g->time-g->trial_birth[i].born);
}
static void spawn_wave(Game *g, bool intro) {
    Wave wave = wave_for((TrialKind)g->trial.kind, duel(g->trial.kind) ? 1 : (unsigned)g->wave);
    unsigned count = 0, index = 0;
    for (unsigned i = 0; i < 3; ++i)
        count += wave.groups[i].count;
    float bulk = g->trial.difficulty == TRIAL_GENTLE   ? .75f
                 : g->trial.difficulty == TRIAL_FIERCE ? 1.50f
                                                       : 1.0f;
    if (g->trial.kind == TRIAL_ENDLESS)
        bulk *= 1.0f + .10f * fminf(15, g->wave - 1);
    for (unsigned i = 0; i < 3; ++i) {
        Group group = wave.groups[i];
        for (unsigned j = 0; j < group.count; ++j, ++index) {
            Vec3 p=trial_spawn_point(g,index,count);
            Creature *c = game_spawn(g, group.species, p, true, false, -1);
            if (c) {
                c->hp = c->max_hp = c->max_hp * bulk;
                /* A source wave begins in :emerge rather than recovery.
                   Bound the clock to this actor's stable identity. */
                int slot=(int)(c-g->creatures);
                g->trial_birth[slot].seed=c->seed;g->trial_birth[slot].born=g->time;g->trial_birth[slot].active=true;
                c->recover=0;c->yaw=LEAF_PI;
                /* Source rune art supplies the complete birth effect. */
            }
        }
    }
    static const char *const taunts[] = {"Gama: Let us settle this by footnote!",
                                         "Kon: Name your stake, Tanuki. I'll name my price!",
                                         "Fukuro: As I wrote in a footnote you never read...",
                                         "Daruma: One eye open. Show me yours."};
    if (intro) {
        game_notice_for(g, taunts[g->trial.kind - TRIAL_GAMA],2.6f);
        return;
    }
    g->trial.phase = TRIAL_FIGHT;
    g->trial.remaining = 0;
    g->duel_stats.fight_age=0;
    char line[80];
    snprintf(line, sizeof line, "WAVE %d: %u challenger%s", g->wave, count, count == 1 ? "" : "s");
    game_notice_for(g,line,1.2f);
}
static void finish(Game *g, TrialPhase phase) {
    TrialRun *t = &g->trial;
    t->phase = phase;
    t->remaining = 0;
    if (t->kind == TRIAL_ENDLESS)
        t->medal = t->cleared >= 10 ? 3 : t->cleared >= 5 ? 2 : t->cleared ? 1 : 0;
    else if (phase == TRIAL_WON) {
        t->medal = ((duel(t->kind) && t->flawless) ||
                    (g->hero.hp >= 80 && (t->kind == TRIAL_SIEGE || t->elapsed < 60)))
                       ? 3
                       : 2;
        t->score += (int)lroundf(2.5f * g->hero.hp + 4 * fmaxf(0, 90 - t->elapsed));
    } else
        t->medal = t->cleared ? 1 : 0;
    game_notice(g, trial_phase_name(phase));
}
static void clamp_body(Game *g, Body *body, float radius) {
    float distance = hypotf(body->pos.x, body->pos.z);
    if (distance > radius) {
        float scale = radius / distance;
        body->pos.x *= scale;
        body->pos.z *= scale;
        body->pos.y = terrain_height(g->terrain, body->pos.x, body->pos.z);
        body->velocity.x = body->velocity.z = 0;
    }
}
static void next_round(Game *g) {
    TrialRun *t = &g->trial;
    if (t->round_wins == 2 || t->round_losses == 2) {
        finish(g, t->round_wins == 2 ? TRIAL_WON : TRIAL_FALLEN);
        return;
    }
    clear_ring(g);
    g->hero.body.pos = V3(0, terrain_height(g->terrain, 0, -6), -6);
    g->hero.body.velocity = V3(0, 0, 0);
    g->hero.yaw = 0;
    g->hero.hp = t->health_limit;
    g->hero.ink = g->hero.max_ink;
    g->hero.stamina = 100;
    g->hero.ward_until=g->hero.mirror_until=-1;
    g->duel_stats.fight_age=0;
    combat_reset(g);
    ++g->wave;
    t->phase = TRIAL_READY;
    t->remaining = 2.4f;
    char line[50];
    snprintf(line, sizeof line, "Round score %u-%u. Get ready.", t->round_wins, t->round_losses);
    game_notice(g, line);
}
void trial_tick(Game *g, float dt, bool simulate) {
    if (!trial_active(g) || trial_finished(g))
        return;
    TrialRun *t = &g->trial;
    if(duel(t->kind)&&simulate)t->elapsed+=dt;
    if (t->phase != TRIAL_FIGHT) {
        if (!simulate)
            return;
        if (t->phase == TRIAL_KO) {
            t->remaining -= dt;
            if (t->remaining <= 0)
                next_round(g);
            return;
        }
        t->remaining -= dt;
        if (duel(t->kind)) {
            if (t->remaining <= 1.1f && g->creature_count == 0)
                spawn_wave(g, true);
            if (t->remaining <= 0) {
                t->phase = TRIAL_FIGHT;
                t->remaining = 0;
                /* The source taunt continues through the FIGHT overlay. */
            }
        } else if (t->remaining <= 0){
            if(t->phase==TRIAL_REST)++g->wave;
            spawn_wave(g, false);
        }
        return;
    }
    if(simulate)g->duel_stats.fight_age+=dt;
    if(!duel(t->kind))t->elapsed += dt;
    g->hero.hp = fminf(g->hero.hp, t->health_limit);
    if (g->hero.hp < t->health_limit)
        t->flawless = false;
    if (g->hero.hp <= 0 && !duel(t->kind)) {
        finish(g, TRIAL_FALLEN);
        return;
    }
    if (trial_time_left(g) == 0) {
        finish(g, TRIAL_TIMEOUT);
        return;
    }
    clamp_body(g, &g->hero.body, 14.6f);
    bool enemies = false;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->hostile) {
            enemies = true;
            if(hypotf(c->body.pos.x,c->body.pos.z)>13.65f)g->trial_motor[i]=V3(0,0,0);
            clamp_body(g, &c->body, 13.65f);
        }
    }
    if (duel(t->kind)) {
        if (enemies && g->hero.hp > 0)
            return;
        if (enemies)
            ++t->round_losses;
        else
            ++t->round_wins;
        g->duel_stats.round_won=!enemies;
        g->duel_stats.taken+=fmaxf(0,t->health_limit-fmaxf(0,g->hero.hp));
        t->cleared = t->round_wins;
        t->score = (int)t->cleared * 1000;
        t->phase = TRIAL_KO;
        t->remaining = .70f;
        game_burst(g,g->hero.body.pos,RGB(.95f,.72f,.35f),20);
        game_notice_for(g, enemies ? "The rival takes the round." : "You take the round.",2.4f);
        return;
    }
    if (enemies)
        return;
    if (t->cleared < 255)
        ++t->cleared;
    t->score = (int)t->cleared * 1000;
    if (trial_total(t->kind) && t->cleared >= trial_total(t->kind)) {
        finish(g, TRIAL_WON);
        return;
    }
    clear_ring(g);
    g->hero.hp = fminf(100, g->hero.hp + 30);
    g->hero.ink = fminf(g->hero.max_ink, g->hero.ink + 5);
    g->hero.ward_until=g->hero.mirror_until=-1;
    combat_reset(g);
    bool supplies = t->kind == TRIAL_SIEGE && t->cleared % 3 == 0;
    if (supplies) {
        if (g->hero.rice < 3)
            ++g->hero.rice;
        if (g->hero.pots < 3)
            ++g->hero.pots;
    }
    t->phase = TRIAL_REST;
    t->remaining = 2.10f;
    game_notice_for(g, supplies ? "WAVE CLEAR! Rice and ink restocked."
                            : "WAVE CLEAR! +3 hearts, +5 ink.",2);
}
TrialRecord trial_record_add(TrialScorebook *book, const Game *g) {
    const TrialRun *r = &g->trial;
    if (!trial_finished(g) || r->kind >= TRIAL_COUNT || r->difficulty >= TRIAL_DIFFICULTIES)
        return (TrialRecord){0};
    TrialRecord *rec = &book->data[r->kind][r->difficulty];
    ++rec->runs;
    if (r->phase == TRIAL_WON) {
        ++rec->wins;
        rec->flawless = rec->flawless || r->flawless;
        if (rec->best_time == 0 || rec->best_time > r->elapsed)
            rec->best_time = r->elapsed;
    }
    if (r->cleared > rec->best_wave)
        rec->best_wave = r->cleared;
    if ((unsigned)r->score > rec->best_score)
        rec->best_score = (unsigned)r->score;
    if (r->medal > rec->medal)
        rec->medal = r->medal;
    return *rec;
}
bool trial_scorebook_load(TrialScorebook *book, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    TrialScorebook tmp = {0};
    char version[12];
    bool ok = fscanf(f, "%11s", version) == 1 && !strcmp(version, "LEAFTRIAL2");
    for (unsigned i = 0; i < TRIAL_COUNT && ok; ++i)
        for (unsigned j = 0; j < TRIAL_DIFFICULTIES && ok; ++j) {
            TrialRecord *r = &tmp.data[i][j];
            unsigned flawless = 0;
            ok = fscanf(f, "%u %u %u %u %u %f %u", &r->runs, &r->wins, &r->best_wave,
                        &r->best_score, &r->medal, &r->best_time, &flawless) == 7 &&
                 flawless <= 1 && r->wins <= r->runs && r->medal <= 3 && isfinite(r->best_time) &&
                 r->best_time >= 0;
            r->flawless = flawless != 0;
        }
    fclose(f);
    if (ok)
        *book = tmp;
    return ok;
}
bool trial_scorebook_save(const TrialScorebook *book, const char *path) {
    FILE *f = fopen(path, "w");
    if (!f)
        return false;
    bool ok = fprintf(f, "LEAFTRIAL2\n") > 0;
    for (unsigned i = 0; i < TRIAL_COUNT && ok; ++i)
        for (unsigned j = 0; j < TRIAL_DIFFICULTIES && ok; ++j) {
            const TrialRecord *r = &book->data[i][j];
            ok = fprintf(f, "%u %u %u %u %u %.3f %u\n", r->runs, r->wins, r->best_wave,
                         r->best_score, r->medal, r->best_time, (unsigned)r->flawless) > 0;
        }
    return fclose(f) == 0 && ok;
}

static Vec3 floor_point(const Game *g, float r, float a, float lift) {
    float x = r * sinf(a), z = r * cosf(a);
    return V3(x, terrain_height(g->terrain, x, z) + lift, z);
}
static ModelRoot stand(const Game *g, float r, float angle) {
    return (ModelRoot){floor_point(g, r, angle, 0), angle + LEAF_PI, 1};
}
void trial_mesh(Mesh *mesh, const Game *g) {
    /* Same four nested source stone discs, tessellated into non-
       overlapping bands. Inlays are drawn in the separate light pass. */
    static const float rings[]={0,3.3f,10.5f,15,16.8f};
    static const Color stone[]={{.34f,.39f,.49f,1},{.59f,.58f,.60f,1},
                                {.67f,.62f,.59f,1},{.38f,.42f,.51f,1}};
    Color jade=RGB(.22f,.38f,.40f),gold=RGB(.92f,.70f,.32f);
    size_t floor_start=mesh->count;
    for(unsigned band=0;band<4;band++)for(unsigned i=0;i<96;i++){
        float a=LEAF_TAU*i/96,b=LEAF_TAU*(i+1)/96;
        float low=rings[band],high=rings[band+1];unsigned n=(unsigned)ceilf((high-low)/1.2f);
        float lift=band==0?.065f:band==1?.043f:band==2?.032f:.023f;
        for(unsigned j=0;j<n;j++){
            float r0=low+(high-low)*j/n,r1=low+(high-low)*(j+1)/n;
            Vec3 p=floor_point(g,r0,a,lift),q=floor_point(g,r0,b,lift);
            Vec3 v=floor_point(g,r1,a,lift),w=floor_point(g,r1,b,lift);
            mesh_flat(mesh,p,v,w,stone[band]);if(r0>0)mesh_flat(mesh,p,w,q,stone[band]);
        }
    }
    mesh_architecture_pigment(mesh,floor_start,LEAF_PAINT_CUTSTONE);mesh_retain_color(mesh,floor_start,1);
    for(int i=0;i<24;i++){
        float a=LEAF_TAU*i/24;
        mesh_box(mesh,floor_point(g,12.75f,a,.08f),V3(.12f,.025f,.71f),a,RGB(.82f,.72f,.52f));
    }
    for (int i = 0; i < 12; ++i) {
        if (i == 0 || i == 6)
            continue;
        float a = LEAF_TAU * i / 12;
        ModelRoot root = stand(g, 16.25f, a);
        game_sculpt_part(mesh,SC_STONE_BASE,true,root,V3(0,0,0),V3(.83f,.82f,.83f),RGB(.58f,.59f,.66f));
        BONE(V3(0,.22f,0),V3(0,2.37f,0),.16f,.16f,jade);
        size_t band=mesh->count;mesh_ring(mesh,model_point(root,V3(0,1.12f,0)),.21f,.045f,24,gold);
        mesh_surface_range(mesh,band,leaf_surface_preset("gold"),false);
        size_t paper=mesh->count;ELLIPSOID(V3(0,2.56f,0),V3(.33f,.37f,.33f),20,RGB(1,.78f,.38f));
        LeafSurface lamp=*leaf_surface_preset("paper");lamp.emission=.64f;
        mesh_surface_range(mesh,paper,&lamp,false);mesh_retain_color(mesh,paper,1);
        game_sculpt_part(mesh,SC_LANTERN_CAGE,true,root,V3(0,2.56f,0),V3(1,1,1),jade);
        game_sculpt_part(mesh,SC_LOTUS,true,root,V3(0,2.08f,0),V3(1,1,1),RGB(.46f,.68f,.64f));
        game_sculpt_part(mesh,SC_LANTERN_CAP,true,root,V3(0,2.92f,0),V3(1,1,1),RGB(.88f,.72f,.38f));
        game_sculpt_part(mesh,SC_FINIAL,true,root,V3(0,3.4f,0),V3(.33f,.33f,.33f),gold);
    }
    for (int i = 0; i < 8; ++i) {
        ModelRoot root = stand(g, 18.05f, LEAF_TAU * (i + .5f) / 8);
        PART_BOX(V3(0, .13f, 0), V3(2.95f, .14f, 1.3f), RGB(.54f,.52f,.63f));
        PART_BOX(V3(0, .36f, -.36f), V3(2.85f, .23f, .94f), RGB(.64f,.61f,.66f));
        PART_BOX(V3(0, .80f, -.75f), V3(2.76f, .19f, .56f), RGB(.35f, .25f, .36f));
        PART_BOX(V3(0, 1.1f, -1.12f), V3(2.82f, .16f, .12f), RGB(.25f,.38f,.42f));
        for(int j=-1;j<=1;j+=2)BONE(V3(j*2.6f,.38f,-.95f),V3(j*2.6f,1.55f,-.95f),.15f,.15f,jade);
        game_sculpt_part(mesh,SC_MOON_RELIEF,true,root,V3(0,.81f,-.12f),V3(.31f,.31f,.31f),gold);
    }
    for (int i = 0; i < 2; ++i) {
        ModelRoot root = stand(g, 17.8f, i * LEAF_PI);
        game_sculpt_part(mesh,SC_GATE,true,root,V3(0,0,0),V3(.62f,.60f,.62f),RGB(.28f,.43f,.44f));
        game_sculpt_part(mesh,SC_ARCH_TRIM,true,root,V3(0,0,.24f),V3(.62f,.60f,.62f),RGB(.90f,.73f,.39f));
        game_sculpt_part(mesh,SC_MOON_RELIEF,true,root,V3(0,4.62f,.28f),V3(.67f,.67f,.67f),RGB(.91f,.77f,.49f));
    }
}
static Color trial_art_hue(const Game *g,bool dark){
    switch(g->trial.kind){
    case TRIAL_GAUNTLET:return dark?RGB(.89f,.41f,.12f):RGB(1,.73f,.28f);
    case TRIAL_RUSH:case TRIAL_SIEGE:return dark?RGB(1,.16f,.047f):RGB(1,.49f,.13f);
    case TRIAL_ENDLESS:return dark?RGB(.18f,.06f,.32f):RGB(.60f,.30f,.90f);
    case TRIAL_GAMA:return dark?RGB(.30f,.85f,.55f):RGB(.65f,1,.65f);
    case TRIAL_KON:return dark?RGB(1,.16f,.047f):RGB(1,.49f,.13f);
    case TRIAL_DARUMA:return dark?RGB(.85f,.12f,.28f):RGB(1,.45f,.55f);
    default:return dark?RGB(.33f,.47f,.92f):RGB(.48f,.76f,1);
    }
}
void trial_inlays(Mesh *m,const Game *g,bool low){
    float glow=.55f+(trial_is_duel(g)?0:1.05f*.7f);
    Color accent=trial_art_hue(g,false);
    leaf_glow_annulus(m,V3(0,.10f,0),13.5f,15,terrain_height,g->terrain,accent,glow*1.2f,low);
    leaf_glow_annulus(m,V3(0,.09f,0),9.45f,10.5f,terrain_height,g->terrain,RGB(.75f,.68f,.50f),.35f,low);
    leaf_glow_annulus(m,V3(0,.085f,0),4.86f,5.4f,terrain_height,g->terrain,accent,glow*.44f,low);
    leaf_glow_annulus(m,V3(0,.10f,0),2.97f,3.3f,terrain_height,g->terrain,RGB(1,.82f,.46f),.65f,low);
}
/* A wave's summoning circles stay at the original spawn coordinates,
   not attached to monsters. Lifetime follows the simulation clock. */
unsigned trial_spawn_art(Mesh *glow,Mesh *shell,Mesh *paint,const Game *g,Vec3 right,Vec3 up,bool low,bool reduced){
    float age=g->duel_stats.fight_age,life=trial_is_duel(g)?1.4f:1.2f;
    if(!trial_active(g))return 0;
    if(trial_is_duel(g)){
        if(g->trial.phase!=TRIAL_READY&&g->trial.phase!=TRIAL_FIGHT)return 0;
        age=-1;
        for(int i=0;i<g->creature_count;i++)if(rival_species(g->creatures[i].species)&&g->creatures[i].alive){
            age=trial_spawn_age(g,&g->creatures[i]);break;
        }
    }else if(g->trial.phase!=TRIAL_FIGHT)return 0;
    if(age<0||age>=life)return 0;
    Wave wave=wave_for((TrialKind)g->trial.kind,trial_is_duel(g)?1:(unsigned)g->wave);
    unsigned count=0;for(int i=0;i<3;i++)count+=wave.groups[i].count;
    float e=clampf(age/life,0,1),q=fminf(1,4*e),grow=1-(1-q)*(1-q);
    if(grow<=0)return 0;
    float fade=2.4f*(1-e*e)*(reduced?.45f:1);
    Color bright=trial_art_hue(g,false),dark=trial_art_hue(g,true);
    LeafParticlePass pass={right,up,low?112:280,low};
    for(unsigned i=0;i<count;i++){
        Vec3 p=trial_spawn_point(g,i,count);p.y=.12f;
        float r=(trial_is_duel(g)?4:3)*grow;
        leaf_glow_rune_ring(glow,p,r,.8f*age,terrain_height,g->terrain,bright,fade,low);
        p.y+=.02f;leaf_glow_rune_ring(glow,p,.6f*r,-1.3f*age,terrain_height,g->terrain,dark,.8f*fade,low);
        p.y=.165f;leaf_shell_ring(shell,p,r*1.02f,r*1.08f,terrain_height,g->terrain,bright,(LeafShellStyle){.9f*fade,.6f*e*e,i*.12f,0},low);
        p.y=.155f;leaf_shell_ring(shell,p,r*1.12f,r*1.18f,terrain_height,g->terrain,bright,(LeafShellStyle){.6f*fade,.5f*e,i*.12f,0},low);
        p.y=terrain_height(g->terrain,p.x,p.z)+.20f;
        size_t first=shell->count;
        /* The source heart knot is a small independent, rotating 3D glyph. */
        Mesh knot={0};if(forge_torus_knot(&knot,2,3,.26f*r,.025f*r,low?24:48,low?4:6,dark)){
            for(size_t j=0;j<knot.count;j++){knot.v[j].position=vadd(p,rotate_y(knot.v[j].position,.6f*age));knot.v[j].normal=rotate_y(knot.v[j].normal,.6f*age);}
            for(size_t j=0;j+2<knot.count;j+=3)mesh_triangle(shell,knot.v[j],knot.v[j+1],knot.v[j+2]);
        }mesh_free(&knot);leaf_shell_style_range(shell,first,(LeafShellStyle){.8f*fade,.6f*e*e,i*.13f,.5f});
        /* Reconstruct the source dojo coordinates (native arena is rotated
           by pi around its local origin). Match the source VFX hash seed. */
        p.y=terrain_height(g->terrain,p.x,p.z)+.12f;
        int n=(31*(int)lrintf(96-p.x)+17*(int)lrintf(140-p.z))%97;
        float seed=(float)((n+97)%97),size=trial_is_duel(g)?4:3;
        LeafEmitter glyph={.kind=LEAF_GLYPH,.origin=p,.duration=life,.radius=.85f*size,
            .size=.28f,.speed=2,.seed=seed,.from=bright,.to=RGBA(dark.r,dark.g,dark.b,0),.count=16};
        if(reduced)glyph.from.a*=.45f;
        LeafEmitter star=glyph;star.kind=LEAF_STAR;star.size=.14f;star.radius=.9f*size;star.count=12;star.speed=1;
        LeafEmitter sprays[]={glyph,star};
        for(unsigned k=0;k<2;k++)for(unsigned j=0;j<sprays[k].count&&pass.remaining;j++){
            LeafParticleSample s;
            if(leaf_particle_sample(&sprays[k],age,j,&s)){
                s.position.x=2*p.x-s.position.x;s.position.z=2*p.z-s.position.z;
                leaf_particle_atlas(paint,&pass,sprays[k].kind,&s);
            }
        }
    }
    return count;
}
Vec3 trial_camera(Vec3 eye) {
    float d = hypotf(eye.x, eye.z);
    if (d > 14.45f) {
        eye.x *= 14.45f / d;
        eye.z *= 14.45f / d;
    }
    return eye;
}
