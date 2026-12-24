#include "source_vfx.h"
#include "story.h"
#include "magic.h"
#include "landmarks.h"
#include "community.h"
#include "life.h"
#include "village_plan.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "story_data.inc"
typedef struct {uint8_t route,stage,wave; Species species;float x,z;} StoryWavePoint;
#include "r39_story.h"
static bool source_route(const Game *g,const Pilgrimage *run){return g->terrain->reference_grid&&!run->accord;}
static bool source_accord(const Game *g,const Pilgrimage *run){return g->terrain->reference_grid&&run->accord;}
static float source_radius(const Pilgrimage *run){return run->witness?(run->stage==2?5.f:8.5f):(run->stage==27?8.5f:12.f);}
static void witness_record(Game *g,unsigned index){landmarks_record_lore(g,38+index);}
static void source_supplies(Game *g){g->hero.hp=100;g->hero.ink=g->hero.max_ink;int rice=g->hero.rank>=3?3:2,pots=g->hero.rank>=3?2:1;if(g->hero.rice<rice)g->hero.rice=rice;if(g->hero.pots<pots)g->hero.pots=pots;}

enum { STAGE_COUNT = sizeof pilgrimage_stages / sizeof pilgrimage_stages[0],
       ACCORD_COUNT = sizeof accord_stages / sizeof accord_stages[0],
       WITNESS_COUNT = sizeof witness_stages / sizeof witness_stages[0],
       SOURCE_CAMPAIGN_END=32, SOURCE_WITNESS_END=33, SOURCE_ACCORD_END=34, SOURCE_ACCORD_BOSS=35, SOURCE_ACCORD_COURT=36, SOURCE_ACCORD_WIN=37, SOURCE_ACCORD_TALK=40 };
_Static_assert(sizeof(Pilgrimage)==68,"Keep existing save layout");

unsigned pilgrimage_colours(const Pilgrimage *run) {
    if (run->accord || run->witness) return 4;
    return (run->stage > 1) + (run->stage > 4) + (run->stage > 11) + (run->stage > 21);
}

unsigned pilgrimage_pigment_count(const Pilgrimage *run) {
    if(!run || !run->enabled || run->accord || run->witness) return 0;
    if(run->finished) return STAGE_COUNT+1u;
    unsigned count=run->stage+(run->page>0&&!run->dialogue_tag ? 1u : 0u);
    return count>STAGE_COUNT?STAGE_COUNT:count;
}

bool pilgrimage_pigment_at(const Pilgrimage *run,unsigned index,PilgrimagePigment *zone) {
    if(!zone || index>=pilgrimage_pigment_count(run)) return false;
    if(index==STAGE_COUNT) {
        *zone=(PilgrimagePigment){0,0,720.f};
        return true;
    }
    const PilgrimageStage *s=run->serpent&&index==3?&serpent_archive:&pilgrimage_stages[index];
    bool village=index==6 || index==12 || index==17 || index==21;
    *zone=(PilgrimagePigment){s->x,s->z,index==0?8.f:village?100.f:s->action==PILGRIM_TALK?35.f:65.f};
    return true;
}

float pilgrimage_saturation(const Pilgrimage *run, Vec3 focus) {
    if (!run->enabled || run->finished || run->accord || run->witness)
        return 1.f;
    float saturation = .08f;
    for (unsigned i = 0; i < run->stage && i < STAGE_COUNT; ++i) {
        const PilgrimageStage *s = run->serpent&&i==3?&serpent_archive:&pilgrimage_stages[i];
        bool village = i == 6 || i == 12 || i == 17 || i == 21;
        float range = i == 0 ? 8 : village ? 100 : s->action == PILGRIM_TALK ? 35 : 65;
        float dist = xzdist(focus, V3(s->x,0,s->z));
        float blend = smoothstep(range * .62f, range, dist);
        saturation = fmaxf(saturation, 1 - .92f * blend);
    }
    return saturation;
}

unsigned pilgrimage_length(void) {
    return STAGE_COUNT;
}

unsigned pilgrimage_route_length(const Pilgrimage *run) {
    return run->witness ? WITNESS_COUNT : run->accord ? ACCORD_COUNT : STAGE_COUNT;
}

