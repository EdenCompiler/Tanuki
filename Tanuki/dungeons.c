#include "dungeons.h"
#include "model_architecture.h"

#include <stdio.h>
#include "../Leaf/architecture.h"
#include "../Leaf/geometry.h"
#include "gear.h"
#include "bestiary.h"
typedef struct {uint8_t ruin,gate;float x,z,r;} SourceRuinCircle;
typedef struct {uint8_t ruin,boss;Species species;float x,z,hp,radius;} SourceRuinFoe;
#include "r39_ruins.h"


#define RUIN_HIDDEN 0x80u
#define RUIN_PHASE_MASK 0x07u
#define FLOOR_HALF_X 14.15f
#define FLOOR_HALF_Z 22.15f

typedef struct {
    Species species;
    float x, z;
} Spawn;
typedef struct {
    float gate, pass, key, secret;
    Spawn guards[3], boss;
    unsigned guard_count;
    float boss_hp, boss_radius;
    const char *boss_name, *lore;
    int reward;
    Color dark, stone, gold, accent;
} Blueprint;

static const Blueprint ruins[3] = {
    {-5,
     5,
     8,
     -9,
     {{LANTERN_MOTH, -4, 13}, {BRIAR_MAW, 4, 14}},
     {ARCHIVE_WARDEN, 0, -16},
     2,
     20,
     1.4f,
     "The Archive Warden",
     "The animal scribes hid their names here when the first human king forbade living ink.",
     45,
     {.39f, .49f, .37f, 1},
     {.62f, .66f, .49f, 1},
     {.91f, .71f, .36f, 1},
     {.31f, .67f, .51f, 1}},
    {5,
     -5,
     -8,
     9,
     {{PAPER_MANTIS, 0, 14}, {LANTERN_MOTH, -7, 15}, {IMP, 7, 14}},
     {RED_SENTINEL, 0, -16},
     3,
     24,
     1.3f,
     "The Red Sentinel",
     "The caravan guards engraved a promise: the road belonged to every traveler, regardless of "
     "species.",
     65,
     {.55f, .30f, .19f, 1},
     {.84f, .59f, .36f, 1},
     {1, .74f, .31f, 1},
     {.85f, .33f, .20f, 1}},
    {0,
     0,
     9,
     -9,
     {{GLASS_WISP, -6, 13}, {PAPER_MANTIS, 6, 15}, {COMMA, 0, 13}},
     {ASTRONOMER, 0, -16},
     3,
     30,
     1.5f,
     "The Hollow Astronomer",
     "Human and animal astronomers once counted the same moon. Their last equation was never "
     "finished.",
     85,
     {.32f, .44f, .52f, 1},
     {.66f, .75f, .80f, 1},
     {.67f, .94f, 1, 1},
     {.41f, .65f, .84f, 1}}};
typedef struct {
    float ax, az, bx, bz, height;
} Wall;

static bool open_world(const Game *g) {
    return g->mode == STORY || g->mode == SANDBOX;
}

static Vec3 point(int id, float x, float y, float z) {
    return vadd(ruin_defs[id].pos, V3(x, y, z));
}

RuinPhase dungeon_phase(const Game *g, int id) {
    if (!g || id < 0 || id >= 3)
        return RUIN_UNSEEN;
    unsigned p = g->ruin_state[id] & RUIN_PHASE_MASK;
    return p <= RUIN_DONE ? (RuinPhase)p : RUIN_UNSEEN;
}

bool dungeon_done(const Game *g, int id) {
    return dungeon_phase(g, id) == RUIN_DONE;
}
bool dungeon_secret_found(const Game *g, int id) {
    return g && id >= 0 && id < 3 && (g->ruin_state[id] & RUIN_HIDDEN);
}

const char *dungeon_objective(const Game *g, int id) {
    switch (dungeon_phase(g, id)) {
    case RUIN_UNSEEN:
        return "Enter the courtyard";
    case RUIN_GUARDS:
        return "Defeat the court guardians";
    case RUIN_KEY:
        return "Find the inscribed key in the side chamber";
    case RUIN_READY:
        return "Enter the inner sanctum";
    case RUIN_BOSS:
        return ruins[id].boss_name;
    case RUIN_TREASURE:
        return "Claim the ancient seal at the altar";
    case RUIN_DONE:
        return "Relic recovered. Explore freely.";
    }
    return "";
}

