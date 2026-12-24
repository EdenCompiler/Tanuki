#ifndef TANUKI_WORLD_H
#define TANUKI_WORLD_H
#include "sound_state.h"
#include "combat_state.h"
#include "../Leaf/math.h"
#include "../Leaf/model.h"
#include "../Leaf/physics.h"
#include "../Leaf/spatial.h"
#include <stdint.h>
#include "climate_types.h"
#include "deed_state.h"
#include "polity_state.h"
#include "story_state.h"
#include "creative_state.h"
#include "source_vfx_state.h"
#include "mod_events.h"
#include "mod_world_state.h"
#include "mod_story_state.h"
#include "mod_combat_state.h"
#include "mod_lesson_state.h"
#define TERRAIN_CELLS 360
#define TERRAIN_STRIDE 361
#define TERRAIN_SIZE 3600.0f
#define CELL_SIZE 10.0f
#define REFERENCE_CELLS 720
#define REFERENCE_STRIDE 721
#define REFERENCE_CELL 5.0f
#define WATER_LEVEL -1.5f
/* Original chart.lisp / fresh-player / start-rig; C yaw is forward bearing. */
#define OPENING_X 0.f
#define OPENING_Z 8.f
#define OPENING_YAW (LEAF_PI-.70f)
#define POKO_WORLD_SCALE 1.f
#define TOWN_COUNT 6
#define MAX_BUILDINGS 512
#define MAX_CREATURES 320
#define HABITAT_COUNT 10
#define MAX_AIR_CELLS 12
#define MARKET_GOOD_COUNT 10
#define MAX_LOOT 48
#define MAX_SOURCE_REWARDS 256
#define MAX_OBJECTS 128
#define MAX_CARAVANS 24
#define MATERIAL_COUNT 8
#define GEAR_SLOTS 3
#define GAME_SPELL_SOURCE 2048
#define MAX_FIELDS 3
#define MAX_DOSES 24
#define MAX_HISTORY 24
#define MAX_PARTICLES 256
#define MAX_PROJECTILES 24
typedef enum { MEADOW, ORCHARD, STEPPE, SNOW, FEN, CRAGS, JADE, SABLE, CROWN, OCEAN } Biome;
typedef enum {
    TANUKI,
    SERPENT,
    HUMAN,
    FOX,
    DEER,
    CRANE,
    WOLF,
    WISP,
    GUARDIAN,
    OTTER,
    LANTERN_MOTH,
    BRIAR_MAW,
    PAPER_MANTIS,
    GLASS_WISP,
    ARCHIVE_WARDEN,
    RED_SENTINEL,
    ASTRONOMER,
    REDACTOR,
    IMP, SHELL, SPITTER, DASH, OPEN_PARENTHESIS, RIVAL_GAMA, RIVAL_KON, RIVAL_FUKURO, RIVAL_DARUMA, HARE, SONGBIRD, HAWK,
    GREAT_ASTERISK, KAKKO_BODY, COMMA, TILDE, DAGGER, AMPERSAND, MOTH_SPIRIT, FROG
} Species;
typedef enum { HOME, SHOP, FARM, WORKSHOP, HALL, SHRINE, STOREHOUSE } BuildingKind;
/* Source civic decorations are independent of residential building slots. */
enum { CIVIC_PLOT_STALL=7,CIVIC_PLOT_GARDEN,CIVIC_PLOT_GATE,CIVIC_PLOT_LANTERN,CIVIC_PLOT_BENCH };
typedef struct {uint16_t id,seed;uint8_t town,role,cottage,initial,bit;float x,z,yaw,sx,sy,sz;} SourceCivicPlot;
typedef enum { STORY, SANDBOX, ARENA, TRAINING, WAVES } PlayMode;
typedef enum { MANDALA, LOOM } School;
typedef enum { NATURAL, ARCANE } Energy;
typedef enum { ATTRACT, REPEL, ORBIT, JET, UPDRAFT } Flow;
typedef enum { DISC, RING, BEAM } Shape;
typedef enum { NONE, FIRE, WATER, COLD, CHARGE, STEAM, ICE, CONDUCTIVE } Element;
enum { CIVIC_ROAD_LIMIT=512 };
typedef struct {float ax,az,bx,bz,half;uint16_t key;uint8_t stage,kind;} CivicRoad;
typedef struct {CivicRoad built[CIVIC_ROAD_LIMIT],project;uint16_t count,builder;uint8_t straw,work,required;bool active;} CivicRoadPlan;
/* Pointer-free 24m height index for built road strips. Rebuilt only when
   the road plan changes; overflow falls back to exact linear sampling. */