const PilgrimageStage *pilgrimage_stage_at(const Pilgrimage *run,unsigned stage){
    if(!run||stage>=pilgrimage_route_length(run))return NULL;
    if(run->witness)return &witness_stages[stage];
    if(run->accord)return &accord_stages[stage];
    if(run->serpent){switch(stage){
        case 0:return &serpent_awake;case 2:return &serpent_crossing;
        case 3:return &serpent_archive;case 21:return &serpent_lotus;default:break;
    }}
    return &pilgrimage_stages[stage];
}
const PilgrimageStage *pilgrimage_current(const Pilgrimage *run){
    if(!run->enabled||run->finished)return NULL;
    if(run->witness&&run->ending)return run->ending==1?&witness_remember:&witness_rest;
    return pilgrimage_stage_at(run,run->stage);
}
AccordTalk accord_npc_talk(const Game *g,AccordNPC npc){
    const Pilgrimage *r=&g->pilgrimage;if(!r->enabled||!source_accord(g,r))return ACCORD_TALK_NONE;
    /* Source demo-talk consults real world flags, not the active journal row. */
    if(npc==ACCORD_BUNBUKU)return r->stage>=1?ACCORD_TALK_SHOP:ACCORD_TALK_MEET;
    if(npc==ACCORD_MOMO&&r->stage>=1&&r->stage<4&&(g->shrine_solved&1))
        return landmarks_lore_found(g,28)?ACCORD_TALK_RETURN_TALE:ACCORD_TALK_FIND_TALE;
    if(npc==ACCORD_AZRI&&r->stage>=4&&r->stage<5)return ACCORD_TALK_SUNREED;
    if(npc==ACCORD_AZRI&&r->stage>=5&&r->stage<7)return (r->stage>=6||r->accomplished)?ACCORD_TALK_PEACE:ACCORD_TALK_WAIT;
    return ACCORD_TALK_NONE;
}
const PilgrimageStage *accord_talk_stage(AccordTalk talk){
    switch(talk){case ACCORD_TALK_MEET:return &accord_stages[0];case ACCORD_TALK_SHOP:return &source_accord_shop;
    case ACCORD_TALK_FIND_TALE:return &source_accord_find_tale;case ACCORD_TALK_RETURN_TALE:return &accord_stages[3];
    case ACCORD_TALK_SUNREED:return &accord_stages[4];case ACCORD_TALK_WAIT:return &source_accord_wait;case ACCORD_TALK_PEACE:return &accord_stages[6];default:return NULL;}
}
const char *accord_talk_speaker(AccordTalk talk,unsigned page){
    switch(talk){case ACCORD_TALK_MEET:return page==2?"Cho":page==4?"Poko":"Bunbuku";
    case ACCORD_TALK_SHOP:return "Bunbuku";case ACCORD_TALK_FIND_TALE:return "Momo Moonbark";
    case ACCORD_TALK_RETURN_TALE:return page==4?"Cho":"Momo Moonbark";
    case ACCORD_TALK_SUNREED:case ACCORD_TALK_PEACE:return page==2?"Poko":page==4?"Cho":"Azri Saffron";
    case ACCORD_TALK_WAIT:return "Azri Saffron";default:return "";}
}
static AccordNPC accord_keeper_id(const Game *g,const Creature *c){
    if(!c||!c->citizen||c->soldier)return (AccordNPC)-1;
    uint32_t id=resident_reference_identity(g,c,life_record(g,c));
    return id==571?ACCORD_MOMO:id==595?ACCORD_AZRI:(AccordNPC)-1;
}
bool accord_resident_known(const Game *g,const Creature *c){
    if(!g->pilgrimage.enabled||!source_accord(g,&g->pilgrimage))return false;
    AccordNPC id=accord_keeper_id(g,c);
    return (id==ACCORD_MOMO&&g->pilgrimage.stage>=4)||(id==ACCORD_AZRI&&g->pilgrimage.stage>=5);
}
const PilgrimageStage *pilgrimage_dialogue_stage(const Pilgrimage *run){
    if(!run->page)return NULL;
    if(run->dialogue_tag==SOURCE_CAMPAIGN_END)return &source_pilgrimage_ending;
    if(run->dialogue_tag==SOURCE_WITNESS_END)return run->ending==1?&witness_remember:&witness_rest;
    if(run->dialogue_tag==SOURCE_ACCORD_END)return &source_accord_ending;
    if(run->dialogue_tag==SOURCE_ACCORD_BOSS)return &source_accord_boss_intro;
    if(run->dialogue_tag==SOURCE_ACCORD_COURT)return &accord_stages[1];
    if(run->dialogue_tag==SOURCE_ACCORD_WIN)return &accord_stages[5];
    if(run->dialogue_tag>SOURCE_ACCORD_TALK&&run->dialogue_tag<=SOURCE_ACCORD_TALK+ACCORD_TALK_PEACE)return accord_talk_stage((AccordTalk)(run->dialogue_tag-SOURCE_ACCORD_TALK));
    if(run->dialogue_tag)return pilgrimage_stage_at(run,run->dialogue_tag-1u);
    return pilgrimage_current(run);
}
bool pilgrimage_dialogue_is_story(const Pilgrimage *run){
    return (run->dialogue_tag>=SOURCE_CAMPAIGN_END&&run->dialogue_tag<=SOURCE_ACCORD_WIN)||
        (!run->dialogue_tag&&run->accord&&(run->source_mode&PILGRIMAGE_SOURCE)&&(run->stage==1||run->stage==5));
}
const char *pilgrimage_story_chapter(const Pilgrimage *run){
    switch(run->dialogue_tag){case SOURCE_ACCORD_COURT:return "I";case SOURCE_ACCORD_BOSS:case SOURCE_ACCORD_WIN:return "III";case SOURCE_ACCORD_END:return "EPILOGUE";default:break;}
    if(!run->dialogue_tag&&run->accord&&run->page)return run->stage==1?"I":run->stage==5?"III":NULL;
    return NULL;
}
const char *pilgrimage_dialogue_speaker(const Pilgrimage *run){
    const PilgrimageStage *s=pilgrimage_dialogue_stage(run);if(!s)return "";
    if(pilgrimage_dialogue_is_story(run))return "";
    if(run->dialogue_tag>SOURCE_ACCORD_TALK&&run->dialogue_tag<=SOURCE_ACCORD_TALK+ACCORD_TALK_PEACE)return accord_talk_speaker((AccordTalk)(run->dialogue_tag-SOURCE_ACCORD_TALK),run->page);
    if(run->source_mode&PILGRIMAGE_SOURCE){
        if(run->accord){switch(run->stage){case 0:return run->page==2?"Cho":run->page==4?"Poko":"Bunbuku";
            case 3:return run->page==4?"Cho":"Momo";
            case 4:return run->page==2?"Poko":run->page==4?"Cho":"Azri";
            case 6:return run->page==2?"Poko":run->page==4?"Cho":"Azri";default:return "";}}
        if(!run->witness)return "Cho";
        unsigned stage=run->dialogue_tag?run->dialogue_tag-1u:run->stage;
        if(stage==0)return run->page==1?"Bell Echo":run->page==2?"Cho":"Poko";
        if(stage==1)return run->page==1?"Stone of Names":"Cho";
        if(stage==3)return run->page==1?"Bell Echo":"Cho";
    }
    return s->speaker;
}
static unsigned dialogue_rank(const Pilgrimage *run){
    if(!run->dialogue_tag||run->witness||run->accord||pilgrimage_dialogue_is_story(run))return 0;
    switch(run->dialogue_tag){case 3:return 2;case 7:return 3;case 13:return 4;case 22:return 5;default:return 0;}
}
unsigned pilgrimage_dialogue_count(const Pilgrimage *run){
    const PilgrimageStage *s=pilgrimage_dialogue_stage(run);unsigned n=0;
    if(s)while(n<6&&s->lines[n])n++;
    return n+(dialogue_rank(run)!=0);
}

static Vec3 ground_at(const Game *g, float x, float z) {
    return V3(x, terrain_height(g->terrain, x, z), z);
}

/* The sandbox terrain has real seas; keep the authored route, but move an
   individual marker to nearby solid land rather than placing it in water. */
