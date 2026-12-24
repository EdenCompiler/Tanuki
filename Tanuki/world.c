#include "mod_story_ext.h"
#include "mod_combat_state.h"
#include "mod_lesson_state.h"
#include "mod_world.h"
#include "mod_combat_ext.h"
#include "soundscape.h"
#include "chronicle.h"
#include "economy.h"
#include "refugees.h"
#include "resources.h"
#include "hydrology.h"
#include "water_magic.h"
#include "land_use.h"
#include "foe_ai.h"
#include "tactics.h"
#include "elemental.h"
#include "resident_mind.h"
#include "life.h"
#include "reference_scenery.h"
#include "city.h"
#include "roads.h"
#include "matter_props.h"
#include "kinetics.h"
#include "room_doors.h"
#include "room_contents.h"
#include "combat.h"
#include "military.h"
#include "conquest.h"
#include "story.h"
#include "projectile_trace.h"
#include "room_plan.h"
#include "village_plan.h"
#include "railway.h"
#include "dungeons.h"
#include "world.h"
#include "r39_collision_radius.h"
#include "gear.h"
#include "climate.h"
#include "magic.h"
#include "community.h"
#include "creative.h"
#include "objects.h"
#include "bestiary.h"
#include "rivals.h"
#include "encounters.h"
#include "ecology.h"
#include "deeds.h"
#include "models.h"
#include "landmarks.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static Vec3 on_land(const Game *g, float x, float z) {
    return V3(x, terrain_height(g->terrain, x, z), z);
}
static float random01(Game *g) {
    return leaf_rng(&g->rng);
}
void game_notice_for(Game *g,const char *s,float seconds){
    snprintf(g->notice,sizeof g->notice,"%s",s);
    g->notice_duration=g->notice_time=fmaxf(0,seconds);
}
void game_notice(Game *g,const char *s){game_notice_for(g,s,5);}
float game_notice_alpha(const Game *g){
    float duration=g->notice_duration>0?g->notice_duration:5;
    return smoothstep(0,.18f,duration-g->notice_time)*smoothstep(0,.50f,g->notice_time);
}
void game_history(Game *g, const char *s) {
    snprintf(g->history[g->history_cursor++ % MAX_HISTORY], 96, "%s", s);
    chronicle_note(g,s);
}
int game_nearest_town(Vec3 p, float reach) {
    int best = -1;
    for (int i = 0; i < TOWN_COUNT; i++) {
        float d = xzdist(p, town_defs[i].pos);
        if (d < reach) {
            best = i;
            reach = d;
        }
    }
    return best;
}
Creature *game_nearest_foe(Game *g, float reach) {
    Creature *best = NULL;
    for (int i = 0; i < g->creature_count; i++) {
        Creature *c = &g->creatures[i];
        float d = xzdist(c->body.pos, g->hero.body.pos);
        if (c->alive && c->hostile && d < reach) {
            best = c;
            reach = d;
        }
    }
    return best;
}
static float source_foe_base_hearts(const Game *g,Species s);
static float species_health(Species s) {
    const BeastSpec *b = beast_spec(s);
    return b ? b->hp : s == WOLF ? 24 : s == WISP ? 18 : 16;
}
uint32_t source_entity_create(Game *g){
    /* Authored initial entities already own IDs. The allocator becomes live
       after ecology_init; simulation-only fixtures can use the native rules. */
    if(!g||!g->terrain||!g->terrain->reference_grid||!g->source_living_next)return 0;
    return source_living_allocate(g);
}
Creature *game_spawn_existing(Game *g, Species s, Vec3 p, bool hostile, bool sapient, int town) {
    int i;
    for (i = 0; i < g->creature_count; i++)
        if (!g->creatures[i].alive&&!g->life_journey[i]&&source_foe_dying_age(g,g->creatures+i)<0)
            break;
    if (i == MAX_CREATURES)
        return NULL;
    if (i == g->creature_count)
        g->creature_count++;
    Creature *c = &g->creatures[i];
    g->life[i]=(ResidentLife){0};g->life_journey[i]=0;g->households[i]=(Household){0};
    g->rival_strikes[i]=(RivalStrike){0};
    g->trial_birth[i].active=false;g->trial_motor[i]=V3(0,0,0);g->trial_phase_at[i]=g->time;g->trial_natural_recover[i]=false;
    *c = (Creature){.body = {.pos = on_land(g, p.x, p.z),
                             .mass = beast_is_boss(s) ? 3 : 1,
                             .friction = 6,
                             .gravity_scale = 1,
                             .radius = beast_spec(s) ? beast_spec(s)->radius : .48f},
                    .species = s,
                    .hp = species_health(s),
                    .max_hp = species_health(s),
                    .town = town,
                    .sapient = sapient,
                    .hostile = hostile,
                    .alive = true,
                    .seed = leaf_hash(g->rng++),
                    .role = i % 8,
                    .timer = 1 + random01(g) * 4,
                    .hunger = 2,
                    .age = 200,
                    .breed = 120 + random01(g) * 120,
                    .last_chat_day = -1};
    g->source_actor_ids[i].id=0;g->source_actor_ids[i].seed=c->seed;
    g->source_wild_citizen_target[i]=0;
    g->source_foe_life[i]=(SourceFoeLife){0};g->source_boss[i]=(SourceBossRuntime){0};g->source_foe_difficulty[i]=g->source_adventure_difficulty;
    memset(&g->source_kinetic_foe[i],0,sizeof g->source_kinetic_foe[i]);g->source_kinetic_foe[i].seed=c->seed;
    if(hostile&&source_foe_hit_hearts(g,s)>0){
        if(source_collision_radius[s]>0)c->body.radius=source_collision_radius[s];
        float factor=source_difficulty_factor(g,ADVENTURE_HP);
        if(factor!=1){float scaled=source_foe_max_hearts(g,s),normal=source_foe_base_hearts(g,s);
            /* The maximum is kept in native model-health units. */
            if(normal>0)c->hp=c->max_hp=c->max_hp*(scaled/normal);}
        g->source_foe_life[i]=(SourceFoeLife){.seed=c->seed,.born=g->time,.born_valid=true};
        if(s==SHELL||s==ARCHIVE_WARDEN)c->shield=true;
    }
    return c;
}
Creature *game_spawn(Game *g,Species s,Vec3 p,bool hostile,bool sapient,int town){
    Creature *c=game_spawn_existing(g,s,p,hostile,sapient,town);
    if(c){int i=c-g->creatures;g->source_actor_ids[i].id=source_entity_create(g);}
    return c;
}
uint32_t source_actor_identity(const Game *g,const Creature *c){
    if(!c||!g)return 0;
    uintptr_t p=(uintptr_t)c,base=(uintptr_t)g->creatures;
    if(p<base||p>=base+(size_t)g->creature_count*sizeof *c||(p-base)%sizeof *c)return 0;
    int i=(int)((p-base)/sizeof *c);
    const ResidentLife *l=life_record(g,c);
    if(l)return resident_reference_identity(g,c,l);
    if(c->soldier&&c->town>=0&&c->town<TOWN_COUNT&&c->role>=0&&c->role<10){
        size_t count;const SourceCivicPlot *plots=civic_source_plots(&count);uint32_t last=0;
        for(size_t j=0;j<count;j++)if(plots[j].town==c->town&&plots[j].role==CIVIC_PLOT_STALL&&plots[j].id>last)last=plots[j].id;
        if(last)return last+1+c->role;
    }
    if(c->habitat&&g->source_wild_ids[i].seed==c->seed&&g->source_wild_ids[i].id)return g->source_wild_ids[i].id;
    if(g->source_actor_ids[i].seed==c->seed)return g->source_actor_ids[i].id;
    return 0;
}
typedef struct {uint16_t id;uint8_t kind;float x,z;} SourceInitialIdentity;
#include "r39_initial_identity.h"
static unsigned initial_identity_kind(const WorldObject *o){
    if(o->kind==OBJECT_WITHERED)return 2;
    if(o->kind==OBJECT_LANTERN)return 3;
    if(o->kind==OBJECT_SPROUT)return 4;
    if(o->shrine&&o->kind==OBJECT_STONE)return o->role==SHRINE_PLINTH?6:5;
    if(o->kind==OBJECT_WATER)return 7;
    if(o->kind==OBJECT_STONE||o->kind==OBJECT_CRATE||o->kind==OBJECT_BARREL||o->kind==OBJECT_POT)return 1;
    return 0;
}
static uint32_t initial_entity_at(unsigned kind,Vec3 p){
    for(unsigned j=0;j<sizeof source_initial_identity/sizeof *source_initial_identity;j++){
        const SourceInitialIdentity *a=source_initial_identity+j;
        if(a->kind==kind&&fabsf(a->x-p.x)<.06f&&fabsf(a->z-p.z)<.06f)return a->id;
    }
    return 0;
}
static void source_initial_registry(Game *g,bool old_save){
    if(!g->terrain->reference_grid||!g->source_living_next)return;
    unsigned body=774;
    for(int i=0;i<g->object_count;i++){
        const WorldObject *o=g->objects+i;unsigned kind=initial_identity_kind(o);
        if(!g->source_object_ids[i]){
            uint32_t id=initial_entity_at(kind,o->body.pos);
            /* Static bodies may have moved in a legacy save, but retain
               their original construction order and identity. */
            if(kind==1&&!o->shrine&&!o->creative_spawn&&body<792)id=body++;
            if(!id&&old_save&&o->active)id=source_entity_create(g);
            g->source_object_ids[i]=id;
        }
    }
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=g->creatures+i;if(!c->alive||c->citizen||c->habitat||g->source_actor_ids[i].id)continue;
        uint32_t id=c->species==WISP&&c->shrine?initial_entity_at(8,c->body.pos):0;
        if(!id&&old_save)id=source_entity_create(g);
        g->source_actor_ids[i].id=id;g->source_actor_ids[i].seed=c->seed;
    }
    if(old_save){
        for(int i=0;i<g->building_count;i++)if(g->city_lots[i].assigned&&g->buildings[i].built)g->source_building_ids[i]=source_entity_create(g);
        for(int i=0;i<MAX_PROJECTILES;i++)if(g->shots[i].active)g->source_shot_ids[i]=source_entity_create(g);
        for(int i=0;i<MAX_LOOT;i++)if(g->loot[i].active)g->source_loot_ids[i]=source_entity_create(g);
        for(int i=0;i<MAX_SOURCE_REWARDS;i++)if(g->source_rewards[i].active)g->source_reward_ids[i]=source_entity_create(g);
        for(int i=0;i<TOWN_COUNT;i++)if(g->chronicle.monuments[i].placed)g->source_monument_ids[i]=source_entity_create(g);
    }
}
typedef struct { float x,z,yaw,scale; BuildingKind role; bool cottage; } VillageLot;
static VillageLot village_lot(int town,int index) {
    static const float row[]={-44,-30,-15,15,30,44},col[]={-28,-10,10,28};
    int i=index%4,j=index/4;
    float bend=town==0||town==4?1.1f:town==3?-1.2f:town==2?.6f:0;
    bool inner=i==1||i==2;
    BuildingKind role=inner&&(j==2||j==3)?SHOP
                          :!inner&&(j==0||j==5)?STOREHOUSE
                          :!inner&&(j==1||j==4)?WORKSHOP:HOME;
    return (VillageLot){col[i]+bend*sinf(j*1.4f+i),row[j]+.48f*cosf(j+i*1.8f),
                        (i>1?-1:1)*LEAF_PI*.5f,.94f+.035f*((j*3+i)%5),role,
                        inner&&(i+j)%4==0};
}
Vec3 village_blueprint(BuildingKind kind,bool cottage,uint32_t seed) {
    float a=leaf_unit(leaf_hash2((int32_t)seed,1)),b=leaf_unit(leaf_hash2((int32_t)seed,2));
    float c=leaf_unit(leaf_hash2((int32_t)seed,3));
    float w,l,h=2.70f+.55f*c;
    switch(kind) {
    case HALL: w=9+.65f*a;l=7.2f+.60f*b;h=3.15f+.75f*c;break;
    case SHOP: w=6.3f+1.2f*a;l=5.8f+1.5f*b;break;
    case WORKSHOP:case STOREHOUSE:
        w=7.6f+1.4f*a;l=6.9f+1.3f*b;h=3.15f+.75f*c;break;
    case FARM: return V3(10,3,9);
    default: w=cottage?4.8f+a:5.9f+1.95f*a;l=cottage?4.6f+1.2f*b:5.2f+2.1f*b;break;
    }
    return V3(1.48f*w,h,1.55f*l);
}
static bool village_rail_buffer(const Railway *r,Vec3 p,float radius) {
    if(p.x < -550-radius || p.x > 335+radius || p.z < 150-radius || p.z > 415+radius) return false;
    for(int i=0;i<3;++i) {
        Vec3 t=rail_stations[i].pos;
        if(fabsf(p.x-t.x)<8+radius && fabsf(p.z-t.z-3.25f)<4+radius) return true;
    }
    for(int i=0;i<2;++i) {
        const ArcPath *path=&r->routes[i].rail;
        for(int j=1;j<path->count;++j)
            if(village_segment_distance(p,path->points[j-1],path->points[j])<radius) return true;
    }
    return false;
}
static void make_buildings(Game *g) {
    Railway rail={0};
    railway_generate(&rail,g->terrain);
    for(int t=0;t<TOWN_COUNT;++t) {
        uint32_t used=0;
        int starters[2]={-1,-1};
        if(g->terrain->reference_grid){
            /* R39 founds each village with the two closest residential
               blueprints, keeping their source lot identity. Reserve them
               before selecting other, planned plots. */
            for(int n=0;n<2;n++){
                float best=1e20f;
                for(int lot=0;lot<24;lot++){
                    if(used&(1u<<lot))continue;
                    VillageLot q=village_lot(t,lot);
                    if(q.role!=HOME)continue;
                    float d=q.x*q.x+q.z*q.z;
                    if(d<best){best=d;starters[n]=lot;}
                }
                if(starters[n]>=0)used|=1u<<starters[n];
            }
            if(starters[1]<starters[0]){
                int swap=starters[0];starters[0]=starters[1];starters[1]=swap;
            }
        }
        unsigned farm_index=0;
        for(int k=0;k<24;++k) {
            int capacity=economy_farm_capacity(t);
            bool farm=capacity>0&&(k==1||k==7||(capacity>=4&&(k==14||k==21))||(capacity>=6&&(k==10||k==17)));
            BuildingKind need=k==0?HALL:farm?FARM:k==2?HOME:k==3?SHOP:k==4?WORKSHOP:k==5?SHRINE:k==6?STOREHOUSE:HOME;
            bool any=k>6 && !farm && k!=8 && k!=9 && k!=11;
            VillageLot choice={0,0,0,1,need,false};
            uint32_t seed=(uint32_t)((t+1)*1000+32+k);
            int founder_lot=k==2?starters[0]:k==8?starters[1]:-1;
            if(founder_lot>=0){
                choice=village_lot(t,founder_lot);
                choice.yaw=copysignf(1.5708f,choice.yaw);
                seed=(uint32_t)((t+1)*1000+founder_lot);
            }else if(need==HALL)
                choice=(VillageLot){45,0,-LEAF_PI*.5f,1,HALL,false};
            else if(need==FARM) {
                static const float standard[][2]={{-43,-40},{-43,40},{43,-40},{43,40}};
                static const float grain[][2]={{-43,-40},{-43,-26},{-43,27},{-43,42},{43,-40},{43,40}};
                const float (*farms)[2]=capacity==6?grain:standard;
                choice.x=farms[farm_index][0];choice.z=farms[farm_index++][1];
            } else if(need==SHRINE)
                choice=(VillageLot){-44,2.2f,LEAF_PI*.5f,1,SHRINE,false};
            else {
                float score=1e9f;
                int picked=-1;
                for(int i=0;i<24;++i) {
                    if(used&(1u<<i)) continue;
                    VillageLot lot=village_lot(t,i);
                    if(!any && lot.role!=need) continue;
                    uint32_t key=(uint32_t)((t+1)*1000+i);
                    Vec3 dim=village_blueprint(lot.role,lot.cottage,key);
                    if(village_rail_buffer(&rail,village_world(t,lot.x,lot.z),
                                          .5f*hypotf(dim.x,dim.z)*lot.scale+1))
                        continue;
                    float d=fabsf(lot.z)+.35f*fabsf(lot.x);
                    if(d<score) { score=d;choice=lot;picked=i;seed=key; }
                }
                if(picked>=0) used|=1u<<picked;
                else {
                    choice.x=k%2?50:-50;
                    choice.z=-35+4*k;
                    choice.yaw=k%2?-LEAF_PI*.5f:LEAF_PI*.5f;
                }
            }
            Vec3 pos=village_world(t,choice.x,choice.z);
            Vec3 size=vmul(village_blueprint(choice.role,choice.cottage,seed),choice.scale);
            bool source_initial=g->terrain->reference_grid&&(founder_lot>=0||k==0||(k==1&&farm));
            if(source_initial&&need==HALL){
                choice.yaw=-1.5708f;
                Vec3 raw=village_blueprint(HALL,false,80u+(unsigned)t%4u);
                size=V3(raw.x*1.22f,raw.y*1.12f,raw.z*1.12f);
            }
            if(!source_initial&&village_rail_buffer(&rail,pos,.5f*hypotf(size.x,size.z)+1)) {
                /* Keep authored rail lanes clear without changing the lot's role. */
                for(int retry=0;retry<6;++retry) {
                    choice.z-=6;
                    pos=village_world(t,choice.x,choice.z);
                    if(!village_rail_buffer(&rail,pos,.5f*hypotf(size.x,size.z)+1)) break;
                }
            }
            float hp=choice.role==HALL?40:choice.role==FARM?18:28;
            g->buildings[g->building_count++]=(Building){
                .pos=on_land(g,pos.x,pos.z),.width=size.x,.length=size.z,.height=size.y,
                .yaw=village_yaw(t)+choice.yaw,.hp=hp,.max_hp=hp,.town=t,
                .role=choice.role,.seed=seed,.source_room=g->terrain->reference_grid&&choice.role!=FARM&&choice.role!=SHRINE?0xA7:0,
                .source_cottage=choice.role==HOME&&choice.cottage,.built=(!g->terrain->reference_grid&&k==0)||k==2||k==8||(k==1&&farm)
            };
        }
    }
}
/* Settlement plots never move during play. Index every potential house so
   construction, destruction and rewinding need no index rebuild. */