const char *dungeon_lore(int id) {
    return id >= 0 && id < 3 ? ruins[id].lore : "";
}

int dungeon_near(Vec3 p, float margin) {
    for (int id = 0; id < 3; ++id) {
        Vec3 q = vsub(p, ruin_defs[id].pos);
        if (fabsf(q.x) <= 14 + margin && fabsf(q.z) <= 23 + margin)
            return id;
    }
    return -1;
}

bool dungeon_floor_at(float x, float z, float *out) {
    for (int id = 0; id < 3; ++id) {
        Vec3 p = ruin_defs[id].pos;
        if (fabsf(x - p.x) <= FLOOR_HALF_X && fabsf(z - p.z) <= FLOOR_HALF_Z) {
            if (out)
                *out = p.y;
            return true;
        }
    }
    return false;
}

float dungeon_foundation_height(float h, float x, float z) {
    for (int id = 0; id < 3; ++id) {
        Vec3 p = ruin_defs[id].pos;
        float edge =
            fmaxf(fabsf(x - p.x) - (FLOOR_HALF_X + 5.5f), fabsf(z - p.z) - (FLOOR_HALF_Z + 5.5f));
        if (edge < 7.5f)
            h = lerpf(p.y - .12f, h, smoothstep(0, 7.5f, fmaxf(0, edge)));
    }
    return h;
}

static unsigned walls_for(int id, bool gate_locked, Wall out[15]) {
    const Blueprint *b = &ruins[id];
    const Wall layout[] = {
        {-14, -22, -14, 22, 3.4f},        {14, -22, 14, 22, 3.4f},
        {-14, -22, 14, -22, 4.3f},        {-14, 22, -3.2f, 22, 3.9f},
        {3.2f, 22, 14, 22, 3.9f},         {-14, 8, b->pass - 3.2f, 8, 2.8f},
        {b->pass + 3.2f, 8, 14, 8, 2.8f}, {-14, -6, b->gate - 3.2f, -6, 4},
        {b->gate + 3.2f, -6, 14, -6, 4},  {.6f * b->secret, 17, .6f * b->secret, 21, 2.1f},
    };
    unsigned n = 0;
    for (unsigned i = 0; i < sizeof layout / sizeof *layout; ++i)
        out[n++] = layout[i];
    if (id == 0) {
        out[n++] = (Wall){-14, -16, -10, -16, 2.8f};
        out[n++] = (Wall){10, -16, 14, -16, 2.8f};
    } else if (id == 1) {
        out[n++] = (Wall){-12, -21, -12, -12, 3.8f};
        out[n++] = (Wall){12, -21, 12, -12, 3.8f};
    } else {
        out[n++] = (Wall){-14, -12, -10, -12, 2.8f};
        out[n++] = (Wall){10, -12, 14, -12, 2.8f};
        out[n++] = (Wall){-5, -22, -5, -19, 3.5f};
        out[n++] = (Wall){5, -22, 5, -19, 3.5f};
    }
    if (gate_locked)
        out[n++] = (Wall){b->gate - 3.15f, -6, b->gate + 3.15f, -6, 4};
    return n;
}

size_t dungeon_visual_walls(int id,RuinVisualWall out[15]){
    if(id<0||id>=3||!out)return 0;
    Wall walls[15];unsigned n=walls_for(id,false,walls);
    for(unsigned i=0;i<n;i++)out[i]=(RuinVisualWall){walls[i].ax,walls[i].az,walls[i].bx,walls[i].bz,walls[i].height};
    return n;
}
void dungeon_visual_anchors(int id,float *pass,float *gate,float *key,float *secret){
    if(id<0||id>=3)return;
    const Blueprint *b=&ruins[id];
    if(pass)*pass=b->pass;if(gate)*gate=b->gate;if(key)*key=b->key;if(secret)*secret=b->secret;
}
static void phase(Game *g, int id, RuinPhase p, const char *line) {
    g->ruin_state[id] = (uint8_t)((g->ruin_state[id] & RUIN_HIDDEN) | p);
    if(g->terrain->reference_grid)game_notice_for(g,line,4);else game_notice(g,line);
}

