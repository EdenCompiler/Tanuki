#include "combat.h"
#include "training.h"
#include "mod_lessons.h"
#include "mandala.h"
#include "landmarks.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

/* The authored grove curriculum, expressed in the native port's Arcane DSL.
   An example is never cast by the coach: world state and player actions drive it. */
enum Check {
    LOOK, WALK, RUN, JUMP, TALK, APPROACH, CLAW, COMBO, ROLL, GUARD, HIT,
    STAND, DRAW, DRAFT, LIT, REWIND, BLOT, SKIP_BLOT, COMBINE, RICE, INK, HINT,
    OPEN_JOURNAL, OPEN_MAP, PLAYING, PAUSED, SLOT, HOME_CURSOR, UNDO, REDO, PREVIEW,
    KEEP, CAST_RECIPE, ALL_LIT, STONES_HOME, HERE_LIT, FAR_LIT, STAND_DRAW
};
enum Setup { NO_SETUP, SHIELD, DARKEN, HURT, DRAIN, THIRD_STONE };
enum Marker { NONE_MARKER, WALK_MARKER, STAND_MARKER, DUMMY_MARKER, BUNBUKU_MARKER };
#define LIGHT "inscribe Light\nradiance of nearest-lantern becomes 1"
#define LIGHT_ALL "inscribe Lights\nradiance of all-lanterns becomes 1"
#define STRIKE "inscribe Strike\nhealth of nearest-foe falls by 5"
#define BLOT_EXAMPLE "inscribe Blot\nradiance of self becomes 1"
#define COMBINED "inscribe Sequence\nradiance of nearest-lantern becomes 1\nhealth of nearest-foe falls by 5"
#define HELD "inscribe Leaf\nword lamp\n  radiance of nearest-lantern becomes 1\nend"
#define ECHO "inscribe Echo\necho\n  radiance of nearest-lantern becomes 1\nend"
#define ECHO_ALL "inscribe EchoAll\necho\n  radiance of all-lanterns becomes 1\nend"
#define DOUBLE_BODY "word double\n  remember n as 4\n  radiance of nearest-lantern becomes (n * 2) / 8\nend"
#define DOUBLE_DEFINE "inscribe Double\n" DOUBLE_BODY
#define DOUBLE_USE "inscribe UseDouble\n" DOUBLE_BODY "\ninvoke double"
#define TEND_BODY "word tend\n  radiance of all-lanterns becomes 1\nend"
#define TEND_DEF "inscribe Tend\n" TEND_BODY
#define TEND_HERE "inscribe TendHere\n" TEND_BODY "\ninvoke tend"
#define TEND_FAR "inscribe TendFar\n" TEND_BODY "\necho\n  invoke tend\nend"
#define TEND_ALL "inscribe TendBoth\n" TEND_BODY "\ninvoke tend\necho\n  invoke tend\nend"
#define NUMBER(name, value, scale) "inscribe " name "\nremember result as " value "\nradiance of nearest-lantern becomes result / " scale
#define STEP(t,k,r,c,test,setup,marker) {t,k,r,c,test,setup,marker}
#define BASIC(t,k,c,test) STEP(t,k,NULL,c,test,NO_SETUP,NONE_MARKER)
#define POS(t,k,c,test,marker) STEP(t,k,NULL,c,test,NO_SETUP,marker)
#define SPELL(t,r,c,test) STEP(t,"F1 / Ctrl+Q",r,c,test,NO_SETUP,NONE_MARKER)