void game_reindex_buildings(Game *g) {
    SpatialEntry data[MAX_BUILDINGS];
    for (int j = 0; j < g->building_count; ++j) {
        const Building *b = &g->buildings[j];
        float u=.5f*b->width,v=.5f*b->length;
        float w=fabsf(cosf(b->yaw))*u+fabsf(sinf(b->yaw))*v;
        float l=fabsf(sinf(b->yaw))*u+fabsf(cosf(b->yaw))*v;
        data[j] = (SpatialEntry){{b->pos.x-w, b->pos.z-l, b->pos.x+w, b->pos.z+l}, (uint32_t)j, 1};
    }
    if (!spatial_fixed_build(&g->terrain->building_grid, data, g->building_count, 16))
        g->terrain->building_grid.cell_size = 0;
}

size_t game_building_candidates(const Game *g, RectXZ rect, uint32_t *out, size_t capacity) {
    if (!g || (capacity && !out))
        return 0;
    SpatialResult found;
    if (g->terrain && spatial_fixed_query(&g->terrain->building_grid, rect, 1, out, capacity, &found))
        return found.matched < capacity ? found.matched : capacity;
    size_t n = (size_t)g->building_count;
    if (n > capacity)
        n = capacity;
    for (size_t i = 0; i < n; ++i)
        out[i] = (uint32_t)i;
    return n;
}

/* Side experiences have a dedicated level floor. The living world terrain
   is unchanged, and saves regenerate the same isolated trial terrain. */
static void trial_flatten(Terrain *terrain,PlayMode mode){
    if(mode!=ARENA&&mode!=WAVES)return;
    if(!terrain->seed)for(int z=352;z<=368;z++)for(int x=352;x<=368;x++){
        float d=hypotf((x-360)*REFERENCE_CELL,(z-360)*REFERENCE_CELL);
        float f=1-smoothstep(23,39,d);int index=z*REFERENCE_STRIDE+x;
        terrain->reference_height[index]=lerpf(terrain->reference_height[index],0,f);
    }
    for(int z=176;z<=184;z++)for(int x=176;x<=184;x++){
        float d=hypotf((x-180)*CELL_SIZE,(z-180)*CELL_SIZE);
        float f=1-smoothstep(23,39,d);
        int index=z*TERRAIN_STRIDE+x;
        terrain->height[index]=lerpf(terrain->height[index],0,f);
    }
}
void game_init(Game *g, Terrain *t, uint32_t seed, Species s, PlayMode mode) {
    memset(g, 0, sizeof *g);
    g->terrain = t;
    g->seed = seed;
    g->source_life_serial=24;
    g->rng = seed ^ 0xc0ffeeu;
    g->mode = mode;
    terrain_generate(t, seed);
    trial_flatten(t,mode);
    bool open_world=mode==STORY || mode==SANDBOX;
    g->hero = (Hero){.body = {.pos = on_land(g, OPENING_X, open_world?OPENING_Z:-3.f),
                              .grounded = true,
                              .mass = 1,
                              .friction = 9,
                              .gravity_scale = 1,
                              .radius = .42f},
                     .species = s,
                     .hp = 100,
                     .ink = mode==STORY?magic_rank_data(1)->capacity:30,
                     .max_ink = mode==STORY?magic_rank_data(1)->capacity:30,
                     .stamina = 100,
                     .rank = mode == SANDBOX ? 5 : 1,
                     .coins = 18,
                     .rice = 2,
                     .pots = 2,
                     .yaw = open_world?OPENING_YAW:0};
    AirClimate air = climate_air(REGION_HOLLOW, 0);
    g->wind = g->ambient_wind = air.shear;
    g->humidity = g->ambient_humidity = air.humidity;
    g->temperature = g->ambient_temperature = air.temperature;
    g->pressure = g->ambient_pressure = air.pressure;
    g->gravity = 1;
    g->season = SPRING;
    if (mode == STORY || mode == SANDBOX) {
        bool first_visit;
        exploration_enter(&g->exploration, region_at(g->hero.body.pos), &first_visit);
    }
    for (int i = 0; i < TOWN_COUNT; i++) {
        Town *v = &g->towns[i];
        /* Keep the original founding census and provisions. */
        unsigned variation=t->reference_grid?world_founder_variation(seed,(unsigned)i):0;
        v->population = 4 + (i+variation)%3;
        v->food = 18 + variation;
        v->tools = 5;
        v->trust = t->reference_grid?(town_defs[i].human?-10:0):(town_defs[i].human?-8:12);
        v->wealth = 16;
        v->weapons = 2;
        v->armor = 0;
    }
    make_buildings(g);
    game_reindex_buildings(g);
    if(!trial_active(g))objects_init(g);
    if (mode == ARENA || mode == WAVES) {
        trial_start(g, mode == WAVES ? TRIAL_SIEGE : TRIAL_GAUNTLET, TRIAL_NORMAL, 0);
    } else if (mode == TRAINING) {
        g->wave = 1;
        g->hero.rank = 5;
        g->hero.ink = g->hero.max_ink = 45;
        game_spawn(g, WISP, on_land(g, -4, 7), true, false, -1);
        game_spawn(g, WOLF, on_land(g, 5, 8), true, false, -1);
    } else {
        /* The opening circle is a social area, not a combat spawn. The
           first roaming moth guards the approach beyond the garden. */
        if(!t->reference_grid){
        game_spawn(g, LANTERN_MOTH, on_land(g, 35, 55), true, false, -1);
        game_spawn(g, WOLF, on_land(g, -14, 27), true, false, -1);
        game_spawn(g, GUARDIAN, on_land(g, 0, 68), true, false, -1);
        game_spawn(g, FOX, on_land(g, 5, -10), false, true, -1);
        game_spawn(g, DEER, on_land(g, -9, 12), false, false, -1);
        }
        community_found(g);
        city_households(g);
        chronicle_initialize(g,true);
        landmarks_init(g);
        if(t->reference_grid)matter_install_world(g);
        ecology_init(g);
        source_initial_registry(g,false);
        resources_init(g);
        if(!t->reference_grid)matter_install_world(g);
    }
    if (mode == STORY)
        community_record(g, CIVIC_PLAYER, -1,
                         "A misplaced closing parenthesis called a wanderer into the world.");
    land_use_sync(g);
    magic_teach_slots(g);
    if (mode == SANDBOX)
        creative_init(g);
    deeds_reveal(g);
    game_notice(
        g, mode == SANDBOX
               ? "Creative: all ranks and infinite Ink."
               : "Welcome, Wanderer. Explore, practice glyphcraft, and make your own history.");
}
static int count_buildings(Game *g, int i, int kind) {
    int n = 0;
    for (int k = 0; k < g->building_count; k++) {
        Building *b = &g->buildings[k];
        if (b->town == i && b->role == kind && b->built && b->hp > 0)
            n++;
    }
    return n;
}
static void build_next(Game *g, int i) {
    Town *v = &g->towns[i];
    if(v->hunger||v->population<2||v->food<3+2*economy_demand(v->population))return;
    int homes=count_buildings(g,i,HOME),farms=count_buildings(g,i,FARM);
    int desired=(int)fminf(economy_farm_capacity(i),fmaxf(1,(v->population+6)/7));
    BuildingKind role;
    if(farms<desired)role=FARM;
    else if(v->population>=4*homes-2)role=HOME;
    else if(v->population>=10&&!count_buildings(g,i,SHOP))role=SHOP;
    else if(v->population>=16&&!count_buildings(g,i,WORKSHOP))role=WORKSHOP;
    else if(v->population>=20&&!count_buildings(g,i,STOREHOUSE))role=STOREHOUSE;
    else if(g->terrain->reference_grid&&v->population>=18&&!count_buildings(g,i,HALL))role=HALL;
    else if(v->population>=24&&!count_buildings(g,i,SHRINE))role=SHRINE;
    else return;
    TownResearch *r=&g->polity.research[i];
    if(r->wood<5||r->stone<3||v->tools<1)return;
    int best=-1;float dist=1e9f;
    for(int k=0;k<g->building_count;k++){
        Building *b=&g->buildings[k];
        if(b->town!=i||b->role!=role||b->built||(k%24>=12&&role!=FARM))continue;
        float d=xzdist(b->pos,town_defs[i].pos);if(d<dist){best=k;dist=d;}
    }
    if(best<0)return;
    g->buildings[best].built=true;r->wood-=5;r->stone-=3;v->tools--;
    const char *name=role==SHOP?"market":role==FARM?"farm":role==WORKSHOP?"workshop":role==STOREHOUSE?"storehouse":role==SHRINE?"shrine":role==HALL?"civic hall":"house";
    char msg[96];snprintf(msg,sizeof msg,"%s built a %s.",town_defs[i].name,name);
    community_record(g,CIVIC_REPAIR,i,msg);

}
/* R39 civic-growth-step runs AFTER all villages produce and dispatch.
 * Its health check sees the actual post-export stores. The existing city,
 * military, research and population modules are later independent phases. */
#include "r39_construction.h"
const SourceCivicPlot *civic_source_plots(size_t *count){
    if(count)*count=sizeof source_civic_plots/sizeof *source_civic_plots;
    return source_civic_plots;
}
static bool plot_matches(const Game *g,int slot,const SourceCivicPlot *p){
    const Building *b=&g->buildings[slot];
    if(b->town!=p->town||b->role!=p->role||g->city_lots[slot].assigned)return false;
    return p->role==FARM?xzdist(b->pos,V3(p->x,0,p->z))<.1f:p->role==HALL||b->seed==p->seed;
}
bool civic_source_plot_built(const Game *g,const SourceCivicPlot *p){
    if(p->bit<32)return (g->civic_plot_mask[p->town]&(1u<<p->bit))!=0;
    for(int k=0;k<g->building_count;k++)if(g->buildings[k].built&&plot_matches(g,k,p))return true;
    return false;
}
unsigned civic_source_plot_health(const SourceCivicPlot *p){
    switch(p->role){case CIVIC_PLOT_STALL:return 6;case CIVIC_PLOT_GATE:return 12;case CIVIC_PLOT_BENCH:return 12;default:return 4;}
}
bool civic_source_plot_intact(const Game *g,const SourceCivicPlot *p){
    return civic_source_plot_built(g,p)&&(p->bit>=32||g->source_plot_damage[p->town][p->bit]<civic_source_plot_health(p));
}
bool source_soldier_active(const Game *g,const Creature *c){
    if(!c||!c->alive||!c->soldier||c->town<0||c->town>=TOWN_COUNT||c->role<0||c->role>=10)return false;
    const Town *v=g->towns+c->town;return !v->destroyed&&v->population>0&&c->role<v->army&&g->source_soldier_damage[c->town][c->role]<8;
}
bool civic_source_prop_at(const Game *g,int town,int role,float x,float z){
    size_t n;const SourceCivicPlot *p=civic_source_plots(&n);
    for(size_t k=0;k<n;k++)if(p[k].town==town&&p[k].role==role&&
       fabsf(p[k].x-x)<.1f&&fabsf(p[k].z-z)<.1f)return civic_source_plot_intact(g,p+k);
    return false;
}
static const SourceCivicPlot *next_plot(const Game *g,int town,int role){
    size_t n;const SourceCivicPlot *p=civic_source_plots(&n);
    for(size_t k=0;k<n;k++)if(p[k].town==town&&p[k].role==role&&!civic_source_plot_built(g,p+k))return p+k;
    return NULL;
}
static bool materialize_plot(Game *g,const SourceCivicPlot *p){
    int town=p->town;
    if(p->bit<32){
        g->civic_plot_mask[town]|=1u<<p->bit;
        if(p->role==CIVIC_PLOT_STALL)g->civic_stalls[town]=1;
        if(p->role==CIVIC_PLOT_BENCH)g->civic_workbenches[town]=1;
        return true;
    }
    int best=-1;
    for(int k=0;k<g->building_count;k++){
        const Building *b=&g->buildings[k];
        if(b->town!=town||b->built||g->city_lots[k].assigned||
           (g->city_projects[town].active&&g->city_projects[town].slot==k+1))continue;
        if(plot_matches(g,k,p)){best=k;break;}
    }
    /* Preserve every other reserved founding lot. If the compact initial
       table omitted this blueprint, append it without consuming a new ID. */
    if(best<0){if(g->building_count>=MAX_BUILDINGS)return false;best=g->building_count++;}
    Building b={.pos=on_land(g,p->x,p->z),.yaw=p->yaw,.town=p->town,.role=p->role,
        .seed=p->seed,.built=true,.source_room=p->role==FARM?0:0xA7,.source_cottage=p->cottage};
    Vec3 raw=room_blueprint(&b);
    b.width=raw.x*p->sx;b.height=raw.y*p->sy;b.length=raw.z*p->sz;
    b.hp=b.max_hp=p->role==HALL?40:p->role==FARM?18:28;
    g->buildings[best]=b;g->source_building_ids[best]=p->id;g->room_doors[best]=(RoomDoorState){0};
    game_reindex_buildings(g);
    return true;
}
uint16_t game_civic_growth_step(Game *g,int i){
    Town *v=&g->towns[i];TownResearch *r=&g->polity.research[i];
    if(v->destroyed||v->population<2||v->hunger||v->food<3+2*economy_demand(v->population))return 0;
    int pop=v->population,homes=count_buildings(g,i,HOME),cap=4*homes;
    int wood=(int)r->wood+(pop/4>0?pop/4:1),stone=(int)r->stone+(pop/6>0?pop/6:1);
    int desired=(int)fminf(economy_farm_capacity(i),fmaxf(1,(pop+6)/7));
    const SourceCivicPlot *p=NULL;
    if(count_buildings(g,i,FARM)<desired)p=next_plot(g,i,FARM);
    else if(pop>=cap-2&&(p=next_plot(g,i,HOME))){}
    else if(pop>=10&&!count_buildings(g,i,SHOP)&&(p=next_plot(g,i,SHOP))){}
    else if(pop>=16&&!count_buildings(g,i,WORKSHOP)&&(p=next_plot(g,i,WORKSHOP))){}
    else if(pop>=20&&!count_buildings(g,i,STOREHOUSE)&&(p=next_plot(g,i,STOREHOUSE))){}
    else if(pop>=12&&!g->civic_stalls[i])p=next_plot(g,i,CIVIC_PLOT_STALL);
    else if(pop>=18&&!count_buildings(g,i,HALL))p=next_plot(g,i,HALL);
    else if(pop>=15&&town_defs[i].human&&g->civic_workbenches[i]==0)p=next_plot(g,i,CIVIC_PLOT_BENCH);
    else if(pop>=24){
        const int roles[]={CIVIC_PLOT_STALL,CIVIC_PLOT_GARDEN,CIVIC_PLOT_GATE,CIVIC_PLOT_LANTERN};
        for(unsigned k=0;k<sizeof roles/sizeof *roles&&!p;k++)p=next_plot(g,i,roles[k]);
    }
    uint16_t built=0;
    if(p&&wood>=5&&stone>=3&&v->tools&&materialize_plot(g,p)){
        wood-=5;stone-=3;v->tools--;built=p->id;
        if(p->role==HOME)cap+=4;
        static const char *name[]={"residence","shop","farm","workshop","village-hall","shrine","storehouse","frontier-stall","village-garden","village-gate","frontier-lantern","artifact-workbench"};
        char msg[96];snprintf(msg,sizeof msg,"%s constructed a %s.",town_defs[i].name,name[p->role]);
        community_record(g,CIVIC_REPAIR,i,msg);
    }
    if(v->turns%2==0&&pop<cap&&pop<96){
        v->population++;v->food-=2;
        if(v->turns%6==0&&g->civic_birth_due[i]<96)g->civic_birth_due[i]++;
    }
    r->wood=(uint8_t)(wood>250?250:wood);r->stone=(uint8_t)(stone>250?250:stone);
    return built;
}
void game_civic_reference_turn(Game *g){
    economy_begin(g);
    community_deliver_cargo(g);
    economy_reference_deliver(g);
    for(int i=0;i<TOWN_COUNT;i++){
        Town *v=&g->towns[i];
        bool lost=false;
        for(int k=0;k<g->building_count;k++){
            const Building *b=&g->buildings[k];
            if(b->town==i&&b->role==HALL&&b->built&&b->hp<=0&&!g->city_lots[k].assigned){lost=true;break;}
        }
        if(lost&&!v->destroyed){
            /* The source marks a destroyed hall closed immediately, then
               evacuates at the civic rate rather than deleting everyone. */
            v->destroyed=true;v->food=v->tools=0;
            community_record(g,CIVIC_CONFLICT,i,"The civic hall fell; families are evacuating.");
        }
        if(!v->destroyed&&v->population>0)v->turns++;
        economy_produce(g,i,count_buildings(g,i,FARM),count_buildings(g,i,WORKSHOP),count_buildings(g,i,HOME));
        v->wealth=(int)fminf(200,v->wealth+v->population/3);
        /* Source suspicion uses the timestamped school-law clock, not civic turns. */
    }
    economy_dispatch(g);
    for(int i=0;i<TOWN_COUNT;i++)game_civic_growth_step(g,i);
    economy_reference_resettle(g);
}
void game_economy(Game *g) {
    bool source=g->terrain->reference_grid;
    if(source)game_civic_reference_turn(g);
    else{
    economy_begin(g);
    community_deliver_cargo(g);
    for(int i=0;i<TOWN_COUNT;i++){
        Town *v=&g->towns[i];v->turns++;
        if(v->destroyed)continue;
        if(!count_buildings(g,i,HALL)){
            economy_ruin(g,i);
            char msg[96];snprintf(msg,sizeof msg,"%s lost its civic hall and disbanded.",town_defs[i].name);
            community_record(g,CIVIC_CONFLICT,i,msg);continue;
        }
        economy_produce(g,i,count_buildings(g,i,FARM),count_buildings(g,i,WORKSHOP),count_buildings(g,i,HOME));
        build_next(g,i);
        v->wealth += v->population / 3;
        if (v->wealth > 200)
            v->wealth = 200;
        if (v->suspicion > 0)
            v->suspicion--;
        int capacity = (int)community_food_storage(g, i);
        if (v->food > capacity)
            v->food = capacity;
    }
    }
    economy_refugees(g);
    if(!source)civic_roads_tick(g);
    city_growth_tick(g);
    community_tick(g);
    conquest_turn(g);
    if(source)city_households(g);
    life_needs_tick(g);
    if(source){resident_reference_minds_tick(g);ecology_reference_recover_citizens(g);ecology_tick(g,20.f);}
    if(!source)city_households(g);
    if(source)civic_roads_tick(g);
    chronicle_tick(g);
    land_use_sync(g);
    if(!source)economy_dispatch(g);
    market_dispatch(g);
}
bool field_contains(const Field *f, Vec3 p) {
    if (!f->active)
        return false;
    float dx = p.x - f->pos.x, dz = p.z - f->pos.z, d2 = dx * dx + dz * dz;
    if (p.y - f->pos.y > f->height || p.y < f->pos.y - (f->atmospheric?1:.08f))
        return false;
    switch (f->shape) {
    case DISC:
        return d2 <= f->radius * f->radius;
    case RING:
        return d2 >= .1764f * f->radius * f->radius && d2 <= f->radius * f->radius;
    case BEAM:
        return fabsf(dx * sinf(f->yaw) + dz * cosf(f->yaw)) <= f->radius &&
               fabsf(dx * cosf(f->yaw) - dz * sinf(f->yaw)) <= fmaxf(.65f, .24f * f->radius);
    }
    return false;
}
/* The wind acts in an annulus of bounded horizontal acceleration.
   Source force uses strength in [0,1]; Field.power stores four times it. */