static int town_tag(int id) {
    return -20 - id;
}
static bool living_guard(const Game *g, int id) {
    for (int i = 0; i < g->creature_count; ++i)
        if (g->creatures[i].alive && g->creatures[i].town == town_tag(id))
            return true;
    return false;
}

static bool summon(Game *g, int id, const Spawn *sp, unsigned n, bool boss) {
    /* No half-spawn transition if the creature pool is temporarily full. */
    unsigned space = MAX_CREATURES - g->creature_count;
    for (int i = 0; i < g->creature_count; ++i)
        space += !g->creatures[i].alive&&!g->life_journey[i]&&source_foe_dying_age(g,g->creatures+i)<0;
    if (n > space)
        return false;
    for (unsigned i = 0; i < n; ++i) {
        Vec3 p = point(id, sp[i].x, 0, sp[i].z);
        Creature *c = game_spawn(g, sp[i].species, p, true, false, town_tag(id));
        if (!c)
            return false;
        if(g->terrain->reference_grid){
            /* Registry values are authoritative: later original mods override
               the historical ruin declaration. Native foe life is 3x source HP. */
            for(size_t j=0;j<sizeof source_ruin_foes/sizeof *source_ruin_foes;j++){
                const SourceRuinFoe *q=source_ruin_foes+j;
                if(q->ruin==id&&q->boss==boss&&q->species==sp[i].species&&xzdist(p,V3(q->x,0,q->z))<.01f){
                    c->hp=c->max_hp=3.f*q->hp;c->body.radius=q->radius;
                    c->body.pos.y=ruin_defs[id].pos.y;break;
                }
            }
        }else if (boss) {
            c->hp = c->max_hp = ruins[id].boss_hp;
            c->body.radius = ruins[id].boss_radius;
        }
        game_burst(g, p, ruins[id].accent, 12);
    }
    return true;
}

void dungeon_tick(Game *g) {
    if (!open_world(g))
        return;
    if(g->terrain->reference_grid&&g->pilgrimage.enabled&&!g->pilgrimage.finished&&!g->pilgrimage.witness&&!g->pilgrimage.accord)return;
    Vec3 p = g->hero.body.pos;
    int id = dungeon_near(p, 0);
    if (id < 0)
        return;
    const Blueprint *b = &ruins[id];
    float z = p.z - ruin_defs[id].pos.z;
    switch (dungeon_phase(g, id)) {
    case RUIN_UNSEEN:
        if (z > 8.5f && summon(g, id, b->guards, b->guard_count, false)) {
            char line[96];
            snprintf(line, sizeof line, "%s: the courtyard awakens.", ruin_defs[id].name);
            phase(g, id, RUIN_GUARDS, line);
        }
        break;
    case RUIN_GUARDS:
        if (!living_guard(g, id))
            phase(g, id, RUIN_KEY,
                  "The court is quiet. Find the inscribed key in the side chamber.");
        break;
    case RUIN_READY:
        if (z < -8 && summon(g, id, &b->boss, 1, true))
            phase(g, id, RUIN_BOSS, b->boss_name);
        break;
    case RUIN_BOSS:
        if (!living_guard(g, id))
            phase(g, id, RUIN_TREASURE, "The guardian falls. Claim the relic at the far altar.");
        break;
    default:
        break;
    }
}

typedef enum {
    DUNGEON_NONE,
    DUNGEON_CACHE,
    DUNGEON_KEY,
    DUNGEON_RELIC,
    DUNGEON_CAVERN
} DungeonAction;
typedef struct {
    DungeonAction action;
    int id;
    Vec3 position;
} Interaction;
static Interaction interaction(const Game *g) {
    if (!open_world(g))
        return (Interaction){0};
    Vec3 p = g->hero.body.pos;
    int id = dungeon_near(p, 0);
    if (id >= 0) {
        const Blueprint *b = &ruins[id];
        Vec3 cache = point(id, b->secret, 0, 19.5f), key = point(id, b->key, 0, 0);
        Vec3 altar = point(id, 0, 0, -20);
        if (!dungeon_secret_found(g, id) && xzdist(cache, p) < 2.25f)
            return (Interaction){DUNGEON_CACHE, id, cache};
        if (dungeon_phase(g, id) == RUIN_KEY && xzdist(key, p) < 2.25f)
            return (Interaction){DUNGEON_KEY, id, key};
        if (dungeon_phase(g, id) == RUIN_TREASURE && xzdist(altar, p) < 2.25f)
            return (Interaction){DUNGEON_RELIC, id, altar};
    }
    for (int i = 0; i < 3; ++i)
        if (xzdist(p, cave_defs[i].pos) < 2.8f)
            return (Interaction){DUNGEON_CAVERN, i, cave_defs[i].pos};
    return (Interaction){0};
}

