#include "projectile_trace.h"
#include "combat.h"
#include "../Leaf/fxgeo.h"
#include "deeds.h"
#include "kinetics.h"
#include "bestiary.h"
#include "encounters.h"
#include "hero_models.h"
#include "landmarks.h"
#include "r39_ledger.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

const DeedDef deed_defs[DEED_COUNT] = {
    [DEED_FIRST_BLOT] = {"First Blot", "Defeat a foe.", 0},
    [DEED_SPELL_SLINGER] = {"Spell-slinger", "Cast twenty spells.", 0},
    [DEED_DO_DRUM] = {"Do Drum", "Strike the belly drum fifteen times.", 0},
    [DEED_RING_BREAKER] = {"Ring-breaker", "Clear three ink rings.", 0},
    [DEED_MARGIN_MASTER] = {"Margin Master", "Clear every ink ring in the valley.", 2},
    [DEED_RESTORER] = {"Sentence Restorer", "Restore every shrine.", 2},
    [DEED_GREEN_PAW] = {"Green Paw", "Wake every withered tree.", 1},
    [DEED_BOOKWORM] = {"Bookworm", "Find every scrap of the Scribe's writing.", 1},
    [DEED_CARTOGRAPHER] = {"Cartographer", "Chart half of the valley.", 1},
    [DEED_CUSTOMER] = {"Teapot's Best Customer", "Buy five things.", 0},
    [DEED_TURN_BACK] = {"The Moon Turns Back", "Rewind the world three times.", 0},
    [DEED_HEARTY] = {"Full-hearted", "Hold twelve hearts.", 0},
    [DEED_HUNDRED_BLOTS] = {"A Hundred Blots", "Defeat one hundred foes.", 1},
    [DEED_IMP_BANE] = {"Imp-bane", "Defeat twenty imps.", 0},
    [DEED_NATURALIST] = {"Naturalist", "Defeat every kind of foe in the field guide.", 1},
    [DEED_SPELL_KEEPER] = {"Spell-keeper", "Keep three spells in the spellbook.", 0},
    [DEED_QUICK_DRAW] = {"Quick Draw", "Cast five spells straight from the spellbook.", 0},
    [DEED_SENTENCE_WHOLE] = {"The Sentence Is Whole", "Close the Serpent's eight mouths.", 0},
    [DEED_NOT_A_HAIR] = {"Not a Hair Out of Place", "Close the sentence without ever falling.", 3},
    [DEED_FAR_TRAVELLER]={"Far Traveller","Walk into every region of the map.",1},
    [DEED_LEAF_GLIDER]={"Leaf-glider","Glide for thirty seconds in all.",0},
    [DEED_MARGIN_KEEPER]={"Margin-keeper","Restore the four courts of the Margins.",2},
    [DEED_MARGIN_WALKER]={"Margin Walker","Clear every ink ring in the far regions.",1},
    [DEED_FOOTNOTE_COLLECTOR]={"Footnote Collector","Find every note in the far regions.",1},
    [DEED_STAR_CLOSED]={"A Footnote Closed","Close the Great Asterisk.",3},
    [DEED_BEYOND_MARGIN]={"Beyond the Margin","Visit all four frontier settlements.",4},
};

