#include "community.h"
#include "resident_mind.h"
#include "life.h"
#include "woodland.h"
#include "combat.h"
/* Native counterpart of ecosystem.lisp: needs, carrying capacity, births, migration and predation. */
#include "ecology.h"
#include "resources.h"
#include "climate.h"
#include "objects.h"
#include "magic.h"
#include <stdio.h>

typedef struct {
    const char *key, *name;
    float x, z, warmth;
    RegionId region;
    unsigned char continent;
    Species predator;
} HabitatDef;

static const HabitatDef sites[HABITAT_COUNT] = {
    {"ORCHARD","Moonpetal woodland",-410,-125,.90f,REGION_ORCHARD,0,FOX},
    {"REED","Lotus marsh",205,-418,.90f,REGION_FEN,0,FOX},
    {"STEPPE","Amber grassland",420,185,.58f,REGION_STEPPE,0,HAWK},
    {"PINE","Whitepine highlands",-135,428,.25f,REGION_TUNDRA,0,WOLF},
    {"GRAIN","Goldgrain fields",-445,365,.80f,REGION_BASIN,0,FOX},
    {"IRON","Ironvale foothills",450,-355,.55f,REGION_CRAGS,0,WOLF},
    {"HOLLOW-WILD","Quotation woodland",-120,115,.68f,REGION_WOOD,0,FOX},
    {"JADE-WILD","Jade coastal forest",1210,-480,.88f,REGION_JADE,1,FOX},
    {"SABLE-WILD","Sable dry canyon",-1250,-445,.75f,REGION_SABLE,2,HAWK},
    {"CROWN-WILD","Crown alpine meadow",45,1350,.18f,REGION_CROWN,3,WOLF},
};
typedef struct {
    Species species;
    const char *name;
    float speed, adult, gestation, lifespan;
    bool flies, predator;
} WildlifeDef;
static const WildlifeDef wildlife[] = {
    {HARE,"hare",3.4f,120,80,4800,false,false},
    {SONGBIRD,"songbird",4.8f,120,80,6000,true,false},
    {DEER,"deer",3.3f,240,160,9600,false,false},
    {FOX,"fox",3.9f,180,120,7800,false,true},
    {WOLF,"wolf",4.1f,240,180,9600,false,true},
    {HAWK,"hawk",5.7f,180,140,8400,true,true},
};

enum { ECO_WANDER, ECO_FLEE, ECO_DRINK, ECO_FORAGE, ECO_HUNT, ECO_HUNT_PLAYER, ECO_FLANK,
       ECO_MIGRATE, ECO_FOLLOW, ECO_REST, ECO_SEARCH, ECO_FEED };
enum { HABITAT_LIMIT = 21 };

