#include "chronicle.h"
#include "military.h"
#include "economy.h"
#include "resources.h"
#include "caravans.h"
#include "resident_mind.h"
#include "life.h"
#include "city.h"
#include "roads.h"
#include "../Leaf/surface.h"
#include "../Leaf/precision.h"
#include "room_plan.h"
#include "village_plan.h"
#include "community.h"
#include "model_military.h"
#include "climate.h"
#include "deeds.h"
#include "landmarks.h"
#include "story.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
static const char *const names[TOWN_COUNT][24] = {
    {"Momo",  "Aki",   "Kiri",  "Hana",  "Yuzu", "Sora", "Kohaku", "Ren",
     "Tama",  "Nashi", "Umeji", "Mitsu", "Kinu", "Aoi",  "Niko",   "Rin",
     "Tsubu", "Hoshi", "Kaede", "Sumi",  "Nene", "Koma", "Tori",   "Mikan"},
    {"Saren", "Azri",  "Nema", "Tavi", "Ruhan", "Mira",  "Dalen", "Safi",
     "Luma",  "Oren",  "Zari", "Kavi", "Anet",  "Veyra", "Halim", "Selin",
     "Kiran", "Nouri", "Adel", "Rima", "Talen", "Sahir", "Lefi",  "Dima"},
    {"Eira",  "Fenn", "Astri",  "Keld", "Liv",  "Toren", "Bryn", "Signe",
     "Alrik", "Mara", "Erin",   "Rook", "Runa", "Hald",  "Siv",  "Nell",
     "Dagna", "Aven", "Solvei", "Otis", "Elin", "Varg",  "Lark", "Nils"},
    {"Sedge",  "Ripple", "Teal",   "Nami", "Rill",    "Pip",  "Mallow", "Dew",
     "Reedie", "Brook",  "Moss",   "Lily", "Pebble",  "Mizu", "Cress",  "Drift",
     "Fern",   "Marsh",  "Minnow", "Tide", "Bracken", "Wisp", "Rush",   "Willow"},
    {"Avel", "Rowan", "Mira",  "Celia", "Merrin", "Tomas", "Nara", "Arlo",
     "Bran", "Hale",  "June",  "Len",   "Iris",   "Anya",  "Finn", "Nori",
     "Wren", "Otto",  "Aster", "Lina",  "Milo",   "Ada",   "Rei",  "Dara"},
    {"Flint",   "Cinder", "Ore",  "Pip",  "Mica",   "Ash",   "Slate", "Wick",
     "Kestrel", "Nix",    "Moss", "Tarn", "Pebble", "Rook",  "Wisp",  "Rill",
     "Brass",   "Copper", "Fern", "Tula", "Owl",    "Stone", "Soot",  "Ember"}};
static const char *const personalities[] = {"Warm", "Curious", "Reserved", "Dutiful",
                                            "Bold", "Wary",    "Cheerful", "Patient"};
static const char *const greetings[] = {"I always have a moment for a neighbor.",
                                        "I keep notes on the strange little things in this valley.",
                                        "I prefer quiet corners. The market tires me.",
                                        "I finish my duties before I sit down to eat.",
                                        "Someone must walk the outer roads first.",
                                        "Trust is earned slowly, but I remember kindness.",
                                        "Even the dullest work is better with a joke.",
                                        "There is no need to hurry the seasons."};
static const char *const jobs[] = {"Merchant", "Courier",     "Forager",
                                   "Scribe",   "Craftworker", "Caretaker"};
static const char *const gods[] = {"Aokiri", "Velos", "Astraea", "Nami", "Serah", "Kurogane"};
static const char *const traditions[] = {"The Blossom Court", "Road of Brass", "Hearth Covenant",
                                         "Reed Communion",    "Golden Table",  "Hearth of Embers"};
typedef struct {
    const char *name, *custom, *promise, *memory;
    float cycle, market, craft;
} LocalCulture;
static const LocalCulture local_cultures[TOWN_COUNT] = {
    {"Lantern Guild", "At moonrise, every family lights a blossom lantern for an absent traveler.",
     "No blade in the ancestral orchard; visitors may share its springs.",
     "Humans fenced the springs and felled the elder grove. We protect the trees that carry our histories.",
     96,.42f,.76f},
    {"Caravan Compact", "We greet a guest with water before counting their coins. The market closes in the noon heat.",
     "Keep brush magic outside the adobe courtyard until the Compact knows you.",
     "A blighted spell burned our stored grain. We trust sealed imported artifacts, not wandering spellcasters.",
     110,.52f,.71f},
    {"Hearth Oath", "Each family keeps a communal hearth. A bell calls lost walkers through the snow.",
     "Share firewood freely, but make no spell near a crowded hearth without permission.",
     "A winter spell broke the watchtower in a storm. Snowbound families remember every loss.",
     105,.24f,.61f},
    {"Reed Covenant", "We tie lotus knots at the dock to remember the currents that brought our ancestors home.",
     "Never dam the shared channels. The river belongs to every family.",
     "Human hunters set traps in the reeds; our families learned to hide on the islands.",
     80,.30f,.83f},
    {"Granary Assembly", "Every household counts its sheaves in the public granary before the winter bell.",
     "No family may hoard the harvest while a neighbor goes hungry.",
     "The last failed harvest taught us that an empty granary can topple a city.",
     104,.43f,.72f},
    {"Forge League", "Each smith stamps tools with the mark of the household that forged them.",
     "A sound plough is owed to the growers who feed the valley.",
     "We remember the famine when a mountain pass closed; a full forge cannot feed a child.",
     112,.48f,.76f},
};
typedef struct {
    const char *name;
    uint8_t animal, human, tension;
    float x, z;
} FrontDef;
static const FrontDef fronts[BORDER_FRONT_COUNT] = {
    {"Orchard March", 0, 1, 62, 70, 150},
    {"Reed March", 3, 2, 56, -20, -125},
    {"Forge March", 5, 4, 67, 110, -255}
};

enum { ARTIFACT_CAP = 40, SOCIAL_FAVOR_DONE = 4 };
static const FrontDef *front_def(int i) {
    return i >= 0 && i < BORDER_FRONT_COUNT ? &fronts[i] : NULL;
}
static bool community_town_ok(int t) { return t >= 0 && t < TOWN_COUNT; }
static void community_record_internal(Game *g,CivicEventKind kind,int town,const char *text,bool archive,bool note) {
    PolityState *p = &g->polity;
    CivicEvent *e = &p->events[p->event_cursor];
    *e = (CivicEvent){.time = g->time, .kind = kind,
                      .town = community_town_ok(town) ? (uint8_t)town : UINT8_MAX};
    snprintf(e->text, sizeof e->text, "%s", text);
    p->event_cursor = (p->event_cursor + 1) % CIVIC_EVENT_LIMIT;
    if (p->event_count < CIVIC_EVENT_LIMIT)
        ++p->event_count;
    if(archive)chronicle_civic(g,kind,town,text);
    if(note)game_history(g,text);
}
void community_record(Game *g,CivicEventKind kind,int town,const char *text){
    community_record_internal(g,kind,town,text,true,true);
}
const CivicEvent *community_civic_event(const Game *g, unsigned newest_index) {
    const PolityState *p = &g->polity;
    if (newest_index >= p->event_count || newest_index >= CIVIC_EVENT_LIMIT)
        return NULL;
    return &p->events[(p->event_cursor + CIVIC_EVENT_LIMIT - newest_index - 1) % CIVIC_EVENT_LIMIT];
}

/* The four original named craft stations belong to stable roster slots,
   not whichever passerby happens to be closest. Existing saves need no new IDs. */
static int heritage_worker_site(const Creature *c) {
    if (!c || !c->alive || !c->citizen || c->soldier) return -1;
    if (c->town==3 && c->role==3 && c->job==JOB_HALL) return 7;
    if (c->role!=4 || c->job!=JOB_WORKSHOP) return -1;
    return c->town==0?1:c->town==2?3:c->town==1?5:-1;
}
static void heritage_production_tick(Game *g, int town);
static Vec3 land(const Game *g, Vec3 p) {
    p.y = terrain_height(g->terrain, p.x, p.z);
    return p;
}
/* Source population.lisp: independent salted random fields ensure that
 * changing world terrain, roster growth or appearance never rerolls a
 * named resident. The 24 original identities remain compact seed+role data. */