static Vec3 dry_ground(const Game *g, float x, float z) {
    Vec3 wanted = ground_at(g, x, z);
    if (wanted.y > WATER_LEVEL + .25f)
        return wanted;
    for (float radius = 2; radius <= 180; radius += 2) {
        for (int i = 0; i < 24; ++i) {
            float a = i * (LEAF_TAU / 24);
            Vec3 p = ground_at(g, x + cosf(a) * radius, z + sinf(a) * radius);
            if (p.y > WATER_LEVEL + .25f)
                return p;
        }
    }
    return wanted;
}

static bool accord_keeper_position(const Game *g,AccordNPC npc,Vec3 *pos,bool active_only){
    for(int i=0;i<g->creature_count;i++){const Creature *c=&g->creatures[i];if(c->alive&&accord_keeper_id(g,c)==npc){*pos=c->body.pos;return true;}}
    if(!active_only)for(int i=0;i<g->cold_count;i++){const ColdCitizen *p=&g->cold_people[i];Creature c;
        if(life_cold_snapshot(p,&c)&&accord_keeper_id(g,&c)==npc){*pos=p->pos;return true;}}
    return false;
}
Vec3 pilgrimage_dialogue_position(const Game *g,const Pilgrimage *run){
    const PilgrimageStage *s=pilgrimage_dialogue_stage(run);if(!s)return g->hero.body.pos;
    if(source_accord(g,run)){
        Vec3 pos;const char *name=s->speaker;
        if(name&&(!strcmp(name,"Momo")||!strcmp(name,"Azri"))&&accord_keeper_position(g,!strcmp(name,"Momo")?ACCORD_MOMO:ACCORD_AZRI,&pos,false))return pos;
    }
    return ground_at(g,s->x,s->z);
}
Vec3 pilgrimage_target(const Game *g, const Pilgrimage *run) {
    if (!pilgrimage_current(run))return g->hero.body.pos;
    if(source_accord(g,run)&&(run->stage==3||run->stage==4||run->stage==6)){
        Vec3 pos;if(accord_keeper_position(g,run->stage==3?ACCORD_MOMO:ACCORD_AZRI,&pos,false))return pos;
    }
    return ground_at(g, run->checkpoint_x, run->checkpoint_z);
}

const char *pilgrimage_hint(const Pilgrimage *run) {
    const PilgrimageStage *s = pilgrimage_current(run);
    if (!s)
        return run->finished ? (run->accord ? "The trade road is open again." : "The covenant is restored.") : "";
    if (run->pending_choice)
        return "Choose whether to remember the names or lay the witness to rest";
    if (run->page)
        return "Interact to continue";
    if(!run->witness&&!run->accord&&run->stage==1)return "Restore the three lanterns of the Lantern Court";
    if (run->accomplished || s->action == PILGRIM_TALK)
        return "Reach the marker and interact";
    if (s->action == PILGRIM_COLLECT)
        return "Walk over the lost page in Petalbrook";
    if (s->action == PILGRIM_LIGHT)
        return "Cast Lantern Seal near each of the three lanterns";
    if (s->action == PILGRIM_BLOOM)
        return "Cast Growth Seal near each of the three sprouts";
    return run->count ? "Defeat every foe in this wave" : "Reach the marker and begin the encounter";
}

const char *pilgrimage_dialogue(const Pilgrimage *run){
    const PilgrimageStage *s=pilgrimage_dialogue_stage(run);if(!s)return NULL;
    unsigned n=0;while(n<6&&s->lines[n])n++;
    if(run->page<=n)return s->lines[run->page-1];
    unsigned rank=dialogue_rank(run);return rank&&run->page==n+1?source_rank_lines[rank]:NULL;
}

static Color pigment(uint8_t index) {
    switch (index) {
    case 1: return RGB(.45f,.82f,.37f);
    case 2: return RGB(.78f,.89f,1);
    case 3: return RGB(1,.46f,.23f);
    case 4: return RGB(.27f,.73f,1);
    case 5: return RGB(.72f,.32f,.68f);
    default: return RGB(1,.79f,.35f);
    }
}

static int reserve_object(Game *g) {
    for (int i = 0; i < g->object_count; ++i)
        if (!g->objects[i].active)
            return i;
    if (g->object_count < MAX_OBJECTS)
        return g->object_count++;
    return -1;
}

static void stage_props(Game *g, Pilgrimage *run, const PilgrimageStage *s) {
    Vec3 target = pilgrimage_target(g, run);
    for (unsigned i = 0; i < PILGRIMAGE_PROP_COUNT; ++i) {
        if (run->props[i] && run->props[i]<=g->object_count && g->objects[run->props[i] - 1].active)
            continue;
        int slot = reserve_object(g);
        if (slot < 0)
            return;
        float angle = LEAF_TAU * i / PILGRIMAGE_PROP_COUNT;
        static const float offsets[3][2]={{-3,-2},{4,1.5f},{1,5}};
        Vec3 p = source_route(g,run)?ground_at(g,target.x+offsets[i][0],target.z+offsets[i][1]):dry_ground(g, target.x + 2.8f*cosf(angle), target.z + 2.8f*sinf(angle));
        g->source_object_ids[slot]=source_entity_create(g);
        g->objects[slot] = (WorldObject){
            .body = {.pos = p, .mass = 5, .radius = .23f, .friction = 9, .gravity_scale = 1},
            .kind = s->action == PILGRIM_LIGHT ? OBJECT_LANTERN : OBJECT_SPROUT,
            .integrity = 30, .active = true
        };
        run->props[i] = (uint8_t)(slot + 1);
    }
}

static Species speaker_species(const Pilgrimage *run) {
    if (run->accord)
        return run->stage == 0 ? TANUKI : run->stage == 3 ? FOX : HUMAN;
    switch (run->stage) {
    case 3: return TANUKI;
    case 6: return FOX;
    case 10: case 16: return HUMAN;
    case 12: return CRANE;
    case 20: return OTTER;
    default: return SONGBIRD;
    }
}

/* Spawn only the current speaker; story dialogue uses the stable marker and
   does not get replaced by the generic villager conversation. */
static void place_speaker(Game *g, Pilgrimage *run) {
    Vec3 p = pilgrimage_target(g, run);
    Creature *npc = game_spawn(g, speaker_species(run), p, false, true, -1);
    if (npc)
        run->speaker = (uint16_t)(npc - g->creatures + 1);
}