static const WildlifeDef *wild_def(Species s) {
    for (unsigned i = 0; i < sizeof wildlife / sizeof *wildlife; ++i)
        if (wildlife[i].species == s)
            return &wildlife[i];
    return NULL;
}
const char *ecology_species_name(Species s) {
    const WildlifeDef *d = wild_def(s);
    return d ? d->name : "animal";
}
const char *ecology_habitat_name(unsigned i) {
    return i >= 1 && i <= HABITAT_COUNT ? sites[i-1].name : "";
}
bool ecology_adult(const Creature *c) {
    const WildlifeDef *d = wild_def(c->species);
    return !d || c->age >= d->adult;
}
bool ecology_flying(const Creature *c) {
    const WildlifeDef *d = wild_def(c->species);
    return c->habitat != 0 && d && d->flies;
}
static bool world_mode(const Game *g) { return g->mode == STORY || g->mode == SANDBOX; }
static bool wildlife_active(const Creature *c) { return c->alive && c->habitat && !c->sapient; }
static bool dry(const Game *g, float x, float z) {
    float radius=g->terrain->reference_grid?1774.f:1792.f;
    return x*x+z*z < radius*radius && terrain_height(g->terrain,x,z) > WATER_LEVEL+.25f;
}
static bool land_point(const Game *g, float x, float z, float radius, Vec3 *out) {
    for (float r = 0; r <= radius; r += 5)
        for (int i = 0; i < 12; ++i) {
            float a = LEAF_TAU*i/12.f, px = x+r*cosf(a), pz = z+r*sinf(a);
            if (dry(g,px,pz)) {
                *out = V3(px, terrain_height(g->terrain,px,pz), pz);
                return true;
            }
        }
    return false;
}
static bool shore_point(const Game *g, Vec3 center, Vec3 *out) {
    for (float r = 5; r <= 45; r += 5)
        for (int i = 0; i < 16; ++i) {
            float a = LEAF_TAU*i/16.f, dx = cosf(a), dz = sinf(a);
            float x = center.x+r*dx, z = center.z+r*dz;
            if (dry(g,x,z) && terrain_height(g->terrain,x+5*dx,z+5*dz) < WATER_LEVEL) {
                *out = V3(x,terrain_height(g->terrain,x,z),z);
                return true;
            }
        }
    return false;
}
static int hash_name(const char *s) {
    int hash = 7;
    for (; *s; ++s)
        hash = (31*hash + (unsigned char)*s) % 100003;
    return hash;
}
uint32_t ecology_source_identity(const Game *g,const Creature *c);
static Creature *wild_spawn(Game *g, Species s, Vec3 p, unsigned home, bool female, Creature *parent) {
    Creature *c = game_spawn_existing(g,s,p,false,false,-1);
    if (c) {
        c->habitat = (uint8_t)home;
        c->eco_female = female;
        c->age = parent ? 0 : 300;
        c->hunger = c->thirst = 2;
        c->eco_health = 4;
        c->eco_target = -1;
        c->eco_parent = parent ? (int16_t)(parent-g->creatures) : -1;
        c->eco_parent_seed = parent ? parent->seed : 0;
        c->breed = g->time + (parent ? 240 : 50);
        c->body.radius = s == HARE || s == SONGBIRD ? .25f : .42f;
        c->eco_goal = p;
        if(g->terrain->reference_grid){
            WildlifeMind *m=&g->wildlife_minds[c-g->creatures];
            unsigned at=c-g->creatures;
            *m=(WildlifeMind){.seed=c->seed};
            g->source_wild_ids[at].seed=c->seed;
            g->source_wild_ids[at].id=parent?source_living_allocate(g):0;
            g->source_wild_ids[at].parent=parent?ecology_source_identity(g,parent):0;
            g->source_wild_ids[at].born=g->time-(parent?0:300);
            m->source_id=(uint16_t)g->source_wild_ids[at].id;
            g->wildlife_experience[c-g->creatures]=(WildlifeExperience){.seed=c->seed,.hp=4};
            c->hp=c->max_hp=16;c->eco_state=ECO_FORAGE;c->eco_updated=g->time;
        }
    }
    return c;
}
void ecology_init(Game *g) {
    if (!world_mode(g))
        return;
    /* R39 registry IDs: body slots end at 791, then
       each viable habitat contributes food, water and 12 wildlife. */
    int source_id=792;
    for (int i = 0; i < HABITAT_COUNT; ++i) {
        const HabitatDef *d = &sites[i];
        Habitat *h = &g->ecology.habitats[i];
        if (!land_point(g,d->x,d->z,85,&h->center))
            continue;
        h->enabled = true;
        h->shore = shore_point(g,h->center,&h->water_pos);
        if (!h->shore && !land_point(g,h->center.x+11,h->center.z+3,25,&h->water_pos))
            h->water_pos = h->center;
        h->food = h->food_cap = (i == 2 || i == 5 || i == 8) ? 22 : 38;
        h->water = h->water_cap = h->shore ? 40 : 25;
        int salt = hash_name(d->key);
        source_id += 2;
        for (unsigned k = 0; k < sizeof wildlife / sizeof *wildlife; ++k) {
            Species s = wildlife[k].species;
            int count = s == HARE ? 4 : s == SONGBIRD || s == DEER ? 3 : s == d->predator ? 2 : 0;
            for (int j = 0; j < count; ++j) {
                float a = LEAF_TAU*leaf_unit(leaf_hash2(j+(int)k*17,salt));
                float r = 3+2.3f*((j+(int)k)%5);
                Vec3 p;
                if (!land_point(g,h->center.x+r*cosf(a),h->center.z+r*sinf(a),20,&p))
                    p = h->center;
                if(g->terrain->reference_grid && g->seed){
                    float angle=LEAF_TAU*leaf_unit(leaf_hash2((int32_t)g->seed,source_id));
                    float radius=2+5*leaf_unit(leaf_hash2(source_id,(int32_t)g->seed));
                    Vec3 seeded;
                    if(land_point(g,p.x+radius*cosf(angle),p.z+radius*sinf(angle),10,&seeded))p=seeded;
                }
                Creature *animal=wild_spawn(g,s,p,(unsigned)i+1,(j&1)==0,NULL);
                if(animal&&g->terrain->reference_grid){
                    int at=animal-g->creatures;
                    g->wildlife_minds[at].source_id=(uint16_t)source_id;
                    g->source_wild_ids[at].id=source_id;
                }
                ++source_id;
            }
        }
    }
    if(g->terrain->reference_grid)g->source_living_next=source_id;
}
static WildlifeMind *mind_of(Game *g,const Creature *c);
static void remember(WildlifeMind *m,int kind,Vec3 p,float now,float strength,float lifetime);
static bool eligible_prey(const Creature *hunter, const Creature *prey) {
    if (hunter == prey || !prey->alive)
        return false;
    if (prey->citizen)
        return hunter->species == WOLF && hunter->hunger > 7 && !prey->soldier;
    if (!wildlife_active(prey))
        return false;
    if (hunter->species == FOX || hunter->species == HAWK)
        return prey->species == HARE || prey->species == SONGBIRD;
    return hunter->species == WOLF && (prey->species == HARE || prey->species == DEER ||
                                       prey->species == FOX);
}
static void wildlife_event(Game *g, unsigned *counter, const Creature *c, const char *action,
                           const char *subject, bool always) {
    ++*counter;
    if (always || *counter == 1 || *counter%20 == 0) {
        char text[96];
        snprintf(text,sizeof text,"A %s %s %s.",ecology_species_name(c->species),action,subject);
        game_history(g,text);
    }
}
static float score_habitat(const Game *g, const Creature *c, int i, int occupancy) {
    const Habitat *h = &g->ecology.habitats[i];
    float winter = season_at(g->time) == WINTER ? 24 : -2;
    return 20*h->food/h->food_cap + 12*h->water/h->water_cap + winter*sites[i].warmth
           - .65f*occupancy - xzdist(c->body.pos,h->center)/42;
}
static unsigned migration_target(const Game *g, const Creature *c, const int occupancy[HABITAT_COUNT]) {
    unsigned home = c->habitat-1, best = home;
    float score = score_habitat(g,c,home,occupancy[home]);
    bool flies = ecology_flying(c);
    for (unsigned i = 0; i < HABITAT_COUNT; ++i) {
        const Habitat *h = &g->ecology.habitats[i];
        if (i == home || !h->enabled || occupancy[i] >= HABITAT_LIMIT ||
            (!flies && sites[i].continent != sites[home].continent) ||
            xzdist(c->body.pos,h->center) >= (flies ? 1100 : 540))
            continue;
        float s = score_habitat(g,c,(int)i,occupancy[i]);
        if (s > score+5) {
            best = i;
            score = s;
        }
    }
    return best == home ? 0 : best+1;
}
static WildlifeExperience *experience(Game *g,Creature *c){
    WildlifeExperience *x=&g->wildlife_experience[c-g->creatures];
    if(x->seed!=c->seed||(!x->seed&&!x->hp&&!x->fear&&!x->flee_until)){
        *x=(WildlifeExperience){.seed=c->seed,.hp=c->eco_health};
    }
    if((uint8_t)ceilf(clampf(x->hp,0,4))!=c->eco_health)x->hp=c->eco_health;
    return x;
}
static void sync_wild_health(Creature *c,const WildlifeExperience *x){
    c->eco_health=(uint8_t)ceilf(clampf(x->hp,0,4));c->hp=4*fmaxf(0,x->hp);c->max_hp=16;
}
const CitizenInjury *ecology_citizen_injury(const Game *g,uint32_t id){
    if(!id)return NULL;
    for(unsigned i=0;i<g->citizen_injury_count;i++)if(g->citizen_injury[i].id==id)return &g->citizen_injury[i];
    return NULL;
}
static CitizenInjury *injury(Game *g,uint32_t id){
    const CitizenInjury *found=ecology_citizen_injury(g,id);if(found)return (CitizenInjury*)found;
    unsigned i=0;for(;i<g->citizen_injury_count;i++)if(!g->citizen_injury[i].id||(g->citizen_injury[i].hp==3&&g->citizen_injury[i].until<g->time))break;
    if(i>=MAX_CREATURES+COLD_CITIZEN_LIMIT)return NULL;
    if(i==g->citizen_injury_count)g->citizen_injury_count++;
    CitizenInjury *r=&g->citizen_injury[i];*r=(CitizenInjury){.id=id,.hp=3};return r;
}
void ecology_reference_recover_citizens(Game *g){
    for(unsigned i=0;i<g->citizen_injury_count;i++){
        CitizenInjury *r=&g->citizen_injury[i];if(r->id&&r->until<g->time&&r->hp>0&&r->hp<3)r->hp++;
    }
}
/* Living identity, rather than the render slot, is the ecology target.
   A view can point to a resident actor or to the dormant census record. */