const char *dungeon_prompt(const Game *g) {
    Interaction use = interaction(g);
    switch (use.action) {
    case DUNGEON_CACHE:
        return "Reveal concealed cache";
    case DUNGEON_KEY:
        return "Take the inscribed key";
    case DUNGEON_RELIC:
        return "Claim the ancient seal";
    case DUNGEON_CAVERN:
        return g->cave_state[use.id] ? NULL : "Harvest cavern crystals";
    default:
        return NULL;
    }
}

static void material(Hero *h, Material mat, int n) {
    int have = h->materials[mat];
    h->materials[mat] = have >= 99 - n ? 99 : have + n;
}

bool dungeon_interact(Game *g) {
    Interaction use = interaction(g);
    int id = use.id;
    Hero *h = &g->hero;
    char line[160];
    switch (use.action) {
    case DUNGEON_CACHE:
        g->ruin_state[id] |= RUIN_HIDDEN;
        h->coins += 15;
        h->rice += 1;
        h->pots += 1;
        material(h, INK_SHARD, 2);
        material(h, FOLDED_PAPER, 2);
        snprintf(line, sizeof line, "Hidden cache: +15 mon, rice, ink. %s", ruins[id].lore);
        if(g->terrain->reference_grid)game_notice_for(g,line,7);else game_notice(g,line);
        game_history(g,line);
        break;
    case DUNGEON_KEY:
        phase(g, id, RUIN_READY,
              "The inscribed key opens the inner gate. A guardian waits beyond.");
        break;
    case DUNGEON_RELIC:
        h->coins += ruins[id].reward;
        g->deeds.praise += 2;
        h->max_ink += 1;
        h->ink = h->max_ink;
        material(h, RUNE_STONE, 3);
        h->gear_xp += 4;
        if(g->terrain->reference_grid){if(h->gear_xp>10000)h->gear_xp=10000;}
        else{h->inventory[2]++;g->colours++;}
        snprintf(line, sizeof line, "%s recovered! +%d mon, +2 praise, +1 maximum ink.",
                 ruin_defs[id].relic, ruins[id].reward);
        phase(g, id, RUIN_DONE, line);
        game_history(g, line);
        break;
    case DUNGEON_CAVERN:
        if (g->cave_state[id]) {
            game_notice(g, "These crystals have already been collected.");
            return true;
        }
        g->cave_state[id] = 1;
        material(h, MOON_GLASS, 3);
        material(h, RUNE_STONE, 2);
        game_notice(g, "Found cavern crystals and stone.");
        game_history(g, cave_defs[id].name);
        break;
    default:
        return false;
    }
    game_burst(g, vadd(use.position, V3(0, .5f, 0)), RGB(.96f, .78f, .34f), 18);
    return true;
}

static bool entry_on_axis(float start, float delta, float lo, float hi, float *first, float *last) {
    if (fabsf(delta) <= 1.e-6f)
        return start >= lo && start <= hi;
    float a = (lo - start) / delta, b = (hi - start) / delta;
    *first = fmaxf(*first, fminf(a, b));
    *last = fminf(*last, fmaxf(a, b));
    return *first <= *last;
}

static float wall_contact(Vec3 from, Vec3 to, Wall w, float padding, float half) {
    float first = 0, last = 1;
    Vec3 delta = vsub(to, from);
    float x0 = fminf(w.ax, w.bx) - padding - half, x1 = fmaxf(w.ax, w.bx) + padding + half;
    float z0 = fminf(w.az, w.bz) - padding - half, z1 = fmaxf(w.az, w.bz) + padding + half;
    bool embedded = from.x > x0 && from.x < x1 && from.z > z0 && from.z < z1;
    if (embedded)
        return 2; /* Allow recovery from a legacy position inside masonry. */
    if (!entry_on_axis(from.x, delta.x, x0, x1, &first, &last) ||
        !entry_on_axis(from.z, delta.z, z0, z1, &first, &last) || last <= 1.e-5f)
        return 2;
    if (lerpf(from.y, to.y, first) >= w.height + .03f)
        return 2;
    return first;
}