static const char *const founder_roles[24]={
    "Keeper","Courier","Forager","Baker","Smith","Gardener","Watch","Carpenter",
    "Weaver","Fisher","Traveler","Miller","Herbalist","Cook","Mason","Potter",
    "Tailor","Scribe","Woodcutter","Porter","Teacher","Merchant","Apprentice","Caretaker"
};
static const char *const founder_families[TOWN_COUNT][6]={
    {"Blossom","Copperleaf","Plum","Moonbark","Lantern","Wildpetal"},
    {"Sunthread","Amberwell","Dunewalker","Redstone","Saffron","Caravan"},
    {"Pinebell","Snowridge","Hearthwood","Frostmill","Woolmark","Northwatch"},
    {"Lotusknot","Willowbank","Fenwake","Reedlace","Stillpool","Mudfin"},
    {"Wheatfield","Amberseed","Millbrook","Oatbloom","Thistle","Breadhall"},
    {"Hammerstone","Copperclaw","Slatefur","Flintpaw","Anvil","Redrock"}
};
static const Job founder_jobs[24]={
    JOB_MARKET,JOB_GATE,JOB_GARDEN,JOB_MARKET,JOB_WORKSHOP,JOB_GARDEN,
    JOB_GATE,JOB_WORKSHOP,JOB_WORKSHOP,JOB_GARDEN,JOB_MARKET,JOB_MARKET,
    JOB_GARDEN,JOB_MARKET,JOB_WORKSHOP,JOB_WORKSHOP,JOB_WORKSHOP,JOB_HALL,
    JOB_GARDEN,JOB_GATE,JOB_HALL,JOB_MARKET,JOB_WORKSHOP,JOB_HALL
};
static uint32_t founder_seed(int town,int role){return (uint32_t)((town+1)*10007+83*role+911);}
static int founder_choice(uint32_t seed,int salt,int count){
    return (int)fminf(count-1,floorf(count*leaf_unit(leaf_hash2((int32_t)seed,salt))));
}
static float founder_range(uint32_t seed,int salt,float low,float high){
    return low+(high-low)*leaf_unit(leaf_hash2((int32_t)seed,salt));
}
static int source_bond_initial(int town,int temper){
    return (town_defs[town].human?-5:0)+((temper==2||temper==5)?-4:(temper==0||temper==6)?2:0);
}
static bool founder_identity(const Creature *c,int *town,int *role){
    if(!c||!c->citizen||c->soldier)return false;
    int t=c->name_key?(int)(c->name_key>>13)-1:c->town;
    int r=c->name_key?(int)(c->name_key&8191)-1:c->role;
    if(t<0||t>=TOWN_COUNT||r<0||r>=24||c->seed!=founder_seed(t,r))return false;
    *town=t;*role=r;return true;
}
/* Generated citizens use the source serial rather than their recycled actor slot. */
static bool source_identity(const Creature *c,int *town,int *index){
    if(founder_identity(c,town,index))return true;
    if(!c||!c->citizen||c->soldier)return false;
    int t=(int)(c->name_key>>13)-1;
    if(t<0||t>=TOWN_COUNT)return false;
    uint32_t base=founder_seed(t,0),label=c->name_key&8191u;
    if(c->seed<base||(c->seed-base)%83u)return false;
    uint32_t serial=(c->seed-base)/83u;
    if(serial<25||label!=25u+(serial-25u)%8167u)return false;
    *town=t;*index=(int)serial;return true;
}
uint32_t resident_source_serial(const Creature *c){
    int t,i;return source_identity(c,&t,&i)&&i>=25?(uint32_t)i:0;
}
uint32_t resident_reference_id(const Creature *c,const ResidentLife *l){
    int town,role;
    if(source_identity(c,&town,&role))return role<24?571u+24u*(unsigned)town+(unsigned)role:1000u+(unsigned)role;
    return l?1000u+l->id:1000u;
}
uint32_t source_living_allocate(Game *g){
    if(!g->source_living_next)g->source_living_next=932;
    return g->source_living_next++;
}
void resident_reference_register(Game *g,uint32_t serial){
    uint32_t id=source_living_allocate(g);
    if(serial<sizeof g->source_citizen_ids/sizeof *g->source_citizen_ids)g->source_citizen_ids[serial]=id;
}
uint32_t resident_reference_identity(const Game *g,const Creature *c,const ResidentLife *l){
    uint32_t serial=resident_source_serial(c);
    if(g&&serial&&serial<sizeof g->source_citizen_ids/sizeof *g->source_citizen_ids&&g->source_citizen_ids[serial])
        return g->source_citizen_ids[serial];
    return resident_reference_id(c,l);
}
static Species founder_species(int town,int role,bool *handborn){
    *handborn=true;
    if(town_defs[town].human)return HUMAN;
    if(town==3&&(role==9||role==14))return SERPENT;
    if(role==6||role==11||role==17||role==22){*handborn=false;return SERPENT;}
    if(role==0||role==4||role==8||role==12||role==15||role==19||role==23){
        *handborn=false;
        return town==3?(Species[]){OTTER,TANUKI,FOX}[role%3]:(Species[]){FOX,TANUKI,OTTER}[role%3];
    }
    if(town==0)return role==1?HARE:(Species[]){TANUKI,FOX,HARE}[role%3];
    if(town==3)return role==1?OTTER:(Species[]){TANUKI,FROG,OTTER}[role%3];
    return TANUKI;
}
static Vec3 founder_spawn(const Game *g,int town,int role){
    if(role<3)return land(g,village_world(town,2.5f*role-2.5f,1.2f));
    static const float rows[]={-44,-30,-15,15,30,44},cols[]={-28,-10,10,28};
    int i=role%4,j=role/4;
    float bend=town==0||town==4?1.1f:town==3?-1.2f:town==2?.6f:0;
    float x=cols[i]+bend*sinf(1.4f*j+i);
    float z=rows[j]+.48f*cosf(j+1.8f*i);
    return land(g,village_world(town,copysignf(fabsf(x)<18?3.2f:19.7f,x),z));
}
float resident_culture_sociability(const Creature *c){
    int town,role;
    if(!source_identity(c,&town,&role))return .5f;
    switch(c->temperament){
      case 0:return .88f;case 6:return .91f;case 2:return .22f;
      default:return founder_range(c->seed,10,.15f,.95f);
    }
}
float resident_walk_speed(const Game *g,const Creature *c){
    if(c->soldier)return 2.1f;
    int town,role;
    if(!source_identity(c,&town,&role))
        return 1.25f*lerpf(.75f,1,life_stature(g,c));
    role%=24;
    float form=c->handborn?(c->species==SERPENT?.90f:1.f):(c->species==SERPENT?.76f:1.12f);
    int age=role==0?4:founder_choice(c->seed,2,5);
    float age_scale=age==4?.74f:age==0?1.12f:1.f;
    const ResidentLife *l=life_record(g,c);
    return form*(role==1?2.65f:2.f)*age_scale*founder_range(c->seed,23,.88f,1.12f)*
           (l&&l->stage==LIFE_CHILD?.82f:1.f);
}
const char *resident_name(const Creature *c) {
    if (c->town < 0)
        return c->sapient ? "Cho" : "Wild creature";
    unsigned code=c->name_key,origin=code>>13,label=code&8191;
    if(!origin||origin>TOWN_COUNT||!label)return names[c->town%TOWN_COUNT][(unsigned)c->role%24];
    --label;
    int t,r;
    if(source_identity(c,&t,&r)){
        static char labels[8][48];static unsigned cursor;
        char *out=labels[cursor++%8];
        snprintf(out,48,"%s %s",names[t][(7u*(unsigned)r+(unsigned)t)%24u],founder_families[t][founder_choice(c->seed,17,6)]);
        return out;
    }
    if(label<24)return names[origin-1][label];
    /* Ring allows several resident names in one formatted sentence. */
    static char generated[8][48];static unsigned cursor;
    char *out=generated[cursor++%8];snprintf(out,48,"%s %u",names[origin-1][label%24],label-23);
    return out;
}
const char *resident_job(const Creature *c) {
    int t,r;if(source_identity(c,&t,&r))return founder_roles[r%24];
    switch (heritage_worker_site(c)) {
    case 1:return "Potter";
    case 3:return "Carpenter";
    case 5:return "Smith";
    case 7:return "Scribe";
    default:return c->soldier ? "Defender" : jobs[c->job % 6];
    }
}
const char *resident_temperament(const Creature *c) {
    return personalities[c->temperament % 8];
}
const char *resident_rank(const Creature *c) {
    return c->relation >= 50   ? "Confidant"
           : c->relation >= 25 ? "Friend"
           : c->relation >= 10 ? "Acquaintance"
           : c->relation < 0   ? "Guarded"
                               : "Stranger";
}
Creature community_resident_profile(const Game *g,int town,int index){
    if(g->terrain->reference_grid&&index>=0&&index<24){
        uint32_t seed=founder_seed(town,index);bool handborn;
        Species species=founder_species(town,index,&handborn);
        return (Creature){.species=species,.body.pos=founder_spawn(g,town,index),
            .town=town,.citizen=true,.sapient=true,.alive=true,.seed=seed,.role=index,
            .name_key=(uint16_t)(((town+1)<<13)|(index+1)),.job=founder_jobs[index],
            .temperament=founder_choice(seed,3,8),.appearance=(uint8_t)founder_choice(seed,34,6),
            .handborn=handborn,.relation=source_bond_initial(town,founder_choice(seed,3,8)),
            .last_chat_day=-1,.last_gift_day=-1};
    }
    uint32_t seed=leaf_hash2((int)g->seed+town*251,index);
    Vec3 p=town_defs[town].pos;
    float a=leaf_unit(seed)*LEAF_TAU,d=5+leaf_unit(leaf_hash(seed))*22;
    p.x+=sinf(a)*d;p.z+=cosf(a)*d;p=land(g,p);
    Species species=town_defs[town].human?HUMAN:(Species[]){TANUKI,FOX,DEER,CRANE,SERPENT,OTTER}[seed%6];
    Creature c={.species=species,.body.pos=p,.town=town,.citizen=true,.sapient=true,
        .alive=true,.seed=seed,.role=index,.job=index%6,.temperament=(seed>>4)%8,.appearance=(seed>>12)%8,
        .handborn=species==HUMAN||((seed>>15)&1),.relation=town_defs[town].human?-4:2,
        .last_chat_day=-1,.last_gift_day=-1};
    if(species==CRANE||species==DEER)c.handborn=false;
    return c;
}
Creature community_source_citizen_profile(const Game *g,int town,int role,uint32_t serial){
    int occupation=(int)(serial%24);uint32_t seed=founder_seed(town,(int)serial);bool handborn;
    Species species=founder_species(town,occupation,&handborn);
    return (Creature){.species=species,.body.pos=land(g,village_world(town,0,-49)),
        .town=town,.citizen=true,.sapient=true,.alive=true,.seed=seed,.role=role,
        .name_key=(uint16_t)(((town+1)<<13)|(25u+(serial-25u)%8167u)),
        .job=founder_jobs[occupation],.temperament=founder_choice(seed,3,8),
        .appearance=founder_choice(seed,34,6),.handborn=handborn,.relation=source_bond_initial(town,founder_choice(seed,3,8)),
        .last_chat_day=-1,.last_gift_day=-1};
}
Creature *community_spawn_resident_kind(Game *g,int town,int index,bool child){
    if(town<0||town>=TOWN_COUNT||index<0)return NULL;
    Creature profile=g->terrain->reference_grid&&g->towns[town].turns>0?
        community_source_citizen_profile(g,town,index,g->source_life_serial+1):community_resident_profile(g,town,index);
    Creature *c=game_spawn_existing(g,profile.species,profile.body.pos,false,true,town);
    if(!c)return NULL;
    c->citizen=true;c->seed=profile.seed;c->name_key=profile.name_key;c->role=index;c->job=profile.job;c->temperament=profile.temperament;
    c->appearance=profile.appearance;c->handborn=profile.handborn;c->relation=profile.relation;
    c->last_chat_day=c->last_gift_day=-1;
    life_register_kind(g,c,index,child);return c;
}
void community_spawn_resident(Game *g,int town,int index){
    community_spawn_resident_kind(g,town,index,index>=6&&((g->life_serial+1)%2==0));
}
void community_found(Game *g) {
    for (int i = 0; i < BORDER_FRONT_COUNT; ++i)
        g->polity.fronts[i].tension = fronts[i].tension;
    for (int i = 0; i < TOWN_COUNT; i++) {
        g->polity.research[i].wood = 8 + (g->terrain->reference_grid?world_founder_variation(g->seed,(unsigned)i)%3:0);
        g->polity.research[i].stone = 6;
        g->towns[i].artifacts = (ArtifactWorkshop){
            .parts = town_defs[i].human ? 6 : 4, .seals = town_defs[i].human ? 2 : 5
        };
        for (int j = 0; j < g->towns[i].population && j < 12; j++)
            community_spawn_resident(g, i, j);
    }
}
int resident_reference_activity(const Game *g,const Creature *c,const ResidentLife *l){
    unsigned id=resident_reference_identity(g,c,l);
    float phase=fmodf(g->time+.8f*(id%7),120.f)/120.f;
    if(phase>.82f||phase<.22f||(l&&l->fatigue>=9))return 0;
    if((l&&l->hunger>=6)||(phase>.48f&&phase<.56f))return 3; /* meal */
    if((l&&l->stage==LIFE_CHILD)||phase>.72f||
       (phase>.62f&&resident_culture_sociability(c)>.75f))return 2;
    return 1;
}
int resident_schedule_kind(const Game *g,const Creature *c) {
    if(c->town<0||c->town>=TOWN_COUNT)return 2;
    if(c->soldier)return 1;
    int town,role;
    if(source_identity(c,&town,&role)||(g->terrain->reference_grid&&life_record(g,c))){
        int activity=resident_reference_activity(g,c,life_record(g,c));
        return activity==3?2:activity;
    }
    const LocalCulture *local=&local_cultures[c->town];
    float day=fmodf(g->time,local->cycle)/local->cycle;
    int normal=day<.22f||day>.84f?0:day>local->craft||(c->job==JOB_MARKET&&fabsf(day-local->market)>.2f)?2:1;
    return life_activity(g,c,normal);
}
static Vec3 source_spot(unsigned index,int job){
    float side=index%2? -1:1,i=index%6,j=.42f*(index%5);
    switch(job){
    case JOB_MARKET:return V3(side*(2.1f+.18f*i),0,-8+3*i);
    case JOB_GATE:return V3(side*(.7f+j),0,-50+.7f*i);
    case JOB_GARDEN:return V3(side*37,0,(index%6)%2?15-j:-15+j);
    case JOB_HALL:return V3(36.3f,0,-2.4f+.9f*i);
    case JOB_WORKSHOP:return V3(side*(18.5f+.13f*i),0,(index%6)%2?22-j:-22+j);
    default:return V3(4.3f,0,-2+.65f*i);
    }
}
Vec3 resident_reference_local_target(const Creature *c,int activity){
    int origin=c->town,index=c->role;if(!source_identity(c,&origin,&index)){index=c->role;origin=c->town;}
    unsigned role=(unsigned)index%24;
    if(activity==0){
        static const float rows[]={-44,-30,-15,15,30,44},cols[]={-28,-10,10,28};
        unsigned i=role%4,j=role/4;float bend=origin==0||origin==4?1.1f:origin==3?-1.2f:origin==2?.6f:0;
        float x=cols[i]+bend*sinf(1.4f*j+i),z=rows[j]+.48f*cosf(j+1.8f*i);
        return V3(copysignf(fabsf(x)<18?3.2f:19.7f,x),0,z);
    }
    if(activity==3)return source_spot(index,JOB_MARKET);
    if(activity==4)return source_spot(index,JOB_GATE);
    if(activity==2)return source_spot(index,c->temperament==2?JOB_GARDEN:c->temperament==1?JOB_HALL:c->temperament==4?JOB_GATE:JOB_WELL);
    if(index<24&&((origin==0&&role==15)||(origin==2&&role==7)||(origin==1&&role==4)||(origin==3&&role==17)))return V3(13.5f,0,7.4f);
    static const Vec3 farms[3][6]={
        {{-43,0,-40},{-43,0,40}},
        {{-43,0,-40},{-43,0,40},{43,0,-40},{43,0,40}},
        {{-43,0,-40},{-43,0,-26},{-43,0,27},{-43,0,42},{43,0,-40},{43,0,40}}};
    int farm=origin==0?0:origin==3?1:origin==4?2:-1;
    if(farm>=0&&(role==5||role==2||role==12||role==9||role==11)){
        Vec3 p=farms[farm][index%(2+2*farm)];p.x-=copysignf(5.4f,p.x);return p;
    }
    return source_spot(index,c->job);
}
float resident_arrival_radius(const Creature *c) { return heritage_worker_site(c)>=0 ? .40f : 1.f; }
Vec3 resident_destination(const Game *g, const Creature *c) {
    if (c->town < 0)
        return c->body.pos;
    Vec3 center = town_defs[c->town].pos;
    float angle = (c->role % 8) * LEAF_TAU / 8;
    if (c->soldier) {
        /* Keep some guards at home. Active companies march to existing camps. */
        for (int i = 0; i < BORDER_FRONT_COUNT; ++i) {
            const FrontDef *f = &fronts[i];
            if ((f->animal == c->town || f->human == c->town) &&
                g->polity.fronts[i].phase == FRONT_SKIRMISH && (c->role % 3 != 2)) {
                Vec3 camp = community_front_position(g, i);
                Vec3 flank = vunit(vsub(center, camp));
                Vec3 offset = V3(flank.x * (8 + c->role % 4) - flank.z * (c->role % 5 - 2), 0,
                                 flank.z * (8 + c->role % 4) + flank.x * (c->role % 5 - 2));
                return land(g, vadd(camp, offset));
            }
        }
        float patrol = angle + g->time * .017f;
        return land(g, vadd(center, V3(30 * cosf(patrol), 0, 30 * sinf(patrol))));
    }
    if(g->terrain->reference_grid){
        const ResidentLife *l=life_record(g,c);int activity=resident_reference_activity(g,c,l);
        if(activity==0){Vec3 home;if(city_home_goal(g,c,&home))return home;}
        if(activity==1){
            Vec3 work;if(city_worker_goal(g,c,&work)||civic_road_worker_goal(g,c,&work))return work;
            if(l&&l->work&&l->work<=g->building_count){
                const Building *b=&g->buildings[l->work-1];
                if(b->town==c->town&&b->built&&b->hp>0){
                    if(b->role==FARM){Vec3 dir=vunit(vsub(town_defs[c->town].pos,b->pos));dir.y=0;return land(g,vadd(b->pos,vmul(dir,4.5f)));}
                    return land(g,room_world(b,V3(0,0,room_front(room_plan(b),false)+1.05f)));
                }
            }
        }
        Vec3 p=resident_reference_local_target(c,activity);
        return land(g,village_world(c->town,p.x,p.z));
    }
    if (resident_schedule_kind(g,c)==0){
        Vec3 home;if(city_home_goal(g,c,&home))return home;
        return land(g, vadd(center, V3(15 * cosf(angle), 0, 15 * sinf(angle) + 3)));
    }
    if (resident_schedule_kind(g,c)==2)
        return land(g, vadd(center, V3(4 * cosf(angle), 0, 4 * sinf(angle))));
    Vec3 road_goal;if(city_worker_goal(g,c,&road_goal)||civic_road_worker_goal(g,c,&road_goal))return road_goal;
    int heritage=heritage_worker_site(c);
    if (heritage>=0 && !g->towns[c->town].destroyed)
        return heritage_work_position(g,heritage);
    BuildingKind role = c->job == JOB_GARDEN     ? FARM
                        : c->job == JOB_WORKSHOP ? WORKSHOP
                        : c->job == JOB_MARKET   ? SHOP
                                                 : HALL;
    const ResidentLife *life=life_record(g,c);
    if(life&&life->work&&life->work<=g->building_count){
        const Building *b=&g->buildings[life->work-1];
        if(b->town==c->town&&b->role==role&&b->built&&b->hp>0)
            return land(g,room_world(b,V3(0,0,room_front(room_plan(b),false)+2)));
    }
    for (int i = 0; i < g->building_count; i++) {
        const Building *b = &g->buildings[i];
        if (b->town == c->town && b->role == role && b->built && b->hp > 0)
            return land(g, room_world(b,V3((c->role % 3 - 1) * 1.5f,0,room_front(room_plan(b),false)+2)));
    }
    return land(g, vadd(center, V3((c->role % 3 - 1) * 3, 0, 6 + 1.2f * (c->role%24))));
}
int community_nearest_resident(const Game *g, float reach) {
    int best = -1;
    for (int i = 0; i < g->creature_count; i++) {
        const Creature *c = &g->creatures[i];
        float d = xzdist(c->body.pos, g->hero.body.pos);
        if (c->alive && c->sapient && !c->hostile && d < reach && (!g->terrain->reference_grid || (c->citizen&&!c->soldier))) {
            reach = d;
            best = i;
        }
    }
    return best;
}
int community_near_building(const Game *g, BuildingKind role, float reach) {
    for (int i = 0; i < g->building_count; i++) {
        const Building *b = &g->buildings[i];
        if (b->built && b->hp > 0 && b->role == role) {
            Vec3 door = room_world(b,V3(0,0,room_front(room_plan(b),false)+1));
            if (xzdist(door, g->hero.body.pos) < reach || xzdist(b->pos, g->hero.body.pos) < reach)
                return b->town;
        }
    }
    return -1;
}
static void relationship(Game *g, Creature *c, int n) {
    int before = c->relation;
    c->relation = (int)clampf(c->relation + n, -50, 100);
    if (community_town_ok(c->town)) {
        Town *v = &g->towns[c->town];
        if (n > 0) {
            v->trust += n / 3;
            v->suspicion = v->suspicion > n / 2 ? v->suspicion - n / 2 : 0;
        } else
            v->trust += n / 2;
    }
    if (before < 25 && c->relation >= 25 && !(c->merit & 1)) {
        c->merit |= 1;
        g->hero.coins += 3;
        g->hero.pots++;
    }
    if (before < 50 && c->relation >= 50 && !(c->merit & 2)) {
        c->merit |= 2;
        g->hero.coins += 5;
        g->hero.rice++;
    }
}
static int rival_town(int town) {
    for (int k = 0; k < BORDER_FRONT_COUNT; ++k) {
        if (fronts[k].animal == town)
            return fronts[k].human;
        if (fronts[k].human == town)
            return fronts[k].animal;
    }
    return -1;
}
static void trust(Town *v, int delta) {
    v->trust = (int)clampf(v->trust + delta, -100, 100);
}
static void favor_spread(Game *g, const Creature *c) {
    Creature *neighbor = NULL, *colleague = NULL;
    int best = 24;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *q = &g->creatures[i];
        if (q == c || !q->alive || !q->citizen || q->soldier || q->town != c->town)
            continue;
        int gap = (q->role + 24 - c->role) % 24;
        if (gap > 0 && gap < best) {
            neighbor = q;
            best = gap;
        }
        if (q->job == c->job && (!colleague || q->seed < colleague->seed))
            colleague = q;
    }
    const Creature *friend=resident_friend(g,c);
    if(friend)neighbor=&g->creatures[friend-g->creatures];
    if (neighbor) {
        neighbor->heard_news = true;
        relationship(g, neighbor, 2);
    }
    if (colleague && colleague != neighbor) {
        colleague->heard_news = true;
        relationship(g, colleague, 2);
    }
}
void community_witness_magic(Game *g, int town, Vec3 where) {
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->citizen && !c->soldier && c->town == town &&
            xzdist(c->body.pos, where) < 7) {
            c->magic_witness = true;
            /* Public trust was already adjusted for the cast by the law. */
            c->relation = (int)clampf(c->relation - (c->temperament == 4 ? 1 : 3), -50, 100);
        }
    }
}
static void favor_raid(Game *g, int town) {
    for (int i = 0; i < g->creature_count; ++i)
        if (g->creatures[i].alive && g->creatures[i].role == 253 &&
            g->creatures[i].town == town)
            return;

    /* Two raiders on a named village's own outer road, not on the speaker's doorstep. */
    Vec3 p = town_defs[town].pos;
    Vec3 away = vunit(V3(p.x, 0, p.z));
    for (int i = 0; i < 2; ++i) {
        Vec3 q = land(g, vadd(p, vadd(vmul(away, 58), V3(away.z * (i * 6 - 3), 0, -away.x * (i * 6 - 3)))));
        Creature *foe = game_spawn(g, i ? PAPER_MANTIS : IMP, q, true, false, town);
        if (foe)
            foe->role = 253;
    }
}
void community_raid_defeat(Game *g, const Creature *c) {
    if(g->terrain->reference_grid)return; /* source beacon resolves once in exploration tick */
    if (c->role != 253 || !community_town_ok(c->town))
        return;
    for (int i = 0; i < g->creature_count; ++i)
        if (&g->creatures[i] != c && g->creatures[i].alive &&
            g->creatures[i].role == 253 && g->creatures[i].town == c->town)
            return;
    g->towns[c->town].raids_cleared++;
    community_record(g, CIVIC_PLAYER, c->town, "The Wanderer cleared a raid on the outer road.");
}
/* Kindred: native state mirrors the reference symbol's social memories. */
static const char *const source_voices[]={
    "I always have a moment for a neighbor.",
    "I am keeping notes on all the strange little things in this valley.",
    "I prefer quiet corners. The market is tiring after a while.",
    "I finish my duties before I sit down for a meal.",
    "Someone must be willing to walk the outer roads first.",
    "Trust is earned slowly, but I remember kindness.",
    "Even the dullest work is better with a joke.",
    "There is no need to hurry the seasons."
};
static const char *const source_chat[]={
    "It is good to have company.","What have you learned on your travels?",
    "Thank you for listening without rushing me.","A little conversation makes the work easier.",
    "Tell me about the roads beyond our gates.","You came back. Perhaps I judged too quickly.",
    "I saved a funny story for you!","The seasons give us things worth remembering."
};
int community_source_suspicion(const Game*g,int town){
    if(!g||!community_town_ok(town))return 0;
    int heat=g->towns[town].suspicion;
    if(!g->terrain||!g->terrain->reference_grid)return heat;
    float elapsed=fmaxf(0,g->time-g->source_suspicion_at[town]);
    if(elapsed>=120.f*(heat/6+1))return 0;
    return (int)fmaxf(0,heat-6*floorf(elapsed/120.f));
}
static void source_set_suspicion(Game*g,int town,int heat){
    g->towns[town].suspicion=(int)clampf(heat,0,100);
    g->source_suspicion_at[town]=g->time;
}
void community_source_reputation(Game *g,int town,int n){
    if(!community_town_ok(town))return;
    Town *v=&g->towns[town];int before=v->trust;
    trust(v,n);int actual=v->trust-before,heat=community_source_suspicion(g,town);
    if(n>0&&heat>0)source_set_suspicion(g,town,heat-2*(actual>0?actual:n));
}
static void source_bond(Game *g,int16_t *bond,uint8_t *merit,int n){
    *bond=(int16_t)clampf(*bond+n,-50,100);
    if(n>0&&*bond>=25&&!(*merit&1)){*merit|=1;g->hero.coins+=3;g->hero.pots=(int)fminf(9,g->hero.pots+1);}
    if(n>0&&*bond>=50&&!(*merit&2)){*merit|=2;g->hero.coins+=5;g->hero.rice=(int)fminf(9,g->hero.rice+1);}
}
/* The law keys witnesses by their immutable resident profile, not their
 * transient town assignment or active rendering slot. */