typedef struct {Creature *active;ColdCitizen *cold;} EcoTarget;
static bool target_present(EcoTarget v){return v.active||v.cold;}
static Vec3 target_pos(EcoTarget v){return v.active?v.active->body.pos:v.cold->pos;}
static const ResidentLife *target_life(const Game *g,EcoTarget v){return v.active?life_record(g,v.active):v.cold?&v.cold->life:NULL;}
static int target_town(EcoTarget v){return v.active?v.active->town:v.cold->town;}
static bool cold_present(const ColdCitizen *p){return p->life.live&&!p->journey&&p->town<TOWN_COUNT&&p->life.id;}
static uint32_t target_order(const Game *g,EcoTarget v){
    if(v.active)return ecology_source_identity(g,v.active);
    Creature c;if(!life_cold_snapshot(v.cold,&c))return UINT32_MAX;
    return resident_reference_identity(g,&c,&v.cold->life);
}
static EcoTarget citizen_target(Game *g,uint32_t id,int hint){
    /* Prefer the existing slot, but resolve through the census on a swap. */
    if(hint>=0&&hint<g->creature_count){
        Creature *c=&g->creatures[hint];const ResidentLife *l=life_record(g,c);
        if(l&&l->id==id)return (EcoTarget){.active=c};
    }
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
        if(l&&l->id==id)return (EcoTarget){.active=c};
    }
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen *p=&g->cold_people[i];
        if(cold_present(p)&&p->life.id==id)return (EcoTarget){.cold=p};
    }
    return (EcoTarget){0};
}
static void citizen_panic(Game *g,EcoTarget v,CitizenInjury *r){
    const ResidentLife *l=target_life(g,v);if(!l)return;
    ResidentMind *m=v.active?&g->resident_minds[v.active-g->creatures]:&v.cold->mind;
    if(m->id!=l->id)*m=(ResidentMind){.id=l->id,.last_alarm=-100};
    m->panic_until=r->until;m->direct_until=r->derived?0:r->until;m->derived=r->derived;
    m->panic_goal=r->threat;m->detour=false;
    if(r->derived){
        /* Source warning carries a spatial danger memory for 85 seconds. */
        int slot=0;float oldest=1e20f;
        for(int i=0;i<3;i++){
            ResidentDanger *d=&m->dangers[i];
            if(d->until>g->time&&xzdist(d->point,r->threat)<5){slot=i;break;}
            if(d->until<oldest){slot=i;oldest=d->until;}
        }
        ResidentDanger *d=&m->dangers[slot];float prior=d->until>g->time&&xzdist(d->point,r->threat)<5?d->confidence:0;
        *d=(ResidentDanger){.point=r->threat,.confidence=fminf(4,1+.65f*prior),.until=g->time+85};
    }
}
typedef struct {Vec3 pos,threat;int town;uint32_t id;} EcoWarning;
static void hear_warnings(Game *g,EcoTarget v,const EcoWarning *warnings,unsigned n){
    const ResidentLife *l=target_life(g,v);if(!l||l->room)return;
    const CitizenInjury *old=ecology_citizen_injury(g,l->id);if(old&&old->until>=g->time)return;
    const EcoWarning *warning=NULL;uint32_t order=UINT32_MAX;
    for(unsigned j=0;j<n;j++)if(warnings[j].town==target_town(v)&&warnings[j].id<order&&xzdist(target_pos(v),warnings[j].pos)<9){
        warning=&warnings[j];order=warning->id;
    }
    if(warning){CitizenInjury *r=injury(g,l->id);if(r){r->threat=warning->threat;r->until=g->time+5;r->derived=true;citizen_panic(g,v,r);}}
}
void ecology_reference_warnings(Game *g){
    /* Snapshot only direct outdoor victims. Active and cold recipients hear
       the same source-ordered signal; relays cannot emit another alarm. */
    EcoWarning warnings[MAX_CREATURES+COLD_CITIZEN_LIMIT];unsigned n=0;
    for(unsigned i=0;i<g->citizen_injury_count;i++){
        const CitizenInjury *r=&g->citizen_injury[i];
        if(!r->id||r->derived||r->until<=g->time)continue;
        EcoTarget v=citizen_target(g,r->id,-1);if(!target_present(v))continue;
        const ResidentLife *l=target_life(g,v);if(!l||l->room)continue;
        warnings[n++]=(EcoWarning){target_pos(v),r->threat,target_town(v),target_order(g,v)};
    }
    if(!n)return;
    for(int i=0;i<g->creature_count;i++)hear_warnings(g,(EcoTarget){.active=&g->creatures[i]},warnings,n);
    for(int i=0;i<g->cold_count;i++)if(cold_present(&g->cold_people[i]))
        hear_warnings(g,(EcoTarget){.cold=&g->cold_people[i]},warnings,n);
}
float ecology_reference_hit(Game *g,Creature *c,float amount,Vec3 origin){
    if(!wildlife_active(c)||amount<=0)return 0;
    WildlifeExperience *x=experience(g,c);float damage=fminf(x->hp,amount);
    x->hp=fmaxf(0,x->hp-amount);sync_wild_health(c,x);
    if(x->hp<=0){c->alive=false;game_history(g,"A wild animal was hunted.");return damage;}
    x->fear=fminf(5,x->fear+1);x->threat=origin;x->flee_until=g->time+8;c->eco_decide=-1;
    WildlifeMind *m=mind_of(g,c);remember(m,WILD_ATTACK,origin,g->time,1,120);m->alarm_point=origin;m->alarm_until=g->time+4;
    return damage;
}
static void resource_tick(Game *g, Season season) {
    for (int i = 0; i < HABITAT_COUNT; ++i) {
        Habitat *h = &g->ecology.habitats[i];
        if (!h->enabled)
            continue;
        bool rain = (g->terrain->reference_grid&&i==5?weather_at_ironvale(g->time):weather_at(sites[i].region,g->time)).kind == WEATHER_RAIN;
        bool heat = season == SUMMER && sites[i].warmth > .7f;
        float growth = season == SPRING ? 5 : season == SUMMER ? (heat ? 1.5f : 3.7f)
                            : season == AUTUMN ? 2 : .35f;
        float refill = h->shore || rain ? 7 : heat ? .5f : season == WINTER ? 1 : 2.4f;
        float capacity=g->terrain->reference_grid?h->food_cap:resources_food_capacity(g,i);
        h->food = fminf(capacity,h->food+growth+(rain ? 1 : 0));
        h->water = fminf(h->water_cap,h->water+refill);
    }
}
void ecology_tick(Game *g, float dt) {
    if (!world_mode(g) || (g->ecology.timer += dt) < 20)
        return;
    g->ecology.timer -= 20;
    Season season = season_at(g->time);
    resource_tick(g,season);
    int n = g->creature_count, occupancy[HABITAT_COUNT] = {0};
    bool source=g->terrain->reference_grid;
    struct {int slot;uint32_t id,seed;} order[MAX_CREATURES];
    int original=0;
    for(int i=0;i<n;i++)if(wildlife_active(&g->creatures[i])){
        uint32_t id=source?ecology_source_identity(g,&g->creatures[i]):(uint32_t)i;
        int j=original++;while(j&&order[j-1].id>id){order[j]=order[j-1];j--;}
        order[j].slot=i;order[j].id=id;order[j].seed=g->creatures[i].seed;
    }
    for (int i = 0; i < n; ++i) {
        Creature *c = &g->creatures[i];
        if (wildlife_active(c))
            ++occupancy[c->habitat-1];
    }
    for (int at = 0; at < original; ++at) {
        int i=order[at].slot;Creature *c = &g->creatures[i];
        if (!wildlife_active(c)||c->seed!=order[at].seed)
            continue;
        const WildlifeDef *d = wild_def(c->species);
        unsigned home = c->habitat-1;
        Habitat *h = &g->ecology.habitats[home];
        if(source&&g->source_wild_ids[i].id&&g->source_wild_ids[i].seed==c->seed)
            c->age=fmaxf(0,g->time-g->source_wild_ids[i].born);
        else c->age += 20;
        c->hunger = fminf(16,c->hunger + (d->predator ? 1.2f : 1.45f));
        c->thirst = fminf(16,c->thirst + 1.25f);
        if (!d->predator && c->hunger > 2 && h->food > .95f &&
            xzdist(c->body.pos,h->center) < 5) {
            c->hunger = fmaxf(0,c->hunger-3.6f);
            h->food = fmaxf(0,h->food-1);
            if(g->terrain->reference_grid)remember(mind_of(g,c),WILD_FOOD_SITE,h->center,g->time,.7f,220);
        }
        if (c->thirst > 2 && h->water > .95f && xzdist(c->body.pos,h->water_pos) < 4) {
            c->thirst = fmaxf(0,c->thirst-5);
            h->water = fmaxf(0,h->water-1);
            if(g->terrain->reference_grid)remember(mind_of(g,c),WILD_WATER_SITE,h->water_pos,g->time,.7f,220);
        }
        if(g->terrain->reference_grid){
            WildlifeExperience *x=experience(g,c);
            if(c->hunger>=13||c->thirst>=13)x->hp=fmaxf(0,x->hp-1);
            if(c->hunger<4&&c->thirst<4)x->hp=fminf(4,x->hp+1);
            x->fear=fmaxf(0,x->fear-.12f);sync_wild_health(c,x);
        }else{
        if ((c->hunger >= 13 || c->thirst >= 13) && c->eco_health > 0)
            --c->eco_health;
        if (c->hunger < 4 && c->thirst < 4 && c->eco_health < 4)
            ++c->eco_health;
        }
        if (!c->eco_health || c->age > d->lifespan) {
            if (!c->eco_health)
                wildlife_event(g,&g->ecology.starvation,c,"died from",
                               c->thirst > c->hunger ? "dehydration" : "starvation",false);
            else
                wildlife_event(g,&g->ecology.old_age,c,"died of","old age",false);
            c->alive = false;
            --occupancy[home];
            continue;
        }
        if (!c->migration && (c->hunger > 8 || c->thirst > 8 ||
                             (season == WINTER && sites[home].warmth < .5f))) {
            c->migration = (uint8_t)migration_target(g,c,occupancy);
            if (c->migration){
                c->eco_decide = source?-1:0;
                if(source){c->eco_state=ECO_MIGRATE;g->source_migration_starts++;}
            }
        }
    }
    int member_head[HABITAT_COUNT],member_next[MAX_CREATURES];
    for(int i=0;i<HABITAT_COUNT;i++)member_head[i]=-1;
    if(g->terrain->reference_grid)for(int i=n-1;i>=0;i--){
        Creature *c=&g->creatures[i];if(!wildlife_active(c))continue;
        unsigned h=c->habitat-1;member_next[i]=member_head[h];member_head[h]=i;
    }
    for (int at = 0; at < original; ++at) {
        int i=order[at].slot;Creature *c = &g->creatures[i];
        if (!wildlife_active(c) || c->seed!=order[at].seed || !c->eco_female)
            continue;
        unsigned home = c->habitat-1;
        Habitat *h = &g->ecology.habitats[home];
        const WildlifeDef *d = wild_def(c->species);
        if (c->gestation > 0 && g->time >= c->gestation) {
            c->gestation = 0;
            c->breed = g->time+180;
            Creature *newborn=NULL;
            if (c->hunger < 9 && c->thirst < 9 && occupancy[home] < HABITAT_LIMIT &&
                (newborn=wild_spawn(g,c->species,c->body.pos,c->habitat,source?!(g->source_living_next&1):!(((int)g->time+i)&1),c))) {
                if(g->terrain->reference_grid){
                    int idx=(int)(newborn-g->creatures);
                    member_next[idx]=member_head[home];member_head[home]=idx;
                }
                ++occupancy[home];
                wildlife_event(g,&g->ecology.births,c,"was born in",sites[home].name,false);
            }
        } else if (c->gestation <= 0 && c->age >= d->adult && g->time >= c->breed &&
                   !c->migration && season <= SUMMER && c->hunger < 5 && c->thirst < 5 &&
                   h->food > 5 && h->water > 4 && occupancy[home] < HABITAT_LIMIT) {
            bool mate = false;
            unsigned count = 0;
            for (int j = g->terrain->reference_grid?member_head[home]:0; j>=0&&j<(g->terrain->reference_grid?g->creature_count:n); j=g->terrain->reference_grid?member_next[j]:j+1) {
                const Creature *q = &g->creatures[j];
                if (wildlife_active(q) && q->species == c->species && q->habitat == c->habitat) {
                    ++count;
                    mate |= !q->eco_female && q->age >= d->adult && q->hunger < 6 &&
                            xzdist(c->body.pos,q->body.pos) < 16;
                }
            }
            if (mate && count < (d->predator ? 4u : 11u))
                c->gestation = g->time+d->gestation;
        }
    }
}