static void collide_walls(Body *body, Vec3 before, Vec3 origin, const Wall *walls, unsigned n,
                          bool gate) {
    Vec3 from = vsub(before, origin), to = vsub(body->pos, origin);
    float best = 2;
    int hit = -1;
    for (unsigned i = 0; i < n; ++i) {
        float half = gate && i == n - 1 ? .22f : .64f;
        float at = wall_contact(from, to, walls[i], body->radius, half);
        if (at < best) {
            best = at;
            hit = (int)i;
        }
    }
    if (hit < 0)
        return;
    Vec3 stop = vlerp(from, to, fmaxf(0, best - .004f));
    Wall w = walls[hit];
    if (w.ax == w.bx) {
        body->velocity.x = 0;
        to.x = stop.x;
    } else {
        body->velocity.z = 0;
        to.z = stop.z;
    }
    for (unsigned i = 0; i < n; ++i) {
        float half = gate && i == n - 1 ? .22f : .64f;
        if (wall_contact(stop, to, walls[i], body->radius, half) < 1) {
            to.x = stop.x;
            to.z = stop.z;
            body->velocity.x = body->velocity.z = 0;
            break;
        }
    }
    body->pos.x = to.x + origin.x;
    body->pos.z = to.z + origin.z;
}

Vec3 dungeon_source_resolve(int id,bool locked,Vec3 p,float radius){
    if(id<0||id>=3)return p;
    /* Source circles in authoritative original sequence, including column
       bases and the optional portcullis. The search stays local to one ruin. */
    for(size_t j=source_ruin_offsets[id];j<source_ruin_offsets[id+1];j++){
        const SourceRuinCircle *c=source_ruin_circles+j;
        if(c->ruin!=id||(c->gate&&!locked))continue;
        float extent=radius+c->r;
        if(fabsf(p.x-c->x)<extent&&fabsf(p.z-c->z)<extent)leaf_circle_push(&p,radius,c->x,c->z,c->r);
    }
    return p;
}
void dungeon_resolve_move(const Game *g, Body *body, Vec3 before) {
    if (!open_world(g))
        return;
    int id = dungeon_near(body->pos, 5);
    if (id < 0)
        id = dungeon_near(before, 5);
    if (id >= 0) {
        bool locked = dungeon_phase(g, id) < RUIN_READY;
        Wall walls[15];
        unsigned n = walls_for(id, locked, walls);
        if(g->terrain->reference_grid){
            /* Keep the native sweep for unusually long displacement, then
               use original circle resolution for the final contact. */
            if(xzdist(before,body->pos)>.66f)collide_walls(body,before,ruin_defs[id].pos,walls,n,locked);
            Vec3 old=body->pos;
            body->pos=dungeon_source_resolve(id,locked,body->pos,body->radius);
            if(fabsf(body->pos.x-old.x)>.001f)body->velocity.x=0;
            if(fabsf(body->pos.z-old.z)>.001f)body->velocity.z=0;
        }else collide_walls(body, before, ruin_defs[id].pos, walls, n, locked);
        float y;
        if (dungeon_floor_at(body->pos.x, body->pos.z, &y) && body->pos.y < y) {
            body->pos.y = y;
            body->grounded = true;
            body->velocity.y = fmaxf(0, body->velocity.y);
        }
    }
    /* Cave vaults are open at both ends, with rock shoulders outside the walkable tube. */
    for (int i = 0; i < 3; ++i) {
        Vec3 p = cave_defs[i].pos;
        if (xzdist(body->pos, p) > 19)
            continue;
        p.y = terrain_height(g->terrain, p.x, p.z);
        const Wall shell[] = {{-4.7f, -15, -4.7f, 15, 4.1f}, {4.7f, -15, 4.7f, 15, 4.1f}};
        collide_walls(body, before, p, shell, 2, false);
        break;
    }
}

static void box(Mesh *m, int id, float x, float y, float z, float w, float h, float depth,
                Color c) {
    mesh_box(m, point(id, x, y, z), V3(w * .5f, h * .5f, depth * .5f), 0, c);
}