static int source_npc_village(const Creature*c){
    int t,r;return source_identity(c,&t,&r)?t:c->town;
}
static bool source_law_resident(const Creature*c){
    return c->alive&&c->citizen&&!c->soldier&&community_town_ok(source_npc_village(c));
}
float resident_source_courage(const Creature*c){
    return c->temperament==4?.96f:c->temperament==5?.25f:founder_range(c->seed,12,.20f,.95f);
}
static bool source_law_witness(Vec3 p,Vec3 f,const Vec3*caster,bool field){
    return xzdist(p,f)<(field?9.f:7.f)||(field&&caster&&xzdist(p,*caster)<7.f);
}
static bool source_resident_witness(Game*g,int town,Vec3 field,const Vec3*caster,bool forbidden,int bond,bool apply){
    bool found=false;
    for(int i=0;i<g->creature_count;i++){
        Creature*c=g->creatures+i;
        if(!source_law_resident(c)||source_npc_village(c)!=town||!source_law_witness(c->body.pos,field,caster,forbidden))continue;
        found=true;
        if(apply){if(forbidden)c->magic_witness=true;
            source_bond(g,&c->relation,&c->merit,forbidden?bond:resident_source_courage(c)>.7f?-1:-3);}
    }
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen*p=g->cold_people+i;Creature c;
        // Travelling residents are physically represented by the moving
        // caravan rather than idle cold coordinates, so omit them here.
        if(!life_cold_snapshot(p,&c)||source_npc_village(&c)!=town||!source_law_witness(p->pos,field,caster,forbidden))continue;
        found=true;
        if(apply){
            uint8_t merit=p->flags>>5;
            source_bond(g,&p->relation,&merit,forbidden?bond:resident_source_courage(&c)>.7f?-1:-3);
            p->flags=(p->flags&31)|(merit<<5)|(forbidden?16:0);
        }
    }
    return found;
}
static int source_settlement_at(Vec3 p){
    for(int t=0;t<TOWN_COUNT;t++)if(xzdist(p,town_defs[t].pos)<86.f)return t;
    return -1;
}
static int source_territory_at(const Game*g,Vec3 p){
    if(g->pilgrimage.enabled&&(!g->pilgrimage.witness||pilgrimage_witness_demo(&g->pilgrimage)))return source_settlement_at(p);
    int best=-1;float score=1.f;
    for(int t=0;t<TOWN_COUNT;t++){
        const Town*v=&g->towns[t];if(v->destroyed||v->population<=0)continue;
        float radius=fminf(180.f,12.f+1.65f*v->population);
        float d=xzdist(p,town_defs[t].pos)/radius;
        if(d<score){score=d;best=t;}
    }
    return best;
}
void community_source_public_magic(Game*g,Vec3 caster){
    if(!g||!g->terrain||!g->terrain->reference_grid||g->mode!=STORY)return;
    int town=source_settlement_at(caster);
    if(town<0||!town_defs[town].human||g->towns[town].trust>=25)return;
    community_source_reputation(g,town,-4);
    source_resident_witness(g,town,caster,NULL,false,0,true);
}
void community_source_field_witness(Game*g,Field*f,const Vec3*caster){
    if(!g||!g->terrain||!g->terrain->reference_grid||g->mode!=STORY||!f||!f->active||f->atmospheric)return;
    ptrdiff_t slot=f-g->fields;if(slot<0||slot>=MAX_FIELDS)return;
    int towns[2]={source_territory_at(g,f->pos),caster?source_territory_at(g,*caster):-1};
    for(int k=0;k<2;k++){
        int t=towns[k];if(t<0||(k&&t==towns[0]))continue;
        uint8_t bit=1u<<t;if(g->source_field_reported[slot]&bit)continue;
        if(!source_resident_witness(g,t,f->pos,caster,true,0,false))continue;
        bool arcane=f->source==ARCANE;
        int loss=t==3?(arcane?9:5):town_defs[t].human?(arcane?18:12):(arcane?14:9);
        int heat=t==3?(arcane?18:10):(arcane?28:18);
        int bond=t==3?-2:arcane?-8:-5;
        g->source_field_reported[slot]|=bit;f->witnessed=true;
        community_source_reputation(g,t,-loss);
        source_set_suspicion(g,t,community_source_suspicion(g,t)+heat);
        g->source_weaving_incidents[t]++;
        g->source_last_weaving_town=t+1;g->source_last_weaving_loss=-loss;
        g->source_last_weaving_heat=(uint8_t)community_source_suspicion(g,t);g->source_last_weaving_until=g->time+5.f;
        source_resident_witness(g,t,f->pos,caster,true,bond,true);
        char note[128];snprintf(note,sizeof note,"%s: forbidden Margin weaving witnessed. Trust %+d; suspicion %d.",
            town_defs[t].name,-loss,community_source_suspicion(g,t));game_notice(g,note);
    }
}
/* Exact landed slash cone: a genuine foe in the larger arc suppresses
 * civilian alarm, and only the first stable source resident receives loss. */