static unsigned bit_count(uint32_t v) {
    unsigned n = 0;
    for (; v; v &= v - 1)
        ++n;
    return n;
}
static void increment(uint32_t *counter) {
    if (*counter < UINT32_MAX)
        (*counter)++;
}
static void mark(uint32_t *mask, int bit) {
    if ((unsigned)bit < 32)
        *mask |= UINT32_C(1) << bit;
}
static unsigned count_pages(const Game *g) {
    unsigned n = 0;
    for (size_t i = 0; i < sizeof g->hero.spell_pages / sizeof *g->hero.spell_pages; i++)
        n += (g->hero.spell_pages[i][0] != 0);
    return n;
}
static bool source_ledger(const Game *g){return g->terrain&&g->terrain->reference_grid&&g->mode==STORY;}
const SourceGuide *deeds_source_guide(size_t *count){
    if(count)*count=sizeof source_guide/sizeof *source_guide;return source_guide;
}
int deeds_count(const Game *g){return source_ledger(g)?DEED_COUNT:DEED_FAR_TRAVELLER;}
const DeedDef *deeds_definition(const Game *g,int k){return k>=0&&k<deeds_count(g)?(source_ledger(g)?source_deed_defs+k:deed_defs+k):NULL;}
int deeds_book_count(const Game *g){
    if(!source_ledger(g))return count_pages(g);
    int n=0;for(int j=0;j<5;j++)n+=g->hero.spell_slots[j][0]!=0;return n;
}
int deeds_ring_count(const Game *g){
    int n=bit_count(g->ring_cleared&65535u);
    if(source_ledger(g)&&g->pilgrimage.witness){
        n+=g->pilgrimage.finished||g->pilgrimage.stage>2;
        n+=g->pilgrimage.finished||g->pilgrimage.stage>4;
    }
    return n;
}
int deeds_ring_total(const Game *g){return source_ledger(g)?SOURCE_RING_TOTAL:INK_RING_COUNT;}
int deeds_shrine_count(const Game *g){return bit_count(g->shrine_solved&255u);}
int deeds_tree_count(const Game *g,int *total){
    int n=0,all=0;
    for(int j=0;j<g->object_count;j++){
        const WorldObject *o=g->objects+j;
        if(o->kind!=(source_ledger(g)?OBJECT_WITHERED:OBJECT_SPROUT))continue;
        all++;n+=o->active&&o->growth>=(source_ledger(g)?1.f:.9f);
    }
    if(total)*total=all;return n;
}
bool deeds_earned(const Game *g, DeedId id) {
    return (unsigned)id < (unsigned)deeds_count(g) && (g->deeds.earned & (UINT32_C(1) << id)) != 0;
}
static void award(Game *g, DeedId id, bool valid, const char **recent) {
    const DeedDef *def=deeds_definition(g,id);
    if (!def || !valid || deeds_earned(g,id))return;
    mark(&g->deeds.earned,id);
    g->deeds.praise+=def->praise;
    char line[96];
    snprintf(line, sizeof line, "Deed earned: %s.", def->title);
    game_history(g, line);
    *recent = def->title;
}
static uint32_t guide_bit(int species) {
    static const Species kinds[] = {
        IMP,          SHELL,      SPITTER,      DASH,       OPEN_PARENTHESIS,
        LANTERN_MOTH, BRIAR_MAW,  PAPER_MANTIS, GLASS_WISP, ARCHIVE_WARDEN,
        RED_SENTINEL, ASTRONOMER, REDACTOR};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++)
        if (kinds[i] == (Species)species)
            return UINT32_C(1) << i;
    return 0;
}
void deeds_migrate_foes(Game *g){
    for(int j=0;j<=FROG;j++)if(guide_bit(j)&g->deeds.foe_kinds)g->source_defeated[j]=1;
    g->source_defeated[IMP]=g->deeds.imps;
}
void deeds_refresh(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    DeedState *d=&g->deeds;
    const char *recent=NULL;
    bool src=source_ledger(g);
    int rings=deeds_ring_count(g),trees=0,awake=deeds_tree_count(g,&trees);
    unsigned met=0,guide_count=sizeof source_guide/sizeof *source_guide;
    if(src)for(unsigned j=0;j<guide_count;j++)met+=g->source_defeated[source_guide[j].species]>0;
    unsigned bought=0;if(src)for(int j=0;j<5;j++)bought+=g->source_shop_bought[j];
    award(g,DEED_FIRST_BLOT,d->foes>=1,&recent);
    award(g,DEED_SPELL_SLINGER,d->casts>=20,&recent);
    award(g,DEED_DO_DRUM,d->drums>=15,&recent);
    award(g,DEED_RING_BREAKER,rings>=3,&recent);
    award(g,DEED_MARGIN_MASTER,rings>=deeds_ring_total(g),&recent);
    award(g,DEED_RESTORER,src?deeds_shrine_count(g)==8:bit_count(g->shrine_solved&15u)>=4,&recent);
    award(g,DEED_GREEN_PAW,trees>0&&awake==trees,&recent);
    award(g,DEED_BOOKWORM,landmarks_lore_count(g)>=landmarks_lore_total(g),&recent);
    award(g,DEED_CARTOGRAPHER,deeds_chart_fraction(g)>=.5f,&recent);
    award(g,DEED_CUSTOMER,(src?bought:d->purchases)>=5,&recent);
    award(g,DEED_TURN_BACK,d->rewinds>=3,&recent);
    award(g,DEED_HEARTY,(src?source_hero_hearts(g):d->hearts)>=12,&recent);
    award(g,DEED_HUNDRED_BLOTS,d->foes>=100,&recent);
    award(g,DEED_IMP_BANE,(src?g->source_defeated[IMP]:d->imps)>=20,&recent);
    award(g,DEED_NATURALIST,src?met==guide_count:bit_count(d->foe_kinds)>=13,&recent);
    award(g,DEED_SPELL_KEEPER,deeds_book_count(g)>=3,&recent);
    award(g,DEED_QUICK_DRAW,d->book_casts>=5,&recent);
    award(g,DEED_SENTENCE_WHOLE,d->won,&recent);
    award(g,DEED_NOT_A_HAIR,d->won&&d->falls==0,&recent);
    if(src){
        uint32_t mask=((1u<<REGION_COUNT)-1u)&~((1u<<REGION_WILDS)|(1u<<REGION_DOJO));
        award(g,DEED_FAR_TRAVELLER,(g->exploration.visited&mask)==mask,&recent);
        award(g,DEED_LEAF_GLIDER,g->source_glide_time>=30.f,&recent);
        award(g,DEED_MARGIN_KEEPER,(g->shrine_solved&240u)==240u,&recent);
        award(g,DEED_MARGIN_WALKER,(g->ring_cleared&0x7f80u)==0x7f80u,&recent);
        award(g,DEED_FOOTNOTE_COLLECTOR,(g->lore_found&0x0fffc000u)==0x0fffc000u,&recent);
        award(g,DEED_STAR_CLOSED,(g->ring_cleared&(1u<<15))!=0,&recent);
        award(g,DEED_BEYOND_MARGIN,(g->source_village_mask&63u)==63u,&recent);
    }
    if(recent){char line[96];snprintf(line,sizeof line,"Deed earned: %s.",recent);game_notice(g,line);}
}
void deeds_note(Game *g, DeedEvent event, int value) {
    if (g->mode != STORY && g->mode != SANDBOX)
        return;
    DeedState *d = &g->deeds;
    switch (event) {
    case DEED_EVENT_BOOK_CAST:
        increment(&d->book_casts); /* A book cast is also a cast. */
        /* fall through */
    case DEED_EVENT_CAST:
        increment(&d->casts);
        break;
    case DEED_EVENT_CLAW:
        increment(&d->claws);
        break;
    case DEED_EVENT_DRUM:
        increment(&d->drums);
        break;
    case DEED_EVENT_FALL:
        increment(&d->falls);
        break;
    case DEED_EVENT_REWIND:
        increment(&d->rewinds);
        break;
    case DEED_EVENT_PURCHASE:
        increment(&d->purchases);
        break;
    case DEED_EVENT_FOE:
        increment(&d->foes);
        if (value == IMP)
            increment(&d->imps);
        d->foe_kinds |= guide_bit(value);
        if(source_ledger(g)&&value>=0&&value<=FROG)increment(&g->source_defeated[value]);
        break;
    case DEED_EVENT_LORE:
        if (value>=0&&value<landmarks_lore_total(g) && d->praise < UINT16_MAX)
            d->praise++;
        break;
    case DEED_EVENT_HEARTS:
        d->hearts = (uint8_t)clampf(value, 0, 255);
        break;
    case DEED_EVENT_WIN:
        d->won = true;
        break;
    }
    deeds_refresh(g);
}
bool deeds_outfit_unlocked(const Game *g, int slot, int item) {
    static const int gates[3][4] = {{-1, DEED_FIRST_BLOT, DEED_DO_DRUM, DEED_RING_BREAKER},
                                    {-1, DEED_SPELL_SLINGER, DEED_CUSTOMER, -1},
                                    {-1, DEED_SPELL_KEEPER, -1, -1}};
    if (item < 0 || item >= hero_outfit_count(slot))
        return false;
    int gate = gates[slot][item];
    return gate < 0 || g->mode == SANDBOX || deeds_earned(g, (DeedId)gate);
}
bool deeds_outfit_next(Game *g, int slot, int direction) {
    int count = hero_outfit_count(slot);
    if (!count || direction == 0)
        return false;
    int old = g->hero.outfit[slot] % count, sign = direction > 0 ? 1 : -1;
    for (int k = 1; k <= count; k++) {
        int item = (old + sign * k + count) % count;
        if (deeds_outfit_unlocked(g, slot, item)) {
            g->hero.outfit[slot] = (uint8_t)item;
            return item != old;
        }
    }
    return false;
}