static const TrainingStep first_steps[] = {
    BASIC("Turn the camera. Hold Left or Right, or move the mouse.", "LEFT / RIGHT", "That is the view.", LOOK),
    POS("Walk to the glowing marker. W goes where the camera looks.", "W A S D", "You can walk.", WALK, WALK_MARKER),
    BASIC("Hold Shift while you move to run.", "SHIFT + W", "Quick paws.", RUN),
    BASIC("Jump and leave the ground.", "SPACE", "Up and over.", JUMP),
    POS("Walk up to Bunbuku and speak to them. Read the whole exchange.", "E, then ENTER", "A guide of few words.", TALK, BUNBUKU_MARKER)
};
static const TrainingStep claws[] = {
    POS("A straw dummy has risen from the ink. Walk close. It cannot hurt you.", "W A S D", "Close enough.", APPROACH, DUMMY_MARKER),
    BASIC("Land a claw hit. Watch the dummy's health.", "LEFT CLICK", "A scratch.", CLAW),
    BASIC("Attack three times in rhythm. The third hit is a spinning tail.", "LEFT CLICK x3", "That is a combo.", COMBO),
    BASIC("Roll away to dodge. In a real fight, roll when a foe commits to its swing.", "CTRL", "Smooth.", ROLL),
    STEP("The dummy raises a shield. Use the Belly Drum close to it to break its guard.", "G", NULL, "Open!", GUARD, SHIELD, DUMMY_MARKER),
    BASIC("Its guard is down. Land a claw hit.", "LEFT CLICK", "Well struck.", HIT)
};
static const TrainingStep glyphcraft[] = {
    POS("Stand at the marker between the lanterns and the dummy.", "W A S D", "Good spot.", STAND, STAND_MARKER),
    BASIC("Open the Mandala in the grimoire. The world pauses while you draw.", "F1", "The world holds its breath.", DRAW),
    STEP("Write an inscription: name it, then put each magical clause on a new line.", "TYPE", LIGHT, "A sentence with an ending.", DRAFT, NO_SETUP, NONE_MARKER),
    SPELL("Cast your seal and watch the lantern light up.", LIGHT, "Let there be light.", LIT),
    BASIC("Turn back the last cast. The lantern should go dark.", "BACKSPACE", "As if it never happened.", REWIND),
    SPELL("The grimoire remembers the last spell. Cast it again.", LIGHT, "Again, and again.", LIT),
    SPELL("Make a mistake on purpose: you have no radiance property. Cast this seal.", BLOT_EXAMPLE, "That went wrong, as planned.", BLOT),
    BASIC("The invalid glyph made no changes. Return to the grimoire to replace it.", "F1", "Mistakes are only ink.", SKIP_BLOT),
    STEP("The shield stops claws, but not a direct health rewrite. Try it on the dummy.", "Ctrl+Q", STRIKE, "Straight through.", HIT, SHIELD, DUMMY_MARKER),
    STEP("Put both instructions in one seal: light a lantern, then damage the dummy.", "Ctrl+Q", COMBINED, "Two spells in one breath.", COMBINE, DARKEN, NONE_MARKER)
};
static const TrainingStep satchel[] = {
    STEP("You are hurt. Open your satchel and eat a rice ball.", "I, then 1", NULL, "Much better.", RICE, HURT, NONE_MARKER),
    STEP("Your brush is nearly dry. Drink an ink pot from the satchel.", "I, then 2", NULL, "Full again.", INK, DRAIN, NONE_MARKER),
    BASIC("Close the satchel, then ask Cho the ink-moth for a tip.", "H", "Cho knows.", HINT),
    BASIC("Open the journal: objectives, lore, foes, and your ledger.", "J", "Everything is written down.", OPEN_JOURNAL),
    BASIC("Open the map. It shows the valley and its waypoints.", "M", "The valley, drawn.", OPEN_MAP),
    BASIC("Close the map.", "ESC", "Back outside.", PLAYING),
    BASIC("Open the pause menu: saving, options, and controls.", "ESC", "You can take a breath.", PAUSED),
    BASIC("Return to the grove.", "ESC", "On we go.", PLAYING)
};
static const TrainingStep spellbook[] = {
    POS("Stand between the lanterns again.", "W A S D", "Good spot.", STAND, STAND_MARKER),
    STEP("Open the grimoire and write the lantern seal. We will save it for later.", "F1 / TYPE", LIGHT, "Worth keeping.", DRAFT, NO_SETUP, NONE_MARKER),
    BASIC("Write the current seal into spell slot 1.", "SHIFT + F1", "Written in the book.", SLOT),
    BASIC("Put the grimoire away.", "ESC", "A favourite in your pocket.", PLAYING),
    STEP("Select slot 1 from the grove, then cast it without opening the grimoire.", "1, then Q", LIGHT, "A favourite, one key away.", LIT, DARKEN, NONE_MARKER)
};
static const TrainingStep workbench[] = {
    POS("Stand between the lanterns and open the grimoire.", "F1", "The page is open.", STAND_DRAW, STAND_MARKER),
    STEP("Write another lantern seal in the editor.", "TYPE", LIGHT, "The glyphs are in place.", DRAFT, NO_SETUP, NONE_MARKER),
    BASIC("Move the cursor to the beginning of the seal.", "CTRL + HOME", "Back at the beginning.", HOME_CURSOR),
    BASIC("Undo the last change.", "CTRL + Z", "As if it never happened.", UNDO),
    BASIC("Redo the change.", "CTRL + Y", "Redone.", REDO),
    BASIC("Preview the spell without changing the real world.", "CTRL + T", "A ghost of a spell.", PREVIEW),
    STEP("Make a word of your own: double is a reusable block and n is a local name.", "TYPE", DOUBLE_DEFINE, "The moon is listening.", DRAFT, NO_SETUP, NONE_MARKER),
    BASIC("Keep this definition as a named page in the archive.", "CTRL + S", "Kept.", KEEP),
    SPELL("Use your word. It doubles four, then uses the result to light the lantern.", DOUBLE_USE, "Four doubled.", LIT)
};
static const TrainingStep many[] = {
    POS("Stand where the lanterns and both stones are in reach.", "W A S D", "Good spot.", STAND, STAND_MARKER),
    SPELL("One target name can describe every lantern in reach. Light them all.", LIGHT_ALL, "Every one at once.", ALL_LIT),
    SPELL("Shove moves a stone two paces. Repeat it to move both stones onto their plinths.", "inscribe RollStones\nrepeat 3 times\n  push all east\nend", "Home, every stone.", STONES_HOME),
    STEP("A third stone came from the east. Push it west; seated stones stay put.", "F1 / Ctrl+Q", "inscribe FromEast\nrepeat 2 times\n  push all west\nend", "Four ways, one word each.", STONES_HOME, THIRD_STONE, NONE_MARKER)
};
static const TrainingStep holding[] = {
    POS("Stand here. The Moon Pool is within reach, but the far lanterns are not.", "W A S D", "Good spot.", STAND, STAND_MARKER),
    SPELL("Try the old lantern seal. It should fail here: the lanterns are too far away.", LIGHT, "Too far, as planned.", BLOT),
    BASIC("Open the grimoire again. The failed seal left the world untouched.", "F1", "Only ink.", SKIP_BLOT),
    SPELL("A word can hold a glyph body without casting it. This seal defines a word but never calls it.", HELD, "Held in a leaf.", CAST_RECIPE),
    SPELL("Echo runs a block from the Moon Pool instead of from you. Light a lantern on the far shore.", ECHO, "Cast from the water.", FAR_LIT),
    STEP("An echo can hold any block. Light both far lanterns.", "F1 / Ctrl+Q", ECHO_ALL, "All of them, over the water.", ALL_LIT, DARKEN, NONE_MARKER)
};
static const TrainingStep numbers[] = {
    SPELL("A seal can compute a value. Add two and three and use the result to light a lantern.", NUMBER("Sum","2 + 3","5"), "Five.", CAST_RECIPE),
    STEP("Parentheses evaluate the inner expression first. Light a lantern with the result.", "F1 / Ctrl+Q", NUMBER("Nested","(2 + 4) * 2","12"), "Twelve.", CAST_RECIPE, DARKEN, NONE_MARKER),
    STEP("Give a value a name with remember. Then multiply that name by itself.", "F1 / Ctrl+Q", "inscribe Square\nremember x as 6\nradiance of nearest-lantern becomes (x * x) / 36", "Thirty-six.", CAST_RECIPE, DARKEN, NONE_MARKER),
    SPELL("Read a property from the world directly. Inspect the lantern to see its radiance.", "inscribe ReadLight\nask radiance of nearest-lantern", "The world answered.", CAST_RECIPE),
    STEP("A when block checks the world before its actions execute. Light them together only when the nearest is dark.", "F1 / Ctrl+Q", "inscribe Choose\nwhen radiance of nearest-lantern below 1\n  radiance of all-lanterns becomes 1\nend", "The spell chose.", ALL_LIT, DARKEN, NONE_MARKER)
};
static const TrainingStep own_word[] = {
    POS("Lanterns here, a Moon Pool to the north, and lanterns beyond it. Stand here.", "W A S D", "Good spot.", STAND, STAND_MARKER),
    STEP("Define tend, a reusable word that lights every lantern it can reach.", "TYPE", TEND_DEF, "The moon is listening.", DRAFT, NO_SETUP, NONE_MARKER),
    BASIC("Keep the seal as a named page in the archive.", "CTRL + S", "Kept.", KEEP),
    SPELL("Call tend from your own position to light the nearby lanterns.", TEND_HERE, "Done here.", HERE_LIT),
    SPELL("Call the same word inside an echo to light the far shore.", TEND_FAR, "Done over there.", ALL_LIT),
    STEP("Bring all four lanterns back with one seal: tend here, then tend from the pool.", "F1 / Ctrl+Q", TEND_ALL, "A word for the whole garden.", ALL_LIT, DARKEN, NONE_MARKER)
};
#define LESSON(a,t,b,p) {t,b,a,sizeof(a)/sizeof((a)[0]),p}
const TrainingLesson training_lessons[TRAINING_LESSON_COUNT] = {
    LESSON(first_steps,"First Steps","Look, walk, run, jump, and meet Bunbuku.",false),
    LESSON(claws,"Claws and Belly Drum","Claws, combos, rolling, and breaking a shield.",false),
    LESSON(glyphcraft,"Glyphcraft","Draw, cast, rewind, and recover from an invalid glyph.",false),
    LESSON(satchel,"Satchel, Journal and Map","Rice, ink, Cho, the journal, the map, and the pause menu.",false),
    LESSON(spellbook,"The Spellbook","Save and cast your favourite seal.",false),
    LESSON(workbench,"The Workbench","Edit, preview, and keep your own words.",false),
    LESSON(many,"Many at Once","Light every lantern; repeat directional movements.",true),
    LESSON(holding,"Holding a Spell","Hold a word and echo it across the water.",true),
    LESSON(numbers,"Names and Numbers","Sums, locals, property reads, and conditional spells.",true),
    LESSON(own_word,"A Word of Your Own","Define a word, then use it here and across the water.",true)
};