static bool source_in_claw(Vec3 from,Vec3 to,float yaw,float range,float angle,bool spin){
    float dx=to.x-from.x,dz=to.z-from.z,d=sqrtf(dx*dx+dz*dz);
    return d<range&&(spin||d<.15f||(dx*sinf(yaw)+dz*cosf(yaw))/d>=cosf(angle));
}
void community_source_civilian_claw(Game*g,float yaw,bool spin){
    if(!g||!g->terrain||!g->terrain->reference_grid||g->mode!=STORY)return;
    Vec3 pp=g->hero.body.pos;int town=source_settlement_at(pp);
    if(town<0||g->time<g->source_claw_alarm[town])return;
    for(int i=0;i<g->creature_count;i++){
        Creature*c=g->creatures+i;
        if(c->alive&&c->hp>0&&c->hostile&&!c->citizen&&!c->soldier&&
           (source_foe_hit_hearts(g,c->species)>0||c->species==KAKKO_BODY||c->mod_actor)&&
           source_in_claw(pp,c->body.pos,yaw,3.5f,1.3f,spin))return;
    }
    Creature*actor=NULL;ColdCitizen*cold=NULL;uint32_t best=UINT32_MAX;
    for(int i=0;i<g->creature_count;i++){
        Creature*c=g->creatures+i;if(!source_law_resident(c)||source_npc_village(c)!=town||
            !source_in_claw(pp,c->body.pos,yaw,2.6f,1.1f,spin))continue;
        uint32_t id=resident_reference_identity(g,c,life_record(g,c));if(id<best){best=id;actor=c;cold=NULL;}
    }
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen*p=g->cold_people+i;Creature c;if(!life_cold_snapshot(p,&c)||source_npc_village(&c)!=town||
            !source_in_claw(pp,p->pos,yaw,2.6f,1.1f,spin))continue;
        uint32_t id=resident_reference_identity(g,&c,&p->life);if(id<best){best=id;cold=p;actor=NULL;}
    }
    if(!actor&&!cold)return;
    g->source_claw_alarm[town]=g->time+1.2f;
    community_source_reputation(g,town,-15);
    if(actor)source_bond(g,&actor->relation,&actor->merit,-15);
    else{uint8_t merit=cold->flags>>5;source_bond(g,&cold->relation,&merit,-15);cold->flags=(cold->flags&31)|(merit<<5);}
    game_notice(g,"The villagers scatter from your claws.");
}
size_t resident_dialogue_count(const char*text,float elapsed,int speed){
    if(!text||elapsed<0)return 0;
    if(speed==3)return strlen(text);
    float rate=speed==0?18.f:speed==2?60.f:32.f;
    float factor=speed==0?1.2f:speed==2?.6f:1.f;
    float delay=0,step=1.f/rate;size_t count=0;
    const unsigned char*p=(const unsigned char*)text;
    while(p[count]&&delay<=elapsed){
        unsigned char c=p[count++];while((p[count]&0xc0)==0x80)count++;
        float pause=(c=='.'||c=='!'||c=='?')?.18f:(c==','||c==':'||c==';')?.09f:0.f;
        delay+=step+factor*pause;
    }
    return count;
}
static bool source_actor(const Game*g,int i){
    return i>=0&&i<g->creature_count&&g->creatures[i].alive&&g->creatures[i].citizen&&!g->creatures[i].soldier&&community_town_ok(g->creatures[i].town);
}
static bool source_major(const Creature*c){int t,j;return founder_identity(c,&t,&j)&&j<=2;}
static int source_role(const Creature*c){int t,j;return source_identity(c,&t,&j)?j%24:c->role%24;}
static bool source_village_tale(const Game*g,int town){return landmarks_lore_found(g,28+town);}
static const char *source_warning(const Game*g,int town){
    int heat=community_source_suspicion(g,town);
    if(heat>=25)return "The Covenant's wardens have heard of your forbidden field magic. Trade is suspended until your deeds restore our trust.";
    if(heat>0)return town==3?"We shelter those who read between the lines, but even here Margin weaving attracts the wardens.":"The Covenant permits editing existing clauses, not weaving new fields. We will remember what you do here.";
    return NULL;
}
static const char *source_reputation_rank(int score){
    return score<0?"Wary":score<10?"Stranger":score<25?"Known":score<50?"Trusted":"Honored";
}
static const char *source_local_role(int town,int role){
    switch(town){
    case 0:return role==4?"I bend copper for lantern cages; no two blossom patterns are alike.":role==5?"We prune the ancestral trees into living family marks.":role==3?"Our mooncakes always leave one share for the traveler.":"Lantern guild families pass patterns down through their own kin.";
    case 1:return role==6?"Caravan watch marks the dust seasons with colored pennants.":role==8?"Our mechanical textile mill runs from imported seals and gears.":role==11?"Water and grain are shared before the market opens.":"Every courtyard owes a cup of water to a passing traveler.";
    case 2:return role==7?"Our machine shop builds rail switches and pumps; the winter railway connects our heated houses.":role==6?"We light the watchtower brazier when the blizzard arrives.":role==3?"The hearth bread is baked for the whole quarter, not one household.":"Our Hearth Oath binds neighbors to keep each other's stoves warm.";
    case 3:return role==9?"We leave the first catch to the fen and share the rest.":role==8?"The knot in a reed roof identifies the family who wove it.":role==7?"Our floors rise on stilts; every deck has a way to the water.":"The Reed Covenant says no one owns the current.";
    case 4:return role==11?"Our steam mill packs flour onto the railway for Sunreed and Whitepine.":"The railway carries our harvest to the industrial towns.";
    default:return role==4?"Our enchanted forges shape ploughs by lawful glyphs. The human gears are noisy and crude.":"Our enchanted forge runs without smoke or a human engine; stone and iron cannot feed us.";
    }
}
static const char *source_parent_name(const Game*g,uint32_t seed){
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].citizen&&g->creatures[i].seed==seed)return resident_name(g->creatures+i);
    for(int i=0;i<g->cold_count;i++){Creature c;if(g->cold_people[i].life.seed==seed&&life_cold_snapshot(g->cold_people+i,&c))return resident_name(&c);}
    return NULL;
}
bool resident_source_shop(const Game*g,int i){
    if(!source_actor(g,i))return false;
    const Creature*c=g->creatures+i;const Town*v=g->towns+c->town;int role=source_role(c);
    return ((source_major(c)&&role==0)||role==21)&&!v->destroyed&&v->population>0&&community_source_suspicion(g,c->town)<25&&v->trust+(!c->met?(source_major(c)&&role==0?6:1):0)>=0;
}
int resident_source_intro(const Game*g,int i,char lines[][512],int cap){
    if(!source_actor(g,i)||!lines||cap<=0)return 0;
    const Creature*c=g->creatures+i;const Town*v=g->towns+c->town;
    const ResidentLife*l=life_record(g,c);int r=source_role(c),t=c->town,n=0;
    int score=v->trust,activity=resident_reference_activity(g,c,l);
    bool met=c->met,known=met||accord_resident_known(g,c),human=town_defs[t].human,office=r==0||r==6||r==4||r==17||r==20;
    const char *voice=source_voices[c->temperament%8];
    char role[32],job[120];snprintf(role,sizeof role,"%s",founder_roles[r]);
    static const char*const job_names[]={"market","outer gate","garden","guild hall","workshop","well"};
    int site=heritage_worker_site(c);const char*work=site<0?job_names[c->job%6]:heritage_title(site);
    if(!strncmp(work,"The ",4))work+=4;snprintf(job,sizeof job,"%s",work);
    for(char*p=role;*p;p++)*p=(char)tolower((unsigned char)*p);
    for(char*p=job;*p;p++)*p=(char)tolower((unsigned char)*p);
#define LINE(...) do{if(n<cap)snprintf(lines[n++],512,__VA_ARGS__);}while(0)
    float courage=c->temperament==4?.96f:c->temperament==5?.25f:founder_range(c->seed,12,.2f,.95f);
    if(!known)LINE("%s I'm %s, the %s. You will usually find me near the %s.",voice,resident_name(c),role,job);
    else if(score<0&&courage<.5f)LINE("I remember you, but I need more time before I feel at ease.");
    else if(activity==1)LINE("I'm working near the %s today. %s",job,voice);
    else if(activity==0)LINE("The day is quiet now. My home is just down the street.");
    else if(activity==3)LINE("I'm taking a break at the market before returning to work.");
    else LINE("%s",voice);
    if(l){
        if(l->hunger>=6)LINE("Our food is running low. I hope the next harvest comes soon.");
        else if(l->parent[0]){
            const char*a=source_parent_name(g,l->parent[0]),*b=l->parent[1]?source_parent_name(g,l->parent[1]):NULL;
            LINE("My family: %s%s%s.",a?a:"",a&&b?" and ":"",b?b:"");
        }else{
            int home=g->households[i].home;
            if(home<=0||home>g->building_count||g->buildings[home-1].hp<=0)LINE("I still need a place to live.");
        }
    }
    if(!known){
        if(human)LINE("Our records distinguish the Firstborn from the Handborn. Neither is an animal without a mind. We distrust independent magic. An imported artifact is different: its spell is already written, and a human can operate it.");
        else if(!c->handborn)LINE("%s",t==3?"I am Firstborn. My family kept the water-road shapes our ancestors had before the First Speaking. We share the reed market with Handborn cousins.":"I am Firstborn. Our ancestors gained speech, not hands. We keep the old ground paths, and we learn the same spells as our Handborn kin.");
        else LINE("%s",c->species==SERPENT?"I am Handborn, one of the serpent families. The Shape Accord gave our ancestors arms, not legs. Our bodies are inherited, not a forbidden spell.":"I am Handborn. Our ancestors chose hands in the famine of Year 216. Our Firstborn cousins chose to keep their shapes. Neither choice gives us more right to this land.");
        if(r==0||r==17||r==20)LINE("Our patron is %s, honored by the %s. Offerings are welcome, but no faith is mandatory.",faith_name(t),faith_tradition(t));
    }
    if(human&&(office||r==21||r==7||r==11))LINE("We cannot cast a glyph, but an artifact carries a spell already written by someone else. Our mills, winches and lanterns run on imported seals and our own engineering. A sealed tool is safer than a spell in the street. Our railways carry grain and iron, not sorcerers' promises.");
    else if(!human&&!c->handborn&&office)LINE("%s",known&&score>=10?"Between us: the mandala can be drawn with a brush held in the mouth. A Margin loom needs two working hands to tension and weave its living threads. The old clans fear losing the offices their families held since the First Speaking. They call human machines an ugly imitation of life.":"The council forbids independent fields after the Blankstorm. We uphold the licensed mandala, whose brush can be held without hands.");
    else if(!human&&c->handborn&&(known||score>=0))LINE("The loom needs both hands. The Firstborn elders call it dangerous, but some simply resent a school they cannot operate. The council has kept the old clans' seats since before the Shape Accord. We prefer glyph-lit streets and self-moving water to the humans' soot and gears.");
    else if(!human&&!c->handborn)LINE("%s",known&&score>=20?"I dislike the smoke and noise, but our villages trade for their tools. Maybe we could learn from each other.":"The human rail line cuts the hills like a scar. Why dirty the world with machines when a glyph can do the work?");
    const char*warning=source_warning(g,t);
    if(source_major(c)){
        int new_score=score+(met?0:6);
        LINE("%s. Your standing in %s is %s (%d).",score<0?"Keep your paws where I can see them":"Welcome, traveler",town_defs[t].name,source_reputation_rank(score),score);
        if(!met){
            LINE("%s",human?(t==2?"A spell collapsed our winter watchtower. We have no magic of our own. Forgive us for fearing what animals can do.":"The last blighted spell burned a granary. We have no magic of our own. Forgive us for fearing what animals can do."):(t==0?"Humans felled our elder grove and fenced the springs. We do not trust their promises, but an animal traveler is welcome.":"Human hunters set traps in these reeds. Our families hid on the islands. We remember the cages."));
            LINE("%s: %s",local_cultures[t].name,local_cultures[t].custom);
        }
        if(warning)LINE("%s",warning);
        if(r==0&&!met&&!warning)LINE("The Covenant licenses Scribes to edit existing clauses. The outlawed Margin Weavers compose new fields; never weave one in the village if you value our trust.");
        if(human&&new_score>=25)LINE("You protected us when ink raiders came. Lawful magic is not the enemy. Forbidden fields are still against the Covenant.");
        if(r==0){
            if(new_score>=0&&community_source_suspicion(g,t)<25)LINE("Our supplies are available to you. Familiar faces pay less; your current discount is %d percent.",new_score>=50?35:new_score>=25?20:new_score>=10?10:0);
            else LINE("My neighbors will not sell to you while they fear you. Speak to our people and help with the beacon to earn trust.");
        }else if(r==1){
            bool found=source_village_tale(g,t);
            LINE("%s",found?(g->source_social_village[t]&1?"You have returned our story. We will remember it.":"You found the old village tale! Thank you for keeping our memory alive. Take these coins."):"A tale of our village fell from my satchel near the plaza. Find that lore scrap and tell me when you do.");
        }else LINE("%s",v->raids_cleared&&!(g->source_social_village[t]&2)?"You drove the raiders away. Our children can sleep safely. You have our thanks.":"The beacon off the road calls for help when ink raiders gather. We reward whoever clears them.");
    }else{
        if(warning)LINE("%s",warning);
        else if(score<0)LINE("%s",human?"We remember the granary fire. We trust rails and sealed artifacts, not wandering spellcasters. Keep your brush closed in our streets.":"We have been hurt before. Human machinery pollutes the old paths. I hope you respect our homes.");
        else LINE("Welcome to our village. I am the %s. Follow the main street to the keeper and market.",role);
        LINE("%s",r==6?"The beacon watches the outer road. If raiders come, our people retreat to the square.":r==5?"The lanes are kept clear for travelers; the gardens grow behind the houses.":"When the market quiets, we return home along the side streets.");
        static const char*const market_desc[]={"Lantern dust and orchard fiber; imports moon glass.","Scale smiths and paper merchants; imports food and lantern dust.","Moon glass and ruin stones; imports orchard dust and reeds.","Rice, reeds and ink; imports paper and rune stone.","Grain and flour; buys tools and timber.","Iron and stone; imports all staple food."};
        if(r==21){if(resident_source_shop(g,i))LINE("%s Fresh stock arrives every three minutes. I buy raw materials too.",market_desc[t]);else LINE("I cannot trade until the village trusts you.");}
        else LINE("%s",source_local_role(t,r));
    }
    switch(g->civic_status[t]){
    case CIVIC_RUINED:LINE("Our hall is gone. Our people are leaving; the caravans cannot trade here.");break;
    case CIVIC_STATE_FAMINE:LINE("The imported grain never came. Families are hungry and some have fled.");break;
    case CIVIC_SHORTAGE:LINE("The market has run short of meals. We are rationing food.");break;
    case CIVIC_LOW:LINE("We are living on our last reserves until the next convoy.");break;
    }
#undef LINE
    return n;
}
bool resident_source_introduce(Game*g,int i){
    if(!source_actor(g,i))return false;
    Creature*c=&g->creatures[i];int role=source_role(c),town=c->town;
    uint8_t *flags=&g->source_social_village[town];bool changed=false;
    if(!c->met){c->met=true;community_source_reputation(g,town,source_major(c)?6:1);if(source_major(c))g->deeds.praise++;source_bond(g,&c->relation,&c->merit,6);changed=true;}
    if(source_major(c)&&role==1&&source_village_tale(g,town)&&!(*flags&1)){*flags|=1;community_source_reputation(g,town,8);g->hero.coins+=4;changed=true;}
    if(source_major(c)&&role==2&&g->towns[town].raids_cleared&&!(*flags&2)){*flags|=2;community_source_reputation(g,town,5);changed=true;}
    if(source_major(c)&&role==0)for(int i=0;i<2;i++)if(g->towns[town].trust>=25*(i+1)&&!(*flags&(4u<<i))){
        *flags|=4u<<i;g->hero.rice=(int)fminf(9,g->hero.rice+i+1);g->hero.pots=(int)fminf(9,g->hero.pots+i+1);changed=true;}
    return changed;
}
Vec3 community_source_beacon(const Game*g,int town){
    return land(g,village_world(town,32.f,-52.f));
}
void community_source_raid_step(Game*g){
    if(!g->terrain->reference_grid||g->mode!=STORY||(g->pilgrimage.started&&!g->pilgrimage.accomplished))return;
    static const Species raiders[TOWN_COUNT][3]={
        {LANTERN_MOTH,BRIAR_MAW,IMP},{PAPER_MANTIS,DASH,LANTERN_MOTH},{GLASS_WISP,PAPER_MANTIS,SHELL},
        {BRIAR_MAW,GLASS_WISP,COMMA},{LANTERN_MOTH,PAPER_MANTIS,GLASS_WISP},{LANTERN_MOTH,PAPER_MANTIS,GLASS_WISP}
    };
    for(int t=0;t<TOWN_COUNT;t++){
        Town*v=&g->towns[t];Vec3 p=community_source_beacon(g,t);float distance=xzdist(p,g->hero.body.pos);
        unsigned bit=1u<<t;bool active=g->source_raid_active&bit;int living=0;
        if(active)for(int i=0;i<g->creature_count;i++){
            const Creature*c=g->creatures+i;living+=c->alive&&c->role==253&&c->town==t;}
        if(!active&&!v->destroyed&&v->population>0&&distance<13&&g->time>=g->source_raid_next[t]){
            int n=0;for(int k=0;k<3;k++){
                float a=k*2.094f;Vec3 q=land(g,vadd(p,V3(5*cosf(a),0,5*sinf(a))));
                Creature*c=game_spawn(g,raiders[t][k],q,true,false,t);
                if(c){c->role=253;n++;}
            }
            if(n){g->source_raid_active|=bit;game_notice(g,"Frontier event: scatter the ink raiders!");}
        }else if(active&&!living){
            g->source_raid_active&=~bit;g->source_raid_next[t]=g->time+90;
            community_source_reputation(g,t,14);v->raids_cleared++;g->hero.coins+=8;g->deeds.praise++;
            g->hero.ink=fminf(g->hero.max_ink,g->hero.ink+2);
            community_record(g,CIVIC_PLAYER,t,"The frontier is safe. The village shares its supplies.");
            game_notice(g,"The frontier is safe. The village shares its supplies.");
        }else if(active&&distance>65){
            for(int i=0;i<g->creature_count;i++){Creature*c=g->creatures+i;if(c->alive&&c->role==253&&c->town==t)c->alive=false;}
            g->source_raid_active&=~bit;g->source_raid_next[t]=g->time+15;
        }
    }
}
static int *source_supply(Game*g,const Creature*c){return c->job==JOB_HALL?&g->hero.pots:c->job==JOB_WORKSHOP?&g->hero.coins:&g->hero.rice;}
static int source_supply_cost(const Creature*c){return c->job==JOB_WORKSHOP?3:1;}
const char *resident_source_favor_label(const Creature*c,bool gift){
    if(!gift&&c->job==JOB_GATE)return "clear a frontier raid";
    return c->job==JOB_HALL?"1 ink pot":c->job==JOB_WORKSHOP?"3 mon":"1 rice ball";
}
static const char*source_favor_description(const Creature*c){
    switch(c->job){
    case JOB_GATE:return "Ink raiders haunt our outer road. Clear a new raid at the village beacon, then tell me what happened.";
    case JOB_HALL:return "I have been copying old maps. Could you spare an ink pot for my work?";
    case JOB_WORKSHOP:return "My tools need repairing. Three mon would buy a new handle.";
    default:return "I've missed my meal while working. A rice ball would mean a great deal.";
    }
}
bool resident_source_favor_ready(const Game*g,const Creature*c){
    if(!c||!c->favor||!community_town_ok(c->town))return false;
    if(c->job==JOB_GATE)return g->towns[c->town].raids_cleared>c->favor_baseline;
    return (c->job==JOB_HALL?g->hero.pots:c->job==JOB_WORKSHOP?g->hero.coins:g->hero.rice)>=source_supply_cost(c);
}
static void source_contact(Game*g,int town,int role){
    uint16_t key=(uint16_t)(((town+1)<<13)|(role+1));
    for(int i=0;i<g->creature_count;i++){
        Creature*c=&g->creatures[i];
        if(source_actor(g,i)&&c->name_key==key&&c->seed==founder_seed(town,role)){
            c->heard_news=true;source_bond(g,&c->relation,&c->merit,2);return;}
    }
    for(int i=0;i<g->cold_count;i++){
        ColdCitizen*c=&g->cold_people[i];
        if(c->life.live&&c->name_key==key&&c->life.seed==founder_seed(town,role)){
            uint8_t merit=c->flags>>5;source_bond(g,&c->relation,&merit,2);
            c->flags=(c->flags&31)|8|(merit<<5);return;}
    }
}
const char *resident_source_voice(const Creature*c){return c?source_voices[c->temperament%8]:"";}
void resident_source_journal_connections(const Game*g,const Creature*c,char*out,size_t cap){
    if(!out||!cap)return;out[0]=0;if(!c||!community_town_ok(c->town))return;
    int t=c->town,index=c->role;source_identity(c,&t,&index);
    int near=(index+1)%24,coworker=-1;
    for(int k=0;k<24;k++)if(k!=near&&k!=index&&founder_jobs[k]==(Job)c->job){coworker=k;break;}
    Creature n=community_resident_profile(g,t,near),q={0};
    if(coworker>=0)q=community_resident_profile(g,t,coworker);
    snprintf(out,cap,"%s%s%s",resident_name(&n),coworker>=0?", ":"",coworker>=0?resident_name(&q):"");
}
static void source_spread(Game*g,const Creature*c){
    int town=c->town,index=c->role;source_identity(c,&town,&index);
    int near=(index+1)%24,job=c->job;
    source_contact(g,town,near);
    for(int k=0;k<24;k++)if(k!=near&&k!=index&&founder_jobs[k]==job){source_contact(g,town,k);break;}
}
const char *resident_source_stance_response(const Creature*c){
    return c->social_stance==1?"I remember your position: you believed both villages could heal.":
        c->social_stance==2?"I remember your position: you asked us to stand apart.":
        "I remember your position: you dismissed our history.";
}
static bool source_resident_action(Game*g,int i,SocialAction action,char out[256]){
    if(!source_actor(g,i))return false;
    Creature*c=&g->creatures[i];Hero*h=&g->hero;Town*v=&g->towns[c->town];
    int day=(int)floorf(g->time/120.f),temper=c->temperament%8;
    int original=c->town,ix;source_identity(c,&original,&ix);
    uint8_t old=c->merit;
    bool changed=false;
    if(action==SOCIAL_TALK){
        if(c->last_chat_day==day){snprintf(out,256,"We have already talked today. Let's catch up tomorrow.");return false;}
        bool friend=c->relation>=25;c->last_chat_day=day;
        source_bond(g,&c->relation,&c->merit,(temper==0||temper==1||temper==6)?7:(temper==2||temper==5)?4:6);
        const char *help=friend?"Come back anytime, Poko.":"";
        float heal=200.f/source_hero_hearts(g);
        if(friend&&h->hp<=100.f-heal){h->hp+=heal;help="Here, eat with me. (+2 hearts)";}
        else if(friend&&h->ink<=h->max_ink-2){h->ink+=2;help="Take a little of my ink. (+2 ink)";}
        const char *note=c->magic_witness&&community_source_suspicion(g,original)>0?"I saw you compose a forbidden field. Help us safely and perhaps I can trust you again.":
            c->heard_news?"My neighbor told me about your help. Kindness travels quickly.":source_voices[temper];
        snprintf(out,256,"%s %s %s",source_chat[temper],note,help);changed=true;
    }else if(action==SOCIAL_GIFT){
        if(c->last_gift_day==day){snprintf(out,256,"You've already given me something today. Keep your supplies.");return false;}
        if(*source_supply(g,c)<source_supply_cost(c)){snprintf(out,256,"You don't have %s to spare.",resident_source_favor_label(c,true));return false;}
        *source_supply(g,c)-=source_supply_cost(c);c->last_gift_day=day;source_bond(g,&c->relation,&c->merit,9);
        snprintf(out,256,"%s",c->job==JOB_HALL?"Ink! Now I can finish the page I began yesterday. Thank you, Poko.":c->job==JOB_WORKSHOP?"This will help replace my worn tools. You remembered my work.":"A meal shared with a neighbor tastes much better. Thank you!");changed=true;
    }else if(action==SOCIAL_ACCEPT||action==SOCIAL_FULFILL){
        if(c->merit&SOCIAL_FAVOR_DONE){snprintf(out,256,"You've already helped me. I won't forget it.");return false;}
        if(!c->favor){c->favor=true;c->favor_baseline=v->raids_cleared;snprintf(out,256,"%s",source_favor_description(c));return true;}
        if(!resident_source_favor_ready(g,c)){snprintf(out,256,"%s",source_favor_description(c));return false;}
        if(c->job!=JOB_GATE)*source_supply(g,c)-=source_supply_cost(c);
        c->favor=false;c->merit|=SOCIAL_FAVOR_DONE;source_bond(g,&c->relation,&c->merit,14);
        community_source_reputation(g,original,6);source_spread(g,c);h->coins+=7;
        snprintf(out,256,"You kept your word! I'll tell my neighbors what you did. Please take these seven mon.");changed=true;
    }else if(action>=SOCIAL_BRIDGE&&action<=SOCIAL_DISMISS){
        if(c->social_stance){snprintf(out,256,"I remember what you told me before.");return false;}
        int local,other,accord,bond;const char *reply;
        if(action==SOCIAL_BRIDGE){local=3;other=2;accord=1;bond=(temper==2||temper==5)?5:9;
            reply="You did not excuse what happened, but you didn't blame every neighbor for it either. Perhaps we could speak across the road again.";}
        else if(action==SOCIAL_SIDE){local=5;other=-6;accord=-1;bool bold=temper==4||temper==5;bond=bold?9:-3;
            reply=bold?"You understand why I want our people to stand apart. The other village will hear what we said.":"I know that some are afraid, but blaming everyone will hurt innocent people.";}
        else{local=-4;other=0;accord=-1;bond=-8;reply="It matters to us, Poko. Calling our pain unimportant will not make it disappear.";}
        c->social_stance=1+action-SOCIAL_BRIDGE;source_bond(g,&c->relation,&c->merit,bond);
        community_source_reputation(g,original,local);community_source_reputation(g,rival_town(original),other);
        g->towns[original].accord=(int8_t)clampf(g->towns[original].accord+accord,-24,24);snprintf(out,256,"%s",reply);changed=true;
    }
    if((c->merit&1)&&!(old&1)){size_t n=strlen(out);snprintf(out+n,256-n," Friendship earned! (+3 mon, +1 ink pot)");}
    else if((c->merit&2)&&!(old&2)){size_t n=strlen(out);snprintf(out+n,256-n," Confidant earned! (+5 mon, +1 rice ball)");}
    return changed;
}
bool resident_action(Game *g, int i, SocialAction action, char text[256]) {
    if(g->terrain->reference_grid)return source_resident_action(g,i,action,text);
    if (i < 0 || i >= g->creature_count)
        return false;
    Creature *c = &g->creatures[i];
    if (!c->alive || !c->sapient || !c->citizen || c->hostile || !community_town_ok(c->town))
        return false;

    Hero *h = &g->hero;
    Town *v = &g->towns[c->town];
    int day = (int)(g->time / 180);
    if (!c->met) {
        c->met = true;
        relationship(g, c, 6);
    }
    if (action == SOCIAL_TALK) {
        if (c->last_chat_day == day) {
            snprintf(text, 256, "We talked earlier today. Come back tomorrow, Wanderer.");
            return false;
        }
        c->last_chat_day = day;
        const bool friend = c->relation >= 25;
        relationship(g, c, (c->temperament == 2 || c->temperament == 5) ? 4 : 7);
        const char *opinion =
            town_defs[c->town].human
                ? "We cannot cast on our own. Our engineers run artifacts fitted with animal-made seals."
            : c->handborn
                ? "The council says weaving is dangerous. The old houses also resent a tool that needs hands."
                : "We draw licensed circles with a brush in the mouth. Looms leave many of our elders out.";
        const LocalCulture *local = &local_cultures[c->town];
        const char *tradition = c->relation >= 25 ? local->memory
                                : c->relation >= 10 ? local->custom : local->promise;
        const char *note = c->magic_witness && v->suspicion > 0
                               ? " I saw your forbidden weaving."
                               : c->heard_news ? " I heard about your help." : "";
        if (friend && h->hp <= 98) {
            h->hp += 2;
            note = " Share my meal. (+2 health)";
        } else if (friend && h->ink <= h->max_ink - 2) {
            h->ink += 2;
            note = " Here, take some ink. (+2 ink)";
        }
        const Creature *friend_npc=resident_friend(g,c);
        if(friend_npc&&!*note&&resident_danger_count(g,c))snprintf(text,256,"%s I warned %s about danger nearby.",tradition,resident_name(friend_npc));
        else if(friend_npc&&!*note)snprintf(text,256,"%s %s I often visit %s.",tradition,opinion,resident_name(friend_npc));
        else snprintf(text, 256, "%s %s%s %s", tradition, opinion, note, greetings[c->temperament % 8]);
        return true;
    }
    if (action >= SOCIAL_BRIDGE && action <= SOCIAL_DISMISS) {
        if (c->social_stance) {
            snprintf(text, 256, "I remember the position you took.");
            return false;
        }
        c->social_stance = (uint8_t)(1 + action - SOCIAL_BRIDGE);
        int other = rival_town(c->town);
        int bridge = action == SOCIAL_BRIDGE;
        bool side = action == SOCIAL_SIDE;
        relationship(g, c, bridge ? (c->temperament == 2 || c->temperament == 5 ? 5 : 9)
                               : side ? (c->temperament == 5 || c->temperament == 4 ? 9 : -3) : -8);
        trust(v, bridge ? 3 : side ? 5 : -4);
        if (other >= 0)
            trust(&g->towns[other], bridge ? 2 : side ? -6 : 0);
        v->accord = (int8_t)clampf(v->accord + (bridge ? 1 : -1), -24, 24);
        snprintf(text, 256, "%s", bridge
                 ? "You did not excuse what happened, but you didn't blame every neighbor for it."
                 : side ? "Some will welcome your support. The other village won't forget it."
                        : "Calling our pain unimportant will not make it disappear.");
        return true;
    }
    const bool raid = c->job == JOB_GATE;
    if (action == SOCIAL_ACCEPT) {
        if (c->favor || (c->merit & SOCIAL_FAVOR_DONE)) {
            snprintf(text, 256, c->favor ? "You already promised to help."
                                         : "You've already helped me. I won't forget it.");
            return false;
        }
        c->favor = true;
        c->favor_baseline = v->raids_cleared;
        if (raid)
            favor_raid(g, c->town);
        snprintf(text, 256, "%s",
                 raid ? "Clear the ink raiders on the outer road, away from the valley center."
                 : c->job == JOB_HALL ? "A scribe needs an ink pot. Can you spare one?"
                 : c->job == JOB_WORKSHOP ? "Three mon would repair my tools."
                                          : "Could you bring me a rice ball?");
        return true;
    }
    const bool doing_favor = action == SOCIAL_FULFILL;
    if (action != SOCIAL_GIFT && !doing_favor)
        return false;
    if (doing_favor && !c->favor) {
        snprintf(text, 256, "Ask about a new favor first.");
        return false;
    }
    if (!doing_favor && c->last_gift_day == day) {
        snprintf(text, 256, "You've already given me something today. Keep your supplies.");
        return false;
    }
    if (doing_favor && raid) {
        if (v->raids_cleared == c->favor_baseline) {
            favor_raid(g, c->town);
            snprintf(text, 256, "The ink raiders still haunt the outer road.");
            return false;
        }
    } else {
        int *stock = c->job == JOB_HALL ? &h->pots : c->job == JOB_WORKSHOP ? &h->coins : &h->rice;
        int n = c->job == JOB_WORKSHOP ? 3 : 1;
        if (*stock < n && g->mode != SANDBOX) {
            snprintf(text, 256, "You don't have the supplies I need yet.");
            return false;
        }
        if (g->mode != SANDBOX)
            *stock -= n;
    }
    relationship(g, c, doing_favor ? 14 : 9);
    if (doing_favor) {
        c->favor = false;
        c->merit |= SOCIAL_FAVOR_DONE;
        h->xp += 4;
        h->coins += 7;
        trust(v, 6);
        favor_spread(g, c);
    } else {
        c->last_gift_day = day;
    }
    snprintf(text, 256, "Thank you, Wanderer. I will remember your kindness. We are now %s.",
             resident_rank(c));
    return true;
}
enum { MARKET_PERIOD = 180, MARKET_PURSE = 100, MARKET_CAP = 24 };
typedef enum { LOCAL_GOOD, IMPORT_GOOD, EXPORT_GOOD } TradeRole;
typedef struct { TradeItem item; uint8_t price, stock, role; } TradeGood;
#define LOCAL(i,p,n) {i,p,n,LOCAL_GOOD}
#define IMPORT(i,p,n) {i,p,n,IMPORT_GOOD}
#define EXPORT(i,p,n) {i,p,n,EXPORT_GOOD}
static const TradeGood market_goods[TOWN_COUNT][7] = {
    {EXPORT(TRADE_MOTH,4,12), EXPORT(TRADE_FIBER,3,10), LOCAL(TRADE_PAPER,5,6),
     IMPORT(TRADE_GLASS,14,2), IMPORT(TRADE_TOOLS,11,2), LOCAL(TRADE_RICE,5,8), LOCAL(TRADE_INK,8,6)},
    {EXPORT(TRADE_TOOLS,5,12), EXPORT(TRADE_PAPER,4,10), LOCAL(TRADE_SHARD,7,4),
     IMPORT(TRADE_MOTH,12,2), IMPORT(TRADE_GRAIN,9,3), LOCAL(TRADE_RICE,7,6), LOCAL(TRADE_INK,10,4)},
    {EXPORT(TRADE_GLASS,5,12), EXPORT(TRADE_RUNESTONE,7,8), LOCAL(TRADE_TOOLS,8,5),
     IMPORT(TRADE_MOTH,14,2), IMPORT(TRADE_FIBER,10,2), LOCAL(TRADE_RICE,8,5), LOCAL(TRADE_INK,10,4)},
    {EXPORT(TRADE_GRAIN,3,14), EXPORT(TRADE_FIBER,3,12), EXPORT(TRADE_SHARD,5,8),
     IMPORT(TRADE_PAPER,10,2), IMPORT(TRADE_RUNESTONE,16,2), LOCAL(TRADE_RICE,4,8), LOCAL(TRADE_INK,6,8)},
    {EXPORT(TRADE_GRAIN,3,18), EXPORT(TRADE_RICE,4,10), LOCAL(TRADE_FIBER,5,6),
     IMPORT(TRADE_TOOLS,12,2), IMPORT(TRADE_PAPER,10,3), LOCAL(TRADE_INK,9,5)},
    {EXPORT(TRADE_TOOLS,4,15), EXPORT(TRADE_RUNESTONE,5,12), IMPORT(TRADE_GRAIN,10,3),
     IMPORT(TRADE_RICE,9,4), IMPORT(TRADE_FIBER,9,4), LOCAL(TRADE_INK,10,5)},
};
#undef LOCAL
#undef IMPORT
#undef EXPORT
_Static_assert(TRADE_COUNT == MARKET_GOOD_COUNT, "Market goods and saved stock indices must match");