bool vortex_core_contains(const Field *f,Vec3 p){
    return f->atmospheric&&f->active&&xzdist(f->pos,p)<f->radius*.72f;
}
Vec3 field_vector(const Field *f, Vec3 p) {
    if (!field_contains(f, p))
        return V3(0, 0, 0);
    Vec3 d = vsub(p, f->pos);
    d.y = 0;
    float l=vlen(d);
    if(f->atmospheric){
        if(l<.05f||l>=f->radius)return V3(0,0,0);
        float strength=clampf(f->power*.25f,0,f->source==NATURAL?.65f:1);
        float a=(3+8*strength)*(1-l/f->radius);
        Vec3 u=vmul(d,1/l);
        return V3(a*(u.z-.55f*u.x),0,a*(-u.x-.55f*u.z));
    }
    float falloff=f->shape==BEAM?.9f:fmaxf(.22f,1-.65f*l/fmaxf(.01f,f->radius));
    float power=3.2f*f->power*falloff;
    Vec3 u = l >= .08f ? vmul(d, 1 / l) : V3(0, 0, 0);
    switch (f->flow) {
    case ATTRACT:
        return vmul(u, -power);
    case REPEL:
        return vmul(u, power);
    case ORBIT:
        return vmul(V3(u.z - .36f * u.x, 0, -u.x - .36f * u.z), power);
    case JET:
        return vmul(V3(sinf(f->yaw), 0, cosf(f->yaw)), power);
    case UPDRAFT:
        return V3(0,12*f->power,0);
    }
    return V3(0, 0, 0);
}
/* Source heights are local to the terrain, not a flat slab at the
 * anchor. Preserve a deliberately elevated anchor's offset and water level. */
static Vec3 field_local_point(const Game *g,const Field *f,Vec3 p){
    if(g&&g->terrain&&!f->atmospheric){
        if(source_physics_active(g))p.y+=f->pos.y-terrain_height(g->terrain,p.x,p.z);
        else p.y-=water_magic_height(g->terrain,p.x,p.z)-water_magic_height(g->terrain,f->pos.x,f->pos.z);
    }
    return p;
}
bool field_contains_world(const Game *g,const Field *f,Vec3 p){return field_contains(f,field_local_point(g,f,p));}
Vec3 field_vector_world(const Game *g,const Field *f,Vec3 p){if(source_physics_active(g)&&f->atmospheric)p.y=f->pos.y;return field_vector(f,field_local_point(g,f,p));}
float weave_price_native(const Field *f){
    float total=f->radius+f->power+f->life;bool ink=f->source==ARCANE;
    return (ink?4+ceilf(total/5):total<=4?1:1+ceilf(total/9))+
        (f->speed>(ink?12:8)?1:0)+fmaxf(0,ceilf((f->height-2)/2));
}
void weave_begin(Game *g,Field *f,int rank){
    WeaveRuntime *r=&g->weave_runtime[f-g->fields];
    g->weave_born[f-g->fields]=g->time;
    g->vortex_absorbed_status[f-g->fields]=false;
    *r=(WeaveRuntime){.initialized=true,.rank=(uint8_t)clampf(rank,1,5),
        .next_hit=g->time+(f->atmospheric?.7f:f->speed>0?0:.45f)};
}
static WeaveRuntime *weave_clock(Game *g,Field *f){
    WeaveRuntime *r=&g->weave_runtime[f-g->fields];
    if(!r->initialized){
        weave_begin(g,f,g->mode==STORY?g->hero.rank:5);
        for(int j=0;j<g->creature_count;j++)if(f->contacted[j/64]&(UINT64_C(1)<<(j%64)))r->hit_seed[j]=g->creatures[j].seed;
    }
    return r;
}
void weave_launched(Game *g,Field *f){weave_clock(g,f)->next_hit=g->time;}
static bool weave_ordinary_foe(const Creature *c){
    return c->alive&&c->gape<=0&&!c->boss_anchored&&c->species!=SHELL&&c->species!=DASH&&c->species!=RIVAL_DARUMA&&!beast_is_boss(c->species)&&c->species!=KAKKO_BODY;
}
static void weave_impulse(Body *body,Vec3 impulse,float dt,float cap,bool horizontal){
    if(horizontal)impulse.y=0;
    if(vdot(impulse,impulse)<.01f)return;
    body->velocity=vadd(body->velocity,vmul(impulse,dt/fmaxf(.4f,body->mass)));
    float speed=hypotf(body->velocity.x,body->velocity.z);
    if(speed>cap){body->velocity.x*=cap/speed;body->velocity.z*=cap/speed;}
}
static void field_witness(Game *g, Field *f) {
    if(g->terrain->reference_grid){if(!f->atmospheric)community_source_field_witness(g,f,NULL);return;}
    if (f->witnessed || g->mode != STORY)
        return;
    int town = game_nearest_town(f->pos, 75);
    if (town < 0)
        return;
    for (int i = 0; i < g->creature_count; i++) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->sapient && c->town == town && xzdist(c->body.pos, f->pos) < 22) {
            Town *v = &g->towns[town];
            v->trust -= f->source == ARCANE ? 12 : 6;
            v->suspicion += f->source == ARCANE ? 20 : 10;
            community_witness_magic(g, town, f->pos);
            f->witnessed = true;
            game_notice(g, "Forbidden weaving was witnessed. Local trust has fallen.");
            return;
        }
    }
}
void game_burst(Game *g, Vec3 p, Color c, int n) {
    for (int i = 0, k = 0; i < MAX_PARTICLES && k < n; i++)
        if (g->particles[i].life <= 0) {
            float a = random01(g) * LEAF_TAU, s = 1 + random01(g) * 4, l = .35f + random01(g) * .6f;
            g->particles[i] = (Particle){p,
                                         V3(cosf(a) * s, 1 + random01(g) * 3, sinf(a) * s),
                                         l,
                                         l,
                                         .06f + random01(g) * .12f,
                                         c};
            k++;
        }
}
typedef struct{float hp,damage;uint8_t poise,gapes;} SourceCombatFoe;
#include "r39_combat.h"
static const SourceCombatFoe *source_foe(const Game *g,Species s){
    if(!g->terrain||!g->terrain->reference_grid||g->mode!=STORY||(unsigned)s>FROG||source_combat_foes[s].hp<=0)return NULL;
    return source_combat_foes+s;
}
void game_set_adventure_difficulty(Game *g,unsigned choice){g->source_adventure_difficulty=choice==0?1:choice==2?2:0;}
unsigned game_adventure_difficulty(const Game *g){return g->source_adventure_difficulty==1?0:g->source_adventure_difficulty==2?2:1;}
static float difficulty_value(unsigned code,AdventureFactor factor){
    static const float values[3][4]={{1,1,1,1},{.75f,.5f,1.5f,1},{1.5f,1.5f,.7f,1.3f}};
    return code<3&&(unsigned)factor<4?values[code][factor]:1.f;
}
float source_difficulty_factor(const Game *g,AdventureFactor factor){
    return g&&g->terrain&&g->terrain->reference_grid&&g->mode==STORY?difficulty_value(g->source_adventure_difficulty,factor):1.f;
}
int source_difficulty_count(const Game *g,float amount,AdventureFactor factor){
    return amount>0?(int)fmaxf(1,ceilf(amount*source_difficulty_factor(g,factor)-.001f)):0;
}
static float source_foe_base_hearts(const Game *g,Species s){const SourceCombatFoe *f=source_foe(g,s);return f?f->hp:0;}
float source_foe_max_hearts(const Game *g,Species s){return source_difficulty_count(g,source_foe_base_hearts(g,s),ADVENTURE_HP);}
static unsigned source_spawn_difficulty(const Game *g,const Creature *c){
    return c>=g->creatures&&c<g->creatures+g->creature_count?g->source_foe_difficulty[c-g->creatures]:g->source_adventure_difficulty;
}
static float source_spawn_hearts(const Game *g,const Creature *c){
    float base=source_foe_base_hearts(g,c->species);
    return base>0?fmaxf(1,ceilf(base*difficulty_value(source_spawn_difficulty(g,c),ADVENTURE_HP)-.001f)):0;
}
int source_foe_reward_mon(const Game *g,const Creature *c,int base){
    return base>0?(int)fmaxf(1,ceilf(base*difficulty_value(source_spawn_difficulty(g,c),ADVENTURE_MON)-.001f)):0;
}
float source_foe_scale(const Game *g,const Creature *c){
    float hearts=source_spawn_hearts(g,c);
    return hearts>0&&c->max_hp>0?c->max_hp/hearts:4.f;
}
float source_foe_hit_hearts(const Game *g,Species s){const SourceCombatFoe *f=source_foe(g,s);return f?f->damage:0;}
bool source_foe_poise(const Game *g,const Creature *c){const SourceCombatFoe *f=source_foe(g,c->species);return f&&f->poise;}
float source_foe_emerge_duration(const Creature *c){
    if(c->species==OPEN_PARENTHESIS)return 1.f+.15f*(c->role&7);
    if(c->species==REDACTOR)return 1.9f;
    if(c->species>=LANTERN_MOTH&&c->species<=REDACTOR)return .8f;
    return .9f;
}
static const SourceFoeLife *source_life(const Game *g,const Creature *c){
    if(!g->terrain||!g->terrain->reference_grid||g->mode!=STORY||c<g->creatures||c>=g->creatures+g->creature_count)return NULL;
    const SourceFoeLife *p=g->source_foe_life+(c-g->creatures);
    return p->seed==c->seed?p:NULL;
}
float source_foe_emerge_age(const Game *g,const Creature *c){
    const SourceFoeLife *p=source_life(g,c);
    return p&&p->born_valid&&c->alive?fmaxf(0,g->time-p->born):-1;
}
float source_foe_dying_age(const Game *g,const Creature *c){
    const SourceFoeLife *p=source_life(g,c);
    float age=p?g->time-p->dead_at:-1;
    return p&&p->dying&&!c->alive&&age>=0&&age<=.8f?age:-1;
}
void source_foe_die(Game *g,Creature *c){
    if(!source_foe(g,c->species))return;
    SourceFoeLife *p=g->source_foe_life+(c-g->creatures);
    p->seed=c->seed;p->dying=true;p->dead_at=g->time;
    c->hp=0;c->attack=0;c->recover=0;c->body.velocity=V3(0,0,0);
}