static const Vec3 standing_spot = {0, 0, 3};
static const Vec3 walk_spot = {-4, 0, 3};
enum { FAR_LANTERN_ROLE = 2, NEAR_LANTERN_ROLE = 3 };

static Vec3 on_ground(const Game *g, float x, float z) {
    return V3(x, terrain_height(g->terrain, x, z), z);
}
static void prop(Game *g, ObjectKind kind, float x, float z, bool movable, uint8_t role) {
    if (g->object_count >= MAX_OBJECTS)
        return;
    WorldObject *o = &g->objects[g->object_count++];
    *o = (WorldObject){
        .body = {.pos = on_ground(g, x, z), .mass = 1, .friction = 7,
                 .gravity_scale = 1, .radius = .4f, .grounded = true},
        .kind = kind, .active = true, .movable = movable,
        .integrity = 100, .role = role, .shrine = 254
    };
}
static void near_lanterns(Game *g) {
    prop(g, OBJECT_LANTERN, -3, 0, false, NEAR_LANTERN_ROLE);
    prop(g, OBJECT_LANTERN, 3, 0, false, NEAR_LANTERN_ROLE);
}
static void far_lanterns(Game *g) {
    /* About twelve paces from the player to the pool; another twelve to the shore.
       Nearby lanterns lie behind the reach of an echo in the final primer lesson. */
    prop(g, OBJECT_WATER, 0, 15.5f, false, 0);
    prop(g, OBJECT_LANTERN, -2, 25, false, FAR_LANTERN_ROLE);
    prop(g, OBJECT_LANTERN, 2, 25, false, FAR_LANTERN_ROLE);
}
static void stone_pair(Game *g, float stone_x, float plinth_x, float z) {
    prop(g, OBJECT_STONE, stone_x, z, true, 0);
    prop(g, OBJECT_STONE, plinth_x, z, false, 1);
}
static Creature *dummy(Training *t, Game *g) {
    return t->dummy >= 0 && t->dummy < g->creature_count ? &g->creatures[t->dummy] : NULL;
}
static void enter_lesson(Training *t, Game *g, int lesson) {
    t->lesson = lesson;
    t->index = 0;
    t->npc = t->dummy = -1;
    t->entered = false;
    t->finished = false;
    g->object_count = g->creature_count = 0;
    memset(g->life_journey,0,sizeof g->life_journey);g->cold_count=0;g->cold_stream_at=0;
    g->hero.body.pos = on_ground(g, 0, -3);
    g->hero.body.grounded = true;
    g->hero.body.velocity = V3(0, 0, 0);
    g->hero.yaw = 0;
    g->hero.ink = g->hero.max_ink;
    g->hero.hp = 100;
    g->hero.stamina = 100;
    g->hero.combo = 0;
    combat_reset(g);
    memset(g->fields, 0, sizeof g->fields);
    memset(g->doses, 0, sizeof g->doses);
    memset(g->shots, 0, sizeof g->shots);
    if (lesson == 0) {
        Creature *guide = game_spawn(g, OTTER, on_ground(g, -4, 8), false, true, -1);
        if (guide) {
            guide->role = TRAINING_DUMMY_ROLE;
            guide->boss_anchored = true;
            t->npc = (int)(guide - g->creatures);
        }
    }
    if (lesson == 1 || lesson == 2) {
        Creature *d = game_spawn(g, RIVAL_DARUMA,
                                  lesson == 1 ? on_ground(g, -3, 3) : on_ground(g, 4, 2),
                                  lesson == 1, false, -1);
        if (d) {
            d->role = TRAINING_DUMMY_ROLE;
            d->hp = d->max_hp = 60;
            d->boss_anchored = true;
            d->boss_anchor = d->body.pos;
            t->dummy = (int)(d - g->creatures);
        }
    }
    if (lesson != 0 && lesson != 1 && lesson != 3 && lesson != 7)
        near_lanterns(g);
    if (lesson == 6) {
        stone_pair(g, -6, -2, 8);
        stone_pair(g, -6, 0, 11);
    }
    if (lesson == 7 || lesson == 9)
        far_lanterns(g);
    if (lesson == 8)
        g->hero.body.pos = on_ground(g, standing_spot.x, standing_spot.z);
}