static void post(Mesh *m, int id, float x, float z, float h) {
    const Blueprint *b = &ruins[id];
    box(m, id, x, .24f, z, 1.85f, .48f, 1.85f, b->dark);
    mesh_tube(m, point(id, x, .48f, z), point(id, x, h - .38f, z), .64f, .59f, 12, b->stone);
    box(m, id, x, h - .23f, z, 1.65f, .46f, 1.65f, b->dark);
    box(m, id, x, h, z, 1.44f, .22f, 1.44f, b->gold);
}

static void portal(Mesh *m, int id, float x, float z, float h) {
    const Blueprint *b = &ruins[id];
    ModelRoot r = {ruin_defs[id].pos, 0, 1};
    mesh_arch(m, r, V3(x, 0, z), 3.2f, h - 3.2f, .58f, 1.55f, 17, b->gold);
    post(m, id, x - 3.8f, z, h);
    post(m, id, x + 3.8f, z, h);
    mesh_ellipsoid(m, point(id, x, h + .48f, z + .64f), V3(.59f, .69f, .22f), 0, 14, 7, b->accent);
}

static void masonry(Mesh *m, int id, Wall s) {
    const Blueprint *b = &ruins[id];
    float len = hypotf(s.bx - s.ax, s.bz - s.az), yaw = atan2f(s.az - s.bz, s.bx - s.ax);
    unsigned n = (unsigned)ceilf(len / 2), rows = (unsigned)fmaxf(2, roundf(s.height / .68f));
    float w = len / n, rh = s.height / rows;
    for (unsigned row = 0; row < rows; ++row)
        for (unsigned i = 0; i < n; ++i) {
            float f = (i + .5f) / n, h = rh;
            if (row == rows - 1)
                h *= .65f + .34f * leaf_unit(leaf_hash2(i + 77u * row, (int)(s.bx + s.bz + 100)));
            Color c = shade(b->stone, .91f + .18f * leaf_unit(leaf_hash2(i, 19u + 91u * row)));
            mesh_box(m, point(id, lerpf(s.ax, s.bx, f), row * rh + .5f * h, lerpf(s.az, s.bz, f)),
                     V3((w - .04f) * .5f, h * .5f, .605f), yaw, c);
        }
    mesh_box(m, point(id, (s.ax + s.bx) * .5f, .16f, (s.az + s.bz) * .5f),
             V3((len + .1f) * .5f, .16f, .775f), yaw, b->dark);
    mesh_box(m, point(id, (s.ax + s.bx) * .5f, s.height - .10f, (s.az + s.bz) * .5f),
             V3(len * .5f, .09f, .70f), yaw, b->dark);
}

void dungeon_static_mesh(Mesh *m, int id) {
    if (id < 0 || id >= 3)
        return;
    if(model_source_ruin_static(m,id))return;
    const Blueprint *b = &ruins[id];
    box(m, id, 0, -.10f, 0, 2 * FLOOR_HALF_X, .18f, 2 * FLOOR_HALF_Z, b->dark);
    for (int z = -20; z <= 20; z += 4)
        for (int x = -12; x <= 12; x += 4)
            box(m, id, x, -.035f, z, 3.91f, .07f, 3.91f,
                ((x / 4 + z / 4) & 1) ? b->stone : b->dark);
    Wall wall[15];
    unsigned n = walls_for(id, false, wall);
    for (unsigned i = 0; i < n; ++i)
        masonry(m, id, wall[i]);
    portal(m, id, 0, 22, 5.8f);
    portal(m, id, b->pass, 8, 4.5f);
    portal(m, id, b->gate, -6, 5.2f);
    mesh_ring(m, point(id, 0, .026f, -15), 7.2f, .08f, 48, b->accent);
    mesh_ring(m, point(id, 0, .029f, -15), 6.7f, .04f, 48, b->gold);
    for (int i = 0; i < 12; ++i) {
        float a = i * (LEAF_TAU / 12);
        mesh_box(m, point(id, 6.6f * sinf(a), .041f, -15 + 6.6f * cosf(a)), V3(.12f, .012f, .45f),
                 a, b->gold);
    }
    for (int side = -1; side <= 1; side += 2) {
        post(m, id, side * 12, -20, 5.6f);
        post(m, id, side * 12, -8, 3.5f);
        post(m, id, side * 12, 10, 3.4f);
        box(m, id, side * 11, .33f, -18, 1.9f, .66f, 1.9f, b->dark);
        mesh_tube(m, point(id, side * 11, .66f, -18), point(id, side * 11, 1.78f, -18), .63f, .59f,
                  12, b->stone);
        mesh_ellipsoid(m, point(id, side * 11, 2, -18), V3(.4f, .4f, .4f), 0, 12, 6, b->gold);
        if (id == 0)
            for (int k = 0; k < 5; ++k)
                mesh_ellipsoid(m, point(id, side * 11.55f, 1 + k * .38f, 3 + .2f * sinf(k)),
                               V3(.32f, .44f, .27f), .20f * k, 9, 5, b->accent);
        if (id == 2)
            mesh_ellipsoid(m, point(id, side * 12, 5.8f, -20), V3(.53f, .42f, .53f), 0, 12, 6,
                           b->accent);
    }
    if (id == 1)
        for (int i = 0; i < 5; ++i)
            box(m, id, i * 5 - 10, 4.55f, -22, 2.1f, .7f, 1.42f, b->gold);
}