static void activate(Game *g, Pilgrimage *run) {
    const PilgrimageStage *s = pilgrimage_current(run);
    if (!s)
        return;
    Vec3 p = (source_route(g,run)||source_accord(g,run))?ground_at(g,s->x,s->z):dry_ground(g, s->x, s->z);
    run->checkpoint_x = p.x;
    run->checkpoint_z = p.z;
    if (s->action == PILGRIM_TALK && !run->witness && !source_route(g,run)&&!source_accord(g,run))
        place_speaker(g, run);
    if ((s->action == PILGRIM_LIGHT || s->action == PILGRIM_BLOOM)&&!(source_route(g,run)&&!run->witness&&run->stage==1)&&!source_accord(g,run))
        stage_props(g, run, s);
    game_notice(g, s->title);
}

static void story_start(Game *g, Pilgrimage *run, bool accord, bool witness) {
    *run = (Pilgrimage){.enabled = true, .serpent = g->hero.species == SERPENT, .accord = accord, .witness = witness,
                        .last_safe_x = g->hero.body.pos.x, .last_safe_z = g->hero.body.pos.z,
                        .source_mode=(g->terrain->reference_grid?PILGRIMAGE_SOURCE:0)|(witness?PILGRIMAGE_WITNESS_DEMO:0)};
    if (!accord && !witness)
        g->colours = (int)pilgrimage_colours(run);
    magic_progression_step(g);
    if(source_route(g,run)){if(!witness){source_supplies(g); if(run->serpent){for(int i=0;i<TOWN_COUNT;i++){if(!strcmp(town_defs[i].name,"Lotus Landing"))g->towns[i].trust=12; if(!strcmp(town_defs[i].name,"Sunreed"))g->towns[i].trust=-16;}}}activate(g,run);return;}
    if(source_accord(g,run)){
        /* Fresh source demo is unranked: only the real three-light recipe and
           piercing Strike are equipped before the two NPC lessons. */
        g->hero.rank=1;g->hero.max_ink=g->hero.ink=8;g->hero.rice=g->hero.pots=0;
        SpellError err;for(int i=0;i<SPELL_SLOT_COUNT;i++)spell_slot_put(&g->hero,i,MANDALA,"",&err);
        spell_slot_put(&g->hero,0,MANDALA,"inscribe ThreeLights\nradiance of nearest-lantern becomes 1\nradiance of nearest-lantern becomes 1\nradiance of nearest-lantern becomes 1",&err);
        spell_slot_put(&g->hero,1,MANDALA,"inscribe Strike\npiercing of nearest-foe becomes 1",&err);
        activate(g,run);return;
    }
    SpellError error;
    spell_slot_put(&g->hero, 0, MANDALA, "inscribe Lantern\nradiance of nearest-lantern becomes 1", &error);
    spell_slot_put(&g->hero, 1, MANDALA, "inscribe Sprout\ngrowth of nearest-sprout becomes 1", &error);
    activate(g, run);
    game_history(g, witness ? "The Bell That Remembers: witness the broken covenant."
                   : accord ? "The Lantern Accord: recover the shared trade lantern."
                            : "The Colors of the Covenant: found Cho's pilgrimage.");
}

void pilgrimage_start(Game *g, Pilgrimage *run) { story_start(g, run, false, false); }
void lantern_accord_start(Game *g, Pilgrimage *run) { story_start(g, run, true, false); }

void witness_start(Game *g, Pilgrimage *run) { story_start(g, run, false, true); }

bool witness_bell_near(const Game *g, const Pilgrimage *run) {
    if (run->enabled || g->mode != STORY)
        return false;
    const PilgrimageStage *bell = &witness_stages[0];
    const Vec3 point = V3(bell->x, 0, bell->z);
    /* The main opening and Bunbuku keep their existing interactions. */
    return xzdist(g->hero.body.pos,point) < 1.65f && (!g->terrain->reference_grid||!(g->ring_started&~g->ring_cleared));
}

bool witness_discover(Game *g, Pilgrimage *run) {
    if (!witness_bell_near(g,run))
        return false;
    *run = (Pilgrimage){.enabled = true, .witness = true,
                        .serpent = g->hero.species == SERPENT,
                        .last_safe_x = g->hero.body.pos.x, .last_safe_z = g->hero.body.pos.z,.source_mode=g->terrain->reference_grid};
    g->hero.rice = g->hero.rice < 3 ? 3 : g->hero.rice;
    g->hero.pots = g->hero.pots < 3 ? 3 : g->hero.pots;
    game_history(g, "The bell's echo asked us to find the Stone of Names.");
    activate(g,run);
    return pilgrimage_interact(g,run);
}

bool pilgrimage_witness_demo(const Pilgrimage *run){return run->witness&&(run->source_mode&PILGRIMAGE_WITNESS_DEMO);}
bool witness_choice_pending(const Pilgrimage *run) {
    return run->enabled && run->witness && run->pending_choice && !run->finished;
}

bool witness_choose(Game *g, Pilgrimage *run, bool remember) {
    if (!witness_choice_pending(run))
        return false;
    run->pending_choice = false;
    run->ending = remember ? 1 : 2;
    run->page = 1;
    g->hero.coins += 18;
    if(source_route(g,run)){
        witness_record(g,2);if(remember)g->deeds.praise+=3;else {g->hero.max_ink+=1;g->hero.ink=g->hero.max_ink;}
        run->stage=WITNESS_COUNT;run->finished=true;run->dialogue_tag=SOURCE_WITNESS_END;run->source_mode|=PILGRIMAGE_SOURCE;
        g->hero.body.velocity=V3(0,0,0);return true;
    }
    if (remember) {
        g->towns[0].trust += 3;
        g->towns[1].trust += 3;
    } else {
        g->hero.max_ink += 1;
        g->hero.ink = g->hero.max_ink;
    }
    return true;
}

static Creature *find_enemy(Game *g, uint32_t key) {
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->seed == key && c->hostile)
            return c;
    }
    return NULL;
}