enum { ROAD_GRID_DIM=150, ROAD_GRID_LINKS=32768 };
typedef struct {uint16_t road,next;} CivicRoadCellLink;
typedef struct {
    uint16_t heads[ROAD_GRID_DIM*ROAD_GRID_DIM],count;
    CivicRoadCellLink links[ROAD_GRID_LINKS];
    bool valid;
} CivicRoadHeightIndex;
enum { LAND_SCAR_MAX=512,LAND_FOOTPRINT_MAX=MAX_BUILDINGS+TOWN_COUNT*(CIVIC_ROAD_LIMIT+2) };
enum { LAND_RECT,LAND_ROAD,LAND_CIRCLE };
typedef struct {float x,z,radius;} LandScar;
typedef struct {float x,z,half_x,half_z,yaw,bound;uint32_t kind;} LandFootprint;
typedef struct {
    float height[TERRAIN_STRIDE * TERRAIN_STRIDE];
    uint32_t seed;
    bool reference_grid;
    int reference_cells;
    SpatialFixed building_grid;
    CivicRoad road_surface[TOWN_COUNT][CIVIC_ROAD_LIMIT];
    uint16_t road_count[TOWN_COUNT];
    CivicRoadHeightIndex road_height_index;
    LandFootprint land[LAND_FOOTPRINT_MAX];
    LandScar scars[LAND_SCAR_MAX];
    uint16_t land_count,scar_count;
    uint32_t land_revision,road_revision;
    /* Original five-metre samples only used for the canonical seed. */
    float reference_height[REFERENCE_STRIDE*REFERENCE_STRIDE];
} Terrain;
typedef struct {
    const char *name, *sector;
    Vec3 pos;
    Biome biome;
    bool human;
} TownDef;
extern const TownDef town_defs[TOWN_COUNT];
/* R39 civic foundation: seed zero is the authored census. */
static inline unsigned world_founder_variation(uint32_t seed,unsigned town) {
    return seed ? (unsigned)(((uint64_t)seed*(town+2u)+97u*town)%7u) : 0u;
}

typedef struct {
    const char *name;
    Vec3 pos;
    const char *relic;
} Landmark;
extern const Landmark ruin_defs[3], cave_defs[3], harbour_defs[4];
typedef struct {
    int population, food, tools, hunger, trust, suspicion, road_level, army, turns, devotion;
    int cargo_food, cargo_tools;
    int market_epoch, market_purse;
    uint8_t market_stock[MARKET_GOOD_COUNT];
    int weapons, armor, recruits, casualties, desertions, wealth, tension, inventions;
    ArtifactWorkshop artifacts;
    int8_t accord;
    uint32_t raids_cleared;
    float faith_ready, alarm_until;
    bool destroyed;
} Town;
typedef struct {
    Vec3 pos;
    float width, length, height, yaw, hp, max_hp;
    uint8_t town, role;
    uint32_t seed;
    bool built;
    uint8_t source_room,source_cottage; /* use former tail padding; 0xA7 marks an R39 room */
} Building;
typedef struct {Vec3 anchor;uint8_t district;bool assigned;} CityLot;
typedef struct {Building building;Vec3 anchor;uint16_t slot,builder;uint8_t district,work,required;bool active;} CityProject;
typedef struct {uint32_t seed;uint16_t home;} Household;
typedef struct {
    uint32_t seed,id,parent[2],born_day,retire_day;
    uint16_t work,room,door,savings;
    uint8_t stage,hunger,fatigue;bool live;
} ResidentLife;
typedef struct {uint32_t births,settlers,elders,deaths,departures;} LifeCensus;
enum { LIFE_MEMORIAL_LIMIT=512 };
typedef struct {uint32_t id,seed,parent[2],day;uint16_t name_key;uint8_t town,stage;} LifeMemorial;
typedef struct {uint32_t id;float seen;uint8_t strength;} ResidentContact;
typedef struct {Vec3 point;float confidence,until;} ResidentDanger;
typedef struct {float hits,misses,last;uint8_t attack;bool used;} FoeAttackMemory;
typedef struct {float count,last;} FoeHabit;
typedef struct {
    uint32_t seed;FoeAttackMemory attacks[8];FoeHabit habits[7];
    float observe_at,reposition_until,reposition_at;
    uint16_t experiences,hits,misses,repositions;uint8_t last_result;bool initialized;
} FoeMind;
typedef struct {uint32_t token,seed;uint16_t owner,remaining;uint8_t attack;bool hit,miss,active;} FoeVolley;
typedef struct {uint32_t token;uint16_t volley;} FoeShotOrigin;
typedef struct {
    uint32_t seed;float waiting_since;
    int8_t ring_slot;uint8_t role;
    bool waiting,permit,initialized;
} TacticMind;
typedef struct {uint32_t seed; Vec3 from; float elapsed; uint8_t pulses; bool active,hit,attempted;} RivalStrike;
typedef struct {uint32_t seed;float wet_until,burn_until,frozen_until;bool initialized;} ElementalMemory;
typedef struct {Vec3 from,to;float born;bool active,master;} ElementalArc;
/* Separate status clocks preserve independent mark, root and fire timers. */
typedef struct {uint32_t seed;float mark_until,burn_next;bool initialized;} StatusClock;
enum { CHRONICLE_RECENT=240, CHRONICLE_LANDMARKS=192, CHRONICLE_LEGENDS=48 };
typedef struct {uint32_t serial,day,actor,subject;int8_t town;uint8_t kind;bool landmark;char text[144];} ChronicleEvent;
typedef struct {uint32_t actor,event;int8_t town;uint8_t title;bool deceased;char name[40];} ChronicleLegend;
typedef struct {uint32_t founder,births,settlers,deaths,departures,casualties;uint8_t status,growth;char founder_name[40];} ChronicleProfile;
typedef struct {Vec3 pos;float yaw,hp;bool placed;} HistoryMonument;
typedef struct {
    ChronicleEvent recent[CHRONICLE_RECENT],landmarks[CHRONICLE_LANDMARKS];
    ChronicleLegend legends[CHRONICLE_LEGENDS];ChronicleProfile town[TOWN_COUNT];
    HistoryMonument monuments[TOWN_COUNT];
    uint32_t serial;uint16_t recent_count,recent_cursor,landmark_count,legend_count;
    uint8_t player_milestones,player_friends;bool initialized;
} ChronicleArchive;
typedef struct {
    uint32_t id;ResidentContact contacts[5];ResidentDanger dangers[3];
    Vec3 panic_goal,nav_goal,nav_waypoint;
    float panic_until,direct_until,last_alarm,nav_until;
    bool derived,detour;
    uint8_t activity,activity_valid; /* previously unused tail padding */
} ResidentMind;
/* Population identity is independent of the finite active-actor pool.
 * Cold residents retain their social memory, household and life data. */