void training_start(Training *t, Game *g, int lesson, bool sequential) {
    uint16_t completed = t->lesson_done;
    ModLessonProgress mod_completed=t->custom_done;
    *t = (Training){.lesson_done = completed, .sequential = sequential,.custom_done=mod_completed};
    if (lesson < 0 || lesson >= TRAINING_LESSON_COUNT)
        lesson = 0;
    enter_lesson(t, g, lesson);
}
static void custom_prop(Training*t,Game*g,ModLessonProp spec){
    switch(spec.kind){
    case LESSON_LANTERN:prop(g,OBJECT_LANTERN,spec.x,spec.z,false,NEAR_LANTERN_ROLE);break;
    case LESSON_SPROUT:prop(g,OBJECT_SPROUT,spec.x,spec.z,false,0);break;
    case LESSON_STONE:prop(g,OBJECT_STONE,spec.x,spec.z,true,0);break;
    case LESSON_PLINTH:prop(g,OBJECT_STONE,spec.x,spec.z,false,1);break;
    case LESSON_POOL:prop(g,OBJECT_WATER,spec.x,spec.z,false,0);break;
    case LESSON_DUMMY:case LESSON_GUIDE:{
        bool dummy=spec.kind==LESSON_DUMMY;
        Creature*c=game_spawn(g,dummy?RIVAL_DARUMA:OTTER,on_ground(g,spec.x,spec.z),dummy,!dummy,-1);
        if(c){c->role=TRAINING_DUMMY_ROLE;c->boss_anchored=true;c->boss_anchor=c->body.pos;
            if(dummy){c->hp=c->max_hp=60;t->dummy=(int)(c-g->creatures);}
            else t->npc=(int)(c-g->creatures);}
        break;}
    }
}
static void custom_refresh(Training*t){
    if(!t->custom||t->index<0||(unsigned)t->index>=t->custom->step_count)return;
    const ModLessonStep*s=t->custom->steps+t->index;
    t->custom_step=(TrainingStep){.text=s->text,.keys=s->keys[0]?s->keys:NULL,.recipe=s->recipe[0]?s->recipe:NULL,.cheer=s->cheer};
}
static void custom_enter(Training*,Game*,float yaw);
void training_start_custom(Training*t,Game*g,const ModLesson*lesson){
    if(!t||!g||!lesson||!lesson->step_count||g->mode!=TRAINING)return;
    uint16_t completed=t->lesson_done;ModLessonProgress done=t->custom_done;
    *t=(Training){.lesson_done=completed,.custom_done=done};
    enter_lesson(t,g,0);
    g->object_count=g->creature_count=0;t->npc=t->dummy=-1;
    t->lesson=-1;t->custom=lesson;
    t->custom_lesson=(TrainingLesson){.title=lesson->title,.blurb=lesson->blurb,.count=lesson->step_count};
    for(unsigned k=0;k<lesson->prop_count;k++)custom_prop(t,g,lesson->props[k]);
    custom_refresh(t);custom_enter(t,g,g->hero.yaw);t->custom_clear_page=t->custom_step.recipe!=NULL;
    game_notice(g,lesson->title);
}
const TrainingLesson *training_lesson_view(const Training*t){
    if(!t)return NULL;
    if(t->custom)return &t->custom_lesson;
    return t->lesson>=0&&t->lesson<TRAINING_LESSON_COUNT?training_lessons+t->lesson:NULL;
}
School training_recipe_school(const Training*t){
    if(t&&t->custom&&t->index>=0&&(unsigned)t->index<t->custom->step_count)return t->custom->steps[t->index].school;
    return MANDALA;
}
const TrainingStep *training_step(const Training *t) {
    if(t&&t->custom)return !t->finished&&(unsigned)t->index<t->custom->step_count?&t->custom_step:NULL;
    if (!t || t->finished || t->lesson < 0 || t->lesson >= TRAINING_LESSON_COUNT)
        return NULL;
    const TrainingLesson *l = &training_lessons[t->lesson];
    return t->index >= 0 && (unsigned)t->index < l->count ? &l->steps[t->index] : NULL;
}
int training_npc(const Training *t, const Game *g) {
    return t->npc >= 0 && t->npc < g->creature_count && g->creatures[t->npc].alive ? t->npc : -1;
}
bool training_marker(const Training *t, const Game *g, Vec3 *out) {
    const TrainingStep *s = training_step(t);
    if (!s || !out)
        return false;
    if(t->custom){
        const ModLessonStep*step=t->custom->steps+t->index;
        if(step->has_marker){*out=on_ground(g,step->marker.x,step->marker.z);out->y+=.08f;return true;}
        for(unsigned k=0;k<step->condition_count;k++)if(step->conditions[k].kind==LESSON_NEAR){
            *out=on_ground(g,step->conditions[k].x,step->conditions[k].z);out->y+=.08f;return true;
        }
        return false;
    }
    int index;
    switch (s->marker) {
    case WALK_MARKER: *out = on_ground(g, walk_spot.x, walk_spot.z); break;
    case STAND_MARKER: *out = on_ground(g, standing_spot.x, standing_spot.z); break;
    case DUMMY_MARKER: case BUNBUKU_MARKER:
        index = s->marker == DUMMY_MARKER ? t->dummy : t->npc;
        if (index < 0 || index >= g->creature_count)
            return false;
        *out = g->creatures[index].body.pos;
        break;
    default: return false;
    }
    out->y += .08f;
    return true;
}
static bool source_matches(const char *a, const char *b) {
    if (!a || !b)
        return false;
    MandalaLowered left,right;SpellError error;
    if(!mandala_legacy(a)){if(!mandala_lower(a,&left,&error))return false;a=left.text;}
    if(!mandala_legacy(b)){if(!mandala_lower(b,&right,&error))return false;b=right.text;}
    do {
        while (isspace((unsigned char)*a)) ++a;
        while (isspace((unsigned char)*b)) ++b;
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return false;
    } while (*a++ && *b++);
    return true;
}
static bool lantern_state(const Game *g, int role, bool all) {
    bool seen = false, lit = false;
    for (int i = 0; i < g->object_count; ++i) {
        const WorldObject *o = &g->objects[i];
        if (!o->active || o->kind != OBJECT_LANTERN || (role && o->role != role))
            continue;
        if (all && o->radiance < .95f)
            return false;
        seen = true;
        lit |= o->radiance >= .95f;
    }
    return all ? seen : lit;
}
static bool all_stones_home(const Game *g) {
    int count = 0;
    for (int i = 0; i < g->object_count; ++i) {
        const WorldObject *o = &g->objects[i];
        if (!o->active || o->kind != OBJECT_STONE || !o->movable)
            continue;
        bool seated = false;
        for (int j = 0; j < g->object_count; ++j) {
            const WorldObject *p = &g->objects[j];
            if (p->active && p->kind == OBJECT_STONE && !p->movable && p->role == 1 &&
                xzdist(o->body.pos, p->body.pos) < .65f) {
                seated = true;
                break;
            }
        }
        if (!seated)
            return false;
        ++count;
    }
    return count > 0;
}
static void enter_step(Training *t, Game *g, const TrainingStep *s, float view_yaw) {
    Creature *d = dummy(t, g);
    if (d && !d->alive) {
        d->alive = true;
        d->hp = d->max_hp;
    }
    switch (s->setup) {
    case SHIELD:
        if (d) { d->hostile = true; d->shield = true; d->recover = 0; }
        g->hero.ink = g->hero.max_ink;
        break;
    case DARKEN:
        for (int i = 0; i < g->object_count; ++i)
            if (g->objects[i].kind == OBJECT_LANTERN)
                g->objects[i].radiance = 0;
        g->hero.ink = g->hero.max_ink;
        break;
    case HURT: g->hero.hp = 45; if (!g->hero.rice) g->hero.rice = 1; break;
    case DRAIN: g->hero.ink = 2; if (!g->hero.pots) g->hero.pots = 1; break;
    case THIRD_STONE: stone_pair(g, 6, 2, 6); break;
    default: break;
    }
    t->entered = true;
    t->elapsed = 0;
    t->yaw = view_yaw;
    t->dummy_hp = d ? d->hp : 0;
    t->rice = g->hero.rice;
    t->pots = g->hero.pots;
    t->events = 0;
    t->cast_matched = false;
    t->observed = false;
    t->last_position = g->hero.body.pos;
}
static bool completed(Training *t, Game *g, const TrainingStep *s, const TrainingFrame *f, float speed) {
    const Hero *h = &g->hero;
    const Vec3 p = h->body.pos;
    const Creature *d = dummy(t, g);
    const bool stand = xzdist(p, standing_spot) < 2.5f;
    const bool hit = d && d->hp < t->dummy_hp - .05f;
    switch (s->test) {
    case LOOK: return fabsf(remainderf(f->view_yaw - t->yaw, LEAF_TAU)) > .8f;
    case WALK: return xzdist(p, walk_spot) < 1.8f;
    case RUN: return speed > 8.5f;
    case JUMP: return !h->body.grounded && h->body.velocity.y > .1f;
    case TALK: return f->view == TRAIN_PLAY && (t->events & TRAIN_TALK);
    case APPROACH: return d && xzdist(p, d->body.pos) < 4;
    case CLAW: case HIT: return hit;
    case COMBO: return h->combo == 3 && h->attack_cd > 0;
    case ROLL: return h->dodge > 0;
    case GUARD: return d && !d->shield && d->recover > 0;
    case STAND: return stand;
    case DRAW: case SKIP_BLOT: return f->view == TRAIN_DRAW;
    case DRAFT: return f->view == TRAIN_DRAW && source_matches(f->source, s->recipe);
    case LIT: return (t->events & TRAIN_CAST) && lantern_state(g, 0, false);
    case REWIND: return (t->events & TRAIN_REWIND) && !lantern_state(g, 0, false);
    case BLOT: return (t->events & TRAIN_CAST_FAILED) && t->cast_matched;
    case COMBINE: return hit && (t->events & TRAIN_CAST) && lantern_state(g, 0, false);
    case RICE: return h->rice < t->rice && h->hp > 45;
    case INK: return h->pots < t->pots && h->ink > 2;
    case HINT: return (t->events & TRAIN_HINT) != 0;
    case OPEN_JOURNAL: return f->view == TRAIN_JOURNAL;
    case OPEN_MAP: return f->view == TRAIN_MAP;
    case PLAYING: return f->view == TRAIN_PLAY;
    case PAUSED: return f->view == TRAIN_PAUSE;
    case SLOT: return (t->events & TRAIN_SLOT) && source_matches(h->spell_slots[0], LIGHT);
    case HOME_CURSOR: return f->view == TRAIN_DRAW && f->caret == 0;
    case UNDO: return (t->events & TRAIN_UNDO) != 0;
    case REDO: return (t->events & TRAIN_REDO) != 0;
    case PREVIEW: return (t->events & TRAIN_PREVIEW) != 0;
    case KEEP:
        if (!(t->events & TRAIN_PAGE))
            return false;
        for (unsigned i = 0; i < sizeof h->spell_pages / sizeof *h->spell_pages; ++i)
            if (h->spell_page_school[i] == MANDALA &&
                source_matches(h->spell_pages[i], t->lesson == 5 ? DOUBLE_DEFINE : TEND_DEF))
                return true;
        return false;
    case CAST_RECIPE: return (t->events & TRAIN_CAST) && t->cast_matched;
    case ALL_LIT: return (t->events & TRAIN_CAST) && lantern_state(g, 0, true);
    case STONES_HOME: return (t->events & TRAIN_CAST) && all_stones_home(g);
    case HERE_LIT: return (t->events & TRAIN_CAST) && lantern_state(g, NEAR_LANTERN_ROLE, true);
    case FAR_LIT: return (t->events & TRAIN_CAST) && lantern_state(g, FAR_LANTERN_ROLE, false);
    case STAND_DRAW: return stand && f->view == TRAIN_DRAW;
    }
    return false;
}
/* Native equivalents of source BEGIN and DONE callbacks. They are evaluated
   only inside the isolated training world, never against a campaign save. */