#define CHART_REACH 445.f
#define CHART_CELL (TERRAIN_SIZE / DEED_CHART_SIZE)
static int chart_coord(float v) {
    return (int)clampf(floorf((v + .5f * TERRAIN_SIZE) / CHART_CELL), 0, DEED_CHART_SIZE - 1);
}
static bool chart_in_reach(int col, int row) {
    float x = (col + .5f) * CHART_CELL - .5f * TERRAIN_SIZE;
    float z = (row + .5f) * CHART_CELL - .5f * TERRAIN_SIZE;
    return x * x + z * z < CHART_REACH * CHART_REACH;
}
void deeds_reveal_at(Game *g,float px,float pz) {
    if (g->mode != STORY && g->mode != SANDBOX)
        return;
    DeedState *d = &g->deeds;
    int col = chart_coord(px), row = chart_coord(pz);
    if (d->chart_last == 1 + row * DEED_CHART_SIZE + col)
        return;
    d->chart_last = (uint16_t)(1 + row * DEED_CHART_SIZE + col);
    for (int y = row - 2; y <= row + 2; y++)
        for (int x = col - 2; x <= col + 2; x++) {
            int dx = x - col, dz = y - row;
            if ((unsigned)x >= DEED_CHART_SIZE || (unsigned)y >= DEED_CHART_SIZE ||
                dx * dx + dz * dz > 4)
                continue;
            int k = y * DEED_CHART_SIZE + x;
            uint64_t bit = UINT64_C(1) << (k % 64);
            if (!(d->chart[k / 64] & bit) && chart_in_reach(x, y))
                d->chart_reached++;
            d->chart[k / 64] |= bit;
        }
    deeds_refresh(g);
}
void deeds_reveal(Game *g) { deeds_reveal_at(g,g->hero.body.pos.x,g->hero.body.pos.z); }
bool deeds_chart_seen(const Game *g, float x, float z) {
    int k = chart_coord(z) * DEED_CHART_SIZE + chart_coord(x);
    return (g->deeds.chart[k / 64] & (UINT64_C(1) << (k % 64))) != 0;
}
float deeds_chart_fraction(const Game *g) {
    /* Number of 45 m cell centres within 445 m of the stone circle. */
    enum { CHART_REACH_CELLS = 308 };
    return clampf(g->deeds.chart_reached / (float)CHART_REACH_CELLS, 0, 1);
}
#define DRUM_DURATION .95f
#define DRUM_POINT (.62f * DRUM_DURATION)
bool drum_busy(const Game *g) {
    return g->time < g->deeds.drum_end;
}
bool drum_start(Game *g) {
    Hero *h = &g->hero;
    if (!h->body.grounded || h->attack_cd > 0 || h->dodge > 0 || g->combat.rolling || g->time<g->combat.hurt_until || g->time < g->deeds.drum_ready ||
        (trial_active(g) && !trial_can_act(g)))
        return false;
    g->deeds.drum_ready = g->time + 3.2f;
    g->deeds.drum_end = g->time + DRUM_DURATION;
    g->deeds.drum_strike = g->time + DRUM_POINT;
    h->attack_cd = fmaxf(h->attack_cd, DRUM_DURATION);
    return true;
}
float drum_motion(const Game *g) {
    if (!drum_busy(g))
        return 0;
    float t = 1 - (g->deeds.drum_end - g->time) / DRUM_DURATION;
    return smoothstep(0, .48f, t) * (1 - smoothstep(.65f, 1, t));
}
bool drum_tick(Game *g) {
    DeedState *d = &g->deeds;
    if (d->drum_strike <= 0 || g->time < d->drum_strike)
        return false;
    d->drum_strike = 0;
    if (trial_active(g) && !trial_can_act(g))
        return false;
    Vec3 p = g->hero.body.pos;
    float radius = g->hero.species == SERPENT ? 4.9f : 4.6f;
    float stun = g->hero.species == SERPENT ? 3.3f : 3;
    bool hit=false;
    for (int i = 0; i < g->creature_count; i++) {
        Creature *c = &g->creatures[i];
        Vec3 delta = vsub(c->body.pos, p);
        if (!c->alive || !c->hostile || (source_civic_rules(g)&&c->soldier) || fabsf(delta.y) > 2.4f ||
            hypotf(delta.x, delta.z) > radius + c->body.radius)
            continue;
        bool source=g->terrain->reference_grid&&g->mode==STORY;
        if(source)game_damage_status(g,c,4,DAMAGE_BREAK);
        if(!c->alive||c->gape>0){hit=true;continue;}
        if(beast_source_encounter(g,c)){beast_source_stun(g,c,stun);hit=true;continue;}
        c->shield = false;
        c->attack = 0;
        if(source){c->rooting=1;c->status_time=fmaxf(c->status_time,stun);}
        c->recover = fmaxf(c->recover, stun);
        c->timer = fmaxf(c->timer, stun);
        if(!source_foe_poise(g,c)){Vec3 impulse=vmul(vunit(V3(delta.x,0,delta.z)),6);if(source_physics_active(g))source_foe_add_momentum(g,c,impulse);else c->body.velocity=vadd(c->body.velocity,impulse);}
        if(!source)game_damage(g,c,1);hit=true;
    }
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *s = &g->shots[i];
        if (s->active && s->enemy && xzdist(s->pos, p) < 6.f && fabsf(s->pos.y - p.y) < 3) {
            s->active = false;hit=true;
            game_burst(g, s->pos, RGB(.87f, .71f, .49f), 5);
        }
    }
    game_burst(g, vadd(p, V3(0, .25f, 0)), RGB(.94f, .71f, .4f), 25);
    deeds_note(g, DEED_EVENT_DRUM, 0);
    landmarks_bunbuku_drum(g);
    if(source_civic_rules(g))hit|=source_civic_area(g,p,4.6f,2,false,0);
    hit|=kinetic_player_blow(g,V3(0,0,1),true,4.6f,8);
    combat_drum_impact(g,hit);
    return true;
}
void drum_effect_model(const Game *g, Mesh *mesh) {
    float since = g->time - (g->deeds.drum_end - DRUM_DURATION + DRUM_POINT);
    if (g->deeds.drum_end <= 0 || g->deeds.drum_strike > 0 || since < 0 || since > .5f)
        return;
    float radius = .20f + since * 10, alpha = .81f * (1 - 2 * since);
    Vec3 p = vadd(g->hero.body.pos, V3(0, .12f, 0));
    leaf_fx_ring(mesh,p,radius,.32f,since,RGBA(1,.88f,.54f,alpha));
    leaf_fx_ring(mesh,vadd(p,V3(0,.10f,0)),radius*.88f,.18f,since,RGBA(.95f,.53f,.22f,alpha*.7f));
}