enum { COLD_CITIZEN_LIMIT=768 };
typedef struct {
    ResidentLife life;
    ResidentMind mind;
    Vec3 pos;
    float yaw,hp;
    uint32_t journey,favor_baseline;
    int32_t last_chat_day,last_gift_day;
    uint16_t name_key,home;
    int16_t relation;
    uint8_t town,role,species,job,temperament,appearance,flags,social_stance;
} ColdCitizen;
typedef struct {
    Body body;
    Species species;
    float hp, max_hp, yaw, phase, timer, attack, alert, hunger, age, breed;
    int town, role;
    bool sapient, hostile, alive;
    Element element;
    float element_time;
    float harmony, wetness, heat, rooting, signature, frost_state, status_time;
    uint32_t seed;
    int16_t relation;
    uint16_t name_key; /* stable founding origin and name, fills legacy alignment */
    int32_t last_chat_day, last_gift_day;
    uint32_t favor_baseline;
    uint8_t social_stance;
    bool heard_news, magic_witness;
    uint8_t temperament, appearance, job, merit, weapon;
    uint8_t attack_kind, attack_index, combat_stage, shrine;
    float recover, attack_duration;
    Vec3 tele_origin, aim;
    bool shield, minion, last_attack_hit, boss_anchored;
    Vec3 boss_anchor;
    float gape;
    uint32_t owner_seed, mod_actor;
    bool citizen, soldier, armored, favor, met, handborn;
    /* Habitat index is one-based; zero means no wildlife lifecycle. */
    uint8_t habitat, migration, eco_state, eco_health, creative_spawn;
    bool eco_female;
    int16_t eco_target, eco_parent;
    uint32_t eco_parent_seed, eco_target_seed;
    float thirst, gestation, eco_updated, eco_decide, eco_attack;
    Vec3 eco_goal, eco_motion;
} Creature;
typedef struct {
    Vec3 pos;
    float radius, height, power, life, speed, yaw;
    Energy source;
    Flow flow;
    Shape shape;
    Element element;
    bool active, witnessed, atmospheric;
    uint64_t contacted[(MAX_CREATURES + 63) / 64];
} Field;
/* A woven field has an independent contact clock and stable hit identities. */
typedef struct {float next_hit;uint32_t hit_seed[MAX_CREATURES];uint8_t rank;bool initialized;} WeaveRuntime;
typedef struct {
    Vec3 pos;
    Element element;
    float life, radius;
} Dose;
typedef struct {
    Vec3 pos, vel;
    float life, maxlife, size;
    Color color;
} Particle;
typedef struct {
    Vec3 pos, vel;
    float life, power;
    Element element;
    bool active, enemy;
} Projectile;
typedef struct {
    Body body;
    Species species;
    float yaw, hp, ink, max_ink, stamina, dodge, attack_cd, combo_until;
    uint8_t combo;
    int rank, xp, coins, inventory[6], specialization[2], school_xp[2];
    int materials[MATERIAL_COUNT], gear_xp, rice, pots;
    uint16_t owned_gear;
    uint8_t equipped[GEAR_SLOTS], outfit[3];
    School school;
    char drafts[2][GAME_SPELL_SOURCE];
    uint8_t skill_tier[2][3], skill_practice[2][3];
    char spell_pages[16][GAME_SPELL_SOURCE], spell_page_names[16][25];
    uint8_t spell_page_school[16];
    char spell_slots[5][GAME_SPELL_SOURCE];
    uint8_t spell_slot_school[5];
    float tidewalk_until, windstep_until, ward_until, mirror_until;
    Vec3 travel_bank;
    bool travel_has_bank;
    uint8_t travel_known, travel_found, patron_faith;
    float faith_trade_until;
} Hero;
typedef struct {
    Vec3 pos;
    uint8_t material, amount;
    bool active;
} Loot;
typedef enum{REWARD_MON,REWARD_INK,REWARD_HEART} RewardKind;
typedef struct{Vec3 pos;float born;uint8_t kind,amount;bool active;} SourceReward;
typedef struct{uint32_t seed;float born,dead_at,gape_until;bool born_valid,dying;} SourceFoeLife;
enum { BOSS_UNSET,BOSS_EMERGE,BOSS_CHASE,BOSS_IDLE,BOSS_WINDUP,BOSS_STRIKE,BOSS_RECOVER,BOSS_STUNNED,BOSS_GAPING,BOSS_DYING };
typedef struct {uint32_t seed,id,attack_count;float at,duration,called_at;uint8_t phase,last_contact;bool resolved;} SourceBossRuntime;
typedef struct {
    Vec3 pos;
    int from, to, food, tools, weapons, armor;
    float progress, hp;
    bool active;
} Caravan;
typedef struct {
    uint32_t serial,raider_seed[3];uint16_t raider[3];
    float wheel,yaw,started,length;Vec3 route[25];float distance[25];
    uint8_t event,outcome;bool done,moving;
} CaravanJourney;
enum { MAX_REFUGEE_GROUPS=24 };
typedef struct {
    Vec3 pos,route[25];float distance[25],length,progress,yaw;
    uint32_t serial;
    uint8_t from,people,rations;
    int8_t to;
    bool active,stepped;
} RefugeeJourney;
typedef enum {
    OBJECT_LANTERN,
    OBJECT_SPROUT,
    OBJECT_STONE,
    OBJECT_LOG,
    OBJECT_WATER,
    OBJECT_EMBER,
    OBJECT_ARCANE_STONE, OBJECT_INVENTION, OBJECT_CRATE, OBJECT_BARREL, OBJECT_POT, OBJECT_WITHERED
} ObjectKind;
typedef struct {
    Body body;
    ObjectKind kind;
    float radiance, growth, integrity, element_time;
    float lifetime, impact_ready;
    Element element;
    bool active, movable;
    uint8_t shrine, role, creative_spawn;
} WorldObject;
typedef struct {
    uint8_t kind, difficulty, preset, phase, cleared, medal, round_wins, round_losses;
    bool flawless;
    int score;
    float remaining, elapsed, health_limit;
} TrialRun;
typedef struct {
    Vec3 center, water_pos;
    float food, water, food_cap, water_cap;
    bool enabled, shore;
} Habitat;
typedef struct {
    unsigned births, predation, citizen_predation, migrations, starvation, old_age;
    Habitat habitats[HABITAT_COUNT];
    float timer;
} Ecology;
typedef struct {
    int16_t x, z;
    float edited_at, pressure, humidity, temperature, wind;
    bool active;
} AirCell;
typedef enum { WILD_DANGER=1, WILD_ALARM, WILD_HUNT_SITE, WILD_FAILED_HUNT, WILD_FOOD_SITE, WILD_WATER_SITE, WILD_ATTACK } WildlifeMemoryKind;
typedef struct {
    Vec3 point;
    float confidence, expires;
    uint8_t kind;
} WildlifeMemory;
typedef struct {
    uint32_t seed;
    Vec3 alarm_point;
    float alarm_until;
    WildlifeMemory memories[6];
    uint8_t social;
    uint8_t source_reserved;
    uint16_t source_id; /* initial registry ID, fits old tail padding */
} WildlifeMind;
typedef struct {uint32_t seed;float hp,fear,flee_until;Vec3 threat;} WildlifeExperience;
/* One original defender per town/role. Its location and pending action
   persist while the aggregate roster makes it temporarily inactive. */