static bool spawn_wave(Game *g, Pilgrimage *run, const PilgrimageStage *s) {
    const PilgrimageWave *w = &s->waves[run->wave];
    int wanted = 0, available = MAX_CREATURES - g->creature_count;
    for (int i = 0; i < 3; ++i) wanted += w->amount[i];
    for (int i = 0; i < g->creature_count; ++i)
        if (!g->creatures[i].alive && (!source_route(g,run)||(!g->life_journey[i]&&source_foe_dying_age(g,g->creatures+i)<0))) ++available;
    if (wanted < 1 || wanted > available || wanted > PILGRIMAGE_WAVE_CAPACITY)
        return false;
    Vec3 center = pilgrimage_target(g, run);
    run->count = 0;
    for (int i = 0; i < 3; ++i) {
        for (int k = 0; k < w->amount[i]; ++k) {
            float angle = LEAF_TAU * run->count / wanted;
            Vec3 p = dry_ground(g, center.x + 7*cosf(angle), center.z + 7*sinf(angle));
            if(source_route(g,run)||source_accord(g,run)){unsigned route=run->accord?3:run->witness?2:run->serpent?1:0; unsigned n=0; for(size_t j=0;j<sizeof source_story_points/sizeof *source_story_points;j++){const StoryWavePoint *q=source_story_points+j;if(q->route==route&&q->stage==run->stage&&q->wave==run->wave&&n++==run->count){p=ground_at(g,q->x,q->z);break;}}}
            Creature *enemy = game_spawn(g, w->species[i], p, true, false, -1);
            if (enemy)
                run->enemies[run->count++] = enemy->seed;
        }
    }
    if (run->count) {
        char notice[96];
        snprintf(notice, sizeof notice, "Pilgrimage: %s / wave %u", s->title, run->wave + 1u);
        game_notice(g, notice);
    }
    return run->count > 0;
}

static void complete_stage(Game *g,Pilgrimage *run,const PilgrimageStage *s);

void pilgrimage_tick(Game *g, Pilgrimage *run) {
    if(run->page||run->pending_choice)return;
    const PilgrimageStage *s = pilgrimage_current(run);
    if (!s)
        return;
    if (run->speaker && run->speaker <= g->creature_count) {
        Creature *c = &g->creatures[run->speaker - 1];
        Vec3 point = pilgrimage_target(g, run);
        if (c->alive && !c->hostile && c->town == -1) {
            c->body.pos = point;
            c->body.velocity = V3(0,0,0);
            c->yaw = atan2f(g->hero.body.pos.x-point.x, g->hero.body.pos.z-point.z);
        }
    }
    if (run->accomplished || run->page) return;
    if(source_accord(g,run)){
        if(run->stage==1){if(g->shrine_solved&1){complete_stage(g,run,s);run->dialogue_tag=SOURCE_ACCORD_COURT;run->page=1;}return;}
        if(run->stage==2){if(landmarks_lore_found(g,28))complete_stage(g,run,s);return;}
        if(run->stage==5&&!run->started&&!(g->ring_started&~g->ring_cleared)&&xzdist(g->hero.body.pos,pilgrimage_target(g,run))<.78f*12.f){
            run->started=spawn_wave(g,run,s);if(run->started){run->dialogue_tag=SOURCE_ACCORD_BOSS;run->page=1;}return;
        }
    }
    if((source_route(g,run)||source_accord(g,run))&&s->action==PILGRIM_BATTLE){
        Vec3 center=pilgrimage_target(g,run);float radius=source_radius(run);
        if(!run->started){if(!(g->ring_started&~g->ring_cleared)&&xzdist(g->hero.body.pos,center)<.78f*radius)run->started=spawn_wave(g,run,s);return;}
        Body *body=&g->hero.body;float dx=body->pos.x-center.x,dz=body->pos.z-center.z,dist=sqrtf(dx*dx+dz*dz);
        if(dist>radius-.8f){float ux=dx/dist,uz=dz/dist;body->pos.x=center.x+ux*(radius-.8f);body->pos.z=center.z+uz*(radius-.8f);float outward=body->velocity.x*ux+body->velocity.z*uz;if(outward>0){body->velocity.x-=outward*ux;body->velocity.z-=outward*uz;}}
        if(run->count){for(unsigned i=0;i<run->count;i++)if(find_enemy(g,run->enemies[i]))return;run->count=0;run->wave++;memcpy(run->enemies,&g->time,sizeof(float));return;}
        float lull;memcpy(&lull,run->enemies,sizeof(float));if(g->time-lull<1.4f)return;
        if(run->wave<4&&s->waves[run->wave].amount[0]){if(spawn_wave(g,run,s)&&!run->witness){g->hero.ink=fminf(g->hero.max_ink,g->hero.ink+(g->hero.rank>=3?2:1));g->hero.hp=fminf(100,g->hero.hp+100.f*(g->hero.rank>=2?2:1)/source_hero_hearts(g));}return;}
        run->accomplished=true;
        g->hero.coins+=run->accord?20:run->witness?(run->stage==2?12:24):16;
        g->deeds.praise+=run->witness?(run->stage==2?1:2):2;
        g->hero.hp=fminf(100,g->hero.hp+100.f*(run->accord?8:run->witness?(run->stage==2?4:6):5)/source_hero_hearts(g));
        if(run->accord){complete_stage(g,run,s);run->dialogue_tag=SOURCE_ACCORD_WIN;run->page=1;return;}complete_stage(g,run,s);return;
    }
    if(source_route(g,run)&&!run->witness&&run->stage==1){if(g->shrine_solved&1){run->accomplished=true;complete_stage(g,run,s);}return;}

    if (s->action == PILGRIM_LIGHT || s->action == PILGRIM_BLOOM) {
        if(!source_route(g,run))stage_props(g, run, s);
        for (unsigned i = 0; i < PILGRIMAGE_PROP_COUNT; ++i) {
            if (!run->props[i] || run->props[i] > g->object_count)
                return;
            const WorldObject *o = &g->objects[run->props[i] - 1];
            if (!o->active || (s->action == PILGRIM_LIGHT ? o->radiance : o->growth) < (source_route(g,run)?1.f:.99f))
                return;
        }
        run->accomplished = true;
    } else if (s->action == PILGRIM_COLLECT &&
               xzdist(g->hero.body.pos, pilgrimage_target(g,run)) <= 1.2f) {
        run->accomplished = true;
    } else if (s->action == PILGRIM_BATTLE && run->started) {
        if (run->count) {
            for (unsigned i = 0; i < run->count && i < PILGRIMAGE_WAVE_CAPACITY; ++i)
                if (find_enemy(g,run->enemies[i]))
                    return;
            ++run->wave;
            run->count = 0;
        }
        if (run->wave < sizeof s->waves / sizeof s->waves[0] && s->waves[run->wave].amount[0]) {
            if (xzdist(g->hero.body.pos, pilgrimage_target(g,run)) < 24)
                spawn_wave(g, run, s);
            return;
        }
        run->accomplished = true;
    } else {
        return;
    }
    game_burst(g, vadd(pilgrimage_target(g, run), V3(0,1,0)), pigment(s->pigment), 30);
    if(source_route(g,run))complete_stage(g,run,s);
    else game_notice(g, "Objective complete. Return to the marker to read its memory.");
}