float game_damage_status_limit(Game *g,Creature *c,float amount,unsigned flags,float max_dealt){
    if(!c||!c->alive||c->species==KAKKO_BODY||c->gape>0||amount<=0)return 0;
    if(g->terrain->reference_grid&&(g->mode==STORY||g->mode==SANDBOX)&&c->soldier){
        float before=c->hp;
        source_civic_damage(g,SHOT_SOLDIER,(int)(c-g->creatures),fminf(amount,max_dealt)*.25f);
        return before-c->hp;
    }
    bool custom=mod_combat_bound(c);
    const SourceCombatFoe *source=custom?NULL:source_foe(g,c->species);
    float scale=source?source_foe_scale(g,c)*.25f:1.f;
    bool dot=(flags&(DAMAGE_DOT|DAMAGE_FIELD))!=0,marked=!dot&&!(flags&DAMAGE_WEAVE)&&elemental_marked(g,c);
    if(c->shield&&!(flags&(DAMAGE_PIERCE|DAMAGE_BREAK))){
        if(source||(flags&DAMAGE_GUARD)){
            combat_block_event(g,c);return 0;
        }
        if(c->recover<=0)amount*=.45f;
    }
    /* Source +2 hearts, in native 4:1 creature-health units. Continuous
       damage never gets this bonus for every simulation substep. */
    float base=amount;
    if(marked)amount+=8;
    if(source){
        switch(c->species){
        case LANTERN_MOTH:if(flags&DAMAGE_STORM)amount+=8;break;
        case BRIAR_MAW:if(flags&DAMAGE_DOT)amount+=base;break;
        case GLASS_WISP:if(flags&(DAMAGE_BREAK|DAMAGE_SHATTER))amount+=8;break;
        case PAPER_MANTIS:if(c->recover>0&&c->rooting<=0)amount+=4;break;
        case RED_SENTINEL:if(c->rooting>0)amount+=8;break;
        case REDACTOR:if(c->recover>0||c->rooting>0)amount+=4;break;
        default:break;
        }
    }
    amount=fminf(amount,max_dealt)*scale;
    if (c->armored&&!source)
        amount = fmaxf(.05f, amount * .72f);
    if(g->terrain->reference_grid&&c->habitat&&!c->sapient)
        return ecology_reference_hit(g,c,amount*.25f,g->hero.body.pos)*4.f;
    float before_hp=c->hp;
    c->hp = fmaxf(0, c->hp - amount);
    if(source&&c->species==REDACTOR&&c->combat_stage<2){
        float floor=floorf(source_spawn_hearts(g,c)*(c->combat_stage==0?.60f:.25f))*source_foe_scale(g,c);
        c->hp=fminf(before_hp,fmaxf(c->hp,floor));
    }
    float dealt=before_hp-c->hp;
    if(custom)mod_combat_on_hurt(g,c,dealt,dot);
    if(source&&dealt>0&&c->species==REDACTOR)g->source_foe_life[c-g->creatures].gape_until=g->time+1.f;
    if(source&&(flags&DAMAGE_BREAK))c->shield=false;
    if(source&&dealt>0&&!dot&&!source->poise&&c->attack>=0&&xzdist(c->body.pos,g->hero.body.pos)<16){
        c->attack=0;c->recover=fmaxf(c->recover,.3f);c->shield=false;
    }
    if(!(flags&DAMAGE_FIELD)){if(flags&DAMAGE_DOT)combat_status_event(g,c,dealt,COMBAT_LABEL_BURN);else combat_damage_event(g,c,dealt);}
    if (c->citizen){
        resident_mind_threat(g,c,g->hero.body.pos);
        community_alarm(g, c->town);
    }
    if(!dot)game_burst(g, vadd(c->body.pos, V3(0, .7f, 0)), RGB(.94f, .6f, .29f), 5);
    if (c->hp <= 0 && !custom && beast_begin_gape(g, c))
        return dealt;
    if (c->hp <= 0) {
        if(!custom&&!source_physics_active(g))beast_release_brood(g, c);
        life_depart(g,c,true);
        if(custom)mod_combat_on_death(g,c);
        c->alive = false;
        if(source)source_foe_die(g,c);
        g->defeated++;
        community_raid_defeat(g, c);
        if (c->hostile&&(!g->terrain->reference_grid||g->mode!=STORY||source||custom))
            deeds_note(g, DEED_EVENT_FOE, c->species);
        if (c->citizen && c->town >= 0) {
            Town *v = &g->towns[c->town];
            if (c->soldier) {
                if (v->army > 0)
                    v->army--;
                v->casualties++;
                if (v->weapons > 0)
                    v->weapons--;
            } else if (v->population > 0)
                v->population--;
            v->trust -= 12;
        }
        if (c->hostile && (g->mode == STORY || g->mode == SANDBOX)) {
            if(custom){g->hero.xp+=12;g->hero.coins+=2;}else if(source){
                gear_source_rewards(g,c);
                gear_loot(g,c);
                g->combat.hitstop=fmaxf(g->combat.hitstop,.07f);
            }else{
                gear_loot(g,c);
                g->hero.xp += beast_is_boss(c->species) ? 35 : 12;
                g->hero.coins += beast_is_boss(c->species) ? 12 : 2;
                if (beast_is_boss(c->species)) {
                    g->colours++;
                    game_history(g, "The Wanderer defeated a Guardian and restored a colour.");
                    game_notice(g, "Guardian defeated. Colour restored!");
                }
            }
            magic_progression_step(g);
        } else if (c->town >= 0) {
            g->towns[c->town].trust -= 10;
            community_alarm(g, c->town);
        }
    }
    return dealt;
}
float game_damage_status(Game *g,Creature *c,float amount,unsigned flags){return game_damage_status_limit(g,c,amount,flags,INFINITY);}
void game_damage(Game *g,Creature *c,float amount){(void)game_damage_status(g,c,amount,0);}
void game_shoot(Game *g, Element e, float power, float speed) {
    for (int i = 0; i < MAX_PROJECTILES; i++)
        if (!g->shots[i].active) {
            foe_ai_shot_done(g,i,FOE_IGNORED);g->source_ground_shot[i]=0;
            Vec3 d = V3(sinf(g->hero.yaw), 0, cosf(g->hero.yaw));
            g->shots[i] = (Projectile){vadd(g->hero.body.pos, vadd(V3(0, .85f, 0), vmul(d, source_physics_active(g)?.45f:.7f))),
                                       vmul(d, speed),
                                       g->mode==STORY?fminf(1.8f,magic_rank_data(g->hero.rank)->reach/fmaxf(speed,1)):1.8f,
                                       g->mode==STORY?fminf(power+gear_stats(&g->hero).spell*(g->terrain->reference_grid?4:1),4*magic_rank_data(g->hero.rank)->shot_cap):power+gear_stats(&g->hero).spell,
                                       e,
                                       true,
                                       false};
            g->source_shot_ids[i]=source_entity_create(g);
            g->shots[i].power+=source_might_bonus(g);
            if(e!=NONE)sound_emit(g,sound_element(e),g->hero.body.pos,.19f,false);
            return;
        }
}
bool game_source_lay(Game *g,Element e,bool launch){
    for(int i=0;i<MAX_PROJECTILES;i++)if(!g->shots[i].active){
        if(launch){foe_ai_shot_done(g,i,FOE_IGNORED);
            Vec3 d=V3(sinf(g->hero.yaw),0,cosf(g->hero.yaw));
            g->shots[i]=(Projectile){.pos=vadd(g->hero.body.pos,vadd(V3(0,.85f,0),vmul(d,.45f))),.vel=vmul(d,13.5f),
                .life=2.4f/13.5f,.power=4,.element=e,.active=true};
            g->source_shot_ids[i]=source_entity_create(g);g->source_ground_shot[i]=1;}
        return true;
    }return false;
}
/* Only a neutral tornado can pick up a physical object's carried dose;
   at most one existing wet/burning status is consumed per storm. */
static void vortex_absorb(Game *g,Field *f){
    if(f->element!=NONE)return;
    for(int i=0;i<g->object_count;i++){
        WorldObject *o=&g->objects[i];
        if(!o->active||!o->movable||o->shrine||o->element==NONE||o->element_time<=0||!vortex_core_contains(f,o->body.pos))continue;
        if(source_physics_active(g)){f->element=o->element;g->field_dose_time[f-g->fields]=fminf(f->life,o->element_time);}
        else field_deposit_matter(g,f,o->element,o->element_time);
        o->element=NONE;o->element_time=0;return;
    }
    int slot=(int)(f-g->fields);
    if(g->vortex_absorbed_status[slot])return;
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];
        if(!c->hostile||!(source_physics_active(g)?source_ordinary_foe(g,c):weave_ordinary_foe(c))||!vortex_core_contains(f,c->body.pos))continue;
        Element e;float life=elemental_extract_wind(g,c,&e);
        if(life<=0)continue;
        field_deposit_matter(g,f,e,fminf(3,life));
        g->vortex_absorbed_status[slot]=true;return;
    }
}
static void vortex_contact(Game *g,Field *f,Creature *c,bool pulse){
    if(!pulse||!c->hostile||!(source_physics_active(g)?source_ordinary_foe(g,c):weave_ordinary_foe(c))||!vortex_core_contains(f,c->body.pos))return;
    float damage=f->source==ARCANE?8:4; /* source two/one hearts */
    game_damage_status_limit(g,c,damage,DAMAGE_WEAVE|DAMAGE_GUARD,source_physics_active(g)?damage:INFINITY);
    if(c->alive&&f->element!=NONE)elemental_field_contact(g,c,f->element,damage);
}
static void vortex_share_dose(Game *g,Field *f){
    float life=g->field_dose_time[f-g->fields];
    if(f->element==NONE||life<=0)return;
    for(int i=0;i<g->object_count;i++){
        WorldObject *o=&g->objects[i];
        if(!o->active||!o->movable||o->shrine||o->element_time>0||(source_physics_active(g)?(!matter_shape(o->kind)||xzdist(o->body.pos,f->pos)>=f->radius):!field_contains_world(g,f,o->body.pos)))continue;
        o->element=f->element;o->element_time=fminf(life,f->life);
    }
}
void game_step_fields(Game *g,float dt){
    bool source=source_physics_active(g),civic_source=source_civic_rules(g);
    /* Source order: ordinary weaves, ground transport, atmospheric vortex. */
    for(int phase=0;phase<(source?2:1);phase++){
    if(source&&phase==1)ground_matter_step(g,dt);
    for(int i=0;i<MAX_FIELDS;i++){
        if(source&&g->fields[i].active&&g->fields[i].atmospheric!=(phase==1))continue;
        Field *f=&g->fields[i];
        if(!f->active){g->field_dose_time[i]=0;g->weave_runtime[i].initialized=false;g->source_field_reported[i]=0;continue;}
        WeaveRuntime *clock=weave_clock(g,f);
        if(g->field_dose_time[i]>0){
            g->field_dose_time[i]=fmaxf(0,g->field_dose_time[i]-dt);
            if(g->field_dose_time[i]<=0)f->element=NONE;
        }
        f->life-=dt;
        if(f->life<=0){f->active=false;clock->initialized=false;continue;}
        if(!world_move_field(g,f,dt)){
            if(source&&!f->atmospheric&&f->speed>0){
                Vec3 q=vadd(f->pos,V3(sinf(f->yaw)*f->speed*dt,0,cosf(f->yaw)*f->speed*dt));
                ShotHit hit=source_civic_trace(g,f->pos,q);
                float wall=source_world_entry(g,f->pos,q,.16f);
                if(hit.kind!=SHOT_NONE&&(wall<0||wall>=hit.t-.01f))source_civic_damage(g,hit.kind,hit.index,f->source==ARCANE?5:2);
            }
            f->active=false;clock->initialized=false;game_burst(g,f->pos,RGB(.82f,.71f,.96f),8);continue;}
        field_witness(g,f);if(!source){water_field_react(g,f);land_use_field(g,f);resources_field(g,f);}
        bool moving=f->speed>0,arcane=f->source==ARCANE;
        bool pulse=g->time+.00001f>=clock->next_hit;
        float damage=arcane?4*clampf(ceilf(f->power/3),1,3):moving?4:0;
        if(f->atmospheric)damage=0; /* dedicated natural vortex retains its force and damage model */
        Vec3 hero_force=field_vector_world(g,f,g->hero.body.pos);
        if(source_physics_active(g)){
            hero_force.y=0;if(vdot(hero_force,hero_force)>.01f)source_hero_add_momentum(g,vmul(hero_force,dt),8);
            for(int j=0;j<g->object_count;j++){
                WorldObject *o=g->objects+j;if(!kinetic_natural(o)&&o->kind!=OBJECT_ARCANE_STONE)continue;
                if(!o->active||o->shrine||!o->movable||(f->atmospheric?xzdist(o->body.pos,f->pos)>=f->radius:!field_contains_world(g,f,o->body.pos)))continue;
                Vec3 force=field_vector_world(g,f,o->body.pos);
                if(f->flow==UPDRAFT&&!f->atmospheric)o->body.velocity.y=clampf(o->body.velocity.y+12*f->power*dt/fmaxf(.05f,o->body.mass),-8,7);
                force.y=0;if(vdot(force,force)>.0001f)body_source_push(&o->body,vmul(force,dt),o->kind==OBJECT_ARCANE_STONE?22:10);
            }
        }
        else weave_impulse(&g->hero.body,hero_force,dt,8,true);
        for(int d=0;!source&&d<MAX_DOSES;d++)
            if(g->doses[d].life>0&&(f->atmospheric?vortex_core_contains(f,g->doses[d].pos):field_contains_world(g,f,g->doses[d].pos))){
                field_deposit_matter(g,f,g->doses[d].element,g->doses[d].life);g->doses[d].life=0;
            }
        if(f->atmospheric)vortex_absorb(g,f);
        for(int j=0;j<g->creature_count;j++){
            Creature *c=&g->creatures[j];
            if(!c->alive||(civic_source&&c->soldier)||(source&&f->atmospheric?xzdist(c->body.pos,f->pos)>=f->radius:!field_contains_world(g,f,c->body.pos)))continue;
            bool ordinary=source_physics_active(g)?source_ordinary_foe(g,c):weave_ordinary_foe(c);
            if(source_physics_active(g)&&source_ordinary_foe(g,c)){
                Vec3 force=field_vector_world(g,f,c->body.pos);force.y=0;
                if(vdot(force,force)>.0001f)source_foe_add_momentum(g,c,vmul(force,dt));
            }else if(!source_physics_active(g)&&(ordinary||!c->hostile))
                weave_impulse(&c->body,field_vector_world(g,f,c->body.pos),dt,10,true);
            if(!f->atmospheric&&c->hostile){
                uint64_t bit=UINT64_C(1)<<(j%64),*visited=&f->contacted[j/64];
                bool seen=(*visited&bit)&&clock->hit_seed[j]==c->seed;
                if(damage>0&&(moving?!seen:pulse)){
                    if(moving){*visited|=bit;clock->hit_seed[j]=c->seed;}
                    game_damage_status_limit(g,c,damage,DAMAGE_WEAVE|DAMAGE_GUARD,source?damage:INFINITY);
                }
                if(pulse&&ordinary&&c->alive&&f->element!=NONE)
                    elemental_field_contact(g,c,f->element,arcane?8:4);
            }else if(!source&&!f->atmospheric&&pulse&&(arcane||f->element==FIRE)){
                /* Living-world collateral is also timed, not frame-dependent. */
                game_damage_status(g,c,fmaxf(damage,f->element==FIRE?4:0),DAMAGE_WEAVE|DAMAGE_GUARD);
            }else if(f->atmospheric){
                vortex_contact(g,f,c,pulse);
            }
        }
        bool civic=(!civic_source&&f->atmospheric)||(!f->atmospheric&&pulse&&(arcane||f->element==FIRE||moving));
        if(civic){
            float civic_damage=f->atmospheric?dt*f->power:fmaxf(damage,f->element==FIRE?12:4);
            if(civic_source){civic_damage*=.25f;if(f->element==FIRE||(arcane&&f->power>=4))land_use_field(g,f);source_civic_field(g,f,civic_damage);}
            else {chronicle_fields(g,f,civic_damage/fmaxf(.01f,f->power));
            for(int j=0;j<g->building_count;j++){
                Building *b=&g->buildings[j];
                if(b->built&&b->hp>0&&field_contains_world(g,f,b->pos)&&(f->element==FIRE||arcane||moving)){
                    b->hp=fmaxf(0,b->hp-civic_damage);
                    if(b->hp==0&&b->town>=0&&b->town<TOWN_COUNT){
                        g->towns[b->town].trust-=9;community_alarm(g,b->town);game_history(g,"A settlement building was destroyed by a field.");
                    }
                }
            }
            for(int k=0;k<MAX_CARAVANS;k++)if(g->caravans[k].active&&field_contains_world(g,f,g->caravans[k].pos)&&(f->element==FIRE||arcane||moving))
                community_damage_caravan(g,&g->caravans[k],civic_damage);
            }
        }
        if(pulse){if(f->atmospheric)vortex_share_dose(g,f);clock->next_hit=g->time+(f->atmospheric?1.5f:1.25f);}
    }
    }
    if(!source)ground_matter_step(g,dt);
}
/* Native counterpart of source moon-shot-effects: select a single
   earliest contact before mutating any target or field. */