typedef struct {Vec3 pos;float yaw,ready,strike_at;uint32_t target_id;bool initialized,striking,target_player;} SourceMilitaryGuard;
typedef struct {uint32_t id;Vec3 threat;float until;uint8_t hp;bool derived;} CitizenInjury;
typedef struct {uint32_t life_id;Vec3 target,points[5],motor;float stuck,last_update;uint8_t count,next,activity;bool ready;} ResidentRoute;
typedef struct {uint32_t seed;float angle;int8_t side;bool target_open,initialized;} RoomDoorState;
enum { TRADE_ROUTE_COUNT=10 };
typedef struct {uint32_t sent,received,lost;} TradeBalance;
enum { RESOURCE_PATCH_COUNT=TOWN_COUNT*2 };
typedef struct {
    Vec3 pos;
    uint16_t stock,capacity,harvested;
    float burn_ready;
    bool initialized;
} ResourcePatch;
typedef struct {
    int produced,need,fed,deficit,made_tools,used_tools;
    int sent_food,sent_tools,received_food,received_tools,pending_food,pending_tools;
    uint32_t lost_food,lost_tools,displaced,refugees,resettled,deaths;
} TownEconomy;
enum { CONQUEST_SITES=TOWN_COUNT+BORDER_FRONT_COUNT, CONQUEST_WARD_MAX=100, CONQUEST_CLAIM_MAX=100 };
typedef struct {
    uint8_t owner, challenger, phase, ward, claim, unrest, cooldown, age;
    uint8_t attune, restore, support, resistance;
    uint16_t captures, holds;
    uint32_t last_turn;
} FortressState;
typedef struct {
    FortressState sites[CONQUEST_SITES];
    /* owner/challenger are town-index + 1, 0 is unclaimed/neutral. */
    uint32_t turn, captures, defended, treaties;
    uint16_t influence[TOWN_COUNT];
    uint8_t enabled, pledge;
    float action_ready;
} ConquestState;
typedef struct {
    Terrain *terrain;
    Ecology ecology;
    DeedState deeds;
    PolityState polity;
    Pilgrimage pilgrimage;
    CreativeState creative;
    uint32_t lore_found, ring_started, ring_cleared;
    uint8_t ring_wave[16];
    uint16_t shrine_solved;
    uint8_t heritage_seen, heritage_renewed;
    Exploration exploration;
    TrialRun trial;
    Hero hero;
    Town towns[TOWN_COUNT];
    Building buildings[MAX_BUILDINGS];
    Creature creatures[MAX_CREATURES];
    Field fields[MAX_FIELDS];
    Dose doses[MAX_DOSES];
    Particle particles[MAX_PARTICLES];
    Projectile shots[MAX_PROJECTILES];
    WorldObject objects[MAX_OBJECTS];
    int object_count;
    Loot loot[MAX_LOOT];
    Caravan caravans[MAX_CARAVANS];
    float forage_ready[12];
    uint32_t completed_mod_quests[64];
    struct { uint32_t id; uint8_t wave; } mod_encounters[32];
    struct { uint32_t id; uint16_t used; } mod_offer_stock[64];
    uint8_t border_war[TOWN_COUNT][TOWN_COUNT];
    int building_count, creature_count, wave, defeated, history_cursor, colours;
    uint8_t ruin_state[3], cave_state[3];
    uint32_t seed, rng;
    float time, economy_time, wind, humidity, temperature, pressure, gravity, season;
    float ambient_wind, ambient_humidity, ambient_temperature, ambient_pressure, air_edit_time;
    AirCell air_cells[MAX_AIR_CELLS];
    float air_vortex_ready;
    PlayMode mode;
    bool creative_flight;
    char history[MAX_HISTORY][96], notice[160];
    float notice_time;
    /* Append-only state; previous v5 save prefix is unchanged. */
    _Alignas(8) WildlifeMind wildlife_minds[MAX_CREATURES];
    _Alignas(8) CombatRuntime combat;
    _Alignas(8) RoomDoorState room_doors[MAX_BUILDINGS];
    _Alignas(8) Quat object_rotation[MAX_OBJECTS];
    _Alignas(8) float field_dose_time[MAX_FIELDS];
    float ground_dose_tick[MAX_DOSES];
    _Alignas(8) CivicRoadPlan civic_roads[TOWN_COUNT];
    _Alignas(8) CityProject city_projects[TOWN_COUNT];
    CityLot city_lots[MAX_BUILDINGS];
    Household households[MAX_CREATURES];
    uint32_t city_serial;
    _Alignas(8) ResidentLife life[MAX_CREATURES];
    LifeCensus life_census[TOWN_COUNT];
    bool life_auto_doors[MAX_BUILDINGS];
    uint32_t life_serial;
    _Alignas(8) ResidentMind resident_minds[MAX_CREATURES];
    float resident_social_next;
    _Alignas(8) FoeMind foe_minds[MAX_CREATURES];
    FoeVolley foe_volleys[32];
    FoeShotOrigin foe_shot_origins[MAX_PROJECTILES];
    uint32_t foe_volley_serial;
    float foe_spell_seen_until;
    _Alignas(8) ChronicleArchive chronicle;
    _Alignas(8) LandScar land_scars[LAND_SCAR_MAX];
    uint16_t scar_count;
    _Alignas(8) CaravanJourney journeys[MAX_CARAVANS];
    uint32_t caravan_serial;
    _Alignas(8) TownEconomy economy[TOWN_COUNT];
    TradeBalance trade_balance[TRADE_ROUTE_COUNT];
    _Alignas(8) uint8_t market_cargo[MAX_CARAVANS][MARKET_GOOD_COUNT];
    _Alignas(8) RefugeeJourney refugees[MAX_REFUGEE_GROUPS];
    uint32_t refugee_serial;
    _Alignas(8) ResourcePatch resources[RESOURCE_PATCH_COUNT];
    _Alignas(8) TacticMind tactics[MAX_CREATURES];
    float tactics_at;bool tactics_ready;
    _Alignas(8) ElementalMemory elemental[MAX_CREATURES];
    uint8_t reactions;bool elemental_reward;
    ElementalArc elemental_arcs[24];uint32_t elemental_arc_next;
    _Alignas(8) SoundState sound;
    _Alignas(8) RivalStrike rival_strikes[MAX_CREATURES];
    /* Match statistics, independent of adventure rewards. */
    _Alignas(8) struct {float taken, fight_age; unsigned casts; bool round_won;} duel_stats;
    _Alignas(8) StatusClock status_clocks[MAX_CREATURES];
    _Alignas(8) struct {float spent_at,ready_at,supply_at;bool paid;} glyph_clock;
    _Alignas(8) WeaveRuntime weave_runtime[MAX_FIELDS];
    _Alignas(8) float weave_born[MAX_FIELDS];
    _Alignas(8) bool vortex_absorbed_status[MAX_FIELDS];
    _Alignas(8) struct {uint32_t seed;float born;bool active;} trial_birth[MAX_CREATURES];
    _Alignas(8) float notice_duration;
    Vec3 trial_motor[MAX_CREATURES]; /* ordinary source chase component, separate from impulses */
    _Alignas(8) float trial_phase_at[MAX_CREATURES];
    bool trial_hurt_pending,trial_hurt_motion;
    bool trial_natural_recover[MAX_CREATURES];
    _Alignas(8) BodyDrive hero_drive;
    float hero_grounded_at,hero_jump_until;
    _Alignas(8) float hero_wish_until;
    float hero_facing;
    uint8_t hero_wish;
    bool hero_facing_ready;
    _Alignas(8) bool civic_established[TOWN_COUNT];
    _Alignas(8) uint32_t life_journey[MAX_CREATURES]; /* 0 resident/free, UINT32_MAX waiting, else group serial */
    uint8_t civic_birth_due[TOWN_COUNT];
    LifeMemorial life_memorial[LIFE_MEMORIAL_LIMIT];
    uint16_t life_memorial_count,life_memorial_cursor;
    _Alignas(8) ColdCitizen cold_people[COLD_CITIZEN_LIMIT];
    uint16_t cold_count;
    float cold_stream_at;
    /* R39 civic shipments settle on the next 20-second economic turn.
       Separate from physical market and military caravans. */
    _Alignas(8) uint16_t civic_pending[TRADE_ROUTE_COUNT];
    uint8_t civic_stalls[TOWN_COUNT]; /* first authored market stall */
    _Alignas(8) uint8_t military_pending[6]; /* source equipment shipments */
    uint8_t civic_workbenches[TOWN_COUNT]; /* 0 planned, 1 built, 2 destroyed */
    uint32_t artifact_parts_overflow[TOWN_COUNT],artifact_seals_overflow[TOWN_COUNT];
    _Alignas(8) uint8_t civic_status[TOWN_COUNT]; /* stable/shortage/famine/ruined/low */
    uint32_t chronicle_recent_clock[CHRONICLE_RECENT],chronicle_landmark_clock[CHRONICLE_LANDMARKS];
    _Alignas(8) uint32_t source_life_serial; /* Lisp birth-id serial, independent of native life IDs */
    _Alignas(8) WildlifeExperience wildlife_experience[MAX_CREATURES];
    CitizenInjury citizen_injury[MAX_CREATURES+COLD_CITIZEN_LIMIT];
    uint16_t citizen_injury_count;
    _Alignas(8) ResidentRoute resident_routes[MAX_CREATURES];
    _Alignas(8) uint32_t civic_plot_mask[TOWN_COUNT]; /* built source streetscape blueprints */
    _Alignas(8) uint32_t source_lore_extra;
    uint8_t source_lore_order[41],source_lore_length,source_village_mask;
    _Alignas(8) float source_ring_lull[16];
    uint16_t source_ring_lull_mask;
    uint8_t source_story_flags; /* met Bunbuku, closing parenthesis freed */
    _Alignas(8) uint8_t source_shop_bought[5];
    uint8_t source_folk_flags; /* four frontier friends, leaf, margins */
    _Alignas(8) float source_forage_ready[21];
    float source_loot_born[MAX_LOOT];
    _Alignas(8) uint32_t source_defeated[FROG+1];
    float source_glide_time;
    _Alignas(8) SourceReward source_rewards[MAX_SOURCE_REWARDS];
    _Alignas(8) SourceFoeLife source_foe_life[MAX_CREATURES];
    _Alignas(8) uint8_t source_adventure_difficulty; /* 0 Normal, 1 Gentle, 2 Fierce; zero migrates old saves. */
    uint8_t source_foe_difficulty[MAX_CREATURES]; /* Each spawn captures HP and mon difficulty. */
    _Alignas(8) Vec3 source_hero_momentum,source_hero_drift;
    struct {Vec3 momentum,drive;uint32_t seed;bool driving;} source_kinetic_foe[MAX_CREATURES];
    uint8_t source_arcane_pending[MAX_OBJECTS];
    _Alignas(8) uint8_t source_ground_shot[MAX_PROJECTILES];
    _Alignas(8) uint8_t source_plot_damage[TOWN_COUNT][32];
    uint8_t source_well_damage[TOWN_COUNT],source_soldier_damage[TOWN_COUNT][10];
    _Alignas(8) SourceBossRuntime source_boss[MAX_CREATURES];
    uint32_t source_boss_serial;
    /* Persist the source registry across resident streaming and animal slot reuse. */
    _Alignas(8) uint32_t source_living_next;
    uint32_t source_citizen_ids[16384];
    struct {uint32_t seed,id,parent;float born;} source_wild_ids[MAX_CREATURES];
    ResidentRoute cold_routes[COLD_CITIZEN_LIMIT];
    uint16_t source_immigrants[TOWN_COUNT];
    uint32_t source_migration_starts;
    /* R39's world-add registry: persistent IDs are independent of pooled slots. */
    _Alignas(8) uint32_t source_wild_citizen_target[MAX_CREATURES];
    struct {uint32_t id,seed;} source_actor_ids[MAX_CREATURES];
    uint32_t source_building_ids[MAX_BUILDINGS],source_object_ids[MAX_OBJECTS];
    uint32_t source_shot_ids[MAX_PROJECTILES],source_loot_ids[MAX_LOOT],source_reward_ids[MAX_SOURCE_REWARDS];
    uint32_t source_monument_ids[TOWN_COUNT];
    /* Stable crew identity survives resident streaming and slot reuse. */
    _Alignas(8) uint32_t source_city_builder_id[TOWN_COUNT],source_road_builder_id[TOWN_COUNT];
    _Alignas(8) SourceMilitaryGuard source_military_guards[TOWN_COUNT][10];
    _Alignas(8) ConquestState conquest;
    _Alignas(8) uint8_t source_social_village[TOWN_COUNT];
    float source_raid_next[TOWN_COUNT];
    uint8_t source_raid_active;
    /* Source school-law state, keyed by town and active field slot. */
    _Alignas(8) float source_suspicion_at[TOWN_COUNT];
    uint32_t source_weaving_incidents[TOWN_COUNT];
    uint8_t source_field_reported[MAX_FIELDS];
    uint8_t source_last_weaving_town,source_last_weaving_heat;
    int8_t source_last_weaving_loss;
    float source_last_weaving_until;
    float source_claw_alarm[TOWN_COUNT];
    _Alignas(8) SourceVfxEvent source_vfx[SOURCE_VFX_CAPACITY];
    _Alignas(8) ModWorldState mod_world;
    ModEventState mod_event_state;
    uint32_t mod_seen_drums,mod_seen_casts,mod_seen_foes;
    uint16_t mod_seen_shrines;
    bool mod_tracking;
    char mod_seen_region[48];
    _Alignas(8) ModCombatState mod_combat_state;
    ModStoryState mod_story;
    ModLessonProgress mod_lessons;
} Game;
typedef struct {
    float forward, strafe, turn, vertical;
    bool sprint, dodge, jump, attack, interact, drum;
} MoveInput;
bool terrain_generate(Terrain *t, uint32_t seed);
float terrain_height(const void *t, float x, float z);
float terrain_visual_height(const Terrain *t,float x,float z);
/* Canonical source U/V, wear, court channels, sampled on the 5m mesh. */
void terrain_reference_paint(float x,float z,float out[4]);
int terrain_reference_region(float x,float z);
bool terrain_reference_near_site(float x,float z,float margin);
bool terrain_reference_near_trail(float x,float z,float radius);
Biome terrain_biome(float x, float z, float h);
Color terrain_color(Biome biome, float x, float z, float h);
void terrain_tile(const Terrain *t, Mesh *m, int gx, int gz, int cells);
/* Detail affects sampling density and paint, never the triangle support surface. */
void terrain_tile_detail(const Terrain *t, Mesh *m, int gx, int gz, int cells, bool fine);
bool terrain_tile_wants_fine(int gx, int gz, int cells, Vec3 focus,
                             const Vec3 *visible_residents, size_t count);