static void complete_stage(Game *g, Pilgrimage *run, const PilgrimageStage *s) {
    uint8_t stage = run->stage;
    game_history(g, s->title);
    if (run->speaker && run->speaker <= g->creature_count)
        g->creatures[run->speaker - 1].alive = false;
    if(source_accord(g,run)){
        if(stage==0||stage==4){g->hero.hp=100;g->hero.ink=g->hero.max_ink;if(g->hero.rice<2)g->hero.rice=2;if(g->hero.pots<5)g->hero.pots=5;}
        if(stage==3){community_source_reputation(g,0,16);g->deeds.praise+=2;g->hero.coins+=12;}
        if(stage==4){community_source_reputation(g,1,8);SpellError err;
            spell_slot_put(&g->hero,2,MANDALA,"inscribe Closing\nclose nearest-gaping",&err);
            if(!g->hero.spell_slots[3][0])spell_slot_put(&g->hero,3,MANDALA,"inscribe Monsoon\nmonsoon of nearest-foe becomes 1",&err);
            if(!g->hero.spell_slots[4][0])spell_slot_put(&g->hero,4,MANDALA,"inscribe Surge\nconduction of nearest-foe becomes 1",&err);}
        if(stage==6){Vec3 p=town_defs[1].pos;p.y=terrain_height(g->terrain,p.x,p.z);Vec3 a=vadd(p,V3(0,1,0)),b=vadd(p,V3(0,.4f,0));source_vfx_emit(g,SV_PILLAR,SV_GOLD,a,a,3.5f,3,0);source_vfx_emit(g,SV_SHOCK,SV_GOLD,b,b,22,2.5f,0);community_source_reputation(g,0,12);community_source_reputation(g,1,28);g->deeds.praise+=3;g->hero.coins+=30;
            int slot=reserve_object(g);if(slot>=0){Vec3 p=village_world(1,4.5f,1);p=ground_at(g,p.x,p.z);g->source_object_ids[slot]=source_entity_create(g);g->objects[slot]=(WorldObject){.body={.pos=p,.mass=5,.radius=.23f},.kind=OBJECT_LANTERN,.radiance=1,.integrity=30,.active=true};}}
        float x=run->checkpoint_x,z=run->checkpoint_z;bool last=stage+1u>=ACCORD_COUNT;
        *run=(Pilgrimage){.stage=stage+1,.enabled=true,.accord=true,.serpent=run->serpent,.source_mode=PILGRIMAGE_SOURCE,
            .finished=last,.dialogue_tag=last?SOURCE_ACCORD_END:0,.page=last?1:0,.last_safe_x=x,.last_safe_z=z};
        if(!last)activate(g,run);return;
    }
    if(source_route(g,run)){
        bool witness=run->witness,serpent=run->serpent;float x=run->checkpoint_x,z=run->checkpoint_z;
        if(!witness){Vec3 point=V3(s->x,terrain_height(g->terrain,s->x,s->z)+1,s->z);static const SourceVfxHue hue[]={SV_GOLD,SV_LEAF,SV_FROST,SV_FIRE_HUE,SV_TIDE,SV_INK};source_vfx_emit(g,SV_SHOCK,hue[s->pigment%6],point,point,18,1.8f,0);source_vfx_emit(g,SV_PILLAR,hue[s->pigment%6],point,point,3,2.2f,0);g->hero.coins+=5;g->deeds.praise++;if(serpent&&stage==3)for(int i=0;i<TOWN_COUNT;i++)if(!strcmp(town_defs[i].name,"Lotus Landing"))community_source_reputation(g,i,8);}
        bool talk=!witness||s->action==PILGRIM_TALK;
        *run=(Pilgrimage){.stage=stage+1,.enabled=true,.finished=stage+1u>=pilgrimage_route_length(run),
            .serpent=serpent,.witness=witness,.source_mode=run->source_mode|PILGRIMAGE_SOURCE,.dialogue_tag=talk?stage+1:0,.page=talk?1:0,
            .last_safe_x=x,.last_safe_z=z,.checkpoint_x=x,.checkpoint_z=z};
        if(!witness){g->colours=(int)pilgrimage_colours(run);magic_progression_step(g);source_supplies(g);}
        g->hero.body.velocity=V3(0,0,0);
        if(talk){const PilgrimageStage *next=pilgrimage_current(run);if(next){run->checkpoint_x=next->x;run->checkpoint_z=next->z;}}
        else if(!run->finished)activate(g,run);
        return;
    }else{
        g->hero.hp = fminf(100, g->hero.hp + 22);
        g->hero.ink = g->hero.max_ink;
        if (g->hero.rice < 2) g->hero.rice = 2;
        if (g->hero.pots < 1) g->hero.pots = 1;
        g->hero.coins += s->action == PILGRIM_BATTLE ? 4 : 0;
    }
    bool accord = run->accord, witness = run->witness;
    uint8_t ending = run->ending;
    unsigned length = pilgrimage_route_length(run);
    if (accord && stage == 3) g->towns[0].trust += 16; /* Petalbrook */
    if (accord && stage == 4) {
        SpellError error;
        g->towns[1].trust += 8; /* Sunreed */
        spell_slot_put(&g->hero, 2, MANDALA, "inscribe Closing\nclose nearest-gaping", &error);
    }
    if (witness && stage == WITNESS_COUNT - 1 && !ending) {
        run->page = 0;
        run->pending_choice = true;
        return;
    }
    *run = (Pilgrimage){.stage = stage + 1, .enabled = true, .finished = stage + 1u >= length,
                       .serpent = run->serpent, .accord = accord, .witness = witness,
                       .ending = ending, .source_mode=run->source_mode, .last_safe_x = run->checkpoint_x,
                       .last_safe_z = run->checkpoint_z};
    if (!accord && !witness)
        g->colours = (int)pilgrimage_colours(run);
    magic_progression_step(g);
    if(source_route(g,run)&&!witness)source_supplies(g);
    if (run->finished) {
        if (witness) {
            game_notice(g, ending == 1 ? "A Covenant Remembered — complete." : "A Witness at Rest — complete.");
        } else if (accord) {
            g->towns[0].trust += 12;
            g->towns[1].trust += 28;
            g->hero.coins += 30;
            int slot = reserve_object(g);
            if (slot >= 0) {
                Vec3 p = dry_ground(g, run->last_safe_x + 2, run->last_safe_z);
                g->source_object_ids[slot]=source_entity_create(g);
        g->objects[slot] = (WorldObject){.body = {.pos = p, .mass = 5, .radius = .23f},
                                               .kind = OBJECT_LANTERN, .radiance = 1,
                                               .integrity = 30, .active = true};
            }
            game_history(g, "Reunited Petalbrook and Sunreed's trade road.");
            game_notice(g, "The Lantern Accord — complete.");
        } else {
            game_history(g, "Restored the four pigments and rang the covenant bell.");
            game_notice(g, "The Colors of the Covenant — complete.");
        }
    } else {
        activate(g, run);
    }
}