static const Material trade_material[TRADE_COUNT] = {
    [TRADE_RICE]=RICE_GRAIN,[TRADE_INK]=INK_SHARD,[TRADE_GRAIN]=RICE_GRAIN,
    [TRADE_TOOLS]=IRON_SCALE,[TRADE_GLASS]=MOON_GLASS,[TRADE_MOTH]=MOTH_DUST,
    [TRADE_FIBER]=BRIAR_FIBER,[TRADE_PAPER]=FOLDED_PAPER,[TRADE_SHARD]=INK_SHARD,
    [TRADE_RUNESTONE]=RUNE_STONE,
};
static bool valid_town(int town) { return town >= 0 && town < TOWN_COUNT; }
static bool food_good(TradeItem item) { return item == TRADE_RICE || item == TRADE_GRAIN; }
static bool raw_good(TradeItem item) { return item != TRADE_RICE && item != TRADE_INK; }
static int current_market_epoch(const Game *g) { return (int)(g->time / MARKET_PERIOD); }
static const TradeGood *trade_good(int town, TradeItem item) {
    if (!valid_town(town) || (unsigned)item >= TRADE_COUNT)
        return NULL;
    for (int i = 0; i < 7 && market_goods[town][i].stock; ++i)
        if (market_goods[town][i].item == item)
            return &market_goods[town][i];
    return NULL;
}
static int season_good_stock(const Game *g, const TradeGood *good) {
    Season season = season_at((float)current_market_epoch(g)*MARKET_PERIOD);
    return season_stock(season,trade_material[good->item],good->stock);
}
/* Local producers renew seasonally. Imported goods do not appear out of
   thin air: the first stock is a founding reserve, thereafter actual cargo. */
static int market_raw_stock(const Game *g,int town,const TradeGood *good) {
    const Town *v=&g->towns[town];
    if(v->destroyed)return 0;
    if(v->market_epoch==current_market_epoch(g)+1 ||
       (v->market_epoch && (good->role==IMPORT_GOOD || v->hunger || !v->population)))
        return v->market_stock[good->item];
    return season_good_stock(g,good);
}
static Town *market_current(Game *g, int town) {
    Town *v = &g->towns[town];
    int epoch = current_market_epoch(g);
    if (v->market_epoch != epoch+1) {
        for (int i = 0; i < 7 && market_goods[town][i].stock; ++i) {
            const TradeGood *good = &market_goods[town][i];
            v->market_stock[good->item] = (uint8_t)market_raw_stock(g,town,good);
        }
        v->market_epoch = epoch+1;
        v->market_purse = MARKET_PURSE;
    }
    return v;
}
const char *market_profile_name(int town) {
    static const char *const profiles[] = {"Blossom lantern guild","Amber caravan exchange",
        "Frost hearth market","Floating reed bazaar","Granary Assembly","Forge League"};
    return valid_town(town) ? profiles[town] : "Market";
}
const char *market_item_name(TradeItem i) {
    if ((unsigned)i >= TRADE_COUNT)
        return "Unknown";
    return i == TRADE_RICE ? "Rice ball" : i == TRADE_INK ? "Ink pot" : material_names[trade_material[i]];
}
int market_row_count(int town, bool buy) {
    int count = 0;
    if (valid_town(town))
        for (int i = 0; i < 7 && market_goods[town][i].stock; ++i)
            count += buy || raw_good(market_goods[town][i].item);
    return count;
}
TradeItem market_row_item(int town, bool buy, int row) {
    if (valid_town(town))
        for (int i = 0; i < 7 && market_goods[town][i].stock; ++i) {
            TradeItem item = market_goods[town][i].item;
            if ((buy || raw_good(item)) && row-- == 0)
                return item;
        }
    return TRADE_COUNT;
}
int market_stock(const Game *g, int town, TradeItem item) {
    const TradeGood *good = trade_good(town,item);
    if (!good)
        return 0;
    const Town *v = &g->towns[town];
    int stock=market_raw_stock(g,town,good);
    if (food_good(item)) stock=(int)fminf(stock,v->food);
    if (item==TRADE_TOOLS) stock=(int)fminf(stock,v->tools);
    return stock>0?stock:0;
}
int market_purse(const Game *g, int town) {
    if (!valid_town(town))
        return 0;
    const Town *v = &g->towns[town];
    return v->market_epoch == current_market_epoch(g)+1 ? v->market_purse : MARKET_PURSE;
}
int market_held(const Game *g, TradeItem item) {
    if ((unsigned)item >= TRADE_COUNT) return 0;
    return item == TRADE_RICE ? g->hero.rice : item == TRADE_INK ? g->hero.pots :
                                g->hero.materials[trade_material[item]];
}
const char *market_role_name(int town, TradeItem item) {
    const TradeGood *good = trade_good(town,item);
    return good && good->role == EXPORT_GOOD ? "Local export" :
           good && good->role == IMPORT_GOOD ? "Wanted import" : "Everyday stock";
}
const char *market_profile_description(int town) {
    static const char *const notes[] = {
        "Lantern dust and orchard fiber; imports moon glass.",
        "Forge tools and folded paper; imports dust and grain.",
        "Moon glass and rune stone; imports lantern dust and fiber.",
        "Rice, reeds and ink shards; imports paper and rune stone.",
        "Food and fiber from fertile farms; imports paper and tools.",
        "Tools and rune stone from the forge; imports food and fiber."
    };
    return valid_town(town) ? notes[town] : "";
}
int market_restock_seconds(const Game *g) {
    return (int)ceilf(MARKET_PERIOD-fmodf(g->time,MARKET_PERIOD));
}
int market_discount(const Game *g, int town) {
    if (!valid_town(town)) return 0;
    int trust = g->towns[town].trust;
    int discount = trust >= 50 ? 35 : trust >= 25 ? 20 : trust >= 10 ? 10 : 0;
    return discount + (g->hero.faith_trade_until > g->time ? 10 : 0);
}
int market_price(const Game *g, int town, TradeItem item, bool buy) {
    const TradeGood *good = trade_good(town,item);
    if (!good || (!buy && !raw_good(item)))
        return 0;
    const Town *v = &g->towns[town];
    int stock = market_stock(g,town,item);
    int scarcity = stock <= 1 ? 2 : stock*2 < good->stock ? 1 : 0;
    if (food_good(item))
        scarcity += (int)fminf(v->hunger/2,8);
    int trust = market_discount(g,town);
    int floor_ask = (int)fmaxf(2,(good->price*(100-trust)+99)/100);
    if (buy)
        return (int)fmaxf(2,((good->price+scarcity)*(100-trust)+99)/100);
    int bid = (int)fmaxf(1,good->price*(good->role == IMPORT_GOOD ? 65 : 45)/100);
    return bid < floor_ask ? bid : floor_ask-1;
}
const char *market_block(const Game *g, int town, TradeItem item, bool buy) {
    const TradeGood *good=trade_good(town,item);
    if (!good || (!buy && !raw_good(item))) return "Not traded here.";
    const Town *v=&g->towns[town];
    if(v->destroyed || v->trust<0 || community_source_suspicion(g,town)>=25) return "This market refuses business until trust is repaired.";
    int price=market_price(g,town,item,buy), held=market_held(g,item);
    if(buy) {
        if(market_stock(g,town,item)<1) return good->role==IMPORT_GOOD ? "Sold out. Awaiting a trade shipment." : "Sold out.";
        if(g->hero.coins<price) return "Not enough mon.";
        if(held>=(raw_good(item)?99:9)) return "Your satchel is full.";
    } else {
        int stock=market_raw_stock(g,town,good);
        if(held<1) return "Nothing in your bag.";
        if(market_purse(g,town)<price) return "Merchant cannot afford this.";
        if(stock>=MARKET_CAP) return "Merchant stock is full.";
    }
    return NULL;
}
bool market_trade(Game *g, int town, TradeItem item, bool buy) {
    const char *blocked=market_block(g,town,item,buy);
    if(blocked){game_notice(g,blocked);return false;}
    Town *v=market_current(g,town);
    Hero *h=&g->hero;
    int *inv=item == TRADE_RICE ? &h->rice : item == TRADE_INK ? &h->pots :
                                     &h->materials[trade_material[item]];
    int price=market_price(g,town,item,buy);
    int delta = buy ? 1 : -1;
    *inv += delta;
    v->market_stock[item] = (uint8_t)(v->market_stock[item]-delta);
    h->coins -= price*delta;
    v->market_purse += price*delta;
    if (food_good(item)) v->food -= delta;
    if (item==TRADE_TOOLS) v->tools -= delta;
    if (buy)
        deeds_note(g, DEED_EVENT_PURCHASE, item);
    char message[96];
    snprintf(message,sizeof message,"%s %s for %d mon.",buy ? "Bought" : "Sold",market_item_name(item),price);
    game_notice(g,message);
    return true;
}
int market_incoming(const Game *g,int town,TradeItem item) {
    int n=0;
    if((unsigned)item>=TRADE_COUNT)return 0;
    for(int i=0;i<MAX_CARAVANS;i++){
        const Caravan *c=&g->caravans[i];
        if(!c->active||c->to!=town)continue;
        n+=g->market_cargo[i][item];
        if(food_good(item))n+=c->food;
        else if(item==TRADE_TOOLS)n+=c->tools;
    }
    return n;
}
const char *market_supply(const Game *g,int town,TradeItem item) {
    const TradeGood *good=trade_good(town,item);
    if(!good)return "";
    if(g->towns[town].destroyed)return "Market ruined";
    if(good->role!=IMPORT_GOOD)return g->towns[town].hunger?"Production disrupted by hunger":"Local seasonal production";
    if(market_incoming(g,town,item))return "Cargo already on the road";
    if(food_good(item)||item==TRADE_TOOLS)return "Supplied by the civic trade routes";
    for(int from=0;from<TOWN_COUNT;from++){
        const TradeGood *source=trade_good(from,item);
        if(from!=town&&source&&source->role==EXPORT_GOOD&&!g->towns[from].destroyed&&!g->border_war[from][town])
            return "Waiting for a regional exporter";
    }
    return "No open supplier route";
}
void market_cargo_loss(Game *g,int slot,bool partial) {
    for(int k=0;k<TRADE_COUNT;k++)g->market_cargo[slot][k]=partial?g->market_cargo[slot][k]/2:0;
}
/* Ship only a depleted import's exact material, from an exporter with
   surplus on its own shelf. Two departures per civic turn bound the work. */
void market_dispatch(Game *g) {
    int departures=0;
    for(int to=0;to<TOWN_COUNT&&departures<2;to++){
        if(g->towns[to].destroyed)continue;
        market_current(g,to);
        for(int k=0;k<7&&market_goods[to][k].stock&&departures<2;k++){
            const TradeGood *good=&market_goods[to][k];
            TradeItem item=good->item;
            if(good->role!=IMPORT_GOOD||food_good(item)||item==TRADE_TOOLS)continue;
            int need=good->stock-market_stock(g,to,item)-market_incoming(g,to,item);
            if(need<=0)continue;
            int from=-1;float best=1e9f;
            for(int j=0;j<TOWN_COUNT;j++){
                const TradeGood *source=trade_good(j,item);
                if(j==to||!source||source->role!=EXPORT_GOOD||g->towns[j].destroyed||
                   g->towns[j].hunger||g->border_war[j][to]||market_stock(g,j,item)<=2)continue;
                float d=xzdist(town_defs[j].pos,town_defs[to].pos);
                if(d<best){best=d;from=j;}
            }
            if(from<0)continue;
            int n=(int)fminf(need,market_stock(g,from,item)-2);
            if(n<=0||!community_caravan_ship(g,from,to,0,0,0,0))continue;
            for(int i=0;i<MAX_CARAVANS;i++){
                Caravan *c=&g->caravans[i];
                if(c->active&&c->from==from&&c->to==to&&c->progress<.02f){
                    g->market_cargo[i][item]+=n;
                    market_current(g,from)->market_stock[item]-=n;
                    departures++;break;
                }
            }
        }
    }
}
static void restock_caravan(Game *g,int slot) {
    const Caravan *c=&g->caravans[slot];
    Town *v=market_current(g,c->to);
    int food=c->food, delivered=c->food+c->tools;
    for(int k=0;k<7&&market_goods[c->to][k].stock;k++){
        const TradeGood *good=&market_goods[c->to][k];
        TradeItem item=good->item;
        if(good->role!=IMPORT_GOOD)continue;
        int units=g->market_cargo[slot][item];
        if(food_good(item)){int n=(int)fminf(food,MARKET_CAP-v->market_stock[item]);units+=n;food-=n;}
        if(item==TRADE_TOOLS)units+=c->tools;
        v->market_stock[item]=(uint8_t)fminf(MARKET_CAP,v->market_stock[item]+units);
        delivered+=g->market_cargo[slot][item];
    }
    v->market_purse+=(int)fminf(18,delivered);
    market_cargo_loss(g,slot,false);
}
const char *faith_name(int town) {
    return town >= 0 && town < TOWN_COUNT ? gods[town] : "Unknown";
}
const char *faith_tradition(int town) {
    return town >= 0 && town < TOWN_COUNT ? traditions[town] : "Unknown";
}
bool faith_offer(Game *g, int t) {
    if (t < 0 || t >= TOWN_COUNT)
        return false;
    Town *v = &g->towns[t];
    if (v->destroyed || g->hero.coins < 3 || v->faith_ready > g->time) {
        game_notice(g, "An offering costs 3 mon; the shrine must be ready.");
        return false;
    }
    g->hero.coins -= 3;
    v->devotion++;
    v->trust++;
    v->faith_ready = g->time + 90;
    switch (t) {
    case 0:
        g->hero.ink = fminf(g->hero.max_ink, g->hero.ink + 2);
        break;
    case 1:
        g->hero.faith_trade_until = g->time + 90;
        break;
    case 2:
        g->hero.ward_until = g->time + 45;
        break;
    case 3:
        g->hero.hp = fminf(100, g->hero.hp + 20);
        break;
    case 4:
        if (g->hero.rice < 9)
            g->hero.rice++;
        break;
    case 5:
        if (g->hero.materials[IRON_SCALE] < 99)
            g->hero.materials[IRON_SCALE]++;
        if (g->hero.materials[FOLDED_PAPER] < 99)
            g->hero.materials[FOLDED_PAPER]++;
        break;
    }
    char msg[80];
    snprintf(msg, sizeof msg, "Offering accepted by %s.", faith_name(t));
    game_notice(g, msg);
    community_record(g, CIVIC_PLAYER, t, msg);
    return true;
}
void faith_follow(Game *g, int town) {
    if (town == -1) {
        g->hero.patron_faith = 0;
        game_notice(g,"You follow no patron.");
    } else if (valid_town(town) && !g->towns[town].destroyed) {
        g->hero.patron_faith = (uint8_t)(town+1);
        char text[96];
        snprintf(text,sizeof text,"You follow %s. Other shrines remain open.",faith_name(town));
        game_notice(g,text);
        community_record(g, CIVIC_PLAYER, town, text);
    }
}
void community_alarm(Game *g, int t) {
    if (t >= 0 && t < TOWN_COUNT) {
        g->towns[t].alarm_until = g->time + 50;
        g->towns[t].tension += 2;
    }
}
bool community_caravan_ship(Game *g, int from, int to, int food, int tools, int weapons,
                            int armor) {
    if (!community_town_ok(from) || !community_town_ok(to) || from == to ||
        food < 0 || tools < 0 || weapons < 0 || armor < 0 ||
        g->towns[from].destroyed || g->towns[to].destroyed || g->border_war[from][to])
        return false;
    for (int i = 0; i < MAX_CARAVANS; i++) {
        Caravan *c = &g->caravans[i];
        if (c->active && c->from == from && c->to == to && c->progress < .02f) {
            c->food += food;
            c->tools += tools;
            c->weapons += weapons;
            c->armor += armor;
            economy_sent(g,from,to,food,tools);
            return true;
        }
    }
    for (int i = 0; i < MAX_CARAVANS; i++)
        if (!g->caravans[i].active) {
            g->caravans[i] = (Caravan){.pos = land(g, town_defs[from].pos),
                                       .from = from,
                                       .to = to,
                                       .food = food,
                                       .tools = tools,
                                       .weapons = weapons,
                                       .armor = armor,
                                       .hp = 24,
                                       .active = true};
            market_cargo_loss(g,i,false);
            caravan_depart(g,i);
            economy_sent(g,from,to,food,tools);
            return true;
        }
    return false;
}
void community_deliver_cargo(Game *g) {
    for (int i = 0; i < MAX_CARAVANS; i++) {
        Caravan *c = &g->caravans[i];
        if (!c->active || !caravan_arrived(g,i))
            continue;
        c->active = false;
        if (c->hp <= 0 || g->towns[c->to].destroyed){economy_lost(g,c->from,c->to,c->food,c->tools);market_cargo_loss(g,i,false);continue;}
        Town *v = &g->towns[c->to];
        economy_received(g,c->from,c->to,c->food,c->tools);
        v->food += c->food;
        v->tools += c->tools;
        v->weapons += c->weapons;
        v->armor += c->armor;
        int goods=0;for(int k=0;k<TRADE_COUNT;k++)goods+=g->market_cargo[i][k];
        restock_caravan(g,i);
        if(g->journeys[i].moving){char message[96];snprintf(message,sizeof message,"%s delivered %d food, %d tools, %d goods to %s.",town_defs[c->from].name,c->food,c->tools,goods,town_defs[c->to].name);community_record(g,CIVIC_SHIPMENT,c->to,message);}

    }
}
void community_damage_caravan(Game *g, Caravan *c, float damage) {
    if (!c->active)
        return;
    c->hp -= damage;
    if (c->hp <= 0) {
        economy_lost(g,c->from,c->to,c->food,c->tools);
        market_cargo_loss(g,c-g->caravans,false);
        caravan_cancel(g,c-g->caravans);
        c->active = false;
        community_alarm(g, c->from);
        g->towns[c->from].trust -= 6;
        community_record(g, CIVIC_SHIPMENT, c->from, "A trade caravan was destroyed; supplies will not arrive.");
    }
}
static void recruit(Game *g, int town) {
    Vec3 p = town_defs[town].pos;
    float a = g->towns[town].army * 1.7f;
    p.x += cosf(a) * 12;
    p.z += sinf(a) * 12;
    Species s = town_defs[town].human ? HUMAN : FOX;
    Creature *c = game_spawn(g, s, land(g, p), false, true, town);
    if (!c)
        return;
    c->citizen = c->soldier = c->handborn = true;
    c->weapon = town == 5 ? 2 : town == 2 ? 1 : 0;
    c->armored = g->towns[town].armor > 0;
    c->role = g->towns[town].recruits % 24;
    c->last_chat_day = c->last_gift_day = -1;
    c->max_hp = c->hp = 28;
    g->towns[town].army++;
    g->towns[town].recruits++;
}
static void military_tick(Game *g) {
    static const int industry[] = {1, 2, 2, 1, 1, 4};
    for (int i = 0; i < TOWN_COUNT; i++) {
        Town *v = &g->towns[i];
        if (v->destroyed) {
            v->army = 0;
            continue;
        }
        int capacity = v->population / 4;
        if (capacity > 12)
            capacity = 12;
        int upkeep = (v->army + 6) / 7;
        bool hungry = v->hunger >= CIVIC_FAMINE || v->food < upkeep;
        if (!hungry)
            v->food -= upkeep;
        int forge = v->tools > 3 ? industry[i] : 0;
        if (forge > v->tools - 2)
            forge = v->tools - 2;
        if (forge > 0 && !hungry) {
            v->tools -= forge;
            v->weapons += forge * 2;
            v->armor += forge;
            if (v->weapons > 60)
                v->weapons = 60;
            if (v->armor > 60)
                v->armor = 60;
        }
        if (v->army < capacity && v->army < v->weapons && !hungry)
            recruit(g, i);
        else if (v->army > 0 && (hungry || v->army > capacity)) {
            for (int k = 0; k < g->creature_count; k++) {
                Creature *c = &g->creatures[k];
                if (c->alive && c->soldier && c->town == i) {
                    c->alive = false;
                    v->army--;
                    v->desertions++;
                    break;
                }
            }
        }
    }
    static const int routes[][4] = {{5, 4, 2, 1}, {5, 3, 2, 1}, {2, 0, 0, 1}, {1, 0, 1, 0}};
    for (int k = 0; k < 4; k++) {
        int a = routes[k][0], b = routes[k][1], w = routes[k][2], r = routes[k][3];
        Town *v = &g->towns[a];
        if (!v->destroyed && !g->towns[b].destroyed && v->weapons >= v->army + 2 + w &&
            v->armor >= v->army + 2 + r && community_caravan_ship(g, a, b, 0, 0, w, r)) {
            v->weapons -= w;
            v->armor -= r;
        }
    }
}
/* Original military.lisp equipment shipments arrive one civic turn later.
 * The roster is independent of the finite visible actor pool. */