static Vec3 avoid(Vec3 p, Vec3 danger, float distance) {
    Vec3 delta = vsub(p,danger);
    delta.y = 0;
    return vadd(p,vmul(vlen(delta)>.05f?vunit(delta):V3(1,0,0),distance));
}
static Creature *indexed_creature(Game *g, int which, uint32_t seed) {
    Creature *c = which >= 0 && which < g->creature_count ? &g->creatures[which] : NULL;
    return c && c->alive && c->seed == seed ? c : NULL;
}
/* Six rotating, expiring spatial memories per stable actor identity.
   The seed check prevents a recycled creature slot inheriting old alarms. */
static WildlifeMind *mind_of(Game *g,const Creature *c) {
    WildlifeMind *m=&g->wildlife_minds[c-g->creatures];
    if(m->seed!=c->seed) {*m=(WildlifeMind){0};m->seed=c->seed;g->source_wild_citizen_target[c-g->creatures]=0;}
    return m;
}
unsigned ecology_memory_count(const Game *g,const Creature *c,float now) {
    const WildlifeMind *m=&g->wildlife_minds[c-g->creatures];
    unsigned count=0;
    if(m->seed==c->seed)
        for(int i=0;i<6;i++)count+=m->memories[i].kind&&m->memories[i].expires>now;
    return count;
}
unsigned ecology_social(const Game *g,const Creature *c) {
    const WildlifeMind *m=&g->wildlife_minds[c-g->creatures];
    return m->seed==c->seed?m->social:WILD_SOCIAL_NONE;
}
static const WildlifeMemory *near_memory(const WildlifeMind *m,int kind,Vec3 p,float now,float radius) {
    for(int i=0;i<6;i++) {
        const WildlifeMemory *r=&m->memories[i];
        if(r->kind==kind&&r->expires>now&&xzdist(r->point,p)<radius*fminf(1.6f,r->confidence))return r;
    }
    return NULL;
}
static void remember(WildlifeMind *m,int kind,Vec3 p,float now,float strength,float lifetime) {
    WildlifeMemory next[6]={0};
    int n=1;float confidence=strength;
    bool merged=false;
    for(int i=0;i<6;i++) {
        WildlifeMemory r=m->memories[i];
        if(!r.kind||r.expires<=now)continue;
        if(!merged&&r.kind==kind&&xzdist(r.point,p)<5) {
            confidence=fminf(4,strength+.65f*r.confidence);merged=true;continue;
        }
        if(n<6)next[n++]=r;
    }
    next[0]=(WildlifeMemory){p,confidence,now+lifetime,(uint8_t)kind};
    for(int i=0;i<6;i++)m->memories[i]=next[i];
}
uint32_t ecology_source_identity(const Game *g,const Creature *c){
    if(wildlife_active(c)){
        unsigned i=c-g->creatures;
        if(g->source_wild_ids[i].seed==c->seed&&g->source_wild_ids[i].id)return g->source_wild_ids[i].id;
        const WildlifeMind *m=&g->wildlife_minds[i];if(m->seed==c->seed&&m->source_id)return m->source_id;
    }
    const ResidentLife *l=life_record(g,c);
    uint32_t id=source_actor_identity(g,c);
    return l?resident_reference_identity(g,c,l):id?id:2000u+(unsigned)(c-g->creatures);
}
static bool source_prey(const Game *g,const Creature *pred,const Creature *prey){
    if(!prey)return false;
    const ResidentLife *l=life_record(g,prey);
    if(prey->citizen&&(!l||l->room))return false;
    return eligible_prey(pred,prey);
}
static bool target_prey(const Game *g,const Creature *pred,EcoTarget v){
    if(v.active)return source_prey(g,pred,v.active);
    return v.cold&&cold_present(v.cold)&&!v.cold->life.room&&pred->species==WOLF&&pred->hunger>7;
}
static EcoTarget find_eco_target(Game *g,Creature *pred){
    unsigned i=pred-g->creatures;
    /* A reused wildlife slot must not inherit another wolf's target. */
    uint32_t id=g->wildlife_minds[i].seed==pred->seed?g->source_wild_citizen_target[i]:0;
    if(id){
        EcoTarget v=citizen_target(g,id,pred->eco_target);
        if(v.active){pred->eco_target=(int16_t)(v.active-g->creatures);pred->eco_target_seed=v.active->seed;}
        else if(v.cold){pred->eco_target=-1;pred->eco_target_seed=v.cold->life.seed;}
        return v;
    }
    Creature *active=indexed_creature(g,pred->eco_target,pred->eco_target_seed);
    const ResidentLife *l=active?life_record(g,active):NULL;
    if(l)g->source_wild_citizen_target[i]=l->id; /* migrate older saves */
    return (EcoTarget){.active=active};
}
static bool same_target(EcoTarget a,EcoTarget b){return target_present(a)&&(a.active==b.active&&a.cold==b.cold);}
static void set_eco_target(Game *g,Creature *pred,EcoTarget v){
    const ResidentLife *l=target_life(g,v);g->source_wild_citizen_target[pred-g->creatures]=l?l->id:0;
    pred->eco_target=v.active?(int16_t)(v.active-g->creatures):-1;
    pred->eco_target_seed=v.active?v.active->seed:v.cold?v.cold->life.seed:0;
}
static bool reference_feed_target(Game *g,Creature *pred,EcoTarget v){
    if(!wildlife_active(pred)||!target_prey(g,pred,v)||g->time<pred->eco_attack)return false;
    const ResidentLife *l=target_life(g,v);
    CitizenInjury *r=l?injury(g,l->id):NULL;
    if(l&&!r)return false;
    remember(mind_of(g,pred),WILD_HUNT_SITE,target_pos(v),g->time,1,180);
    set_eco_target(g,pred,(EcoTarget){0});pred->eco_state=ECO_FEED;pred->eco_attack=g->time+3;
    if(v.active&&wildlife_active(v.active)){
        pred->hunger=fmaxf(0,pred->hunger-7);v.active->alive=false;
        wildlife_event(g,&g->ecology.predation,pred,"caught",ecology_species_name(v.active->species),false);return true;
    }
    if(!r)return false;
    if(r->hp>0)r->hp--;
    if(r->hp){r->threat=pred->body.pos;r->until=g->time+12;r->derived=false;citizen_panic(g,v,r);return true;}
    int town=target_town(v);r->until=0;r->id=0;
    if(v.active){life_depart(g,v.active,true);v.active->alive=false;}
    else life_cold_depart(g,v.cold,true);
    if(g->towns[town].population>0)g->towns[town].population--;
    g->economy[town].deaths++;
    pred->hunger=fmaxf(0,pred->hunger-8);
    wildlife_event(g,&g->ecology.citizen_predation,pred,"killed","a sapient traveler",true);return true;
}
bool ecology_reference_feed(Game *g,Creature *pred,Creature *prey){return reference_feed_target(g,pred,(EcoTarget){.active=prey});}
bool ecology_reference_feed_citizen(Game *g,Creature *pred,uint32_t life_id){
    if(!life_id)return false;
    return reference_feed_target(g,pred,citizen_target(g,life_id,-1));
}
static Vec3 source_away(Vec3 p,Vec3 q,uint32_t id,float distance){
    Vec3 d=vsub(p,q);d.y=0;return vadd(p,vmul(vlen(d)>.05f?vunit(d):V3(id%2?-1:1,0,0),distance));
}
typedef struct {Creature *c;uint32_t id;float dist;} WildlifeCandidate;
void ecology_reference_decide(Game *g,Creature *c,bool near){
    const WildlifeDef *d=wild_def(c->species);if(!d||!wildlife_active(c))return;
    WildlifeMind *m=mind_of(g,c);uint32_t id=ecology_source_identity(g,c);
    Habitat *h=&g->ecology.habitats[c->habitat-1];Vec3 p=c->body.pos,pp=g->hero.body.pos;
    WildlifeCandidate list[MAX_CREATURES];unsigned n=0;
    for(int i=0;i<g->creature_count;i++){
        Creature *q=&g->creatures[i];if(q==c||!q->alive)continue;
        if(q->soldier&&!source_soldier_active(g,q))continue;
        float dx=q->body.pos.x-p.x,dz=q->body.pos.z-p.z,ds=dx*dx+dz*dz;
        if(ds>=33.f*33.f)continue;
        WildlifeCandidate item={q,ecology_source_identity(g,q),sqrtf(ds)};
        unsigned j=n++;while(j&&list[j-1].id>item.id){list[j]=list[j-1];j--;}list[j]=item;
    }
    Creature *leader=NULL,*danger=NULL,*parent=indexed_creature(g,c->eco_parent,c->eco_parent_seed);
    EcoTarget prey={0},shared={0};uint32_t prey_order=UINT32_MAX;
    const WildlifeMind *alarm=NULL;float alarm_d=12,danger_d=9,best=-1000;
    bool social_species=c->species==WOLF||c->species==DEER||c->species==SONGBIRD||c->species==HARE;
    bool kin_exists=false;uint32_t leader_id=UINT32_MAX;
    if(!ecology_adult(c)&&parent&&xzdist(p,parent->body.pos)<27){leader=parent;leader_id=ecology_source_identity(g,parent);}
    else if(social_species&&ecology_adult(c)){leader=c;leader_id=id;}
    for(unsigned i=0;i<n;i++){
        Creature *q=list[i].c;float dist=list[i].dist;bool kin=wildlife_active(q)&&q->species==c->species&&dist<15;
        if(dist<danger_d&&((wildlife_active(q)&&source_prey(g,q,c))||(d->predator&&q->soldier))){danger=q;danger_d=dist;}
        if(kin){
            kin_exists=true;
            if(social_species&&!(leader==parent&&parent&&!ecology_adult(c))&&ecology_adult(q)&&list[i].id<leader_id){leader=q;leader_id=list[i].id;}
            WildlifeMind *qm=mind_of(g,q);
            if(dist<alarm_d&&qm->alarm_until>g->time){alarm=qm;alarm_d=dist;}
            if(!target_present(shared)&&c->species==WOLF&&c->hunger>3.5f&&q->eco_state==ECO_HUNT){
                EcoTarget a=find_eco_target(g,q);
                if(target_prey(g,c,a)&&xzdist(p,target_pos(a))<24)shared=a;
            }
        }
        if(d->predator&&c->hunger>3.5f&&dist<(d->flies?33:24)&&source_prey(g,c,q)){
            const ResidentLife *ql=life_record(g,q);
            const CitizenInjury *ci=ql?ecology_citizen_injury(g,ql->id):NULL;
            float injury=q->habitat?4-experience(g,q)->hp:ci?3-ci->hp:0;
            float score=.9f*injury+(ecology_adult(c)?.4f:0)-.32f*dist;
            if(near_memory(m,WILD_FAILED_HUNT,q->body.pos,g->time,7))score-=2.5f;
            if(q->citizen)for(unsigned j=0;j<n;j++)if(list[j].c->soldier&&xzdist(q->body.pos,list[j].c->body.pos)<9)score-=4;
            /* The Lisp candidate list places wildlife before citizens;
               equal scores retain that order, then the stable entity ID. */
            bool wild=wildlife_active(q),old_wild=prey.active&&wildlife_active(prey.active);
            if(score>best||(score==best&&((wild&&!old_wild)||(wild==old_wild&&list[i].id<prey_order)))){
                prey=(EcoTarget){.active=q};best=score;prey_order=list[i].id;
            }
        }
    }
    /* The source considers every living outdoor citizen regardless of where
       it is rendered. Compare with active prey using identical scoring. */
    if(c->species==WOLF&&c->hunger>7)for(int i=0;i<g->cold_count;i++){
        ColdCitizen *q=&g->cold_people[i];EcoTarget v={.cold=q};
        if(!target_prey(g,c,v))continue;
        float dx=q->pos.x-p.x,dz=q->pos.z-p.z,ds=dx*dx+dz*dz;
        if(ds>=24.f*24.f)continue;
        const CitizenInjury *ci=ecology_citizen_injury(g,q->life.id);
        float score=.9f*(ci?3-ci->hp:0)+(ecology_adult(c)?.4f:0)-.32f*sqrtf(ds);
        if(near_memory(m,WILD_FAILED_HUNT,q->pos,g->time,7))score-=2.5f;
        for(unsigned j=0;j<n;j++)if(list[j].c->soldier&&xzdist(q->pos,list[j].c->body.pos)<9)score-=4;
        uint32_t rank=target_order(g,v);
        if(score>best||(score==best&&(!prey.active||!wildlife_active(prey.active))&&rank<prey_order)){prey=v;best=score;prey_order=rank;}
    }
    if(target_present(shared))prey=shared;
    const WildlifeMemory *r=near_memory(m,WILD_ATTACK,p,g->time,8);
    if(!r)r=near_memory(m,WILD_DANGER,p,g->time,6);
    if(!r)r=near_memory(m,WILD_ALARM,p,g->time,6);
    unsigned state=ECO_WANDER;EcoTarget target={0};Vec3 goal=p;
    m->social=WILD_SOCIAL_NONE;
    WildlifeExperience *x=experience(g,c);
    if(g->time<x->flee_until){state=ECO_FLEE;goal=source_away(p,x->threat,id,12);}
    else if(danger){state=ECO_FLEE;goal=source_away(p,danger->body.pos,id,12);
        remember(m,WILD_DANGER,danger->body.pos,g->time,1,120);m->alarm_point=danger->body.pos;m->alarm_until=g->time+4;m->social=WILD_SOCIAL_ALARM;}
    else if(alarm){state=ECO_FLEE;goal=source_away(p,alarm->alarm_point,id,10);remember(m,WILD_ALARM,alarm->alarm_point,g->time,.8f,45);m->social=WILD_SOCIAL_ALERTED;}
    else if(r&&(!d->predator||c->hunger<10)){state=ECO_FLEE;goal=source_away(p,r->point,id,10);m->social=WILD_SOCIAL_REMEMBERED;}
    else if(near&&!d->predator&&xzdist(p,pp)<3.2f+.6f*x->fear){state=ECO_FLEE;goal=source_away(p,pp,id,8);}
    else if(c->thirst>5&&h->water>0){state=ECO_DRINK;goal=vadd(h->water_pos,V3(1.1f*sinf((float)id),0,1.1f*cosf((float)id)));}
    else if(target_present(prey)){state=ECO_HUNT;target=prey;goal=target_pos(prey);
        if(c->species==WOLF){
            Creature *lead=c;uint32_t lid=id;
            for(unsigned i=0;i<n;i++){Creature *q=list[i].c;if(list[i].id<lid&&list[i].dist<15&&wildlife_active(q)&&q->species==WOLF&&q->eco_state==ECO_HUNT&&same_target(find_eco_target(g,q),prey)){lead=q;lid=list[i].id;}}
            if(lead!=c&&xzdist(p,goal)>3.6f){Vec3 delta=vunit(vsub(goal,lead->body.pos));float side=id%2?-1:1;
                goal=vadd(goal,V3(-.6f*delta.x+side*2.8f*delta.z,0,-.6f*delta.z-side*2.8f*delta.x));state=ECO_FLANK;m->social=WILD_SOCIAL_PACK_FLANK;}
            else if(kin_exists)m->social=WILD_SOCIAL_PACK_LEAD;
        }}
    else if(near&&c->species==WOLF&&c->hunger>8&&xzdist(p,pp)<13){state=ECO_HUNT_PLAYER;goal=pp;}
    else if(c->migration){state=ECO_MIGRATE;goal=g->ecology.habitats[c->migration-1].center;}
    else if(!d->predator&&c->hunger>3&&h->food>0){state=ECO_FORAGE;goal=vadd(h->center,V3(2.3f*sinf((float)id),0,2.3f*cosf((float)id)));}
    else if(leader&&leader!=c&&xzdist(p,leader->body.pos)>3.2f){state=ECO_FOLLOW;target=(EcoTarget){.active=leader};goal=vadd(leader->body.pos,V3(1.8f*sinf((float)id),0,1.8f*cosf((float)id)));m->social=ecology_adult(c)?WILD_SOCIAL_GROUP:WILD_SOCIAL_PARENT;}
    else{
        float phase=fmodf(g->time+2.5f*(id%5),120)/120;
        if((phase<.15f||phase>.86f)&&c->species!=FOX&&c->species!=WOLF){state=ECO_REST;goal=h->center;}
        else{bool search=false;if(d->predator&&c->hunger>4)for(int i=0;i<6;i++)if(m->memories[i].kind==WILD_HUNT_SITE&&m->memories[i].expires>g->time){goal=m->memories[i].point;state=ECO_SEARCH;search=true;break;}
            if(!search){float radius=6+2*(id%5),angle=g->time*.027f+(float)id;goal=vadd(h->center,V3(radius*cosf(angle),0,radius*sinf(angle)));}}
    }
    c->eco_state=state;c->eco_goal=goal;set_eco_target(g,c,target);
    c->eco_decide=g->time+(near?.45f:1.4f);
}
static void wildlife_decide(Game *g, Creature *c, const WildlifeDef *d, bool near) {
    if(g->terrain->reference_grid){ecology_reference_decide(g,c,near);return;}
    const Habitat *home = &g->ecology.habitats[c->habitat-1];
    Vec3 p = c->body.pos, player = g->hero.body.pos;
    Creature *danger = NULL, *prey = NULL, *follow = NULL, *pack_leader=NULL;
    WildlifeMind *mind=mind_of(g,c);
    const WildlifeMind *alarm=NULL;float alarm_distance=12,best_score=-1e9f;
    float danger_distance = 9, prey_distance = d->flies ? 33 : 24, follow_distance = 20;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *q = &g->creatures[i];
        if (q == c || !q->alive)
            continue;
        float dx = q->body.pos.x-p.x, dz = q->body.pos.z-p.z;
        float ds = dx*dx+dz*dz;
        if (ds >= 33.f*33.f)
            continue;
        float dist = sqrtf(ds);
        if (dist < danger_distance && ((wildlife_active(q) && eligible_prey(q,c)) ||
                                     (d->predator && q->soldier))) {
            danger = q;
            danger_distance = dist;
        }
        if (d->predator && c->hunger > 3.5f && dist < (d->flies?33:24) && eligible_prey(c,q)) {
            float injury=q->habitat?4-q->eco_health:3*(1-q->hp/fmaxf(.1f,q->max_hp));
            float score=.9f*injury-.32f*dist;
            if(near_memory(mind,WILD_FAILED_HUNT,q->body.pos,g->time,7))score-=2.5f;
            if(q->citizen)for(int k=0;k<g->creature_count;k++) {
                Creature *guard=&g->creatures[k];
                if(guard->alive&&guard->soldier&&xzdist(guard->body.pos,q->body.pos)<9)score-=4;
            }
            if(score>best_score){best_score=score;prey=q;prey_distance=dist;}
        }
        if(wildlife_active(q)&&q->species==c->species&&dist<alarm_distance) {
            const WildlifeMind *qm=mind_of(g,q);
            if(qm->alarm_until>g->time){alarm=qm;alarm_distance=dist;}
        }
        if(c->species==WOLF&&c->hunger>3.5f&&wildlife_active(q)&&q->species==WOLF&&
           dist<15&&q->eco_state==ECO_HUNT&&(!pack_leader||q<pack_leader)) {
            Creature *shared=indexed_creature(g,q->eco_target,q->eco_target_seed);
            if(shared&&eligible_prey(c,shared)&&xzdist(shared->body.pos,p)<24)pack_leader=q;
        }
        if ((c->species==HARE||c->species==SONGBIRD||c->species==DEER||c->species==WOLF) && wildlife_active(q) && ecology_adult(q) && q->species == c->species &&
            q->habitat == c->habitat && q < c && dist > 3.2f && dist < follow_distance) {
            follow = q;
            follow_distance = dist;
        }
    }
    if(pack_leader) {
        prey=indexed_creature(g,pack_leader->eco_target,pack_leader->eco_target_seed);
        prey_distance=xzdist(p,prey->body.pos);
    }
    const WildlifeMemory *memory=near_memory(mind,WILD_DANGER,p,g->time,6);
    if(!memory)memory=near_memory(mind,WILD_ALARM,p,g->time,6);
    mind->social=WILD_SOCIAL_NONE;
    unsigned state = ECO_WANDER;
    Creature *target = NULL;
    float noise = (float)(c-g->creatures);
    float angle = g->time*.027f + noise, radius = 6+2*(int)noise%10;
    Vec3 goal = vadd(home->center,V3(radius*cosf(angle),0,radius*sinf(angle)));
    Creature *parent = indexed_creature(g,c->eco_parent,c->eco_parent_seed);
    if (c->age < d->adult && parent && xzdist(p,parent->body.pos) > 3.2f && xzdist(p,parent->body.pos)<27)
        follow = parent;
    if (danger) {
        state=ECO_FLEE;goal=avoid(p,danger->body.pos,12);
        remember(mind,WILD_DANGER,danger->body.pos,g->time,1,120);
        mind->alarm_point=danger->body.pos;mind->alarm_until=g->time+4;
        mind->social=WILD_SOCIAL_ALARM;
    } else if(alarm) {
        state=ECO_FLEE;goal=avoid(p,alarm->alarm_point,10);
        remember(mind,WILD_ALARM,alarm->alarm_point,g->time,.8f,45);
        mind->social=WILD_SOCIAL_ALERTED;
    } else if(memory&&(!d->predator||c->hunger<10)) {
        state=ECO_FLEE;goal=avoid(p,memory->point,10);mind->social=WILD_SOCIAL_REMEMBERED;
    } else if(near&&!d->predator&&xzdist(p,player)<3.2f) {
        state=ECO_FLEE;goal=avoid(p,player,8);
    } else if (c->thirst > 5 && home->water > 0 &&
               (!c->migration || xzdist(p,home->water_pos)<25)) {
        state = ECO_DRINK;
        goal = home->water_pos;
    } else if (prey) {
        state = ECO_HUNT;
        target = prey;
        goal = prey->body.pos;
        if (c->species == WOLF && prey_distance > 3.6f) {
            for (int i = 0; i < g->creature_count; ++i) {
                Creature *kin = &g->creatures[i];
                if (kin>=c || !wildlife_active(kin) || kin->species != WOLF || kin->eco_state!=ECO_HUNT || kin->eco_target_seed!=prey->seed ||
                    xzdist(kin->body.pos,p)>13 || kin->eco_target != (int)(prey-g->creatures))
                    continue;
                Vec3 delta = vsub(prey->body.pos, kin->body.pos);
                delta.y = 0;
                Vec3 side = vunit(V3(delta.z,0,-delta.x));
                goal = vadd(goal,vmul(side,((int)noise&1) ? 3 : -3));
                state = ECO_FLANK;mind->social=WILD_SOCIAL_PACK_FLANK;
                break;
            }
            if(state==ECO_HUNT) {
                for(int i=0;i<g->creature_count;i++) {
                    Creature *kin=&g->creatures[i];
                    if(kin!=c&&wildlife_active(kin)&&kin->species==WOLF&&xzdist(kin->body.pos,p)<15) {
                        mind->social=WILD_SOCIAL_PACK_LEAD;break;
                    }
                }
            }
        }
    } else if (near && c->species == WOLF && c->hunger > 8 && xzdist(p,player)<13) {
        state = ECO_HUNT_PLAYER;
        goal = player;
    } else if (c->migration) {
        state = ECO_MIGRATE;
        goal = g->ecology.habitats[c->migration-1].center;
    } else if (!d->predator && c->hunger > 3 && home->food > 0) {
        state = ECO_FORAGE;
        goal = vadd(home->center,V3(2.3f*sinf(noise),0,2.3f*cosf(noise)));
    } else if (follow) {
        state = ECO_FOLLOW;
        mind->social=follow==parent&&!ecology_adult(c)?WILD_SOCIAL_PARENT:WILD_SOCIAL_GROUP;
        target = follow;
        goal = vadd(follow->body.pos,V3(1.8f*sinf(noise),0,1.8f*cosf(noise)));
    } else {
        float day = fmodf(g->time+2.5f*((int)noise%5),120)/120;
        if ((day < .15f || day > .86f) && c->species != FOX && c->species != WOLF) {
            state = ECO_REST;
            goal = home->center;
        } else if(d->predator&&c->hunger>4) {
            for(int k=0;k<6;k++)if(mind->memories[k].kind==WILD_HUNT_SITE&&mind->memories[k].expires>g->time){
                goal=mind->memories[k].point;state=ECO_SEARCH;break;
            }
        }
    }
    c->eco_state = (uint8_t)state;
    c->eco_goal = goal;
    c->eco_target = target ? (int16_t)(target-g->creatures) : -1;
    c->eco_target_seed = target ? target->seed : 0;
    c->eco_decide = g->time + (near ? .45f : 1.4f);
}