bool accord_talk_finish(Game *g,AccordTalk talk){
    Pilgrimage *r=&g->pilgrimage;if(!source_accord(g,r))return false;
    AccordNPC npc=talk<=ACCORD_TALK_SHOP?ACCORD_BUNBUKU:talk<=ACCORD_TALK_RETURN_TALE?ACCORD_MOMO:ACCORD_AZRI;
    if(accord_npc_talk(g,npc)!=talk)return false;
    if(talk==ACCORD_TALK_SHOP)return true;
    int stage=talk==ACCORD_TALK_MEET?0:talk==ACCORD_TALK_RETURN_TALE?3:talk==ACCORD_TALK_SUNREED?4:talk==ACCORD_TALK_PEACE?6:-1;
    if(stage>=0){r->stage=(uint8_t)stage;complete_stage(g,r,&accord_stages[stage]);}
    return false;
}
static bool accord_start_near(Game *g,Pilgrimage *r){
    if((g->ring_started&~g->ring_cleared)||(r->started&&!r->accomplished))return false;
    float distance=3.4f;AccordNPC npc=(AccordNPC)-1;Vec3 p=V3(5,0,3);
    float d=xzdist(p,g->hero.body.pos);if(d<distance){npc=ACCORD_BUNBUKU;distance=d;}
    /* Exact source selects the closest NPC. Ordinary citizens must not lose
       their own dialogue to a farther keeper with an Accord branch. */
    int slot=community_nearest_resident(g,distance);
    if(slot>=0)npc=accord_keeper_id(g,&g->creatures[slot]);
    if((int)npc<0)return false;
    AccordTalk talk=accord_npc_talk(g,npc);if(talk==ACCORD_TALK_NONE||talk==ACCORD_TALK_SHOP)return false;
    r->dialogue_tag=SOURCE_ACCORD_TALK+talk;r->page=1;g->hero.body.velocity=V3(0,0,0);return true;
}
static void source_dialogue_close(Game *g,Pilgrimage *run){
    uint8_t tag=run->dialogue_tag;
    if(tag>SOURCE_ACCORD_TALK&&tag<=SOURCE_ACCORD_TALK+ACCORD_TALK_PEACE){run->dialogue_tag=0;run->page=0;accord_talk_finish(g,(AccordTalk)(tag-SOURCE_ACCORD_TALK));return;}
    if(tag==SOURCE_ACCORD_BOSS||tag==SOURCE_ACCORD_COURT||tag==SOURCE_ACCORD_WIN){run->dialogue_tag=0;run->page=0;return;}
    if(tag==STAGE_COUNT&&!run->witness){run->dialogue_tag=SOURCE_CAMPAIGN_END;run->page=1;return;}
    run->dialogue_tag=0;run->page=0;
    if(!run->finished)activate(g,run);
    else game_notice(g,run->witness?(run->ending==1?"A Covenant Remembered — complete.":"A Witness at Rest — complete."):"The Colors of the Covenant — complete.");
}
void pilgrimage_skip_dialogue(Game *g,Pilgrimage *run){
    if(run->dialogue_tag){source_dialogue_close(g,run);return;}
    const PilgrimageStage *s=pilgrimage_current(run);if(s&&run->page){if(source_route(g,run)){complete_stage(g,run,s);source_dialogue_close(g,run);}else complete_stage(g,run,s);}
}
bool pilgrimage_interact(Game *g, Pilgrimage *run) {
    if(run->dialogue_tag&&run->page){if(++run->page>pilgrimage_dialogue_count(run))source_dialogue_close(g,run);return true;}
    if(source_accord(g,run)&&!run->page)return accord_start_near(g,run);
    const PilgrimageStage *s = pilgrimage_current(run);
    if (!s)
        return false;
    if (witness_choice_pending(run)) {
        game_notice(g,pilgrimage_hint(run));
        return true;
    }
    Vec3 goal = pilgrimage_target(g,run);
    float reach=source_route(g,run)?(run->witness?3.2f:3.4f):source_accord(g,run)?2.6f:5.f;
    if(!run->page && (source_route(g,run)||source_accord(g,run)) && (run->started||g->ring_started&~g->ring_cleared))return false;
    if (!run->page && xzdist(g->hero.body.pos, goal) >= reach) {
        /* The two named villages issue invitations. Use the stone where the
           invitation was received, or ignore it and travel naturally. */
        Vec3 stone = V3(run->last_safe_x,0,run->last_safe_z);
        if (run->accord&&!source_accord(g,run) && (run->stage == 2 || run->stage == 4) &&
            xzdist(g->hero.body.pos,stone) <= 5) {
            g->hero.body.pos = dry_ground(g,goal.x,goal.z - 6);
            g->hero.body.velocity = V3(0,0,0);
            game_notice(g, "The invited waystone carried you to the village.");
            return true;
        }
        return false;
    }
    if (run->page) {
        ++run->page;
        if (!pilgrimage_dialogue(run))
            complete_stage(g, run, s);
    } else if (run->accomplished || s->action == PILGRIM_TALK) {
        if(source_route(g,run)&&run->witness){
            if(run->stage==0){if(g->hero.rice<3)g->hero.rice=3;if(g->hero.pots<3)g->hero.pots=3;
                const char *spells[]={"inscribe Lance\nsend ink with 1 across 16","inscribe Burst\nsend ink with 2 across 9","inscribe Ward\nshelter 1","inscribe Mend\nmending of self becomes 1"};
                SpellError error;for(int j=0;j<4;j++)if(!g->hero.spell_slots[j][0])spell_slot_put(&g->hero,j,MANDALA,spells[j],&error);}
            if(run->stage==1)witness_record(g,0);
            if(run->stage==3){witness_record(g,1);g->hero.hp=100;g->hero.ink=g->hero.max_ink;if(g->hero.rice<2)g->hero.rice=2;if(g->hero.pots<2)g->hero.pots=2;}
            if(run->stage==5&&!run->ending){run->pending_choice=true;return true;}
        }
        if(source_route(g,run))complete_stage(g,run,s);else run->page=1;
    } else if (s->action == PILGRIM_BATTLE && !run->started && !source_route(g,run)&&!source_accord(g,run)) {
        run->started = spawn_wave(g, run, s);
        if (!run->started)
            game_notice(g, "The encounter cannot begin while the area is crowded.");
    } else {
        game_notice(g, pilgrimage_hint(run));
    }
    return true;
}