void game_init(Game *g, Terrain *terrain, uint32_t seed, Species species, PlayMode mode);
size_t game_building_candidates(const Game *game, RectXZ rect, uint32_t *out, size_t capacity);
void game_step(Game *g, MoveInput input, float dt);
void game_economy(Game *g);
void game_civic_reference_turn(Game *g);
uint16_t game_civic_growth_step(Game *g,int town);
const SourceCivicPlot *civic_source_plots(size_t *count);
bool civic_source_plot_built(const Game *g,const SourceCivicPlot *plot);
bool civic_source_plot_intact(const Game *g,const SourceCivicPlot *plot);
unsigned civic_source_plot_health(const SourceCivicPlot *plot);
bool source_soldier_active(const Game *g,const Creature *c);
bool civic_source_prop_at(const Game *g,int town,int role,float x,float z);
void game_notice(Game *g, const char *text);
void game_notice_for(Game *g,const char *text,float seconds);
float game_notice_alpha(const Game *g);
void game_history(Game *g, const char *text);
Creature *game_spawn(Game *g, Species s, Vec3 p, bool hostile, bool sapient, int town);
Creature *game_spawn_existing(Game *g, Species s, Vec3 p, bool hostile, bool sapient, int town);
uint32_t source_entity_create(Game *g);
uint32_t source_actor_identity(const Game *g,const Creature *c);
void game_damage(Game *g, Creature *c, float amount);
enum { DAMAGE_GUARD=1, DAMAGE_PIERCE=2, DAMAGE_DOT=4, DAMAGE_FIELD=8, DAMAGE_WEAVE=16, DAMAGE_BREAK=32, DAMAGE_STORM=64, DAMAGE_SHATTER=128 };
float game_damage_status(Game *g,Creature *c,float amount,unsigned flags);
float game_damage_status_limit(Game *g,Creature *c,float amount,unsigned flags,float max_dealt);
typedef enum {ADVENTURE_HP,ADVENTURE_DAMAGE,ADVENTURE_REGEN,ADVENTURE_MON} AdventureFactor;
void game_set_adventure_difficulty(Game *g,unsigned menu_choice);
unsigned game_adventure_difficulty(const Game *g);
float source_difficulty_factor(const Game *g,AdventureFactor factor);
int source_difficulty_count(const Game *g,float amount,AdventureFactor factor);
float source_foe_max_hearts(const Game *g,Species species);
int source_foe_reward_mon(const Game *g,const Creature *c,int base_mon);
float source_foe_scale(const Game *g,const Creature *c);
float source_foe_hit_hearts(const Game *g,Species species);
bool source_foe_poise(const Game *g,const Creature *c);
float source_foe_emerge_duration(const Creature *c);
float source_foe_emerge_age(const Game *g,const Creature *c);
float source_foe_dying_age(const Game *g,const Creature *c);
void source_foe_die(Game *g,Creature *c);
void game_burst(Game *g, Vec3 p, Color c, int n);
void game_shoot(Game *g, Element e, float power, float speed);
bool game_source_lay(Game *g,Element e,bool launch);
void game_interact(Game *g);
int game_nearest_town(Vec3 p, float reach);
Creature *game_nearest_foe(Game *g, float reach);
void game_attack(Game *g);
Vec3 field_vector(const Field *f, Vec3 p);
bool vortex_core_contains(const Field *f,Vec3 p);
bool field_contains(const Field *f, Vec3 p);
bool field_contains_world(const Game *g,const Field *f,Vec3 p);
Vec3 field_vector_world(const Game *g,const Field *f,Vec3 p);
float weave_price_native(const Field *f);
void weave_begin(Game *g,Field *f,int rank);
void weave_launched(Game *g,Field *f);
void game_step_fields(Game *g,float dt);
bool game_save(const Game *g, const char *path);
bool game_load(Game *g, Terrain *terrain, const char *path);
#endif