static bool path_clear(const Game *g, const Creature *c, Vec3 p) {
    if(g->terrain->reference_grid?terrain_height(g->terrain,p.x,p.z)<-1.2f:!dry(g,p.x,p.z))
        return false;
    p.y=terrain_height(g->terrain,p.x,p.z);
    /* Existing spawns may overlap a newly generated trunk. Let them exit,
       then use the same solid vegetation clearance as the player. */
    if(woodland_blocks(g->terrain,p,c->body.radius)&&
       !woodland_blocks(g->terrain,c->body.pos,c->body.radius))return false;
    uint32_t indices[MAX_BUILDINGS];
    float reach = c->body.radius;
    size_t count = game_building_candidates(g, (RectXZ){p.x-reach,p.z-reach,p.x+reach,p.z+reach},
                                            indices, MAX_BUILDINGS);
    for (size_t i = 0; i < count; ++i) {
        const Building *b = &g->buildings[indices[i]];
        if (!b->built || b->hp <= 0 || b->role == FARM)
            continue;
        float r = c->body.radius;
        if (fabsf(p.x-b->pos.x) < b->width*.5f+r &&
            fabsf(p.z-b->pos.z) < b->length*.5f+r)
            return false;
    }
    return true;
}
float ecology_reference_delta(float distance,bool critical,float elapsed,float dt,unsigned id,bool mobile){
    bool near=distance<82;
    if(!near)return elapsed>.9f+.17f*(id%5)?fminf(elapsed,1.8f):0;
    if(critical)return dt;
    float cadence=distance<=(mobile?18.f:40.f)?dt:distance<(mobile?40.f:60.f)?
        (mobile?.12f:.08f):(mobile?.25f:.12f);
    if(cadence==dt)return dt;
    return elapsed>=cadence?fminf(elapsed,1.8f):0;
}
bool ecology_move(Game *g, Creature *c, float dt) {
    if (!wildlife_active(c))
        return false;
    const WildlifeDef *d = wild_def(c->species);
    if (!d)
        return false;
    c->attack = fmaxf(0,c->attack-dt);
    bool near = xzdist(c->body.pos,g->hero.body.pos) < 82;
    float elapsed = g->time-c->eco_updated;
    bool source=g->terrain->reference_grid;
    if(source){
        unsigned i=c-g->creatures;
        if(g->source_wild_ids[i].seed==c->seed&&g->source_wild_ids[i].id)
            c->age=fmaxf(0,g->time-g->source_wild_ids[i].born);
        bool critical=c->eco_state==ECO_HUNT||c->eco_state==ECO_HUNT_PLAYER||c->eco_state==ECO_FLEE||c->eco_state==ECO_FLANK;
#ifdef __ANDROID__
        bool mobile=true;
#else
        bool mobile=false;
#endif
        dt=ecology_reference_delta(xzdist(c->body.pos,g->hero.body.pos),critical,elapsed,dt,ecology_source_identity(g,c),mobile);
        if(dt<=0)return true;
    }else{
        if(!near&&elapsed<.9f+.17f*((c-g->creatures)%5))return true;
        if(!near)dt=fminf(elapsed,1.8f);
    }
    c->eco_updated=g->time;
    if (g->time >= c->eco_decide)
        wildlife_decide(g,c,d,near);
    Vec3 p = c->body.pos, goal = c->eco_goal;
    unsigned motion_state=c->eco_state;
    EcoTarget v=source?find_eco_target(g,c):(EcoTarget){.active=indexed_creature(g,c->eco_target,c->eco_target_seed)};
    Creature *target=v.active;
    if (c->eco_state == ECO_HUNT_PLAYER)
        goal = g->hero.body.pos;
    else if (target_present(v) && c->eco_state == ECO_HUNT)
        goal = target_pos(v);
    else if (target && c->eco_state==ECO_FOLLOW) {
        float noise=source?(float)ecology_source_identity(g,c):(float)(c-g->creatures);
        goal=vadd(target->body.pos,V3(1.8f*sinf(noise),0,1.8f*cosf(noise)));
    } else if (!target_present(v) && (c->eco_state==ECO_HUNT||c->eco_state==ECO_FLANK||c->eco_state==ECO_FOLLOW)) {
        if(c->eco_state!=ECO_FOLLOW)remember(mind_of(g,c),WILD_FAILED_HUNT,goal,g->time,.7f,65);
        c->eco_state=ECO_WANDER;set_eco_target(g,c,(EcoTarget){0});c->eco_decide=source?-1:0;
    }
    unsigned state=source?motion_state:c->eco_state;
    float factor = state == ECO_HUNT || state == ECO_HUNT_PLAYER ||
                   state == ECO_FLEE || state == ECO_FLANK ? 1
                 : state == ECO_MIGRATE ? .82f : state == ECO_FOLLOW ? .76f
                 : state == ECO_REST ? .42f : .52f;
    float age_factor = !source&&c->age<d->adult?.75f:1;
    Vec3 delta = vsub(goal,p);
    delta.y = 0;
    float dist = vlen(delta), step = fminf(dist,d->speed*factor*age_factor*dt);
    Vec3 dir = dist > .05f ? vmul(delta,1/dist) : V3(0,0,0);
    if(source&&dist<.15f)step=0;
    if (c->rooting > 0)
        step *= .10f;
    if (c->element == COLD && c->element_time > 0)
        step *= .6f;
    /* Other systems can impulse a wildlife actor between movement updates.
       Remove last frame's steering to retain only external force. */
    Vec3 push = vsub(c->body.velocity,c->eco_motion);
    float impulse = vlen(push);
    if (impulse > 12)
        push = vmul(push,12/impulse);
    Vec3 moved = vadd(vadd(p,vmul(dir,step)),vmul(V3(push.x,0,push.z),dt));
    if (!d->flies && !path_clear(g,c,moved)) {
        Vec3 side = V3(dir.z,0,-dir.x);
        if (((source?ecology_source_identity(g,c):(unsigned)(c-g->creatures))+(int)(g->time/3))&1)
            side = vmul(side,-1);
        if(source){
            moved=p;
            if(dist>2){Vec3 q=vadd(p,vmul(side,fminf(5,d->speed*factor*dt)));if(path_clear(g,c,q))moved=q;}
        }else{
            moved = vadd(p,vmul(side,step));
            if (!path_clear(g,c,moved)) {
                moved = vsub(p,vmul(side,step));
                if (!path_clear(g,c,moved))moved=p;
            }
        }
    }
    float altitude = 0;
    if (d->flies) {
        float desired_altitude = state==ECO_REST||state==ECO_DRINK||state==ECO_FORAGE?.15f:state==ECO_HUNT?.60f:3.4f;
        float old = p.y - terrain_height(g->terrain,p.x,p.z);
        altitude = lerpf(fmaxf(0,old),desired_altitude,fminf(1,dt*2));
    }
    moved.y = terrain_height(g->terrain,moved.x,moved.z) + altitude;
    float travel = xzdist(moved,p);
    c->eco_motion = dt > 0 ? vmul(vsub(moved,p),1/dt) : V3(0,0,0);
    c->body.velocity = c->eco_motion;
    c->body.pos = moved;
    if (travel > .001f)
        c->yaw = atan2f(moved.x-p.x,moved.z-p.z);
    c->phase += travel*4;
    world_element_step(g,c,dt);
    if (c->element_time > 0) {
        c->element_time -= dt;

    }
    if (c->eco_state == ECO_MIGRATE && c->migration && xzdist(moved,goal) < 8) {
        c->habitat = c->migration;
        c->migration = 0;
        c->eco_decide = source?-1:0;
        if(source)c->eco_state=ECO_WANDER;
        wildlife_event(g,&g->ecology.migrations,c,"reached",ecology_habitat_name(c->habitat),true);
    }
    if (g->time < c->eco_attack || !c->alive)
        return true;
    if(source&&c->eco_state==ECO_HUNT&&target_present(v)){
        Vec3 q=target_pos(v);
        if(xzdist(moved,q)<1.35f&&fabsf((moved.y-terrain_height(g->terrain,moved.x,moved.z))-
           (q.y-terrain_height(g->terrain,q.x,q.z)))<1.8f){
            reference_feed_target(g,c,v);return true;
        }
    }
    if ((!g->terrain->reference_grid&&(c->eco_state == ECO_HUNT || c->eco_state==ECO_FLANK)) && target && (g->terrain->reference_grid?source_prey(g,c,target):eligible_prey(c,target)) &&
        xzdist(moved,target->body.pos) < 1.35f && fabsf(moved.y-target->body.pos.y) < 1.8f) {
        c->eco_attack = g->time + 3;
        if(target->citizen)resident_mind_threat(g,target,moved);
        target->hp -= target->citizen ? 6 : target->max_hp;
        if (target->hp <= 0) {
            if(target->citizen)life_depart(g,target,true);
            target->alive = false;
            remember(mind_of(g,c),WILD_HUNT_SITE,target->body.pos,g->time,1,180);
            c->hunger = fmaxf(0,c->hunger-(target->citizen ? 8 : 7));
            c->eco_decide = 0;
            if (target->citizen) {
                if (target->town >= 0 && g->towns[target->town].population > 0)
                    --g->towns[target->town].population;
                wildlife_event(g,&g->ecology.citizen_predation,c,"killed","a sapient traveler",true);
            } else
                wildlife_event(g,&g->ecology.predation,c,"caught",ecology_species_name(target->species),false);
        } else if (target->citizen) {
            target->body.velocity = vmul(vsub(avoid(target->body.pos,moved,3),target->body.pos),1.5f);
        }
    } else if (c->eco_state == ECO_HUNT_PLAYER && xzdist(moved,g->hero.body.pos) < 1.45f) {
        c->eco_attack = g->time+3.5f;
        c->hunger = fmaxf(0,c->hunger-2);
        c->attack = .28f;
        if (g->mode != SANDBOX && combat_receive(g,c,c->body.pos,7.5f)) {
            game_notice(g,"A hungry wolf lunged at you.");
        }
    }
    return true;
}