static void altar(Mesh *m, int id, float x, float z, bool active, float time) {
    const Blueprint *b = &ruins[id];
    box(m, id, x, .31f, z, 1.90f, .64f, 1.40f, b->dark);
    box(m, id, x, .70f, z, 1.46f, .16f, 1.14f, b->gold);
    if (active)
        mesh_ellipsoid(m, point(id, x, 1.15f + .14f * sinf(2.5f * time), z), V3(.32f, .42f, .32f),
                       time, 12, 8, b->gold);
}

void dungeon_dynamic_mesh(Mesh *m, const Game *g, Vec3 focus) {
    int id = open_world(g) ? dungeon_near(focus, 42) : -1;
    if (id < 0)
        return;
    const Blueprint *b = &ruins[id];
    RuinPhase p = dungeon_phase(g, id);
    if(model_source_ruin_dynamic(m,id,p>=RUIN_READY,p==RUIN_KEY,p==RUIN_TREASURE,dungeon_secret_found(g,id),g->time))return;
    if (p < RUIN_READY) {
        for (int i = -4; i <= 4; ++i)
            box(m, id, b->gate + i * .70f, 1.95f, -6, .24f, 3.88f, .32f, b->gold);
        box(m, id, b->gate, .55f, -6, 6.3f, .22f, .38f, b->dark);
        box(m, id, b->gate, 3.40f, -6, 6.3f, .22f, .38f, b->dark);
    }
    altar(m, id, b->key, 0, p == RUIN_KEY, g->time);
    altar(m, id, 0, -20, p == RUIN_TREASURE, g->time);
    if (!dungeon_secret_found(g, id)) {
        box(m, id, b->secret, .27f, 19.5f, 1.1f, .60f, .80f, b->dark);
        box(m, id, b->secret, .59f, 19.5f, 1.2f, .24f, .92f, b->gold);
    }
}

typedef struct {
    Vec3 origin;
    bool inner;
    Color rock;
} CaveShell;

static Vec3 cave_surface(float u, float v, void *data) {
    const CaveShell *s = data;
    float a = LEAF_PI * (s->inner ? u : 1 - u), z = v * 30 - 15;
    float radius =
        4.8f + .36f * sinf(v * 19) + (s->inner ? 0 : .65f) + .22f * sinf(a * 8 + z * .8f);
    return vadd(s->origin, V3(radius * cosf(a), radius * sinf(a), z));
}

static Color cave_paint(Vec3 p, Vec3 normal, float u, float v, void *data) {
    (void)normal;
    (void)u;
    (void)v;
    const CaveShell *s = data;
    Vec3 q = vsub(p, s->origin);
    return shade(s->rock, (s->inner ? .72f : 1.f) *
                              (.92f + .13f * leaf_fbm(q.x * .65f + q.y * .43f, q.z * .5f, 4)));
}