static void step_shots(Game *g,float dt){
    for(int i=0;i<MAX_PROJECTILES;i++)if(!g->shots[i].active&&g->foe_shot_origins[i].volley)foe_ai_shot_done(g,i,FOE_IGNORED);
    for(int i=0;i<MAX_PROJECTILES;i++){
        Projectile *s=&g->shots[i];if(!s->active)continue;
        bool source=source_civic_rules(g);
        Vec3 from=s->pos,to=vadd(from,vmul(s->vel,source?dt:fminf(dt,s->life)));
        if(source&&s->life<dt){if(s->enemy)foe_ai_shot_done(g,i,FOE_MISS);
            else if(g->source_ground_shot[i])world_deposit_matter(g,s->pos,s->element,true);
            g->source_ground_shot[i]=0;s->active=false;continue;}
        s->life-=dt;ShotHit hit=source?source_shot_trace(g,s,to):shot_trace(g,s,to);s->pos=hit.point;int outcome=FOE_MISS;
        if(source&&!s->enemy&&source_civic_damage(g,hit.kind,hit.index,s->element==FIRE?5:s->element!=NONE?1:ceilf(s->power*.25f))){
            /* Source civic hits are complete, with no duplicate elemental reaction. */
        }else switch(hit.kind){
        case SHOT_BUILDING: {
            Building *b=&g->buildings[hit.index];if(!s->enemy){
                b->hp=fmaxf(0,b->hp-(source?(s->element==FIRE?5:ceilf(s->power*.25f)):s->power));
                if(b->hp==0&&b->town<TOWN_COUNT){g->towns[b->town].trust-=9;community_alarm(g,b->town);game_history(g,"A building was destroyed by a projectile.");}
            }break;
        }
        case SHOT_MONUMENT: chronicle_shot_apply(g,s,hit.index);break;
        case SHOT_OBJECT: if(!s->enemy)object_shot_apply(g,s,hit.index);break;
        case SHOT_FIELD: field_deposit_matter(g,&g->fields[hit.index],s->element,source&&!g->fields[hit.index].atmospheric?3.5f:3);break;
        case SHOT_HERO:{
            Vec3 contact=vsub(s->pos,vunit(s->vel));bool source_bolt=false;
            FoeShotOrigin o=g->foe_shot_origins[i];
            if(g->terrain->reference_grid&&g->mode==STORY&&o.volley&&o.volley<=32){
                const FoeVolley*v=g->foe_volleys+o.volley-1;
                if(v->active&&v->token==o.token&&v->owner&&v->owner<=g->creature_count){
                    const Creature*c=g->creatures+v->owner-1;
                    source_bolt=c->seed==v->seed&&source_foe_hit_hearts(g,c->species)>0;
                }
            }
            outcome=foe_ai_outcome(g,(source_bolt||mod_combat_projectile(g,i))?combat_receive_source_projectile(g,contact,s->power*.1f):combat_receive(g,NULL,contact,s->power));break;
        }
        case SHOT_CREATURE:{
            Creature *c=&g->creatures[hit.index];
            if(source&&s->element!=NONE)elemental_field_contact(g,c,s->element,4);
            else{float dealt=game_damage_status(g,c,s->power,DAMAGE_GUARD);if(dealt>0)world_apply_element(g,c,s->element,s->power);}break;
        }
        case SHOT_CARAVAN: community_damage_caravan(g,&g->caravans[hit.index],s->power);break;
        case SHOT_GROUND: if(!s->enemy)world_deposit_matter(g,s->pos,s->element,true);break;
        default:break;
        }
        if(hit.kind!=SHOT_NONE||(!source&&s->life<=0)){
            if(s->enemy)foe_ai_shot_done(g,i,outcome);
            if(hit.kind!=SHOT_NONE){if(s->enemy&&s->element==NONE)combat_ink_impact(g,s->pos,s->vel);else combat_spell_impact(g,s->pos,s->vel,s->element,s->power,hit.kind==SHOT_SCENERY||hit.kind==SHOT_BUILDING||hit.kind==SHOT_GROUND);}
            g->source_ground_shot[i]=0;s->active=false;
        }
    }
}
void game_interact(Game *g) {
    if (trial_active(g) || room_door_interact(g) || game_room_stairs(g))
        return;
    if(g->terrain->reference_grid&&dungeon_near(g->hero.body.pos,0)>=0&&dungeon_interact(g))return;
    int heritage = heritage_near(g, 3.2f);
    if (heritage >= 0 && heritage_interact(g, heritage))
        return;
    if (resources_interact(g))return;
    if (gear_forage(g))
        return;
    for (int i = 0; i < 4; i++)
        if (xzdist(g->hero.body.pos, harbour_defs[i].pos) < 6) {
            if (g->hero.coins < 3 && g->mode != SANDBOX) {
                game_notice(g, "Ferry passage costs 3 mon.");
                return;
            }
            if (g->mode != SANDBOX)
                g->hero.coins -= 3;
            int dest = (i + 1) % 4;
            Vec3 p = harbour_defs[dest].pos;
            g->hero.body.pos = on_land(g, p.x, p.z + 5);
            g->hero.body.velocity = V3(0, 0, 0);
            game_notice(g, harbour_defs[dest].name);
            return;
        }
    if (dungeon_interact(g))
        return;

    int t = game_nearest_town(g->hero.body.pos, 70);
    if (t >= 0) {
        Town *v = &g->towns[t];
        if ((g->terrain->reference_grid?community_source_suspicion(g,t):v->suspicion) >= 25 || v->trust < 0)
            game_notice(g, "Local traders refuse service. Help residents to earn trust.");
        else {
            char msg[120];
            snprintf(msg, sizeof msg,
                     "%s: %d residents, %d food, %d tools. Received a meal for 2 mon.",
                     town_defs[t].name, v->population, v->food, v->tools);
            if (g->hero.coins >= 2 && v->food > 0) {
                g->hero.coins -= 2;
                v->food--;
                g->hero.hp = fminf(100, g->hero.hp + 20);
                v->trust++;
            }
            game_notice(g, msg);
        }
        return;
    }
    if (xzdist(g->hero.body.pos,V3(0,0,5.1f))<3.0f || xzdist(g->hero.body.pos,V3(0,0,0))<4.f) {
        g->hero.hp = 100;
        g->hero.ink = g->hero.max_ink;
        game_notice(g, "Moon shrine: health and Ink restored.");
        return;
    }
    for (int i = 0; i < g->creature_count; i++) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->sapient && xzdist(c->body.pos, g->hero.body.pos) < 4) {
            game_notice(g, "Cho: Both schools can restore the world. Choose your own path.");
            return;
        }
    }
    g->hero.inventory[0]++;
    game_notice(g, "Gathered a wild herb.");
}
static void step_creatures(Game *g, float dt) {
    if(source_physics_active(g))for(int i=0;i<g->creature_count;i++){
        Creature*c=g->creatures+i;if(!c->alive||!c->minion)continue;
        bool parent=false;for(int j=0;j<g->creature_count;j++)if(g->creatures[j].alive&&g->creatures[j].gape<=0&&g->creatures[j].seed==c->owner_seed){parent=true;break;}
        if(!parent){c->alive=false;source_foe_die(g,c);}
    }
    Hero *h = &g->hero;
    tactics_plan(g);
    for (int i = 0; i < g->creature_count; i++) {
        Creature *c = &g->creatures[i];
        if (!c->alive)
            continue;
        /* Source guards have their own source-driven patrol and strike phase;
           generic monster pursuit would run twice and break marked targets. */
        if(source_civic_rules(g)&&c->soldier)continue;
        if(c->species==MOTH_SPIRIT||((!g->seed||g->terrain->reference_grid)&&c->species==WISP&&c->shrine>0&&c->shrine<=8))continue;
        if (g->mode == TRAINING && c->role == 254)
            continue;
        if(mod_combat_bound(c)) {
            Vec3 before=c->body.pos;
            world_element_step(g,c,dt);
            if(!c->alive)continue;
            c->element_time=fmaxf(0,c->element_time-dt);
            if(mod_combat_step(g,c,dt)) {
                game_room_resolve(g,&c->body,before);
                dungeon_resolve_move(g,&c->body,before);
                water_magic_body(g,&c->body,dt);
                water_wet_creature(g,c);
                c->phase+=xzdist(before,c->body.pos)*4;
                continue;
            }
        }
        if (ecology_move(g, c, dt))
            continue;
        float dist = xzdist(c->body.pos, h->body.pos);
        if (dist > 95 && c->town < 0){
            if(source_physics_active(g))body_source_expire(&c->body,dt,false);
            continue;
        }
        Vec3 dir = vsub(h->body.pos, c->body.pos);
        dir.y = 0;
        dir = vunit(dir);
        Vec3 desired = V3(0, 0, 0);
        float speed = 2.8f;
        float emergence=trial_spawn_age(g,c);
        bool source_motor=emergence>=0&&c->species==IMP;
        bool source_resident=false,source_resident_direct=false,source_resident_moved=false;float resident_span=dt;ResidentRoute *route=NULL;
        /* Remove only the previous locomotion component. Spell impulses,
           contact velocity and vertical physics remain in the rigid body. */
        if(source_motor){c->body.velocity=vsub(c->body.velocity,g->trial_motor[i]);g->trial_motor[i]=V3(0,0,0);}
        float source_emerge=source_foe_emerge_age(g,c);
        if(source_emerge>=0&&c->attack==0&&c->gape<=0&&c->rooting<=0&&
           (source_emerge<=source_foe_emerge_duration(c)||source_emerge-dt<=source_foe_emerge_duration(c))){
            c->body.velocity=V3(0,0,0);
            if(source_emerge>source_foe_emerge_duration(c)&&beast_source_encounter(g,c))beast_source_emerged(g,c);
            continue;
        }
        if(emergence>=0&&(emergence<=.90001f||emergence-dt<=.90001f)){ /* Source transitions to chase on its own tick. */
        }else if (beast_step(g, c, dt, &desired,
                       &speed)) { /* Data-driven windup, contact and recovery. */
        } else if (c->recover > 0) {
            c->recover = fmaxf(0,c->recover-dt);
            c->attack = 0;
        } else if (c->hostile && dist < 24) {
            c->yaw = atan2f(dir.x, dir.z);
            c->timer -= dt;
            float reach = c->species == GUARDIAN ? 3.4f : 1.6f;
            float power = (c->species == GUARDIAN ? 17 : 7) * trial_enemy_damage(g);
            if (c->attack > 0) {
                c->attack -= dt;
                if (c->attack <= 0) {
                    if(dist<reach+.6f)combat_receive(g,c,c->body.pos,power);
                    c->timer = c->species == GUARDIAN ? 1.3f : .8f;
                }
            } else if (dist < reach && c->timer <= 0) {
                c->attack = c->species == GUARDIAN ? .9f : .55f;
            } else if (dist > reach * .8f) {
                desired = vmul(dir, c->hp < c->max_hp * .35f && c->timer > 0 ? -2 : 1);
                speed = c->species == GUARDIAN ? 2.2f : 3.5f;
            }
        } else if (c->citizen && c->town >= 0) {
            source_resident=g->terrain->reference_grid&&!c->soldier&&life_record(g,c);
            if(source_resident){
                route=life_reference_route_state(g,c);
                bool critical=resident_mind_fear(g,c);
#ifdef __ANDROID__
                bool mobile=true;
#else
                bool mobile=false;
#endif
                resident_span=life_reference_delta(dist,critical,g->time-route->last_update,dt,resident_reference_identity(g,c,life_record(g,c)),mobile);
                if(resident_span<=0&&vlen(vsub(c->body.velocity,route->motor))<.1f)continue;
                if(resident_span<=0)resident_span=dt;
                route->last_update=g->time;
            }
            source_resident_direct=source_resident&&route&&c->body.mass_time<=0&&c->body.gravity_time<=0&&c->body.friction_time<=0&&
                (life_room_collision(g,c)||fabsf(c->body.pos.y-terrain_height(g->terrain,c->body.pos.x,c->body.pos.z))<.35f)&&
                vlen(vsub(c->body.velocity,route->motor))<.1f;
            if(!source_resident_direct){
                resident_mind_observe_activity(g,c);
                int activity=source_resident?resident_reference_activity(g,c,life_record(g,c)):resident_schedule_kind(g,c);
                Vec3 dest=resident_destination(g,c);
                dest=life_route(g,c,dest,activity);
                dest=resident_mind_goal(g,c,dest,activity);
                Vec3 delta=vsub(dest,c->body.pos);delta.y=0;
                float d=vlen(delta);
                float arrival=source_resident?.15f:resident_navigation_active(g,c)?.33f:life_arrival_radius(g,c,resident_arrival_radius(c));
                if(d>arrival){desired=vunit(delta);c->yaw=atan2f(desired.x,desired.z);}
                else desired=V3(0,0,0);
            }
            speed = c->soldier?2.1f:resident_walk_speed(g,c)*(resident_mind_fear(g,c)?1.8f:1);
            if(g->terrain->reference_grid){const ResidentLife *l=life_record(g,c);const CitizenInjury *r=l?ecology_citizen_injury(g,l->id):NULL;
                if(r&&r->until>g->time&&!l->room)speed=3.8f;}
        } else {
            c->timer -= dt;
            if (c->timer <= 0) {
                c->yaw += random01(g) * 2.8f - 1.4f;
                c->timer = 2 + random01(g) * 5;
            }
            desired = V3(sinf(c->yaw), 0, cosf(c->yaw));
            speed = c->sapient ? .9f : 1.8f;
            if (c->town >= 0) {
                Vec3 home = town_defs[c->town].pos;
                float d = xzdist(c->body.pos, home);
                if (d > 45) {
                    desired = vunit(vsub(home, c->body.pos));
                    c->yaw = atan2f(desired.x, desired.z);
                }
            } else if (c->species == DEER && dist < 7) {
                desired = vmul(dir, -1);
                speed = 4;
            }
        }
        world_element_step(g,c, dt);
        if(!c->alive)continue;
        if (c->rooting > 0)
            speed *= .10f;
        if (c->element_time > 0) {
            c->element_time -= dt;
            if (c->element == COLD)
                speed *= .6f;
        }
        if(beast_kinematic(g,c))continue;
        Vec3 force = vmul(desired, speed * c->body.friction * c->body.mass);
        Vec3 before = c->body.pos;
        float grip = c->body.grounded ? world_ground_traction(g, c->body.pos) : 1;
        if(source_motor&&dt>0&&c->body.grounded&&c->body.mass_time<=0&&c->body.friction_time<=0&&c->body.gravity_time<=0){
            /* Lisp's ordinary foe-walk integrates commanded speed directly.
               Keep drag/gravity on the residual, not on the walking motor. */
            Vec3 motor=vmul(desired,speed);
            float drag=expf(-c->body.friction*clampf(grip,.1f,4)*dt);
            force=vmul(motor,c->body.mass/(fmaxf(.001f,drag)*dt));
            g->trial_motor[i]=motor;
        }
        if(source_resident_direct&&c->body.mass_time<=0&&c->body.gravity_time<=0&&c->body.friction_time<=0&&
           vlen(vsub(c->body.velocity,route->motor))<.1f){
            life_reference_move(g,c,resident_span,speed);
            source_resident_moved=true;
        }else if(source_physics_active(g)&&source_ordinary_foe(g,c)){
            source_foe_step(g,c,vmul(desired,speed),dt);
        }else{
            body_step_traction(&c->body, force, terrain_height, g->terrain, dt, grip);
            if(route)route->motor=c->body.velocity;
        }
        if(c->hostile&&(g->mode==STORY||g->mode==SANDBOX)&&
           (opening_prop_blocks(g->terrain,c->body.pos,c->body.radius)||resources_blocks(g,c->body.pos,c->body.radius))&&
           !(opening_prop_blocks(g->terrain,before,c->body.radius)||resources_blocks(g,before,c->body.radius))){
            c->body.pos.x=before.x;c->body.pos.z=before.z;c->body.velocity.x=c->body.velocity.z=0;
        }
        if(!source_resident_moved){
            if(source_resident||life_room_collision(g,c)||resident_navigation_active(g,c)||c->hostile)game_room_resolve(g,&c->body,before);
            life_room_update(g,c);
        }
        dungeon_resolve_move(g, &c->body, before);
        water_magic_body(g,&c->body,dt);
        water_wet_creature(g,c);
        c->phase += xzdist(before,c->body.pos)*4;
    }
}
const Building *game_room_at(const Game *g, Vec3 where, int *floor) {
    RectXZ point={where.x,where.z,where.x,where.z};
    uint32_t nearby[MAX_BUILDINGS];
    size_t count=game_building_candidates(g,point,nearby,MAX_BUILDINGS);
    for(size_t i=0;i<count;++i) {
        const Building *b=&g->buildings[nearby[i]];
        int level=room_display_floor(b,where);
        if(level>=0) {
            if(floor) *floor=level;
            return b;
        }
    }
    if(floor) *floor=-1;
    return NULL;
}
static const Building *stairs_at(const Game *g, int *floor) {
    const Building *b=game_room_at(g,g->hero.body.pos,floor);
    if (!b) return NULL;
    RoomPlan p=room_plan(b);
    return p.upper && xzdist(room_local(b,g->hero.body.pos),room_stair(p))<=1.55f ? b : NULL;
}
const char *game_room_stairs_hint(const Game *g) {
    int floor;
    return stairs_at(g,&floor) ? (floor?"E Go downstairs":"E Go upstairs") : NULL;
}
bool game_room_stairs(Game *g) {
    int floor;
    const Building *b=stairs_at(g,&floor);
    if(!b) return false;
    RoomPlan p=room_plan(b);
    Vec3 arrival=room_stair(p);
    arrival.z+=fminf(1.4f,room_front(p,!floor)*.62f);
    arrival.y=floor?p.deck:p.upper_floor;
    g->hero.body.pos=room_world(b,arrival);
    g->hero.body.velocity=V3(0,0,0);
    g->hero.body.grounded=true;
    game_notice(g,floor?"Downstairs.":"Upstairs.");
    return true;
}
static bool wall_crossed(RoomPlan p, Vec3 previous, Vec3 next, float radius) {
    for(unsigned face=0;face<p.sides;++face) {
        Vec3 a=room_corner(p,false,face),b=room_corner(p,false,(face+1)%p.sides);
        Vec3 delta=vsub(b,a);
        float length=hypotf(delta.x,delta.z);
        float along=vdot(vsub(next,a),delta)/fmaxf(.001f,length);
        if(along < -radius || along > length+radius) continue;
        if(face==0 && fabsf(next.x)<p.gap*.5f-radius && next.y<p.deck+p.door_height-.4f)
            continue;
        float before=room_signed_edge(a,b,previous);
        float after=room_signed_edge(a,b,next);
        if(fabsf(after)<radius+.10f && fabsf(after)<fabsf(before)) return true;
        if(before*after<0 && fabsf(before-after)<2.2f) return true;
    }
    return false;
}
void game_room_resolve(Game *g, Body *body, Vec3 previous) {
    Vec3 attempt=body->pos;
    float pad=body->radius+2.2f;
    RectXZ route={fminf(previous.x,attempt.x)-pad,fminf(previous.z,attempt.z)-pad,
                  fmaxf(previous.x,attempt.x)+pad,fmaxf(previous.z,attempt.z)+pad};
    uint32_t nearby[MAX_BUILDINGS];
    size_t count=game_building_candidates(g,route,nearby,MAX_BUILDINGS);
    for(size_t j=0;j<count;++j) {
        Building *b=&g->buildings[nearby[j]];
        if (!b->built || b->hp <= 0 || b->role==FARM || xzdist(body->pos,b->pos)>15)
            continue;
        RoomPlan p=room_plan(b);
        Vec3 before=room_local(b,previous),q=room_local(b,body->pos);
        bool upstairs=p.upper && before.y>=p.upper_floor-.08f && room_contains(p,true,before,.05f);
        if ((upstairs && !room_contains(p,true,q,-body->radius)) ||
            (!upstairs && q.y>=-.4f && q.y<p.deck+p.level &&
             (wall_crossed(p,before,q,body->radius)||room_door_crossed(g,b,before,q,body->radius)))) {
            body->pos.x=previous.x; body->pos.z=previous.z;
            body->velocity.x=body->velocity.z=0;
            q=room_local(b,body->pos);
        }
        int floor=upstairs?1:0;
        float deck=upstairs?p.upper_floor:p.deck;
        if(q.y<deck+1.35f&&room_contains(p,upstairs,q,.02f)&&
           room_furniture_crossed(b,floor,before,q,body->radius)){
            body->pos.x=previous.x;body->pos.z=previous.z;
            body->velocity.x=body->velocity.z=0;q=room_local(b,body->pos);
        }
        float support=-10000;
        if(upstairs && room_contains(p,true,q,0))
            support=p.upper_floor;
        else if(room_contains(p,false,q,.045f))
            support=p.deck+(p.source?.035f*p.sy:0);
        else if(fabsf(q.x)<p.gap*.52f && q.z>=room_front(p,false) &&
                q.z<room_front(p,false)+(p.source?p.sz:1.35f))
            support=(p.deck+(p.source?.035f*p.sy:0))*clampf(1-(q.z-room_front(p,false))/(p.source?p.sz:1.35f),0,1);
        if(support>-9999&&room_contains(p,upstairs,q,.02f)){
            float level=upstairs?p.upper_height:p.level;
            float max_y=deck+fmaxf(.35f,level-1.15f);
            if(q.y>max_y&&before.y<=max_y+.1f){
                body->pos.y=b->pos.y+max_y;body->velocity.y=fminf(0,body->velocity.y);q.y=max_y;
            }
        }
        if(q.y<=support && body->velocity.y<=0) {
            body->pos.y=b->pos.y+support;
            body->velocity.y=0;
            body->grounded=true;
        }
    }
}
void game_step(Game *g, MoveInput in, float dt) {
    dt = clampf(dt, 0, .05f);
    if(trial_is_duel(g)&&g->trial.phase==TRIAL_KO)dt*=.35f;
    /* Input during the source hit-stop is not lost. The action/AI clock
       remains frozen; queue the press against simulation time. */
    if(combat_freeze(g,dt)){
        combat_queue_input(g,in);
        return;
    }
    /* Source incoming hit-stop is queued as an event and begins after the
       next full step, unlike the immediate player-claw hit-stop. */
    bool incoming_pause=g->trial_hurt_pending;
    g->trial_hurt_pending=false;
    g->time += dt;
    life_doors_step(g);
    room_doors_step(g,dt);
    g->notice_time = fmaxf(0, g->notice_time - dt);
    Hero *h = &g->hero;
    if (trial_active(g) && !trial_can_act(g)) {
        if(trial_is_duel(g))for(int k=0;k<MAX_PARTICLES;k++){
            Particle *p=&g->particles[k];if(p->life<=0)continue;
            p->life-=dt;p->pos=vadd(p->pos,vmul(p->vel,dt));p->vel.y-=3*dt;
        }
        trial_tick(g, dt, true);
        return;
    }
    bool source_step=source_physics_active(g);
    if(source_step){
        AirClimate air=climate_air(region_at(h->body.pos),g->time);
        g->ambient_pressure=air.pressure;g->ambient_humidity=air.humidity;g->ambient_temperature=air.temperature;g->ambient_wind=air.shear;
        magic_atmosphere_refresh(g);game_step_fields(g,dt);magic_travel_safe_restore(g);
    }
    h->yaw += in.turn * dt;
    h->attack_cd = fmaxf(0, h->attack_cd - dt);
    h->dodge = fmaxf(0, h->dodge - dt);
    /* Right is cross(forward, world up), matching the view matrix. */
    Vec3 direction = rotate_y(V3(-in.strafe, 0, in.forward), h->yaw);
    float len = vlen(direction);
    if (len > 1)
        direction = vmul(direction, 1 / len);
    bool sprint=in.sprint&&h->stamina>2;
    float speed=(sprint?11.5f:7.f)*(h->species==SERPENT?(sprint?1.10f:1.12f):1);
    if(g->combat.rolling&&combat_roll_progress(g)>=1)g->combat.rolling=false;
    if(g->combat.slashing&&combat_slash_progress(g)>=1){g->combat.slashing=false;h->combo_until=g->time+.5f;h->attack_cd=0;}
    if (in.sprint && len > .1f)
        h->stamina = fmaxf(0, h->stamina - dt * 11);
    else
        h->stamina = fminf(100, h->stamina + dt * 19);
    combat_queue_input(g,in);
    CombatWish wish=combat_current_wish(g);
    if(combat_begin_wish(g,wish,direction))g->hero_wish=WISH_NONE;
    /* Player jump/coyote buffer follows the source without changing the
       generic rigid-body gravity used by creatures or world props. */
    if(h->body.grounded)g->hero_grounded_at=g->time;
    bool jumping=wish==WISH_JUMP&&(h->body.grounded||g->time-g->hero_grounded_at<.10f)&&
        h->body.velocity.y<=.5f&&!g->combat.rolling&&!g->combat.slashing&&
        !drum_busy(g)&&g->time>=g->combat.hurt_until;
    if(jumping){h->body.velocity.y=magic_travel_jump(g);g->hero_wish=WISH_NONE;g->hero_jump_until=0;g->hero_grounded_at=-10;}
    bool sailing=(g->mode==STORY||g->mode==SANDBOX)&&(magic_travel_wind(g)||(g->source_folk_flags&SOURCE_LEAF))&&in.vertical>0&&
        !h->body.grounded&&h->body.velocity.y<1&&!g->combat.rolling&&!g->combat.slashing&&!drum_busy(g)&&g->time>=g->combat.hurt_until;
    if(sailing){speed=11.f;if(g->terrain->reference_grid&&g->mode==STORY)g->source_glide_time+=dt;}
    Vec3 before=h->body.pos;
    Vec3 target=vmul(direction,speed);
    float rate=!h->body.grounded?7:len<.1f?26:19;
    if(g->combat.slashing){target=vmul(target,.2f);rate=10;}
    if(g->time<g->combat.hurt_until){target=V3(0,0,0);rate=8;}
    if(drum_busy(g))target=V3(0,0,0);
    if(g->combat.rolling){
        float p=combat_roll_progress(g);
        float pace=13.5f*(.15f+.85f*(1-smoothstep(.50f,.96f,p)));
        target=vmul(g->combat.roll_direction,pace);rate=38;
    }
    const bool flying=g->mode==SANDBOX&&g->creative_flight;
    bool physical=source_physics_active(g);Vec3 source_wanted=before,source_drift=V3(0,0,0);
    if(flying){
        g->hero_drive.ready=false;
        h->body.velocity=V3(direction.x*16,in.vertical*12,direction.z*16);
        h->body.pos=vadd(h->body.pos,vmul(h->body.velocity,dt));
        float surface=terrain_height(g->terrain,h->body.pos.x,h->body.pos.z);
        h->body.pos.y=clampf(h->body.pos.y,surface+.3f,surface+40);
        h->body.grounded=false;
    }else if(physical){
        Body *b=&h->body;body_source_expire(b,dt,false);
        float mass=b->mass_time>0?b->mass/fmaxf(.05f,b->base_mass):1;
        float friction=(b->friction_time>0?b->friction/fmaxf(.05f,b->base_friction):1)*world_ground_traction(g,b->pos);
        source_drift=body_source_momentum_step(&g->source_hero_momentum,mass,friction,dt);
        Vec3 prior=g->hero_drive.ready?g->source_hero_drift:V3(0,0,0);
        Vec3 vel=body_source_player_velocity(b->velocity,prior,target,rate,mass,friction,b->grounded,source_drift,dt);
        Vec3 delta=vmul(vel,dt);source_wanted=vadd(before,delta);
        Vec3 p=before;int steps=vdot(source_drift,source_drift)>.0001f?(int)fmaxf(1,ceilf(xzdist(before,source_wanted)/.30f)):1;
        Vec3 part=vmul(delta,1.f/steps);
        for(int k=0;k<steps;k++){
            DiscSweep swept=source_world_sweep(g,p,part,.5f);
            if(steps>1&&(terrain_height(g->terrain,swept.pos.x,swept.pos.z)<(magic_travel_tide(g)?-1e6f:-1.2f)||
               magic_travel_blocks(g,p,swept.pos,before.y,b->grounded,jumping)))break;
            Vec3 wanted=vadd(p,part);p=swept.pos;if(steps>1&&xzdist(wanted,p)>.05f)break;
        }
        p=leaf_clamp_world_circle(p,1782);
        bool blocked=magic_travel_blocks(g,before,p,before.y+b->velocity.y*dt,b->grounded,jumping);
        if(blocked)p=before;
        float gravity=b->gravity_scale>0?b->gravity_scale:1;
        if(magic_travel_wind(g))gravity=fmaxf(1,gravity);
        float floor=terrain_height(g->terrain,p.x,p.z);if(magic_travel_tide(g))floor=fmaxf(floor,-1.2f);
        b->pos.x=p.x;b->pos.z=p.z;body_source_player_vertical(b,before.y,floor,26*g->gravity*gravity,jumping,sailing,dt);
        b->velocity.x=dt>0?(p.x-before.x)/dt:0;b->velocity.z=dt>0?(p.z-before.z)/dt:0;
        g->hero_drive.ready=true;
        g->source_hero_drift=blocked||xzdist(source_wanted,p)>.05f?V3(0,0,0):source_drift;
        if(blocked||xzdist(source_wanted,p)>.05f)g->source_hero_momentum=V3(0,0,0);
    }else{
        float grip=h->body.grounded?world_ground_traction(g,h->body.pos):1;
        float pre_vy=h->body.velocity.y;bool pre_grounded=h->body.grounded;
        body_drive_step(&h->body,&g->hero_drive,target,rate,26.f*g->gravity,dt,grip,jumping,sailing?1.7f:0,terrain_height,g->terrain);
        if(magic_travel_blocks(g,before,h->body.pos,before.y+pre_vy*dt,pre_grounded,jumping)){
            float vy=jumping?pre_vy:pre_vy-26.f*g->gravity*dt;
            if(sailing)vy=fmaxf(vy,-1.7f);
            float floor=terrain_height(g->terrain,before.x,before.z);
            if(magic_travel_tide(g))floor=fmaxf(floor,-1.2f);
            float y=before.y+vy*dt;
            h->body.pos=V3(before.x,fmaxf(y,floor),before.z);
            h->body.grounded=y<=floor;h->body.velocity=V3(0,h->body.grounded?0:vy,0);
            g->hero_drive.ready=false;
        }
    }
    if(!physical){h->body.pos.x=clampf(h->body.pos.x,-1780,1780);h->body.pos.z=clampf(h->body.pos.z,-1780,1780);}
    if (!flying && (g->mode == STORY || g->mode == SANDBOX) &&
        h->body.pos.y < terrain_height(g->terrain, h->body.pos.x, h->body.pos.z) + 2 &&
        (opening_prop_blocks(g->terrain, h->body.pos, h->body.radius)||
         (resources_blocks(g,h->body.pos,h->body.radius)&&!resources_blocks(g,before,h->body.radius)))) {
        h->body.pos.x = before.x;
        h->body.pos.z = before.z;
        h->body.velocity.x = h->body.velocity.z = 0;
    }
    if (!flying)
        {game_room_resolve(g,&h->body,before);chronicle_resolve(g,&h->body,before);conquest_resolve(g,&h->body,before);}
    if (!flying)
        dungeon_resolve_move(g, &h->body, before);
    bool on_rail=!flying&&railway_resolve(g,&h->body,before);
    if (!flying && !on_rail && !magic_travel_land(g, before))water_magic_body(g,&h->body,dt);
    landmarks_ring_clamp(g);
    if(physical){
        if(dt>0){h->body.velocity.x=(h->body.pos.x-before.x)/dt;h->body.velocity.z=(h->body.pos.z-before.z)/dt;}
        if(xzdist(source_wanted,h->body.pos)>.05f){g->source_hero_drift=V3(0,0,0);g->source_hero_momentum=V3(0,0,0);}
        source_hero_contact_props(g,before);
        g->hero_drive.motor=vsub(V3(h->body.velocity.x,0,h->body.velocity.z),g->source_hero_drift);
        g->hero_drive.drift=g->source_hero_drift;g->hero_drive.mass=h->body.mass;
        g->hero_drive.last_velocity=V3(h->body.velocity.x,0,h->body.velocity.z);g->hero_drive.last_position=h->body.pos;
    }else body_drive_finish(&h->body,&g->hero_drive);
    g->combat.stride+=xzdist(before,h->body.pos);
    if(!g->combat.slashing&&!g->combat.rolling&&!drum_busy(g)&&g->time>=g->combat.hurt_until&&
       h->body.velocity.x*h->body.velocity.x+h->body.velocity.z*h->body.velocity.z>.25f)
        g->hero_facing+=remainderf(atan2f(h->body.velocity.x,h->body.velocity.z)-g->hero_facing,LEAF_TAU)*(1-expf(-23*dt));
    combat_tick(g);
    drum_tick(g);
    if (in.interact)
        game_interact(g);
    {
        float phase_rate = moon_ink_factor(g->time);
        float regen = magic_ink_regen_rate(g,magic_combat_threat(g))*phase_rate*trial_ink_regen(g)*source_difficulty_factor(g,ADVENTURE_REGEN);
        h->ink = fminf(h->max_ink, h->ink + dt * regen);
    }
    gear_collect(g,dt);
    if(!source_step)game_step_fields(g,dt);
    step_shots(g, dt);
    if (g->mode == STORY || g->mode == SANDBOX) {
        AirClimate air = climate_air(region_at(h->body.pos), g->time);
        g->ambient_pressure = air.pressure;
        g->ambient_humidity = air.humidity;
        g->ambient_temperature = air.temperature;
        g->ambient_wind = air.shear;
    }
    if (g->mode == SANDBOX)
        creative_apply_climate(g);
    magic_atmosphere_refresh(g);
    objects_step(g, dt);
    if (g->mode != SANDBOX || !g->creative.ai_paused) {
        community_step(g, dt);
        refugee_advance(g,dt);
        life_cold_step(g,dt);
        life_stream(g);
        if ((g->mode == STORY || g->mode == SANDBOX)&&!g->terrain->reference_grid)
            ecology_tick(g, dt);
        step_creatures(g, dt);
        if(source_civic_rules(g)){military_live_step(g,dt);community_source_raid_step(g);}
        if(g->terrain->reference_grid)ecology_reference_warnings(g);
        resident_minds_tick(g);
    }
    if (g->mode != SANDBOX && g->mode != TRAINING) {
        dungeon_tick(g);
        landmarks_tick(g);
        landmarks_discovery_step(g);
    }
    if (g->mode == SANDBOX)
        creative_tick(g);
    deeds_reveal(g);
    magic_progression_step(g);
    if (h->hp <= 0 && !trial_active(g)) {
        deeds_note(g, DEED_EVENT_FALL, 0);
        landmarks_ring_reset(g);
        combat_reset(g);
        h->hp = 100;
        h->ink = h->max_ink;
        h->body.pos = on_land(g, OPENING_X, g->mode==TRAINING?-3.f:OPENING_Z);
        h->body.velocity = V3(0, 0, 0);
        if(source_physics_active(g)){
            source_hero_clear_physics(g);memset(g->doses,0,sizeof g->doses);
            for(int k=0;k<MAX_FIELDS;k++)if(g->fields[k].atmospheric)g->fields[k].active=false;
        }
        game_notice(g, "Returned to the moon shrine.");
    }
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &g->particles[i];
        if (p->life > 0) {
            p->life -= dt;
            p->pos = vadd(p->pos, vmul(p->vel, dt));
            p->vel.y -= 3 * dt;
        }
    }
    if(incoming_pause)g->combat.hitstop=fmaxf(g->combat.hitstop,fmaxf(0,.06f-dt));
    if (trial_active(g))
        trial_tick(g, dt, true);
    if (g->mode == STORY || g->mode == SANDBOX) {
        g->economy_time += dt;
        if (g->economy_time >= 20) {
            g->economy_time -= 20;
            game_economy(g);
        }
    }
    g->season = (float)season_at(g->time);
    if (g->mode == STORY || g->mode == SANDBOX) {
        bool first_visit;
        RegionId id = region_at(h->body.pos);
        if (exploration_enter(&g->exploration, id, &first_visit)) {
            const ValleyRegion *region = &valley_regions[id];
            char arrival[160];
            if (first_visit) {
                snprintf(arrival, sizeof arrival, "%s: %s", region->name, region->blurb);
                char history[96];
                snprintf(history, sizeof history, "Discovered %.80s.", region->name);
                chronicle_player(g,-1,300+id,history);game_history(g, history);
                if(g->terrain->reference_grid&&g->mode==STORY)g->deeds.praise++;else h->xp++;
            } else
                snprintf(arrival, sizeof arrival, "%s", region->name);
            game_notice(g, arrival);
        }
    }

}
/* Save format has a version and stores state, never raw pointers. */
enum { C_SAVE_VERSION = 69 };
typedef struct {size_t begin,bytes;} SaveGap;
#define OLD_BUILDINGS 144u
#define OLD_ROADS 96u
#define SAVE_ARRAY_GAP(field,old) {offsetof(Game,field)+(old)*sizeof(((Game*)0)->field[0]),(sizeof(((Game*)0)->field)-((old)*sizeof(((Game*)0)->field[0])))}
#define ROAD_GAP(t) {offsetof(Game,civic_roads)+(t)*sizeof(CivicRoadPlan)+OLD_ROADS*sizeof(CivicRoad),(CIVIC_ROAD_LIMIT-OLD_ROADS)*sizeof(CivicRoad)}
static const SaveGap save_gaps[]={
    SAVE_ARRAY_GAP(buildings,OLD_BUILDINGS),
    SAVE_ARRAY_GAP(room_doors,OLD_BUILDINGS),
    ROAD_GAP(0),ROAD_GAP(1),ROAD_GAP(2),ROAD_GAP(3),ROAD_GAP(4),ROAD_GAP(5),
    SAVE_ARRAY_GAP(city_lots,OLD_BUILDINGS),
    SAVE_ARRAY_GAP(life_auto_doors,OLD_BUILDINGS),
    SAVE_ARRAY_GAP(source_building_ids,OLD_BUILDINGS)
};
#undef ROAD_GAP
#undef SAVE_ARRAY_GAP
static size_t old_save_offset(size_t current){
    size_t removed=0;for(unsigned i=0;i<sizeof save_gaps/sizeof *save_gaps;i++)
        if(current>=save_gaps[i].begin+save_gaps[i].bytes)removed+=save_gaps[i].bytes;
    return current-removed;
}
/* Read older array layout while preserving every prior field and slot. Also
   accept synthetic old-prefix fixtures made from the expanded layout. */