static bool rewindable(WorldObject o) {
    return o.kind == OBJECT_LANTERN || o.kind == OBJECT_SPROUT || o.kind == OBJECT_STONE ||
           o.kind == OBJECT_LOG || o.kind==OBJECT_CRATE||o.kind==OBJECT_BARREL||o.kind==OBJECT_POT;
}
void rewind_capture(RewindSnapshot *s, const Game *g) {
    s->object_count = g->object_count;
    if (s->object_count < 0 || s->object_count > MAX_OBJECTS) {
        s->valid = false;
        return;
    }
    memcpy(s->objects, g->objects, (size_t)s->object_count * sizeof *s->objects);
    memcpy(s->object_rotation,g->object_rotation,sizeof s->object_rotation);
    s->seed = g->seed;
    s->valid = true;
}
bool rewind_apply(RewindSnapshot *s, Game *g) {
    if (!s->valid || s->seed != g->seed) {
        game_notice(g, "No recent spell to rewind.");
        return false;
    }
    if (trial_active(g) || game_nearest_foe(g, 16)) {
        game_notice(g, "Combat cannot be rewound.");
        return false;
    }
    int count = s->object_count < g->object_count ? s->object_count : g->object_count;
    for (int i = 0; i < count; i++)
        if (rewindable(s->objects[i]) && g->objects[i].kind == s->objects[i].kind)
            {g->objects[i] = s->objects[i];g->object_rotation[i]=s->object_rotation[i];}
    s->valid = false;
    deeds_note(g, DEED_EVENT_REWIND, 0);
    game_notice(g, "The moon turns back time.");
    return true;
}