typedef struct {uint8_t from,to,armor,quota;} MilitaryRoute;
static const MilitaryRoute military_routes[6]={
    {5,4,0,2},{5,4,1,1},{5,3,0,2},{5,3,1,1},{2,0,1,1},{1,0,0,1}
};
static bool reference_closed(const Game *g,int town){
    return g->towns[town].destroyed||g->towns[town].population<=0;
}
static void reference_military_tick(Game *g){
    static const int output[]={1,2,2,1,1,4};
    for(int i=0;i<6;i++){
        const MilitaryRoute *r=&military_routes[i];Town *to=&g->towns[r->to];
        if(!reference_closed(g,r->to)){
            if(r->armor)to->armor+=g->military_pending[i];
            else to->weapons+=g->military_pending[i];
        }
        g->military_pending[i]=0;
    }
    for(int i=0;i<TOWN_COUNT;i++){
        Town *v=&g->towns[i];bool closed=reference_closed(g,i);
        int capacity=v->population/4;if(capacity>20)capacity=20;
        int upkeep=(v->army+6)/7;
        bool hungry=closed||v->hunger>=12||v->food<upkeep;
        int forged=hungry?0:(int)fminf(output[i],fmaxf(0,v->tools-2));
        if(!closed)v->food=(int)clampf(v->food-upkeep,0,community_food_storage(g,i));
        if(forged){
            v->tools-=forged;v->weapons=(int)fminf(60,v->weapons+2*forged);
            v->armor=(int)fminf(60,v->armor+forged);
        }
        if(hungry||v->army>capacity){
            if(v->army>0){v->army-=(int)fminf(v->army,closed?3:1);v->desertions++;}
        }else if(v->army<capacity&&v->army<v->weapons){
            v->army++;v->recruits++;
            for(int j=0;j<10;j++)if(g->source_soldier_damage[i][j]>=8){g->source_soldier_damage[i][j]=0;break;}
        }
    }
    for(int i=0;i<6;i++){
        const MilitaryRoute *r=&military_routes[i];Town *v=&g->towns[r->from];
        if(reference_closed(g,r->from)||reference_closed(g,r->to))continue;
        int *stock=r->armor?&v->armor:&v->weapons;
        int n=(int)clampf(*stock-v->army-2,0,r->quota);
        *stock-=n;g->military_pending[i]=(uint8_t)n;
    }
}
static void reference_soldiers(Game *g){
    for(int t=0;t<TOWN_COUNT;t++){
        Town *v=&g->towns[t];int count=reference_closed(g,t)?0:(int)clampf(v->army,0,10);
        bool present[10]={0};
        for(int i=0;i<g->creature_count;i++){
            Creature *c=&g->creatures[i];
            if(!c->alive||!c->soldier||c->town!=t)continue;
            if(c->role<0||c->role>=count||g->source_soldier_damage[t][c->role]>=8||present[c->role]){
                if(c->role>=0&&c->role<10&&!present[c->role])military_guard_capture(g,c);
                c->alive=false;continue;
            }
            present[c->role]=true;c->armored=c->role<v->armor;
        }
        for(int role=0;role<count;role++)if(!present[role]&&g->source_soldier_damage[t][role]<8){
            float x=(role%2?1.f:-1.f)*(role<4?3.9f:8.5f);
            float z=-47.f+3.4f*(role/2);
            Creature *c=game_spawn_existing(g,town_defs[t].human?HUMAN:FOX,
                                   land(g,village_world(t,x,z)),false,true,t);
            if(!c)break;
            c->citizen=c->soldier=c->handborn=true;c->role=role;
            c->weapon=t==5?2:t==2?1:0;c->armored=role<v->armor;
            c->max_hp=32;c->hp=32-4*g->source_soldier_damage[t][role];c->last_chat_day=c->last_gift_day=-1;
            military_guard_restore(g,c);
        }
    }
}
/* The historic byte fields stay at their original save offsets. Large
 * imported stocks are continued in an appended ledger without truncation. */
uint32_t community_artifact_stock(const Game *g,int t,bool seals){
    if(t<0||t>=TOWN_COUNT)return 0;
    const ArtifactWorkshop *a=&g->towns[t].artifacts;
    return seals?(uint32_t)a->seals+g->artifact_seals_overflow[t]:
                 (uint32_t)a->parts+g->artifact_parts_overflow[t];
}
static void reference_artifact_set(Game *g,int t,bool seals,uint32_t n){
    ArtifactWorkshop *a=&g->towns[t].artifacts;
    uint8_t *low=seals?&a->seals:&a->parts;
    uint32_t *high=seals?&g->artifact_seals_overflow[t]:&g->artifact_parts_overflow[t];
    *low=(uint8_t)(n>255?255:n);*high=n-*low;
}
static bool workshop_open(const Game *g, int t) {
    if (!community_town_ok(t) || g->towns[t].destroyed || g->towns[t].population <= 0)
        return false;
    if(g->terrain->reference_grid)return town_defs[t].human&&g->civic_workbenches[t]==1;
    for (int i = 0; i < g->building_count; ++i) {
        const Building *b = &g->buildings[i];
        if (b->town == t && b->role == WORKSHOP && b->built && b->hp > 0)
            return true;
    }
    return false;
}
bool community_artifact_powered(const Game *g, int t) {
    return workshop_open(g,t)&&(g->towns[t].artifacts.live_until>g->time||
           (g->terrain->reference_grid&&community_artifact_stock(g,t,true)>0));
}
/* Source frontier.lisp: a real sealed artifact on a cabinet, with
   driven gear, belt, spindle, charge core and three instrument lights.
   Its appearance follows the exact existing economy state. */