void pilgrimage_retry(Game *g, Pilgrimage *run) {
    if (!pilgrimage_current(run))
        return;
    if((source_route(g,run)||source_accord(g,run))&&run->started&&!run->accomplished){for(unsigned i=0;i<run->count;i++){Creature *c=find_enemy(g,run->enemies[i]);if(c)c->alive=false;}run->started=false;run->count=run->wave=0;memset(run->enemies,0,sizeof run->enemies);}
    g->hero.body.pos = source_route(g,run)?ground_at(g,run->last_safe_x,run->last_safe_z):dry_ground(g, run->last_safe_x, run->last_safe_z - 2);
    g->hero.body.velocity = V3(0,0,0);
    game_notice(g, "Returned to the pilgrimage marker.");
}

static void draw_path_leg(Mesh *mesh, const Game *g, Vec3 a, Vec3 b,
                          Vec3 focus, float reach, Color accent) {
    float length = xzdist(a,b);
    if (length < 4 || (xzdist(a,focus) > reach+length && xzdist(b,focus) > reach+length))
        return;
    for (float step = 4; step < length - 2; step += 7) {
        Vec3 p = vadd(a,vmul(vsub(b,a),step/length));
        if (xzdist(p,focus) > reach)
            continue;
        p = ground_at(g,p.x,p.z);
        if (p.y <= WATER_LEVEL)
            continue;
        mesh_tube(mesh, p, vadd(p,V3(0,.44f,0)), .13f,.10f,5,RGB(.39f,.31f,.23f));
        mesh_tube(mesh,vadd(p,V3(0,.44f,0)),vadd(p,V3(0,.56f,0)),.12f,.065f,5,accent);
    }
}

static void draw_witness_stone(Mesh *mesh, Vec3 p, bool bell, Color accent) {
    mesh_tube(mesh,p,vadd(p,V3(0,.92f,0)),.31f,.22f,8,RGB(.42f,.35f,.36f));
    if (bell) {
        mesh_tube(mesh,vadd(p,V3(0,.94f,0)),vadd(p,V3(0,1.35f,0)),.34f,.12f,16,accent);
        mesh_ring(mesh,vadd(p,V3(0,.94f,0)),.31f,.035f,18,accent);
    } else {
        mesh_box(mesh,vadd(p,V3(0,1.08f,0)),V3(.29f,.29f,.10f),0,RGB(.65f,.59f,.49f));
    }
}

void pilgrimage_draw(Mesh *mesh, const Game *g, const Pilgrimage *run, Vec3 focus, float reach) {
    const PilgrimageStage *s = pilgrimage_current(run);
    if (!s) {
        if (g->mode == STORY && !run->enabled) {
            const PilgrimageStage *bell = &witness_stages[0];
            Vec3 point = ground_at(g,bell->x,bell->z);
            if (xzdist(focus,point) < reach)
                draw_witness_stone(mesh,point,true,pigment(0));
        }
        return;
    }
    Vec3 p = pilgrimage_target(g, run);
    float pulse = .07f * sinf(g->time * 3);
    Color accent = pigment(s->pigment);
    Vec3 a = V3(run->last_safe_x,0,run->last_safe_z);
    /* The archive wall, northern ridge and lake require bends rather than
       breadcrumbs that lead through walls or directly across the lake. */
    static const float bends[3][6][2] = {
        {{-108,-30},{-113,-51}},
        {{-27,349},{-24,380}},
        {{2,5},{8,13},{14,19},{17.5f,25},{17,31},{22,40}}
    };
    int bend = run->accord ? -1 : run->stage == 3 ? 0 : run->stage == 13 ? 1 : run->stage == 27 ? 2 : -1;
    if (bend >= 0) {
        for (int i = 0; i < (bend == 2 ? 6 : 2); ++i) {
            Vec3 b = V3(bends[bend][i][0],0,bends[bend][i][1]);
            draw_path_leg(mesh,g,a,b,focus,reach,accent);
            a = b;
        }
    }
    draw_path_leg(mesh,g,a,p,focus,reach,accent);
    if (xzdist(p, focus) > reach)
        return;
    mesh_ring(mesh, vadd(p,V3(0,.11f,0)), 1.15f+pulse, .045f, 26, accent);
    if (run->witness && s->action == PILGRIM_TALK)
        draw_witness_stone(mesh,p,run->stage == 0 || run->stage == 5,accent);
    if (s->action == PILGRIM_COLLECT && !run->accomplished)
        mesh_box(mesh, vadd(p,V3(0,.52f+pulse,0)), V3(.24f,.035f,.16f), g->time*.7f, accent);
    mesh_tube(mesh,vadd(p,V3(0,1.5f+pulse,0)),vadd(p,V3(0,1.82f+pulse,0)),.0f,.15f,4,accent);
    mesh_tube(mesh,vadd(p,V3(0,1.82f+pulse,0)),vadd(p,V3(0,2.15f+pulse,0)),.15f,.0f,4,accent);
}