static void custom_enter(Training*t,Game*g,float yaw){
    const ModLessonStep*s=t->custom->steps+t->index;
    for(unsigned k=0;k<s->action_count;k++){
        ModLessonAction a=s->actions[k];Creature*d=dummy(t,g);
        switch(a.kind){
        case LESSON_REFILL:g->hero.ink=g->hero.max_ink;break;
        case LESSON_DARKEN:for(int j=0;j<g->object_count;j++)if(g->objects[j].kind==OBJECT_LANTERN)g->objects[j].radiance=0;break;
        case LESSON_SHIELD:if(d){d->shield=true;d->hostile=true;d->recover=0;}break;
        case LESSON_HURT:g->hero.hp=45;if(!g->hero.rice)g->hero.rice=1;break;
        case LESSON_DRAIN:g->hero.ink=.5f;if(!g->hero.pots)g->hero.pots=1;break;
        case LESSON_SPAWN:custom_prop(t,g,a.prop);break;
        }
    }
    Creature*d=dummy(t,g);if(d&&!d->alive){d->alive=true;d->hp=d->max_hp;}
    t->entered=true;t->elapsed=0;t->yaw=yaw;t->dummy_hp=d?d->hp:0;
    t->rice=g->hero.rice;t->pots=g->hero.pots;t->events=0;t->cast_matched=false;t->observed=false;t->last_position=g->hero.body.pos;
}
static bool custom_text_matches(School school,const char*a,const char*b){
    if(school==MANDALA)return source_matches(a,b);
    if(!a||!b)return false;
    for(;;){while(isspace((unsigned char)*a))a++;while(isspace((unsigned char)*b))b++;
        if(tolower((unsigned char)*a)!=tolower((unsigned char)*b))return false;
        if(!*a)return true;
        a++;b++;
    }
}
static bool custom_complete(const Training*t,const Game*g,const TrainingFrame*f,float speed){
    const ModLessonStep*s=t->custom->steps+t->index;const Hero*h=&g->hero;
    const Creature*d=t->dummy>=0&&t->dummy<g->creature_count?g->creatures+t->dummy:NULL;
    for(unsigned k=0;k<s->condition_count;k++){
        ModLessonCondition c=s->conditions[k];bool ok=false;
        switch(c.kind){
        case LESSON_EVENT:ok=(t->events&c.events)!=0;break;
        case LESSON_NEAR:ok=xzdist(h->body.pos,V3(c.x,0,c.z))<c.value;break;
        case LESSON_SPEED:ok=speed>=c.value;break;
        case LESSON_ELAPSED:ok=t->elapsed>=c.value;break;
        case LESSON_LOOK:ok=fabsf(remainderf(f->view_yaw-t->yaw,LEAF_TAU))>=c.value;break;
        case LESSON_JUMP:ok=!h->body.grounded&&h->body.velocity.y>.1f;break;
        case LESSON_ROLL:ok=h->dodge>0;break;
        case LESSON_COMBO:ok=h->combo==3&&h->attack_cd>0;break;
        case LESSON_HIT:ok=d&&d->hp<t->dummy_hp-.05f;break;
        case LESSON_GUARD:ok=d&&!d->shield&&d->recover>0;break;
        case LESSON_LIT:ok=lantern_state(g,0,false);break;
        case LESSON_ALL_LIT:ok=lantern_state(g,0,true);break;
        case LESSON_DRAFT:ok=f->view==TRAIN_DRAW&&custom_text_matches(s->school,f->source,s->recipe);break;
        case LESSON_CAST:ok=(t->events&TRAIN_CAST)&&t->cast_matched;break;
        case LESSON_RICE:ok=h->rice<t->rice&&h->hp>45;break;
        case LESSON_INK:ok=h->pots<t->pots&&h->ink>.5f;break;
        case LESSON_FIELD_COUNT:{unsigned count=0;for(int j=0;j<MAX_FIELDS;j++)count+=g->fields[j].active;ok=count>=(unsigned)c.value;break;}
        }
        if(!ok)return false;
    }
    return true;
}
static bool custom_update(Training*t,Game*g,const TrainingFrame*f,float dt){
    if(g->mode!=TRAINING||!t->custom||t->finished||(unsigned)t->index>=t->custom->step_count)return false;
    const ModLessonStep*s=t->custom->steps+t->index;
    if(!t->entered)custom_enter(t,g,f->view_yaw);
    t->events|=f->events;
    if(f->events&(TRAIN_CAST|TRAIN_CAST_FAILED))t->cast_matched=custom_text_matches(s->school,f->cast_source,s->recipe);
    if(dt>0)t->elapsed+=dt;
    float speed=dt>0?xzdist(g->hero.body.pos,t->last_position)/dt:0;t->last_position=g->hero.body.pos;
    bool skip_lesson=(t->events&TRAIN_SKIP_LESSON)!=0,skip=(t->events&TRAIN_SKIP)!=0;
    bool eligible=f->view<=TRAIN_OTHER&&(s->modes&(1u<<f->view));
    /* R39 coach tests live conditions only after minimum dwell, in an
       allowed view. Action/event predicates themselves compare step marks. */
    bool done=eligible&&t->elapsed>=.6f&&custom_complete(t,g,f,speed);
    if(!skip&&!skip_lesson&&!done)return false;
    if(!skip&&!skip_lesson)game_notice(g,s->cheer);
    t->entered=false;
    if(!skip_lesson&&++t->index<(int)t->custom->step_count){
        custom_refresh(t);custom_enter(t,g,f->view_yaw);
        t->custom_clear_page=t->custom_step.recipe!=NULL;return true;
    }
    if(!skip_lesson)mod_lesson_progress_mark(&t->custom_done,t->custom->id);
    t->finished=true;game_notice(g,"Lesson complete.");return true;
}
bool training_update(Training *t, Game *g, const TrainingFrame *f, float dt) {
    if(t&&t->custom)return custom_update(t,g,f,dt);
    const TrainingStep *s = training_step(t);
    if (g->mode != TRAINING || !s)
        return false;
    if (!t->entered)
        enter_step(t, g, s, f->view_yaw);
    t->events |= f->events;
    if (f->events & (TRAIN_CAST | TRAIN_CAST_FAILED))
        t->cast_matched = source_matches(f->cast_source, s->recipe);
    if (dt > 0)
        t->elapsed += dt;
    float speed = dt > 0 ? xzdist(g->hero.body.pos, t->last_position) / dt : 0;
    t->last_position = g->hero.body.pos;
    bool skip_lesson = (t->events & TRAIN_SKIP_LESSON) != 0;
    bool skip = (t->events & TRAIN_SKIP) != 0;
    t->observed |= completed(t, g, s, f, speed);
    if (!skip && !skip_lesson && (t->elapsed < .6f || !t->observed))
        return false;
    if (!skip && !skip_lesson)
        game_notice(g, s->cheer);
    t->entered = false;
    if (++t->index < (int)training_lessons[t->lesson].count && !skip_lesson) {
        enter_step(t, g, training_step(t), f->view_yaw);
        return true;
    }
    if (!skip_lesson)
        t->lesson_done |= (uint16_t)(1u << t->lesson);
    if (t->sequential && t->lesson != 5 && t->lesson + 1 < TRAINING_LESSON_COUNT) {
        enter_lesson(t, g, t->lesson + 1);
        enter_step(t, g, training_step(t), g->hero.yaw);
    } else {
        t->finished = true;
        game_notice(g, t->sequential && t->lesson == 5 ? "Grove course complete. The Primer awaits."
                                                      : "Lesson complete.");
    }
    return true;
}