static const Building *artifact_workshop(const Game *g,int town){
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];
        if(b->town==town&&b->role==WORKSHOP&&b->built&&b->hp>0)return b;
    }
    return NULL;
}
Vec3 community_artifact_position(const Game *g,int town){
    if(g->terrain->reference_grid)return workshop_open(g,town)?
        land(g,village_world(town,13.f,3.8f)):V3(0,0,0);
    const Building *b=artifact_workshop(g,town);
    if(!b)return V3(0,0,0);
    ModelRoot r={b->pos,b->yaw,1};
    Vec3 p=model_point(r,V3(b->width*.31f,0,b->length*.5f+1.25f));
    p.y=terrain_height(g->terrain,p.x,p.z);return p;
}
int community_near_artifact(const Game *g,float reach){
    int best=-1;
    for(int i=0;i<TOWN_COUNT;i++){
        if(!town_defs[i].human||!workshop_open(g,i))continue;
        float d=xzdist(g->hero.body.pos,community_artifact_position(g,i));
        if(d<reach){reach=d;best=i;}
    }
    return best;
}
void community_artifact_draw(Mesh *mesh,const Game *g,Vec3 focus,float range){
    for(int town=0;town<TOWN_COUNT;town++){
        if(!town_defs[town].human||g->towns[town].destroyed)continue;
        if(!workshop_open(g,town))continue;
        const Building *b=artifact_workshop(g,town);
        Vec3 p=community_artifact_position(g,town);float distance=xzdist(p,focus);
        if(distance>range)continue;
        ModelRoot root={p,g->terrain->reference_grid?village_yaw(town):b->yaw,1};
        const Color wood=RGB(.50f,.31f,.18f),iron=RGB(.24f,.27f,.29f),brass=RGB(.72f,.54f,.30f);
        bool powered=community_artifact_powered(g,town);
        Color core=powered?RGB(.42f,.83f,.76f):RGB(.28f,.32f,.33f);
        PART_BOX(V3(0,.13f,0),V3(1,.13f,.45f),wood);
        PART_BOX(V3(0,.56f,0),V3(.90f,.36f,.37f),wood);
        PART_BOX(V3(0,.95f,0),V3(1.02f,.07f,.43f),brass);
        BONE(V3(-.65f,.94f,0),V3(-.65f,1.75f,0),.055f,.055f,iron);
        PART_BOX(V3(-.18f,1.69f,0),V3(.54f,.055f,.08f),iron);
        BONE(V3(.26f,1,0),V3(.26f,1.07f,0),.24f,.24f,brass);
        size_t start=mesh->count;
        ELLIPSOID(V3(.26f,1.24f,0),V3(.18f,.24f,.18f),16,core);
        LeafSurface glaze=*leaf_surface_preset("jade");glaze.emission=powered?.95f:0;
        mesh_surface_range(mesh,start,&glaze,false);mesh_retain_color(mesh,start,1);
        float turn=powered?g->time*3.6f:0;
        precision_gear_part(mesh,root,V3(-.45f,.57f,.41f),.34f,0,0,turn,distance>18,iron);
        ELLIPSOID(V3(-.45f,.57f,.45f),V3(.08f,.08f,.08f),12,brass);
        for(int i=0;i<4;i++){
            float a=turn+i*LEAF_PI*.5f;
            BONE(V3(-.45f,.57f,.44f),V3(-.45f+.26f*cosf(a),.57f+.26f*sinf(a),.44f),.022f,.022f,iron);
        }
        PART_BOX(V3(0,.51f,.40f),V3(.31f,.045f,.035f),RGB(.18f,.13f,.11f));
        PART_BOX(V3(.47f,.57f,.39f),V3(.23f,.14f,.025f),iron);
        for(int i=0;i<3;i++){
            size_t light=mesh->count;
            ELLIPSOID(V3(.33f+i*.14f,.57f,.43f),V3(.038f,.038f,.022f),10,powered?core:brass);
            mesh_surface_range(mesh,light,&glaze,false);
        }
    }
}
static bool artifact_operate(Game *g, int t) {
    if(g->terrain->reference_grid){
        if(!workshop_open(g,t)||!community_artifact_stock(g,t,true))return false;
        ArtifactWorkshop *a=&g->towns[t].artifacts;
        reference_artifact_set(g,t,true,community_artifact_stock(g,t,true)-1);
        a->used++;
        if(g->towns[t].tools<60)g->towns[t].tools++;
        a->live_until=g->time+20.f;return true;
    }
    if (!workshop_open(g, t) || !town_defs[t].human || g->towns[t].tools >= 60)
        return false;
    ArtifactWorkshop *a = &g->towns[t].artifacts;
    if (!a->seals || a->live_until > g->time)
        return false;
    --a->seals;
    ++a->used;
    ++g->towns[t].tools;
    a->live_until = g->time + 19.9f;
    return true;
}
bool community_artifact_operate(Game *g, int t) {
    bool ok = artifact_operate(g, t);
    if (ok) {
        community_record(g, CIVIC_PLAYER, t, "The Wanderer powered a workshop with a purchased seal.");
        game_notice(g, "Imported seal spent: the workshop gained one tool.");
    } else {
        game_notice(g, "Operation needs an intact human workshop, a spare seal, and room for tools.");
    }
    return ok;
}
static void artifact_tick(Game *g) {
    /* Cargo committed last turn either arrives intact or is lost with the recipient. */
    for (int i = 0; i < BORDER_FRONT_COUNT; ++i) {
        const FrontDef *f = &fronts[i];
        BorderFront *front = &g->polity.fronts[i];
        int n = front->cargo;
        if (n) {
            ArtifactWorkshop *a = &g->towns[f->animal].artifacts;
            ArtifactWorkshop *h = &g->towns[f->human].artifacts;
            if (!g->towns[f->animal].destroyed) {
                int delivered = (int)fminf(n, ARTIFACT_CAP - a->parts);
                a->parts += delivered;
                a->imported += delivered;
            }
            if (!g->towns[f->human].destroyed) {
                int delivered = (int)fminf(n, ARTIFACT_CAP - h->seals);
                h->seals += delivered;
                h->imported += delivered;
            }
            front->cargo = 0;
        }
    }
    for (int t = 0; t < TOWN_COUNT; ++t) {
        Town *v = &g->towns[t];
        ArtifactWorkshop *a = &v->artifacts;
        if (v->destroyed) {
            a->parts = a->seals = 0;
            a->live_until = 0;
        } else if (v->hunger < 12 && workshop_open(g, t)) {
            if (town_defs[t].human) {
                a->parts += (int)fminf(3, ARTIFACT_CAP - a->parts);
                artifact_operate(g, t);
            } else {
                int made = (int)fminf(2, fminf(a->parts, ARTIFACT_CAP - a->seals));
                a->parts -= made;
                a->seals += made;
                a->made += made;
            }
        }
    }
    for (int i = 0; i < BORDER_FRONT_COUNT; ++i) {
        const FrontDef *f = &fronts[i];
        if (!workshop_open(g, f->animal) || !workshop_open(g, f->human) ||
            g->border_war[f->animal][f->human])
            continue;
        ArtifactWorkshop *a = &g->towns[f->animal].artifacts;
        ArtifactWorkshop *h = &g->towns[f->human].artifacts;
        int n = (int)fminf(2, fminf((int)a->seals - 1, (int)h->parts - 1));
        n = (int)fminf(n, fminf(ARTIFACT_CAP - a->parts, ARTIFACT_CAP - h->seals));
        if (n <= 0)
            continue;
        if (!h->exported) {
            char text[96];
            snprintf(text, sizeof text, "%s and %s exchanged mechanisms and seals.",
                     town_defs[f->human].name, town_defs[f->animal].name);
            community_record(g, CIVIC_SHIPMENT, f->human, text);
        }
        a->seals -= n;
        h->parts -= n;
        a->exported += n;
        h->exported += n;
        g->polity.fronts[i].cargo = (uint8_t)n;
    }
}
static void reference_artifact_tick(Game *g){
    /* Paired cargo field already preserves both directions by corridor. */
    for(int i=0;i<BORDER_FRONT_COUNT;i++){
        const FrontDef *f=&fronts[i];int n=g->polity.fronts[i].cargo;
        if(!n)continue;
        if(!reference_closed(g,f->animal)){
            reference_artifact_set(g,f->animal,false,community_artifact_stock(g,f->animal,false)+n);
            g->towns[f->animal].artifacts.imported+=n;
        }
        if(!reference_closed(g,f->human)){
            reference_artifact_set(g,f->human,true,community_artifact_stock(g,f->human,true)+n);
            g->towns[f->human].artifacts.imported+=n;
        }
        g->polity.fronts[i].cargo=0;
    }
    for(int t=0;t<TOWN_COUNT;t++){
        Town *v=&g->towns[t];ArtifactWorkshop *a=&v->artifacts;
        uint32_t parts=community_artifact_stock(g,t,false),seals=community_artifact_stock(g,t,true);
        if(reference_closed(g,t)){
            reference_artifact_set(g,t,false,0);reference_artifact_set(g,t,true,0);
        }else if(v->hunger<12){
            if(town_defs[t].human){
                unsigned n=parts<40?(40-parts<3?40-parts:3):0;
                reference_artifact_set(g,t,false,parts+n);
                artifact_operate(g,t);
            }else{
                unsigned n=seals<40?40-seals:0;if(n>2)n=2;if(n>parts)n=parts;
                reference_artifact_set(g,t,false,parts-n);
                reference_artifact_set(g,t,true,seals+n);a->made+=n;
            }
        }
    }
    for(int i=0;i<BORDER_FRONT_COUNT;i++){
        const FrontDef *f=&fronts[i];int animal=f->animal,human=f->human;
        if(reference_closed(g,animal)||reference_closed(g,human)||g->border_war[animal][human]||
           g->polity.fronts[i].phase==FRONT_SKIRMISH)continue;
        uint32_t seals=community_artifact_stock(g,animal,true),parts=community_artifact_stock(g,human,false);
        if(seals<=1||parts<=1)continue;
        unsigned n=2;if(n>seals-1)n=seals-1;if(n>parts-1)n=parts-1;
        reference_artifact_set(g,animal,true,seals-n);reference_artifact_set(g,human,false,parts-n);
        g->towns[animal].artifacts.exported+=n;g->towns[human].artifacts.exported+=n;
        g->polity.fronts[i].cargo=(uint8_t)n;
    }
}
const char *community_front_name(int i) {
    return front_def(i) ? fronts[i].name : "Unknown march";
}
const char *community_front_phase(const Game *g, int i) {
    static const char *const phase[] = {"Standoff", "Skirmish", "Withdrawal", "Truce"};
    if (!front_def(i) || g->polity.fronts[i].phase > FRONT_TRUCE)
        return "Unknown";
    return phase[g->polity.fronts[i].phase];
}
void community_front_towns(int i, int *animal, int *human) {
    const FrontDef *f = front_def(i);
    if (animal) *animal = f ? f->animal : -1;
    if (human) *human = f ? f->human : -1;
}
Vec3 community_front_position(const Game *g, int i) {
    const FrontDef *f = front_def(i);
    return f ? land(g, V3(f->x, 0, f->z)) : V3(0, 0, 0);
}
static bool world_has_fronts(const Game *g) {
    return g->mode == STORY || g->mode == SANDBOX;
}
int community_near_front(const Game *g, float reach) {
    if (!world_has_fronts(g))
        return -1;
    int best = -1;
    for (int i = 0; i < BORDER_FRONT_COUNT; ++i) {
        float d = xzdist(community_front_position(g, i), g->hero.body.pos);
        if (d < reach) {
            best = i;
            reach = d;
        }
    }
    return best;
}
static void border_phase(Game *g, int i, FrontPhase phase) {
    BorderFront *b = &g->polity.fronts[i];
    const FrontDef *f = &fronts[i];
    g->border_war[f->animal][f->human] = g->border_war[f->human][f->animal] =
        phase == FRONT_SKIRMISH;
    if (b->phase == phase)
        return;
    b->phase = phase;
    if(g->terrain->reference_grid)return; /* Source records the transition after the skirmish. */
    char text[96];
    snprintf(text, sizeof text, "%s: %s.", f->name, community_front_phase(g, i));
    community_record(g, CIVIC_CONFLICT, f->animal, text);
}
bool community_front_aid(Game *g, int i, bool human) {
    const FrontDef *f = front_def(i);
    if (!world_has_fronts(g) || !f)
        return false;
    int target = human ? f->human : f->animal;
    int opposed = human ? f->animal : f->human;
    Town *v = &g->towns[target];
    if (v->destroyed || (g->terrain->reference_grid&&!v->population)||g->hero.coins < 8) {
        game_notice(g, "Aid requires an inhabited camp and 8 mon.");
        return false;
    }
    g->hero.coins -= 8;
    v->food += 4;
    if(g->terrain->reference_grid)v->food=(int)fminf(v->food,community_food_storage(g,target));
    v->weapons += 2;
    if(g->terrain->reference_grid){community_source_reputation(g,target,5);community_source_reputation(g,opposed,-3);}
    else{trust(v,5);trust(&g->towns[opposed],-3);}
    g->polity.allegiance = human ? 1 : -1;
    char text[96];
    snprintf(text, sizeof text, "The Wanderer supplied %s at %s.", town_defs[target].name, f->name);
    if(g->terrain->reference_grid){
        snprintf(text,sizeof text,"You supplied %s's border company.",town_defs[target].name);
        chronicle_border_player(g,target,i,false,text);
        community_record_internal(g,CIVIC_PLAYER,target,text,false,true);
    }else community_record(g,CIVIC_PLAYER,target,text);
    game_notice(g, text);
    return true;
}
bool community_front_negotiate(Game *g, int i) {
    const FrontDef *f = front_def(i);
    if (!world_has_fronts(g) || !f)
        return false;
    if (g->towns[f->animal].destroyed || g->towns[f->human].destroyed ||
        (g->terrain->reference_grid&&(!g->towns[f->animal].population||!g->towns[f->human].population))||
        g->towns[f->animal].trust < 10 || g->towns[f->human].trust < 10 || g->hero.coins < 5) {
        game_notice(g, "An armistice needs 5 mon and at least +10 trust from both villages.");
        return false;
    }
    BorderFront *b = &g->polity.fronts[i];
    if(!g->terrain->reference_grid&&b->truce>=6){
        game_notice(g, "The companies have already accepted your armistice.");
        return false;
    }
    g->hero.coins -= 5;
    b->truce = 6;
    b->tension = (uint8_t)fmaxf(12, (int)b->tension - 25);
    g->polity.allegiance = 0;
    border_phase(g, i, FRONT_TRUCE);
    if(g->terrain->reference_grid){
        char text[144];snprintf(text,sizeof text,"The Wanderer negotiated an armistice between %s and %s.",
            town_defs[f->animal].name,town_defs[f->human].name);
        chronicle_border_player(g,f->animal,i,true,text);
        community_record_internal(g,CIVIC_PLAYER,f->animal,"Negotiated a temporary armistice.",false,true);
    }else community_record(g, CIVIC_PLAYER, f->animal, "The Wanderer negotiated a temporary armistice.");
    game_notice(g, "Both companies accept your temporary armistice.");
    return true;
}
static float supply_power(const Town *v) {
    return v->army + .25f * fminf(v->army, v->weapons) + .15f * fminf(v->army, v->armor) +
           .06f * v->food - .20f * v->hunger;
}
static unsigned border_losses(Game *g, int t, unsigned count) {
    Town *v = &g->towns[t];
    unsigned lost = 0;
    if(g->terrain->reference_grid){
        unsigned actual=(unsigned)fminf(count,fmaxf(0,v->army));
        v->army-=actual;v->population=(int)fmaxf(0,v->population-(int)actual);
        v->casualties+=actual;g->economy[t].deaths+=actual;
        life_remove_people(g,t,0,(int)actual);
        return actual;
    }
    for (int i = 0; i < g->creature_count && lost < count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->soldier && c->town == t) {
            c->alive = false;
            ++lost;
        }
    }
    v->army = (int)fmaxf(0, v->army - (int)lost);
    v->population = (int)fmaxf(0, v->population - (int)lost);
    life_remove_people(g,t,0,(int)lost);
    v->casualties += (int)lost;
    return lost;
}
static void border_tick(Game *g) {
    for (int i = 0; i < BORDER_FRONT_COUNT; ++i) {
        const FrontDef *f = &fronts[i];
        BorderFront *b = &g->polity.fronts[i];
        Town *a = &g->towns[f->animal], *h = &g->towns[f->human];
        float ap = supply_power(a), hp = supply_power(h);
        ++b->turn;
        bool ref=g->terrain->reference_grid;FrontPhase before=(FrontPhase)b->phase;
        if (a->destroyed || h->destroyed || (ref&&(!a->population||!h->population))) {
            border_phase(g, i, FRONT_WITHDRAWAL);
        } else if (b->truce) {
            --b->truce;
            b->tension = (uint8_t)fmaxf(12, (int)b->tension - 3);
            border_phase(g, i, FRONT_TRUCE);
        } else if ((!ref&&(!a->army||!h->army)) || ap < 4 || hp < 4) {
            b->tension = (uint8_t)fmaxf(12, (int)b->tension - 4);
            border_phase(g, i, FRONT_WITHDRAWAL);
        } else {
            int pressure = (a->food < 10 ? 2 : 0) + (h->food < 10 ? 2 : 0);
            int accord = ref?0:(a->accord + h->accord) / 6;
            b->tension = (uint8_t)clampf(b->tension + pressure + 2 * (b->turn % 2 == 0) - accord, 12, 100);
            border_phase(g, i, b->tension >= 65 ? FRONT_SKIRMISH : FRONT_STANDOFF);
            if (b->phase == FRONT_SKIRMISH && b->turn % 3 == 0) {
                unsigned requested_a=ap<hp?2:1,requested_h=ap>hp?2:1;
                unsigned al=border_losses(g,f->animal,requested_a);
                unsigned hl=border_losses(g,f->human,requested_h);
                if(ref){al=requested_a;hl=requested_h;}
                a->food = ref?(int)clampf(a->food-2,0,community_food_storage(g,f->animal)):(int)fmaxf(0,a->food-2);
                h->food = ref?(int)clampf(h->food-2,0,community_food_storage(g,f->human)):(int)fmaxf(0,h->food-2);
                b->animal_losses += al;
                b->human_losses += hl;
                b->control = (int8_t)clampf(b->control + (ref?(ap>hp?1:-1):(ap>hp)-(hp>ap)), -3, 3);
                b->tension -= 8;
                char text[96];
                snprintf(text, sizeof text, "%s skirmish: %s lost %u; %s lost %u.",
                         f->name, town_defs[f->animal].name, al, town_defs[f->human].name, hl);
                if(ref){
                    static const char *const ids[]={"ORCHARD-MARCH","REED-MARCH","FORGE-MARCH"};
                    char source_text[144];snprintf(source_text,sizeof source_text,"Skirmish at %s: %s lost %u troops; %s lost %u.",
                        ids[i],town_defs[f->animal].name,al,town_defs[f->human].name,hl);
                    chronicle_border_war(g,f->animal,f->human,i,4,source_text,false);
                    community_record_internal(g,CIVIC_CONFLICT,f->animal,text,false,false);
                }else community_record(g, CIVIC_CONFLICT, f->animal, text);
                if (b->turn % 9 == 0)
                    b->truce = 3;
            }
        }
        if(ref&&before!=b->phase){
            static const char *const titles[]={"Orchard-March","Reed-March","Forge-March"};
            static const char *const phases[]={"STANDOFF","SKIRMISH","WITHDRAWAL","TRUCE"};
            char text[96];snprintf(text,sizeof text,"Border %s: %s.",titles[i],phases[b->phase]);
            chronicle_border_war(g,f->animal,f->human,i,b->phase,text,true);
            community_record_internal(g,CIVIC_CONFLICT,f->animal,text,false,true);
        }
    }
}
void community_front_draw(Mesh *m, const Game *g, Vec3 focus, float range) {
    if(!world_has_fronts(g))return;
    for(int i=0;i<BORDER_FRONT_COUNT;i++)
        if(xzdist(community_front_position(g,i),focus)<=range)
            model_military_camp(m,g,i,focus);
}
typedef enum { TECH_FOOD, TECH_TOOLS, TECH_TRADE, TECH_STORAGE } TechnologyEffect;
typedef struct {
    const char *title;
    uint8_t population, wood, stone, tools;
    BuildingKind site;
    TechnologyEffect effect;
} TechnologyDef;
static const TechnologyDef first_tech[TOWN_COUNT] = {
    {"Blossom grafting", 17, 6, 4, 2, WORKSHOP, TECH_FOOD},
    {"Geared textile shuttle", 17, 7, 4, 2, WORKSHOP, TECH_TRADE},
    {"Water-driven tool lathe", 17, 6, 6, 2, WORKSHOP, TECH_TOOLS},
    {"Rune-guided irrigation", 17, 6, 5, 2, WORKSHOP, TECH_FOOD},
    {"Geared grain mill", 17, 7, 5, 2, WORKSHOP, TECH_FOOD},
    {"Glyph-bound forge jigs", 17, 5, 7, 2, WORKSHOP, TECH_TOOLS},
};
_Static_assert(TOWN_COUNT == sizeof(((PolityState *)0)->research) /
                            sizeof(((PolityState *)0)->research[0]), "Research mirrors towns.");
static TechnologyDef technology(int town, int index) {
    if (!index) return first_tech[town];
    return (TechnologyDef){town_defs[town].human ? "Vented granary bins" : "Preservation glyphs",
                           29, 9, 5, 3, STOREHOUSE, TECH_STORAGE};
}
static const Building *research_site(const Game *g, int town, BuildingKind role) {
    const Building *site=NULL;uint32_t order=UINT32_MAX;
    for (int i = 0; i < g->building_count; ++i) {
        const Building *b = &g->buildings[i];
        if (b->town != town || b->role != role || !b->built || b->hp <= 0)continue;
        if(!g->terrain->reference_grid)return b;
        uint32_t id=civic_source_building_id(g,i);
        if(!site||id<order){site=b;order=id;}
    }
    return site;
}
static bool technology_intact(const Game *g, int town, int index) {
    const CivicTechnology *tech = &g->polity.research[town].tech[index];
    /* A discovered method may have no physical prototype if the
       source yard search found no safe site. It remains known. */
    if(!tech->prototype)return g->terrain->reference_grid&&tech->completed;
    if(tech->prototype>g->object_count)return false;
    const WorldObject *p = &g->objects[tech->prototype - 1];
    return p->active && p->kind == OBJECT_INVENTION && (!g->terrain->reference_grid||p->integrity>0) && p->role == 224 + town * 2 + index;
}
static bool technology_active(const Game *g, int town, int index) {
    return community_town_ok(town) && !g->towns[town].destroyed &&
        (!g->terrain->reference_grid||g->towns[town].population>0)&&technology_intact(g, town, index) && research_site(g, town, technology(town,index).site);
}
unsigned community_food_storage(const Game *g, int town) {
    return technology_active(g,town,1) ? 260 : 200;
}
float community_food_factor(const Game *g, int town) {
    return technology_active(g,town,0) && first_tech[town].effect == TECH_FOOD ? 1.24f : 1;
}
int community_tool_bonus(const Game *g, int town) {
    return technology_active(g,town,0) && first_tech[town].effect == TECH_TOOLS ? 2 : 0;
}
int community_trade_bonus(const Game *g, int town) {
    return technology_active(g,town,0) && first_tech[town].effect == TECH_TRADE ? 3 : 0;
}
/* Research is attached to a saved person, not a slot in the rendered
 * actor pool. The preferred inventor may be off-screen indefinitely. */
static const Creature *researcher(const Game *g, int town, uint32_t seed, bool *working,
                                  Creature *snapshot,const ResidentLife **worker_life) {
    const Creature *best = NULL;
    *working=false;*worker_life=NULL;
    if(g->terrain->reference_grid){
        uint32_t order=UINT32_MAX;
        for(int i=0;i<g->creature_count;i++){
            const Creature *c=&g->creatures[i];const ResidentLife *life=life_record(g,c);
            if(!life||c->town!=town||c->job!=JOB_WORKSHOP||life->stage!=LIFE_ADULT||life->hunger>=7)continue;
            bool shift=resident_reference_activity(g,c,life)==1;
            if(c->seed==seed){*working=shift;*worker_life=life;return c;}
            uint32_t id=resident_reference_identity(g,c,life);
            if(!best||(shift&&!*working)||(shift==*working&&id<order)){
                best=c;*working=shift;order=id;*worker_life=life;
            }
        }
        for(int i=0;i<g->cold_count;i++){
            const ColdCitizen *p=&g->cold_people[i];const ResidentLife *life=&p->life;
            if(p->town!=town||p->job!=JOB_WORKSHOP||life->stage!=LIFE_ADULT||life->hunger>=7)continue;
            Creature c;if(!life_cold_snapshot(p,&c))continue;
            bool shift=resident_reference_activity(g,&c,life)==1;
            if(c.seed==seed){*snapshot=c;*working=shift;*worker_life=life;return snapshot;}
            uint32_t id=resident_reference_identity(g,&c,life);
            if(!best||(shift&&!*working)||(shift==*working&&id<order)){
                *snapshot=c;best=snapshot;*working=shift;order=id;*worker_life=life;
            }
        }
        return best;
    }
    for (int i = 0; i < g->creature_count; ++i) {
        const Creature *c = &g->creatures[i];
        if (!c->alive || !c->citizen || c->soldier || c->town != town || c->job != JOB_WORKSHOP)
            continue;
        float phase = fmodf(g->time + .8f * (c->seed % 7),120) / 120;
        bool on_shift = phase >= .22f && phase <= .72f && (phase <= .48f || phase >= .56f);
        if (!best || c->seed == seed || (on_shift && !*working)) {
            best = c;
            *working = on_shift;
            *worker_life=life_record(g,c);
        }
        if (c->seed == seed)
            break;
    }
    return best;
}
static bool prototype_clear(const Game *g, Vec3 q) {
    if (q.y < WATER_LEVEL + .25f)
        return false;
    for (int i = 0; i < g->building_count; ++i) {
        const Building *b = &g->buildings[i];
        if (circle_box(room_local(b,q),1.3f,V3(0,0,0),V3(b->width*.5f,0,b->length*.5f)))
            return false;
    }
    for (int i = 0; i < g->object_count; ++i)
        if (g->objects[i].active && xzdist(g->objects[i].body.pos,q) < 2.2f)
            return false;
    return fabsf(terrain_height(g->terrain, q.x+.9f,q.z)-q.y)
         + fabsf(terrain_height(g->terrain, q.x,q.z+.9f)-q.y) < .85f;
}
static uint8_t prototype_place(Game *g, const Building *site, int town, int index) {
    int slot = 0;
    while (slot < g->object_count && g->objects[slot].active)
        ++slot;
    if (slot >= MAX_OBJECTS)
        return 0;
    if(g->terrain->reference_grid){
        Vec3 q;if(!chronicle_reference_yard(g,site,&q))return 0;
        if(slot==g->object_count)g->object_count++;
        g->objects[slot]=(WorldObject){.body={.pos=q,.radius=.90f,.mass=20},.kind=OBJECT_INVENTION,
                                    .active=true,.integrity=24,.role=(uint8_t)(224+town*2+index)};
        g->source_object_ids[slot]=source_entity_create(g);
        return (uint8_t)(slot+1);
    }
    for (int i = 0; i < 16; ++i) {
        float a = LEAF_TAU * i / 16+(g->terrain->reference_grid?site->yaw:0);
        float r = fmaxf(site->width,site->length) / 2 + 2.7f;
        Vec3 q = land(g,vadd(site->pos,V3(sinf(a)*r,0,cosf(a)*r)));
        if (!prototype_clear(g,q)) continue;
        if (slot == g->object_count)
            ++g->object_count;
        g->objects[slot] = (WorldObject){
            .body = {.pos=q,.radius=.86f,.mass=20},
            .kind = OBJECT_INVENTION, .active = true,
            .integrity = 24, .role = (uint8_t)(224+town*2+index)
        };
        g->source_object_ids[slot]=source_entity_create(g);
        return (uint8_t)(slot+1);
    }
    return 0;
}
void community_research_status(const Game *g, int town, char *out, size_t size) {
    if (!community_town_ok(town)) {
        snprintf(out,size,"Unknown");
        return;
    }
    const TownResearch *r = &g->polity.research[town];
    if (g->towns[town].destroyed)
        snprintf(out,size,"Settlement closed");
    else if (r->project == 1 || r->project == 2)
        snprintf(out,size,"%s: %u/3 shifts",technology(town,r->project-1).title,
                 r->tech[r->project-1].work);
    else if (technology_active(g,town,1))
        snprintf(out,size,"%s and %s", technology(town,0).title,technology(town,1).title);
    else if (technology_active(g,town,0))
        snprintf(out,size,"%s", technology(town,0).title);
    else
        snprintf(out,size,"No invention yet");
}
static void research_tick(Game *g, int town) {
    Town *v = &g->towns[town];
    TownResearch *r = &g->polity.research[town];
    resources_town_tick(g,town);
    static const int milestone[3] = {14,36,72};
    static const char *const tier[3] = {"a village","a town","a city"};
    char event[96];
    for (int i = 0; i < 3; ++i)
        if (v->population >= milestone[i] && !(r->census & (1u<<i))) {
            r->census |= (uint8_t)(1u<<i);
            snprintf(event,sizeof event,"%s reached %d residents and became %s.",town_defs[town].name,
                     milestone[i],tier[i]);
            community_record(g,CIVIC_CENSUS,town,event);
        }
    int index = r->project ? r->project - 1 : technology_intact(g,town,0) ? 1 : 0;
    CivicTechnology *t = &r->tech[index];
    TechnologyDef def = technology(town,index);
    if (!r->project && technology_intact(g,town,index)) return;
    const Building *site = research_site(g,town,def.site);
    bool working;
    bool ref=g->terrain->reference_grid;
    Creature snapshot;const ResidentLife *worker_life;
    const Creature *worker = researcher(g,town,ref&&!r->project?0:t->researcher,&working,&snapshot,&worker_life);
    if ((ref&&reference_closed(g,town))||v->hunger || v->population < def.population || v->food < 3 + 2 * ((v->population + 5)/6) ||
        !site || !worker)
        return;
    if (!r->project) {
        if(r->wood<def.wood+(ref?5:0)||r->stone<def.stone+(ref?3:0)||v->tools<def.tools+(ref?1:0))return;
        r->wood -= def.wood;
        r->stone -= def.stone;
        v->tools -= def.tools;
        r->project = (uint8_t)(index+1);
        t->work = 0;
        t->researcher = worker->seed;
        snprintf(event,sizeof event,"%s began experiments into %s.",resident_name(worker),def.title);
        if(ref)chronicle_research_person(g,town,index,worker,worker_life,event);
        community_record(g,CIVIC_RESEARCH,town,event);
        return;
    }
    t->researcher = worker->seed;
    if (working && t->work < 3)
        ++t->work;
    if (t->work < 3) return;
    uint8_t slot = prototype_place(g,site,town,index);
    if(!slot&&!ref)return;
    t->prototype = slot;
    if(ref)snprintf(event,sizeof event,"%s of %s %s %s after 3 work shifts.",resident_name(worker),town_defs[town].name,
             t->completed?"rebuilt":"invented",def.title);
    else snprintf(event,sizeof event,"%s of %s %s %s.",resident_name(worker),town_defs[town].name,
             t->completed ? "rebuilt" : "invented",def.title);
    bool first=!t->completed;
    if (!t->completed) {
        ++v->inventions;
        t->inventor = worker->seed;
    }
    t->completed = true;
    r->project = 0;
    chronicle_invention_person(g,town,index,worker,worker_life,event,first);
    community_record(g,CIVIC_DISCOVERY,town,event);
}