void cavern_static_mesh(Mesh *m, int id, const Terrain *terrain) {
    if (id < 0 || id >= 3)
        return;
    Vec3 p = cave_defs[id].pos;
    p.y = terrain_height(terrain, p.x, p.z);
    if(model_source_structure(m,(ModelRoot){p,0,1},SOURCE_CAVE,id,0))return;
    const Color colors[] = {RGB(.32f, .43f, .33f), RGB(.57f, .34f, .23f), RGB(.48f, .59f, .65f)};
    const Color crystals[] = {RGB(.35f, 1, .65f), RGB(1, .61f, .25f), RGB(.52f, .89f, 1)};
    CaveShell shell = {p, false, colors[id]};
    mesh_parametric(m, cave_surface, cave_paint, &shell, 38, 70);
    shell.inner = true;
    mesh_parametric(m, cave_surface, cave_paint, &shell, 38, 70);
    for (int i = 0; i < 12; ++i) {
        float x = ((i & 1) ? 1 : -1) * (5 + .8f * sinf(i));
        mesh_ellipsoid(m, vadd(p, V3(x, 1.9f, i * 2.5f - 13.5f)), V3(2, 2.7f, 2.9f), i * 1.7f, 9, 6,
                       colors[id]);
    }
    for (int i = 0; i < 16; ++i) {
        float x = 2.5f * sinf(i * 2.3f), z = i * 1.7f - 13;
        mesh_tube(m, vadd(p, V3(x, 3.80f, z)), vadd(p, V3(x, 3.25f - .22f * sinf(i), z)), .25f,
                  .015f, 7, colors[id]);
        x = (i & 1) ? 3.35f : -3.35f;
        mesh_tube(m, vadd(p, V3(x, 0, z)), vadd(p, V3(x, .50f + .24f * cosf(i), z)), .31f, .015f, 7,
                  colors[id]);
    }
    for (int i = 0; i < 7; ++i) {
        float x = (i & 1) ? 2.6f : -2.6f, z = i * 3.3f - 10;
        Vec3 base = vadd(p, V3(x, .06f, z)), mid = vadd(base, V3(0, .42f, 0)),
             tip = vadd(base, V3(.20f, 1.35f, 0));
        mesh_tube(m, base, mid, .12f, .40f, 5, shade(crystals[id], .70f));
        mesh_tube(m, mid, tip, .40f, .025f, 5, crystals[id]);
    }
}

void dungeon_camera(const Game *g, Vec3 focus, Vec3 *eye, Vec3 *aim) {
    int id = open_world(g) ? dungeon_near(focus, 3) : -1;
    if (id < 0 || !eye || !aim)
        return;
    Wall walls[15];
    bool locked = dungeon_phase(g, id) < RUIN_READY;
    unsigned n = walls_for(id, locked, walls);
    Vec3 back = vsub(*eye, focus);
    back.y = 0;
    back = vlen(back) < .1f ? V3(0, 0, -1) : vunit(back);
    float distance = 7, rise = 8.6f;
    Vec3 target = vadd(g->hero.body.pos, V3(0, 1.1f, 0)), local = vsub(target, ruin_defs[id].pos);
    for (unsigned i = 0; i < n; ++i) {
        Wall s = walls[i];
        float vx = s.bx - s.ax, vz = s.bz - s.az, det = back.x * vz - back.z * vx;
        if (fabsf(det) < .0001f)
            continue;
        float dx = s.ax - local.x, dz = s.az - local.z;
        float hit = (dx * vz - dz * vx) / det, along = (dx * back.z - dz * back.x) / det;
        if (hit > 0 && hit < distance && along >= -.07f && along <= 1.07f &&
            local.y + rise * hit / distance < s.height + .9f)
            distance = fmaxf(.48f, hit - 1.05f);
    }
    *aim = target;
    *eye = vadd(vadd(target, vmul(back, distance)), V3(0, rise, 0));
}
size_t dungeon_source_gate_circles(const Game *g,float *packed,size_t capacity){
    int id=dungeon_near(g->hero.body.pos,18);
    if(id<0||dungeon_phase(g,id)>=RUIN_READY)return 0;
    size_t n=0;
    for(size_t j=source_ruin_offsets[id];j<source_ruin_offsets[id+1]&&n<capacity;j++){
        const SourceRuinCircle *c=source_ruin_circles+j;if(!c->gate)continue;
        packed[n*3]=c->x;packed[n*3+1]=c->z;packed[n*3+2]=c->r;n++;
    }
    return n;
}