static bool save_size_matches(uint32_t actual,size_t expected,size_t *selected){
    *selected=expected;
    return actual==expected||actual==old_save_offset(expected);
}
static bool read_save_payload(FILE *f,Game *g,size_t bytes,unsigned version,size_t expected){
    if(version>=62||bytes==expected)return fread(g,bytes,1,f)==1;
    unsigned char *dest=(unsigned char*)g;size_t cursor=0;
    for(unsigned i=0;i<sizeof save_gaps/sizeof *save_gaps&&bytes;i++){
        SaveGap gap=save_gaps[i];size_t n=gap.begin-cursor;if(n>bytes)n=bytes;
        if(n&&fread(dest+cursor,n,1,f)!=1)return false;
        bytes-=n;cursor=gap.begin+gap.bytes;
    }
    return !bytes||fread(dest+cursor,bytes,1,f)==1;
}
typedef struct {
    char magic[8];
    uint32_t version, seed, size;
} SaveHeader;
bool game_save(const Game *g, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    SaveHeader h = {{'T', 'A', 'N', 'U', 'K', 'I', 'C', 0}, C_SAVE_VERSION, g->seed, sizeof(Game)};
    Game *copy=malloc(sizeof *copy);if(!copy){fclose(f);return false;}
    *copy=*g;copy->terrain=NULL;copy->sound=(SoundState){0};
    bool ok=fwrite(&h,sizeof h,1,f)==1&&fwrite(copy,sizeof *copy,1,f)==1;
    free(copy);return fclose(f)==0&&ok;
}
static bool game_load_payload(Game *g,Terrain *terrain,const char *path,Game *loaded){
#define tmp (*loaded)
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    SaveHeader h;size_t expected=0;
    memset(&tmp,0,sizeof tmp);
    bool ok = fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.magic, "TANUKIC", 7) &&
              ((h.version == C_SAVE_VERSION && h.size == sizeof(Game)) ||
               (h.version == 68 && h.size == offsetof(Game,mod_combat_state)) ||
               (h.version == 67 && h.size == offsetof(Game,mod_world)) ||
               (h.version == 66 && h.size == offsetof(Game,source_vfx)) ||
               (h.version == 65 && h.size == offsetof(Game,source_suspicion_at)) ||
               (h.version == 64 && h.size == offsetof(Game,source_social_village)) ||
               (h.version == 63 && h.size == offsetof(Game,conquest)) ||
               (h.version == 62 && h.size == offsetof(Game,source_military_guards)) ||
               (h.version == 61 && save_size_matches(h.size,offsetof(Game,source_city_builder_id),&expected)) ||
               (h.version == 60 && save_size_matches(h.size,offsetof(Game,source_wild_citizen_target),&expected)) ||
               (h.version == 59 && save_size_matches(h.size,offsetof(Game,source_living_next),&expected)) ||
               (h.version == 58 && save_size_matches(h.size,offsetof(Game,source_boss),&expected)) ||
               (h.version == 57 && save_size_matches(h.size,offsetof(Game,source_plot_damage),&expected)) ||
               (h.version == 56 && save_size_matches(h.size,offsetof(Game,source_ground_shot),&expected)) ||
               (h.version == 55 && save_size_matches(h.size,offsetof(Game,source_hero_momentum),&expected)) ||
               (h.version == 54 && save_size_matches(h.size,offsetof(Game,source_adventure_difficulty),&expected)) ||
               (h.version == 53 && save_size_matches(h.size,offsetof(Game,source_foe_life),&expected)) ||
               (h.version == 52 && save_size_matches(h.size,offsetof(Game,source_rewards),&expected)) ||
               (h.version == 51 && save_size_matches(h.size,offsetof(Game,source_defeated),&expected)) ||
               (h.version == 50 && save_size_matches(h.size,offsetof(Game,source_forage_ready),&expected)) ||
               (h.version == 49 && save_size_matches(h.size,offsetof(Game,source_shop_bought),&expected)) ||
               (h.version == 48 && save_size_matches(h.size,offsetof(Game,source_ring_lull),&expected)) ||
               (h.version == 47 && save_size_matches(h.size,offsetof(Game,source_lore_extra),&expected)) ||
               (h.version == 46 && save_size_matches(h.size,offsetof(Game,civic_plot_mask),&expected)) ||
               (h.version == 45 && save_size_matches(h.size,offsetof(Game,resident_routes),&expected)) ||
               (h.version == 44 && save_size_matches(h.size,offsetof(Game,wildlife_experience),&expected)) ||
               (h.version == 43 && save_size_matches(h.size,offsetof(Game,source_life_serial),&expected)) ||
               (h.version == 42 && save_size_matches(h.size,offsetof(Game,civic_status),&expected)) ||
               (h.version == 41 && save_size_matches(h.size,offsetof(Game,military_pending),&expected)) ||
               (h.version == 40 && save_size_matches(h.size,offsetof(Game,civic_pending),&expected)) ||
               (h.version == 39 && save_size_matches(h.size,offsetof(Game,cold_people),&expected)) ||
               (h.version == 38 && save_size_matches(h.size,offsetof(Game,life_journey),&expected)) ||
               (h.version == 37 && save_size_matches(h.size,offsetof(Game,civic_established),&expected)) ||
               (h.version == 36 && save_size_matches(h.size,offsetof(Game,hero_wish_until),&expected)) ||
               (h.version == 35 && save_size_matches(h.size,offsetof(Game,hero_drive),&expected)) ||
               (h.version == 34 && save_size_matches(h.size,offsetof(Game,trial_phase_at),&expected)) ||
               (h.version == 33 && save_size_matches(h.size,offsetof(Game,notice_duration),&expected)) ||
               (h.version == 32 && save_size_matches(h.size,offsetof(Game,trial_birth),&expected)) ||
               (h.version == 31 && save_size_matches(h.size,offsetof(Game,vortex_absorbed_status),&expected)) ||
               (h.version == 30 && save_size_matches(h.size,offsetof(Game,weave_born),&expected)) ||
               (h.version == 29 && save_size_matches(h.size,offsetof(Game,weave_runtime),&expected)) ||
               (h.version == 28 && save_size_matches(h.size,offsetof(Game,glyph_clock),&expected)) ||
               (h.version == 27 && save_size_matches(h.size,offsetof(Game,status_clocks),&expected)) ||
               (h.version == 26 && save_size_matches(h.size,offsetof(Game,duel_stats),&expected)) ||
               (h.version == 25 && save_size_matches(h.size,offsetof(Game,rival_strikes),&expected)) ||
               (h.version == 24 && save_size_matches(h.size,offsetof(Game,sound),&expected)) ||
               (h.version == 23 && save_size_matches(h.size,offsetof(Game,elemental),&expected)) ||
               (h.version == 22 && save_size_matches(h.size,offsetof(Game,tactics),&expected)) ||
               (h.version == 21 && save_size_matches(h.size,offsetof(Game,resources),&expected)) ||
               (h.version == 20 && save_size_matches(h.size,offsetof(Game,refugees),&expected)) ||
               (h.version == 19 && save_size_matches(h.size,offsetof(Game,market_cargo),&expected)) ||
               (h.version == 18 && save_size_matches(h.size,offsetof(Game,economy),&expected)) ||
               (h.version == 17 && save_size_matches(h.size,offsetof(Game,journeys),&expected)) ||
               (h.version == 16 && save_size_matches(h.size,offsetof(Game,land_scars),&expected)) ||
               (h.version == 15 && save_size_matches(h.size,offsetof(Game,chronicle),&expected)) ||
               (h.version == 14 && save_size_matches(h.size,offsetof(Game,foe_minds),&expected)) ||
               (h.version == 13 && save_size_matches(h.size,offsetof(Game,resident_minds),&expected)) ||
               (h.version == 12 && save_size_matches(h.size,offsetof(Game,life),&expected)) ||
               (h.version == 11 && save_size_matches(h.size,offsetof(Game,city_projects),&expected)) ||
               (h.version == 10 && save_size_matches(h.size,offsetof(Game,civic_roads),&expected)) ||
               (h.version == 9 && save_size_matches(h.size,offsetof(Game,field_dose_time),&expected)) ||
               (h.version == 8 && save_size_matches(h.size,offsetof(Game,object_rotation),&expected)) ||
               (h.version == 7 && save_size_matches(h.size,offsetof(Game,room_doors),&expected)) ||
               (h.version == 6 && save_size_matches(h.size,offsetof(Game,combat),&expected)) ||
               (h.version == 5 && save_size_matches(h.size,offsetof(Game,wildlife_minds),&expected))) &&
              h.seed <= 99999999 && read_save_payload(f,&tmp,h.size,h.version,expected);
    fclose(f);
    if (!ok || tmp.seed != h.seed || tmp.creature_count < 0 || tmp.creature_count > MAX_CREATURES ||
        tmp.building_count < 0 || tmp.building_count > MAX_BUILDINGS ||
        tmp.object_count < 0 || tmp.object_count > MAX_OBJECTS ||
        (unsigned)tmp.mode > WAVES || (unsigned)tmp.exploration.current >= REGION_COUNT ||
        tmp.polity.event_count > CIVIC_EVENT_LIMIT || tmp.polity.event_cursor >= CIVIC_EVENT_LIMIT ||
        !isfinite(tmp.time) || tmp.time < 0 || tmp.time >= 1e9f ||
        !isfinite(tmp.hero.body.pos.x) || !isfinite(tmp.hero.body.pos.y) ||
        !isfinite(tmp.hero.body.pos.z))
        return false;
    for (int i = 0; i < tmp.creature_count; ++i) {
        const Creature *c = &tmp.creatures[i];
        if ((unsigned)c->species > FROG || c->habitat > HABITAT_COUNT ||
            c->migration > HABITAT_COUNT || c->town >= TOWN_COUNT)
            return false;
    }
    if(h.version<39)for(int i=0;i<tmp.creature_count;i++)tmp.creatures[i].name_key=0;
    for(int i=0;i<TRADE_ROUTE_COUNT;i++)if(tmp.civic_pending[i]>trade_routes[i].quota+3)return false;
    for(int i=0;i<TOWN_COUNT;i++)if(tmp.civic_stalls[i]>1)return false;
    for(int k=0;k<16;k++)if((tmp.source_ring_lull_mask&(1u<<k))&&(!isfinite(tmp.source_ring_lull[k])||tmp.source_ring_lull[k]<0||tmp.source_ring_lull[k]>tmp.time))return false;
    for(int k=0;k<21;k++)if(!isfinite(tmp.source_forage_ready[k])||tmp.source_forage_ready[k]<0)return false;
    for(int k=0;k<MAX_LOOT;k++)if(tmp.loot[k].active&&(!isfinite(tmp.source_loot_born[k])||tmp.source_loot_born[k]>tmp.time))return false;
    if(!isfinite(tmp.source_glide_time)||tmp.source_glide_time<0)return false;
    for(unsigned i=0;i<MAX_SOURCE_REWARDS;i++){
        const SourceReward *p=tmp.source_rewards+i;
        if(p->active&&(p->kind>REWARD_HEART||!p->amount||!isfinite(p->born)||p->born<0||p->born>tmp.time||
                       !isfinite(p->pos.x)||!isfinite(p->pos.y)||!isfinite(p->pos.z)))return false;
    }
    for(unsigned i=0;i<MAX_CREATURES;i++){const SourceFoeLife *p=tmp.source_foe_life+i;if(tmp.source_foe_difficulty[i]>2)return false;
        if((p->born_valid||p->dying)&&(!isfinite(p->born)||!isfinite(p->dead_at)||!isfinite(p->gape_until)||p->born<0||p->born>tmp.time||p->dead_at>tmp.time||p->gape_until<0))return false;
    }
    for(int i=0;i<MAX_CREATURES;i++){
        const SourceBossRuntime *b=tmp.source_boss+i;if(b->phase>BOSS_DYING||b->last_contact>2||!isfinite(b->at)||!isfinite(b->duration)||!isfinite(b->called_at)||b->duration<0||b->duration>20)return false;
    }
    for(int t=0;t<TOWN_COUNT;t++)for(int role=0;role<10;role++){
        const SourceMilitaryGuard *m=&tmp.source_military_guards[t][role];
        if(m->initialized&&(!isfinite(m->pos.x)||!isfinite(m->pos.y)||!isfinite(m->pos.z)||!isfinite(m->yaw)||
            !isfinite(m->ready)||!isfinite(m->strike_at)||(m->striking&&!m->target_player&&!m->target_id)))return false;
    }
    if(!conquest_valid(&tmp)||!mod_world_state_valid(&tmp.mod_world)||!mod_combat_state_valid(&tmp.mod_combat_state)||!mod_story_state_valid(&tmp.mod_story)||!mod_lesson_progress_valid(&tmp.mod_lessons)||!mod_event_state_valid(&tmp.mod_event_state)||!memchr(tmp.mod_seen_region,0,sizeof tmp.mod_seen_region))return false;
    for(int i=0;i<SOURCE_VFX_CAPACITY;i++){const SourceVfxEvent *e=&tmp.source_vfx[i];if(e->active&&(e->kind>=SV_COUNT||e->hue>=SV_HUE_COUNT||!isfinite(e->born)||!isfinite(e->size)||!isfinite(e->life)||e->life<=0||e->size<=0||!isfinite(vlen(e->origin))||!isfinite(vlen(e->target))))return false;}
    if(tmp.pilgrimage.source_mode>3||tmp.pilgrimage.stage>pilgrimage_route_length(&tmp.pilgrimage))return false;
    unsigned tag=tmp.pilgrimage.dialogue_tag;
    if(tag>0&&!(tag<=29||(tag>=32&&tag<=37)||(tag>=41&&tag<=47)))return false;
    if(tmp.source_raid_active>>TOWN_COUNT)return false;
    for(int t=0;t<TOWN_COUNT;t++)if(!isfinite(tmp.source_suspicion_at[t])||tmp.source_suspicion_at[t]<0||tmp.source_suspicion_at[t]>tmp.time+.01f)return false;
    for(int i=0;i<MAX_FIELDS;i++)if(tmp.source_field_reported[i]>>TOWN_COUNT)return false;
    for(int t=0;t<TOWN_COUNT;t++)if(!isfinite(tmp.source_claw_alarm[t])||tmp.source_claw_alarm[t]<0)return false;
    if(!isfinite(tmp.source_last_weaving_until)||tmp.source_last_weaving_until<0||tmp.source_last_weaving_town>TOWN_COUNT)return false;
    for(int t=0;t<TOWN_COUNT;t++)if(tmp.source_social_village[t]>15||!isfinite(tmp.source_raid_next[t])||tmp.source_raid_next[t]<0)return false;
    if(tmp.source_adventure_difficulty>2)return false;
    if(!isfinite(vlen(tmp.source_hero_momentum))||!isfinite(vlen(tmp.source_hero_drift)))return false;
    for(int k=0;k<MAX_CREATURES;k++)if(!isfinite(vlen(tmp.source_kinetic_foe[k].momentum))||!isfinite(vlen(tmp.source_kinetic_foe[k].drive)))return false;
    for(int k=0;k<MAX_OBJECTS;k++)if(tmp.source_arcane_pending[k]>1)return false;
    for(int k=0;k<MAX_PROJECTILES;k++)if(tmp.source_ground_shot[k]>1)return false;
    for(int t=0;t<TOWN_COUNT;t++){if(tmp.source_well_damage[t]>10)return false;
        for(int j=0;j<32;j++)if(tmp.source_plot_damage[t][j]>12)return false;
        for(int j=0;j<10;j++)if(tmp.source_soldier_damage[t][j]>8)return false;}
    if(h.version<58)for(int j=0;j<tmp.creature_count;j++){Creature *c=tmp.creatures+j;if(c->alive&&c->soldier&&c->town>=0&&c->town<TOWN_COUNT&&c->role>=0&&c->role<10)tmp.source_soldier_damage[c->town][c->role]=(uint8_t)clampf(8-ceilf(c->hp*.25f),0,8);}
    if(tmp.source_story_flags>3||tmp.source_folk_flags>63||tmp.source_shop_bought[0]>3||tmp.source_shop_bought[1]>3||tmp.source_shop_bought[2]>2||tmp.source_shop_bought[3]>99||tmp.source_shop_bought[4]>99)return false;
    if(tmp.source_lore_length>SOURCE_LORE_COUNT||(tmp.source_lore_extra>>13)||(tmp.source_village_mask>>TOWN_COUNT))return false;
    if(tmp.cold_count>COLD_CITIZEN_LIMIT)return false;
    for(int i=0;i<tmp.cold_count;i++){const ColdCitizen *p=&tmp.cold_people[i];if(!p->life.live)continue;
        if(p->town>=TOWN_COUNT||(p->species>AMPERSAND&&p->species!=FROG)||p->role>=96||p->life.stage>LIFE_ELDER||!p->life.id||
           !isfinite(p->pos.x)||!isfinite(p->pos.y)||!isfinite(p->pos.z))return false;
        if(p->journey&&p->journey!=UINT32_MAX){bool found=false;for(int j=0;j<MAX_REFUGEE_GROUPS;j++)found|=tmp.refugees[j].active&&tmp.refugees[j].serial==p->journey;if(!found)return false;}}
    if(tmp.life_memorial_count>LIFE_MEMORIAL_LIMIT||tmp.life_memorial_cursor>=LIFE_MEMORIAL_LIMIT)return false;
    for(int i=0;i<tmp.creature_count;i++)if(tmp.life_journey[i]){
        const Creature *c=&tmp.creatures[i];const ResidentLife *l=&tmp.life[i];
        if(c->alive||!c->citizen||c->town<0||!l->live||l->seed!=c->seed)return false;
        if(tmp.life_journey[i]!=UINT32_MAX){bool found=false;
            for(int j=0;j<MAX_REFUGEE_GROUPS;j++)found|=tmp.refugees[j].active&&tmp.refugees[j].serial==tmp.life_journey[i];
            if(!found)return false;
        }
    }
    if(h.version<35)for(int i=0;i<tmp.creature_count;i++){
        Creature *c=&tmp.creatures[i];BeastMove move=beast_source_move(c->species);
        tmp.trial_natural_recover[i]=c->recover>0&&c->recover<=move.recover;
        tmp.trial_phase_at[i]=tmp.time-(c->attack>0?c->attack_duration-c->attack:
            c->attack<0?move.strike+c->attack:c->recover>0?fmaxf(0,move.recover-c->recover):0);
    }
    for(int i=0;i<tmp.building_count;i++){
        RoomDoorState *door=&tmp.room_doors[i];
        if(door->initialized&&(!isfinite(door->angle)||fabsf(door->angle)>1.52f||abs(door->side)!=1))return false;
    }
    for (int i = 0; i < BORDER_FRONT_COUNT; ++i) {
        BorderFront *b = &tmp.polity.fronts[i];
        if (b->phase > FRONT_TRUCE || b->tension > 100 || b->cargo > 2)
            return false;
    }
    for(int i=0;i<6;i++)if(tmp.military_pending[i]>2)return false;
    for (int i = 0; i < TOWN_COUNT; ++i)
        if ((h.version<42&&(tmp.towns[i].artifacts.parts>40||tmp.towns[i].artifacts.seals>40)) ||
            tmp.civic_workbenches[i]>2 ||
            (tmp.artifact_parts_overflow[i]&&tmp.towns[i].artifacts.parts!=255)||
            (tmp.artifact_seals_overflow[i]&&tmp.towns[i].artifacts.seals!=255)||
            tmp.polity.research[i].project > 2 ||
            tmp.polity.research[i].tech[0].prototype > tmp.object_count ||
            tmp.polity.research[i].tech[1].prototype > tmp.object_count)
            return false;
    for(int i=0;i<TOWN_COUNT;i++){
        CivicRoadPlan *p=&tmp.civic_roads[i];
        if(p->count>CIVIC_ROAD_LIMIT||p->builder>MAX_CREATURES)return false;
        for(int j=0;j<p->count;j++)if(p->built[j].stage<1||p->built[j].stage>3||!isfinite(p->built[j].half)||p->built[j].half<=0)return false;
    }
    for(int i=0;i<TOWN_COUNT;i++){
        const CityProject *p=&tmp.city_projects[i];
        if(p->active&&(!p->slot||p->slot>tmp.building_count||p->builder>MAX_CREATURES||
           p->district<1||p->district>CITY_CIVIC||p->required==0||p->work>=p->required||
           !isfinite(p->building.pos.x)||!isfinite(p->building.pos.z)))return false;
    }
    for(int j=0;j<tmp.building_count;j++)
        if(tmp.city_lots[j].assigned&&(tmp.city_lots[j].district<1||tmp.city_lots[j].district>CITY_CIVIC||
            !isfinite(tmp.city_lots[j].anchor.x)||!isfinite(tmp.city_lots[j].anchor.z)))return false;
    for(int i=0;i<MAX_CARAVANS;i++){
        const Caravan *c=&tmp.caravans[i];const CaravanJourney *j=&tmp.journeys[i];
        if(c->active&&(c->from<0||c->from>=TOWN_COUNT||c->to<0||c->to>=TOWN_COUNT||!isfinite(c->progress)||c->progress<0||c->progress>1))return false;
        for(int k=0;k<MARKET_GOOD_COUNT;k++)if(tmp.market_cargo[i][k]>24)return false;
        if(j->event>2||!isfinite(j->wheel)||!isfinite(j->yaw)||!isfinite(j->length)||j->length<0)return false;
    }
    for(int i=0;i<MAX_REFUGEE_GROUPS;i++)if(!refugee_valid(&tmp.refugees[i]))return false;
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++)if(!resources_valid(&tmp.resources[i]))return false;
    tmp.tactics_ready=false;
    if(tmp.reactions>15)return false;
    if(tmp.scar_count>LAND_SCAR_MAX)return false;
    for(int i=0;i<tmp.scar_count;i++){const LandScar *s=&tmp.land_scars[i];
        if(!isfinite(s->x)||!isfinite(s->z)||!isfinite(s->radius)||s->radius<1||s->radius>6)return false;}
    if(tmp.chronicle.recent_count>CHRONICLE_RECENT||tmp.chronicle.recent_cursor>=CHRONICLE_RECENT||
       tmp.chronicle.landmark_count>CHRONICLE_LANDMARKS||tmp.chronicle.legend_count>CHRONICLE_LEGENDS)return false;
    for(int i=0;i<TOWN_COUNT;i++)if(tmp.chronicle.town[i].status>(h.version>=43?4:3)||tmp.civic_status[i]>4)return false;
    for(int i=0;i<CHRONICLE_RECENT;i++)tmp.chronicle.recent[i].text[143]=0;
    for(int i=0;i<CHRONICLE_LANDMARKS;i++)tmp.chronicle.landmarks[i].text[143]=0;
    for(int i=0;i<CHRONICLE_LEGENDS;i++)tmp.chronicle.legends[i].name[39]=0;
    for (int i = 0; i < CIVIC_EVENT_LIMIT; ++i)
        tmp.polity.events[i].text[sizeof tmp.polity.events[i].text - 1] = 0;
    terrain_generate(terrain, h.seed);
    trial_flatten(terrain,tmp.mode);
    tmp.hero.drafts[0][GAME_SPELL_SOURCE - 1] = 0;
    tmp.hero.drafts[1][GAME_SPELL_SOURCE - 1] = 0;
    for (int i = 0; i < 16; ++i) {
        tmp.hero.spell_pages[i][GAME_SPELL_SOURCE - 1] = 0;
        tmp.hero.spell_page_names[i][24] = 0;
    }
    for (int i = 0; i < 5; ++i)
        tmp.hero.spell_slots[i][GAME_SPELL_SOURCE - 1] = 0;
    float ruin_floor;
    if (dungeon_floor_at(tmp.hero.body.pos.x, tmp.hero.body.pos.z, &ruin_floor))
        tmp.hero.body.pos.y = fmaxf(tmp.hero.body.pos.y, ruin_floor);
    *g = tmp;
    g->terrain = terrain;
    if(h.version<66)for(int t=0;t<TOWN_COUNT;t++)g->source_suspicion_at[t]=g->time;
    if(terrain->reference_grid&&g->mode==STORY&&!strcmp(g->hero.spell_slots[4],"inscribe Mending\nmending of self becomes 5"))
        snprintf(g->hero.spell_slots[4],sizeof g->hero.spell_slots[4],"inscribe Mending\nmending of self becomes 1");
    if(h.version<52)deeds_migrate_foes(g);
    if(h.version<51){
        g->source_forage_ready[0]=g->forage_ready[0];g->source_forage_ready[1]=g->forage_ready[1];
        for(int j=0;j<MAX_LOOT;j++)if(g->loot[j].active)g->source_loot_born[j]=g->time-.61f;
    }
    if(h.version<49){
        if(g->ring_started&1u)g->source_story_flags|=1u;
        if(g->ring_started&(1u<<6))g->source_story_flags|=2u;
    }
    if(h.version<48){
        for(int j=0;j<LORE_COUNT;j++)if(g->lore_found&(1u<<j))g->source_lore_order[g->source_lore_length++]=j;
        for(int j=0;j<TOWN_COUNT;j++)if(deeds_chart_seen(g,town_defs[j].pos.x,town_defs[j].pos.z))g->source_village_mask|=1u<<j;
    }
    if(h.version<47){
        size_t n;const SourceCivicPlot *p=civic_source_plots(&n);
        for(size_t j=0;j<n;j++)if((p[j].role==CIVIC_PLOT_STALL&&p[j].bit==0&&g->civic_stalls[p[j].town])||
             (p[j].role==CIVIC_PLOT_BENCH&&g->civic_workbenches[p[j].town]))
             g->civic_plot_mask[p[j].town]|=1u<<p[j].bit;
    }
    if(h.version<44){
        g->source_life_serial=24;
        for(int i=0;i<TOWN_COUNT;i++)g->source_life_serial+=g->life_census[i].births+g->life_census[i].settlers;
    }
    if(g->source_life_serial<24)g->source_life_serial=24;
    if(h.version<60&&terrain->reference_grid){
        g->source_living_next=1030+g->source_life_serial+g->ecology.births;
        for(int i=0;i<g->creature_count;i++){
            Creature *c=&g->creatures[i];uint32_t serial=resident_source_serial(c);
            if(serial&&serial<16384)g->source_citizen_ids[serial]=1000+serial;
            if(c->habitat&&g->wildlife_minds[i].seed==c->seed&&g->wildlife_minds[i].source_id){
                g->source_wild_ids[i].seed=c->seed;g->source_wild_ids[i].id=g->wildlife_minds[i].source_id;
                g->source_wild_ids[i].born=g->time-c->age;
            }
        }
        for(int i=0;i<g->cold_count;i++){
            ColdCitizen *p=&g->cold_people[i];Creature c={.citizen=true,.seed=p->life.seed,.name_key=p->name_key,.town=p->town,.role=p->role};
            uint32_t serial=resident_source_serial(&c);if(serial&&serial<16384)g->source_citizen_ids[serial]=1000+serial;
        }
    }
    if(h.version<61)source_initial_registry(g,true);
    if(h.version<62&&terrain->reference_grid)for(int town=0;town<TOWN_COUNT;town++){
        unsigned b=g->city_projects[town].builder,r=g->civic_roads[town].builder;
        if(b&&b<=(unsigned)g->creature_count&&g->life[b-1].live)g->source_city_builder_id[town]=g->life[b-1].id;
        if(r&&r<=(unsigned)g->creature_count&&g->life[r-1].live)g->source_road_builder_id[town]=g->life[r-1].id;
    }
    if(h.version<63&&terrain->reference_grid)for(int i=0;i<g->creature_count;i++){
        const Creature *c=g->creatures+i;
        if(c->alive&&c->soldier&&c->town>=0&&c->town<TOWN_COUNT&&c->role>=0&&c->role<10)
            military_guard_capture(g,c);
    }
    if(g->citizen_injury_count>MAX_CREATURES+COLD_CITIZEN_LIMIT)g->citizen_injury_count=0;
    if(h.version<43){
        for(int k=0;k<g->chronicle.recent_count;k++)g->chronicle_recent_clock[k]=g->chronicle.recent[k].day?120*(g->chronicle.recent[k].day-1):0;
        for(int k=0;k<g->chronicle.landmark_count;k++)g->chronicle_landmark_clock[k]=g->chronicle.landmarks[k].day?120*(g->chronicle.landmarks[k].day-1):0;
        if(terrain->reference_grid)for(int i=0;i<TOWN_COUNT;i++){
            const Town *v=&g->towns[i];const TownEconomy *e=&g->economy[i];ChronicleProfile *p=&g->chronicle.town[i];
            g->civic_status[i]=v->destroyed||!v->population?CIVIC_RUINED:v->hunger>=12?CIVIC_STATE_FAMINE:
                e->deficit?CIVIC_SHORTAGE:v->food<economy_demand(v->population)?CIVIC_LOW:CIVIC_STABLE;
            p->status=g->civic_status[i];p->deaths=e->deaths;p->departures=e->displaced;p->settlers=e->resettled;
        }
    }
    combat_reset(g);
    /* Preserve the finite drive/momentum state independently of the
       intentionally canceled combat actions on load. */
    if(tmp.hero_drive.ready&&isfinite(tmp.hero_drive.mass)&&tmp.hero_drive.mass>0&&
       isfinite(vlen(tmp.hero_drive.motor))&&isfinite(vlen(tmp.hero_drive.drift))&&
       isfinite(vlen(tmp.hero_drive.last_velocity))&&
       vlen(vsub(tmp.hero_drive.last_position,g->hero.body.pos))<.003f)
        g->hero_drive=tmp.hero_drive;
    game_reindex_buildings(g);
    civic_roads_sync(g);
    life_restore(g);
    city_households(g);
    chronicle_initialize(g,false);
    resources_init(g);
    land_use_sync(g);
    return true;
}
#undef tmp
bool game_load(Game *g,Terrain *terrain,const char *path){
    Game *loaded=malloc(sizeof *loaded);if(!loaded)return false;
    bool ok=game_load_payload(g,terrain,path,loaded);free(loaded);return ok;
}