void community_reference_research_step(Game *g,int town){
    if(community_town_ok(town))research_tick(g,town);
}
void community_reference_faction_turn(Game *g){
    reference_military_tick(g);
    reference_artifact_tick(g);
    border_tick(g);
    reference_soldiers(g);
}
void community_tick(Game *g) {
    bool ref=g->terrain->reference_grid;
    if(ref){community_reference_faction_turn(g);for(int t=0;t<TOWN_COUNT;t++)life_reference_outgoing(g,t);}
    for (int t = 0; t < TOWN_COUNT; t++) {
        Town *v = &g->towns[t];
        life_reconcile_town(g,t);
        if(v->destroyed){if(!ref)resources_town_tick(g,t);continue;}
        if (v->hunger > 2)
            v->tension += 2;
        else if (v->tension > 0)
            v->tension--;
        if(!ref)research_tick(g,t);
        heritage_production_tick(g,t);
    }
    if(!ref){border_tick(g);military_tick(g);artifact_tick(g);}

}
void community_step(Game *g, float dt) {
    if (g->mode != STORY && g->mode != SANDBOX)
        return;
    caravan_advance(g,dt);
    community_deliver_cargo(g);
    for (int k = 0; k < g->creature_count; k++) {
        Creature *c = &g->creatures[k];
        if (!c->alive || !c->soldier || c->town < 0)
            continue;
        Town *v = &g->towns[c->town];
        if(g->terrain->reference_grid)continue; /* Source soldier AI owns hostility and strike state. */
        c->hostile =
            g->mode == STORY && (v->trust < -24 || community_source_suspicion(g,c->town) >= 45 || v->alarm_until > g->time);
    }
}

/* Optional Covenant Threads: real places, renewed by trust, with stock mirrors. */
typedef enum {
    HERITAGE_SPRING, HERITAGE_LANTERN, HERITAGE_WATCH, HERITAGE_PRISM,
    HERITAGE_CUPS, HERITAGE_YARD, HERITAGE_BOATS, HERITAGE_ARCHIVE
} HeritageKind;
typedef struct {
    const char *title, *before, *after;
    float x, z, reach;
    uint8_t town;
    HeritageKind kind;
    TradeItem good;
} HeritageSite;
static const HeritageSite heritage_sites[] = {
    {"The Split Spring",
     "A round lantern hangs beside a human fence post. The people who felled the grove cut both names out of the spring marker.",
     "One shoot grows between post and stump. Repair does not require forgetting the injury.",
     -152,-87,2.1f,0,HERITAGE_SPRING,TRADE_COUNT},
    {"The Lantern Guild's Workbench",
     "The second stool has been empty since the spring dispute. A lamp made by only one village cannot weather the long winter.",
     "A finished blossom lantern hangs on the second hook, an invitation to a new apprentice.",
     13.5f,9.8f,1.8f,0,HERITAGE_LANTERN,TRADE_MOTH},
    {"The Watchkeeper's Empty Seat",
     "Two stools face a sighting instrument. The watchkeeper remembered the fox who saved his daughter, even when he could not write her name.",
     "A white reflector signals toward the orchard road. Both seats are ready for winter.",
     -248,224,2,2,HERITAGE_WATCH,TRADE_COUNT},
    {"The Two-Handed Observatory",
     "A carpenter's ruler fits the crescent slot in an owl's transit stand. Without green lantern dust, the prism reads gray sky.",
     "The prism carries white light again. The workshop can send its measurements to the caravans.",
     13.5f,9.8f,1.8f,2,HERITAGE_PRISM,TRADE_GLASS},
    {"The Two Cups at the Road Mark",
     "Two clay cups sit beside a dry trough and a burnt grain sack. The water oath was older than Sunreed's fear of magic.",
     "There is water again. A traveler can drink before being asked for a name.",
     229,230,2,1,HERITAGE_CUPS,TRADE_COUNT},
    {"The Caravan Compact's Repair Yard",
     "A spare wheel and burnt ledger share a bench. The Compact replaces axles, but no longer orders orchard lanterns.",
     "A lantern above the wheel marks a small trial exchange, not a treaty that erases everyone's fear.",
     13.5f,9.8f,1.8f,1,HERITAGE_YARD,TRADE_TOOLS},
    {"The Two Paper Boats",
     "Two children hid confiscated records in paper boats, one signed with a human initial and the other with an otter's mark.",
     "Blue ink shows through the folds. The names remain separate, but both boats point to the same shore.",
     312,-171,2.1f,3,HERITAGE_BOATS,TRADE_COUNT},
    {"The Reed Archive's Drying Rack",
     "Reed bundles hold paper over a wet tray. The fishers remember the human child who saved the ledger as carefully as the otter.",
     "Repaired reeds hold newly written promises beside surviving pages.",
     13.5f,9.8f,1.8f,3,HERITAGE_ARCHIVE,TRADE_FIBER},
};
_Static_assert(sizeof heritage_sites / sizeof *heritage_sites == HERITAGE_COUNT,"Heritage bits match sites");
static bool heritage_mode(const Game *g) { return g->mode == STORY || g->mode == SANDBOX; }
static bool heritage_restored(const Game *g, const HeritageSite *s) {
    return !g->towns[s->town].destroyed && g->towns[s->town].trust >= 20;
}
static Vec3 heritage_position(const Game *g, const HeritageSite *s) {
    if (s->good == TRADE_COUNT)
        return land(g,V3(s->x,0,s->z));
    Vec3 p = town_defs[s->town].pos;
    float a = atan2f(p.x,p.z);
    return land(g,vadd(p,rotate_y(V3(1.5f*s->x,0,1.5f*s->z),a)));
}
Vec3 heritage_site_position(const Game *g,int i) {
    return (unsigned)i<HERITAGE_COUNT ? heritage_position(g,&heritage_sites[i]) : V3(0,0,0);
}
Vec3 heritage_work_position(const Game *g,int i) {
    if ((unsigned)i>=HERITAGE_COUNT) return V3(0,0,0);
    const HeritageSite *s=&heritage_sites[i];
    Vec3 p=heritage_position(g,s);
    if (s->good==TRADE_COUNT) return p;
    Vec3 town=town_defs[s->town].pos;
    float a=atan2f(town.x,town.z);
    /* Original heritage-work-spot: 2.4 metres south in village local space. */
    return land(g,vadd(p,rotate_y(V3(0,0,-2.4f),a)));
}
int heritage_worker_index(const Game *g,int i) {
    if ((unsigned)i>=HERITAGE_COUNT || heritage_sites[i].good==TRADE_COUNT) return -1;
    for(int k=0;k<g->creature_count;k++)
        if(heritage_worker_site(&g->creatures[k])==i) return k;
    return -1;
}
bool heritage_attended(const Game *g,int i) {
    int k=heritage_worker_index(g,i);
    if(k<0) return false;
    const Creature *c=&g->creatures[k];
    if(g->towns[c->town].destroyed || c->hostile) return false;
    return xzdist(resident_destination(g,c),heritage_work_position(g,i))<.05f
        && xzdist(c->body.pos,heritage_site_position(g,i))<3.2f
        && hypotf(c->body.velocity.x,c->body.velocity.z)<.15f;
}
int heritage_stock(const Game *g,int i) {
    if((unsigned)i>=HERITAGE_COUNT || heritage_sites[i].good==TRADE_COUNT) return 0;
    const HeritageSite *s=&heritage_sites[i];
    return market_stock(g,s->town,s->good);
}
static void heritage_production_tick(Game *g,int town) {
    for(int i=0;i<HERITAGE_COUNT;i++) {
        const HeritageSite *s=&heritage_sites[i];
        if(s->town!=town || s->good==TRADE_COUNT || !heritage_attended(g,i))continue;
        Town *v=market_current(g,town);
        if(!v->hunger && v->market_stock[s->good]<MARKET_CAP) {
            ++v->market_stock[s->good];
            if(s->good==TRADE_TOOLS&&v->tools<60)++v->tools;
        }
    }
}
const char *heritage_title(int i) {
    return (unsigned)i < HERITAGE_COUNT ? heritage_sites[i].title : "";
}
const char *heritage_text(const Game *g, int i) {
    if ((unsigned)i >= HERITAGE_COUNT)
        return "";
    const HeritageSite *s = &heritage_sites[i];
    return heritage_restored(g,s) ? s->after : s->before;
}
int heritage_near(const Game *g, float reach) {
    if (!heritage_mode(g))
        return -1;
    int best = -1;
    for (int i = 0; i < HERITAGE_COUNT; ++i) {
        Vec3 p = heritage_position(g,&heritage_sites[i]);
        float d = xzdist(g->hero.body.pos,p);
        if (d < reach && d < heritage_sites[i].reach+1) {
            best = i;
            reach = d;
        }
    }
    return best;
}
bool heritage_interact(Game *g, int i) {
    if (!heritage_mode(g) || (unsigned)i >= HERITAGE_COUNT)
        return false;
    const HeritageSite *s = &heritage_sites[i];
    uint8_t mask = (uint8_t)(1u<<i);
    bool renewed = heritage_restored(g,s);
    if (!(g->heritage_seen & mask)) {
        g->heritage_seen |= mask;
        game_history(g,s->title);
    }
    if (renewed && !(g->heritage_renewed & mask)) {
        g->heritage_renewed |= mask;
        char record[96];
        snprintf(record,sizeof record,"%s renewed.",s->title);
        game_history(g,record);
    }
    if(s->good!=TRADE_COUNT) {
        char notice[256];
        snprintf(notice,sizeof notice,"Ledger: %d %s. %s. %.96s",
                 heritage_stock(g,i),market_item_name(s->good),
                 heritage_attended(g,i)?"At work":"Away",heritage_text(g,i));
        game_notice(g,notice);
    } else game_notice(g,heritage_text(g,i));
    return true;
}
static void heritage_paper_boat(Mesh *m, Vec3 p, float yaw, Color c) {
    const Vec3 verts[] = {{0,.12f,.63f},{0,.12f,-.63f},{-.28f,.22f,0},{.28f,.22f,0},
                          {0,0,.28f},{0,0,-.28f},{0,.44f,0}};
    const unsigned tri[][3] = {{0,2,4},{2,5,4},{2,1,5},{0,4,3},{3,4,5},{3,5,1},{0,6,2},
                               {0,3,6},{1,2,6},{1,6,3}};
    for (unsigned i = 0; i < sizeof tri/sizeof *tri; ++i) {
        Vec3 q[3];
        for (int j=0;j<3;++j)
            q[j]=vadd(p,rotate_y(verts[tri[i][j]],yaw));
        mesh_flat(m,q[0],q[1],q[2],shade(c,i%2 ? .86f : 1));
    }
}
void heritage_draw(Mesh *m, const Game *g, Vec3 focus, float range) {
    if (!heritage_mode(g))
        return;
    Color wood=RGB(.34f,.23f,.17f), paper=RGB(.94f,.84f,.60f), stone=RGB(.53f,.48f,.41f);
    Color trim=RGB(.71f,.55f,.34f);
    for (int i=0;i<HERITAGE_COUNT;++i) {
        const HeritageSite *s=&heritage_sites[i];
        Vec3 p=heritage_position(g,s);
        if (xzdist(p,focus)>range)
            continue;
        bool restored=heritage_restored(g,s);
        Color water=restored ? RGB(.30f,.66f,.73f) : RGB(.31f,.32f,.35f);
        Color lamp=restored ? RGB(1,.74f,.35f) : RGB(.55f,.51f,.45f);
        if (s->good!=TRADE_COUNT) {
            mesh_box(m,vadd(p,V3(0,.76f,0)),V3(1.38f,.12f,.60f),0,wood);
            for (int x=-1;x<=1;x+=2)
                for (int z=-1;z<=1;z+=2)
                    mesh_box(m,vadd(p,V3(x,.34f,z*.40f)),V3(.11f,.34f,.11f),0,wood);
            int stock=heritage_stock(g,i);
            /* Occupied workshop signal and tools; no stock is invented by drawing. */
            if(heritage_attended(g,i)) {
                Vec3 q=vadd(p,V3(0,.94f,.1f));
                mesh_box(m,q,V3(.38f,.07f,.28f),0,trim);
                mesh_tube(m,vadd(q,V3(-.22f,.04f,0)),vadd(q,V3(.22f,.04f,0)),.035f,.035f,8,wood);
            }
            for (int k=0;k<(stock+4)/5 && k<4;++k) {
                Vec3 q=vadd(p,V3(.9f-k*.60f,.19f,.77f));
                mesh_box(m,q,V3(.25f,.19f,.22f),0,wood);
                mesh_box(m,vadd(q,V3(0,.2f,0)),V3(.18f,.02f,.15f),0,paper);
            }
        }
        switch (s->kind) {
        case HERITAGE_SPRING:
        case HERITAGE_CUPS:
        case HERITAGE_BOATS:
            mesh_box(m,vadd(p,V3(0,.13f,0)),V3(1.4f,.13f,.8f),0,stone);
            mesh_box(m,vadd(p,V3(0,.28f,0)),V3(1.15f,.018f,.60f),0,water);
            if (s->kind==HERITAGE_BOATS) {
                heritage_paper_boat(m,vadd(p,V3(-.61f,.30f,-.11f)),.18f,restored ? RGB(.72f,.88f,.95f) : paper);
                heritage_paper_boat(m,vadd(p,V3(.53f,.30f,.13f)),-.21f,paper);
            } else if(s->kind==HERITAGE_CUPS) {
                for(int j=-1;j<=1;j+=2) {
                    Vec3 cup=vadd(p,V3(j*.48f,.28f,.50f));
                    mesh_tube(m,cup,vadd(cup,V3(0,.27f,0)),.14f,.17f,16,j<0 ? trim : paper);
                }
            } else {
                mesh_tube(m,vadd(p,V3(-.9f,.25f,0)),vadd(p,V3(-.9f,.82f,0)),.31f,.29f,13,wood);
                mesh_box(m,vadd(p,V3(.77f,.76f,0)),V3(.08f,.67f,.09f),.18f,wood);
                mesh_ellipsoid(m,vadd(p,V3(.77f,1.44f,0)),V3(.19f,.24f,.19f),0,16,8,lamp);
            }
            break;
        case HERITAGE_LANTERN:
            for (int j=-1;j<=1;j+=2) {
                Vec3 q=vadd(p,V3(.96f*j,1.12f,0));
                mesh_ellipsoid(m,q,V3(.26f,.28f,.25f),0,16,10,j==1?lamp:paper);
                mesh_box(m,vadd(q,V3(0,.23f,0)),V3(.24f,.06f,.23f),0,wood);
            }
            break;
        case HERITAGE_WATCH:
        case HERITAGE_PRISM:
            mesh_box(m,vadd(p,V3(0,.64f,-.34f)),V3(1.45f,.62f,.08f),0,stone);
            mesh_tube(m,vadd(p,V3(0,.28f,0)),vadd(p,V3(0,1.35f,0)),.13f,.09f,16,trim);
            mesh_tube(m,vadd(p,V3(0,1.31f,-.23f)),vadd(p,V3(0,1.55f,.45f)),.18f,.13f,15,trim);
            mesh_ellipsoid(m,vadd(p,V3(0,1.58f,.49f)),V3(.13f,.15f,.12f),0,16,8,restored?water:paper);
            break;
        case HERITAGE_YARD:
            if(!precision_gear_part(m,(ModelRoot){p,0,1},V3(-.5f,1,.18f),.57f,0,0,
                    heritage_attended(g,i)?g->time*1.2f:0,xzdist(p,focus)>18,trim))
                mesh_tube(m,vadd(p,V3(-.50f,1,-.12f)),vadd(p,V3(-.5f,1,.16f)),.57f,.57f,24,trim);
            for (int j=0;j<4;++j)
                mesh_box(m,vadd(p,V3(.17f+j*.20f,.91f,0)),V3(.07f,.03f,.28f),.17f,stone);
            break;
        case HERITAGE_ARCHIVE:
            for (int j=-1;j<=1;j+=2)
                mesh_tube(m,vadd(p,V3(j*1.16f,.78f,0)),vadd(p,V3(j*1.16f,2.12f,0)),.065f,.048f,10,wood);
            for (int j=0;j<5;++j) {
                Vec3 q=vadd(p,V3(j*.43f-.86f,1.65f,.06f));
                mesh_box(m,q,V3(.17f,.27f,.025f),.06f*j,restored?water:paper);
            }
            mesh_box(m,vadd(p,V3(0,2.04f,0)),V3(1.24f,.05f,.04f),0,wood);
            break;
        }
    }
}