/* Cho starts with a clue, then names the relevant game mechanic, then offers a
   recipe pattern. These are suggestions; the game never edits the player's page. */
const char *training_cho_hint(const Game *g, uint8_t asks[8]) {
    static const char *const clues[SHRINE_COUNT][3] = {
        {"Cho: The glass is intact. Only the light has been taken. Grove primer: Many at Once.",
         "Cho: Radiance belongs to the lantern. Restore it to 1; name all-lanterns to affect several.",
         "Cho: Write radiance of all-lanterns becomes 1. Cast within fourteen paces."},
        {"Cho: Look at the seats beneath the stones. The wear marks point in the direction they need to roll.",
         "Cho: Each shove moves a stone two paces. Repeat a safe move until it reaches its plinth.",
         "Cho: Repeat 2 times, push all east, then end. Change the direction as needed."},
        {"Cho: The far shore is out of brush reach, but the Moon Pool is not. Grove primer: Holding a Spell.",
         "Cho: Echo casts a block from a Moon Pool. Use it to restore both light and growth.",
         "Cho: Use echo, then radiance of all-lanterns becomes 1 and growth of all-sprouts becomes 1 on separate lines. Finish with end."},
        {"Cho: First see what this bank needs, then look across the water. Grove primer: A Word of Your Own.",
         "Cho: Put light and growth clauses in a named word, then use it here and in an echo. Calming reaches wisps.",
         "Cho: Define word tend, write the radiance clause, then end. Invoke tend here and inside an echo. Add growth and calm."},
        {"Cho: Not all four stones roll along the same line. Grove primer: Many at Once.",
         "Cho: Stand by each unsolved stone and send it along the right axis. Seated stones won't move.",
         "Cho: Use shove east;, shove west;, shove north;, or shove south; inside a seal. Repeat only where needed."},
        {"Cho: The oases are farther apart than they look. Grove primer: A Word of Your Own.",
         "Cho: Write the recovery clauses once in a word. Walk between oases and call it from each bank.",
         "Cho: Define word tend, write the radiance clause, end, then invoke tend. Extend it with growth."},
        {"Cho: The terrace is more than its bell. Look for stones, plants, lanterns, and restless wisps.",
         "Cho: Seat the stones, restore light and growth, and weave a calm clause for the wisps.",
         "Cho: Try calm all-wisps; in a seal where the wisps are in reach. The other props each need their own clause."},
        {"Cho: The pools form stepping-stones for a voice, not a body. Grove primer: Holding a Spell.",
         "Cho: Nested echoes move the casting point from one pool to the next. Each level needs a new pool in reach.",
         "Cho: Write echo twice, the radiance clause, then end twice. Restore growth in the same clause."}
    };
    int nearest = -1;
    float best = 34;
    for (int i = 0; i < SHRINE_COUNT; ++i) {
        const ShrineDef *s = &shrine_defs[i];
        if ((g->shrine_solved & (1u << i)) ||
            (g->shrine_solved & s->prerequisite) != s->prerequisite)
            continue;
        float range = xzdist(g->hero.body.pos,V3(s->x, 0, s->z));
        if (range < best) {
            best = range;
            nearest = i;
        }
    }
    if (nearest < 0)
        return "Cho: Explore the valley, speak to its people, and try your glyphs.";
    uint8_t rung = asks[nearest] < 2 ? asks[nearest]++ : 2;
    return clues[nearest][rung];
}
