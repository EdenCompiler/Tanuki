#include "mod_combat_ext.h"
#include "mod_world.h"
#include "mod_api.h"
#include "community.h"
#include "life.h"
#include "kinetics.h"
#include "objects.h"
#include "climate.h"
#include "landmarks.h"
#include "deeds.h"
#include "source_vfx.h"
#include "elemental.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool eq(const char*a,const char*b){return a&&b&&!strcmp(a,b);}
static bool token(const char*s,size_t max){if(!s||!*s)return false;size_t n=0;for(;*s;s++,n++)if(n>=max||(!isalnum((unsigned char)*s)&&*s!='-'&&*s!='_'))return false;return true;}
static bool key(char out[98],const char*ns,const char*k){if(!token(ns,48)||!token(k,48))return false;snprintf(out,98,"%s/%s",ns,k);return true;}
static bool stored_key(const char*s){if(!s||!memchr(s,0,98))return false;const char*slash=strchr(s,'/');if(!slash||slash==s||slash-s>48)return false;char ns[49];memcpy(ns,s,(size_t)(slash-s));ns[slash-s]=0;return token(ns,48)&&token(slash+1,48);}
bool mod_world_state_valid(const ModWorldState*s){
    if(!s||s->flag_count>MOD_WORLD_FLAGS||s->story_count>MOD_WORLD_STORIES||s->story_cursor>=MOD_WORLD_STORIES)return false;
    for(unsigned i=0;i<s->flag_count;i++){if(!stored_key(s->flags[i].name)||!isfinite(s->flags[i].value))return false;for(unsigned j=0;j<i;j++)if(eq(s->flags[i].name,s->flags[j].name))return false;}
    for(unsigned i=0;i<s->story_count;i++)if(!stored_key(s->stories[i].name)||!s->stories[i].serial||s->stories[i].serial>s->serial)return false;
    return true;
}
typedef struct{ModWorldEntity entity;int slot;} Hit;
static bool decimal_id(const char*s,uint32_t*out){if(!s||!*s)return false;uint64_t v=0;for(;*s;s++){if(*s<'0'||*s>'9')return false;v=v*10+(unsigned)(*s-'0');if(v>UINT32_MAX)return false;}*out=(uint32_t)v;return v>0;}
static Hit hero_hit(const Game*g){return (Hit){{0,MOD_ENTITY_HERO,g->hero.body.pos,g->hero.species,0},0};}
static uint32_t cold_id(const Game*g,const ColdCitizen*p){Creature c={0};if(!life_cold_snapshot(p,&c))return 0;return resident_reference_identity(g,&c,&p->life);}
static Hit actor_hit(const Game*g,int i){const Creature*c=g->creatures+i;return (Hit){{source_actor_identity(g,c),MOD_ENTITY_ACTOR,c->body.pos,c->species,0},i};}
static Hit fixed_hit(uint32_t id,ModEntityKind kind,Vec3 position,int subtype,int slot){return (Hit){{id,kind,position,subtype,0},slot};}
static bool find(const Game*g,const char*target,Hit*out){
    if(!g||!target||!out)return false;
    if(eq(target,"hero")||eq(target,"player")){*out=hero_hit(g);return true;}
    uint32_t id=0;bool numeric=decimal_id(target,&id);
    for(int i=0;i<g->creature_count;i++){const Creature*c=g->creatures+i;if(!c->alive)continue;Hit h=actor_hit(g,i);if((numeric&&h.entity.id==id)||(!numeric&&mod_actor_matches(c,target))){*out=h;return true;}}
    if(!numeric){
        const char*dot=strchr(target,'.');if(dot&&dot>target&&dot-target<=48){char ns[49],local[49],alias[49];memcpy(ns,target,(size_t)(dot-target));ns[dot-target]=0;
            if(strlen(dot+1)<=40){strcpy(local,dot+1);snprintf(alias,sizeof alias,"entity_%s",local);float v;if(mod_world_flag(g,ns,alias,&v)&&v>0&&v<=16777216&&v==truncf(v)){char number[24];snprintf(number,sizeof number,"%u",(unsigned)v);return find(g,number,out);}}}
        return false;}
    for(int i=0;i<g->cold_count;i++){const ColdCitizen*c=g->cold_people+i;if(cold_id(g,c)==id){*out=fixed_hit(id,MOD_ENTITY_COLD,c->pos,c->species,i);return true;}}
    for(int i=0;i<g->object_count;i++)if(g->objects[i].active&&g->source_object_ids[i]==id){*out=fixed_hit(id,MOD_ENTITY_OBJECT,g->objects[i].body.pos,g->objects[i].kind,i);return true;}
    for(int i=0;i<g->building_count;i++)if(g->buildings[i].built&&g->source_building_ids[i]==id){*out=fixed_hit(id,MOD_ENTITY_BUILDING,g->buildings[i].pos,g->buildings[i].role,i);return true;}
    for(int i=0;i<MAX_PROJECTILES;i++)if(g->shots[i].active&&g->source_shot_ids[i]==id){*out=fixed_hit(id,MOD_ENTITY_PROJECTILE,g->shots[i].pos,g->shots[i].element,i);return true;}
    for(int i=0;i<MAX_LOOT;i++)if(g->loot[i].active&&g->source_loot_ids[i]==id){*out=fixed_hit(id,MOD_ENTITY_LOOT,g->loot[i].pos,g->loot[i].material,i);return true;}
    for(int i=0;i<MAX_SOURCE_REWARDS;i++)if(g->source_rewards[i].active&&g->source_reward_ids[i]==id){*out=fixed_hit(id,MOD_ENTITY_REWARD,g->source_rewards[i].pos,g->source_rewards[i].kind,i);return true;}
    for(int i=0;i<TOWN_COUNT;i++)if(g->chronicle.monuments[i].placed&&g->source_monument_ids[i]==id){*out=fixed_hit(id,MOD_ENTITY_MONUMENT,g->chronicle.monuments[i].pos,i,i);return true;}
    return false;
}
bool mod_world_entity(const Game*g,const char*target,ModWorldEntity*out){Hit h;if(!out||!find(g,target,&h))return false;*out=h.entity;return true;}
static void insert(ModWorldEntity*out,unsigned cap,unsigned*n,ModEntityKind kind,Vec3 center,float range,ModWorldEntity e){
    if(!e.id||(kind&&e.kind!=kind))return;e.distance=xzdist(center,e.position);if(e.distance>range)return;
    unsigned at=0;while(at<*n&&(out[at].distance<e.distance||(out[at].distance==e.distance&&out[at].id<e.id)))at++;
    if(at>=cap)return;unsigned end=*n<cap?(*n)++:cap-1;while(end>at){out[end]=out[end-1];end--;}out[at]=e;
}
unsigned mod_world_entities(const Game*g,ModEntityKind kind,Vec3 pos,float range,ModWorldEntity*out,unsigned capacity){
    if(!g||!out||!capacity||!isfinite(range)||range<0)return 0;unsigned n=0;
#define ADD(ID,K,P,S,I) insert(out,capacity,&n,kind,pos,range,fixed_hit(ID,K,P,S,I).entity)
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive)insert(out,capacity,&n,kind,pos,range,actor_hit(g,i).entity);
    for(int i=0;i<g->cold_count;i++){const ColdCitizen*c=g->cold_people+i;ADD(cold_id(g,c),MOD_ENTITY_COLD,c->pos,c->species,i);}
    for(int i=0;i<g->object_count;i++)if(g->objects[i].active)ADD(g->source_object_ids[i],MOD_ENTITY_OBJECT,g->objects[i].body.pos,g->objects[i].kind,i);
    for(int i=0;i<g->building_count;i++)if(g->buildings[i].built)ADD(g->source_building_ids[i],MOD_ENTITY_BUILDING,g->buildings[i].pos,g->buildings[i].role,i);
    for(int i=0;i<MAX_PROJECTILES;i++)if(g->shots[i].active)ADD(g->source_shot_ids[i],MOD_ENTITY_PROJECTILE,g->shots[i].pos,g->shots[i].element,i);
    for(int i=0;i<MAX_LOOT;i++)if(g->loot[i].active)ADD(g->source_loot_ids[i],MOD_ENTITY_LOOT,g->loot[i].pos,g->loot[i].material,i);
    for(int i=0;i<MAX_SOURCE_REWARDS;i++)if(g->source_rewards[i].active)ADD(g->source_reward_ids[i],MOD_ENTITY_REWARD,g->source_rewards[i].pos,g->source_rewards[i].kind,i);
    for(int i=0;i<TOWN_COUNT;i++)if(g->chronicle.monuments[i].placed)ADD(g->source_monument_ids[i],MOD_ENTITY_MONUMENT,g->chronicle.monuments[i].pos,i,i);
#undef ADD
    return n;
}
bool mod_world_flag(const Game*g,const char*ns,const char*k,float*out){char name[98];if(!g||!out||!key(name,ns,k))return false;for(unsigned i=0;i<g->mod_world.flag_count;i++)if(eq(name,g->mod_world.flags[i].name)){*out=g->mod_world.flags[i].value;return true;}*out=0;return true;}
static bool flag_set(Game*g,const char*ns,const char*k,float value){char name[98];if(!key(name,ns,k))return false;ModWorldState*s=&g->mod_world;for(unsigned i=0;i<s->flag_count;i++)if(eq(name,s->flags[i].name)){s->flags[i].value=value;return true;}if(s->flag_count>=MOD_WORLD_FLAGS)return false;ModWorldFlag*f=s->flags+s->flag_count++;strcpy(f->name,name);f->value=value;return true;}
bool mod_world_alias(Game*g,const char*ns,const char*local,uint32_t id){
    if(!g||!token(local,40)||!id||id>16777216)return false;
    char alias[49];snprintf(alias,sizeof alias,"entity_%s",local);return flag_set(g,ns,alias,(float)id);
}
static bool story_add(Game*g,const char*ns,const char*k){char name[98];if(!key(name,ns,k)||g->mod_world.serial==UINT32_MAX)return false;ModWorldState*s=&g->mod_world;unsigned slot=s->story_cursor;strcpy(s->stories[slot].name,name);s->stories[slot].serial=++s->serial;s->story_cursor=(slot+1)%MOD_WORLD_STORIES;if(s->story_count<MOD_WORLD_STORIES)s->story_count++;return true;}
static int town_index(const char*s){if(!s||strncmp(s,"town:",5))return -1;return s[5]>='0'&&s[5]<'0'+TOWN_COUNT&&!s[6]?s[5]-'0':-1;}
static float hp_scale(const Game*g){return g->terrain&&g->terrain->reference_grid?source_hero_hearts(g)/100.f:1;}
static const Body* entity_body(const Game*g,Hit h){switch(h.entity.kind){case MOD_ENTITY_HERO:return &g->hero.body;case MOD_ENTITY_ACTOR:return &g->creatures[h.slot].body;case MOD_ENTITY_OBJECT:return &g->objects[h.slot].body;default:return NULL;}}
bool mod_world_point(const Game*g,Vec3 p,ModWorldPoint*out){
    if(!g||!g->terrain||!out||!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)||fabsf(p.x)>TERRAIN_SIZE*.5f||fabsf(p.z)>TERRAIN_SIZE*.5f)return false;
    RegionId region=region_at(p);AirClimate base=climate_air(region,g->time);
    *out=(ModWorldPoint){.height=terrain_height(g->terrain,p.x,p.z),.traction=world_ground_traction(g,p),.pressure=base.pressure,.humidity=base.humidity,.temperature=base.temperature,.wind=base.shear,.region=region};
    int x=(int)floorf(p.x/24),z=(int)floorf(p.z/24);
    for(int i=0;i<MAX_AIR_CELLS;i++){const AirCell*c=g->air_cells+i;if(!c->active||g->time-c->edited_at>=30||x!=c->x||z!=c->z)continue;float d=expf(-.045f*fmaxf(0,g->time-c->edited_at));out->pressure+=roundf(c->pressure*d);out->humidity+=roundf(c->humidity*100*d)*.01f;out->temperature+=roundf(c->temperature*d);out->wind+=roundf(c->wind*d);break;}
    for(int i=0;i<MAX_DOSES;i++){const Dose*d=g->doses+i;if(d->life>0&&d->element>NONE&&xzdist(d->pos,p)<=d->radius)out->dose_mask|=1u<<(unsigned)d->element;}
    for(int i=0;i<MAX_FIELDS;i++)if(g->fields[i].active&&field_contains_world(g,g->fields+i,p))out->weave_mask|=1u<<i;
    return true;
}
bool mod_world_weave_vector(const Game*g,unsigned slot,Vec3 p,Vec3*out){if(!g||!out||slot>=MAX_FIELDS||!g->fields[slot].active||!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z))return false;*out=field_vector_world(g,g->fields+slot,p);return true;}
static bool custom_key(char key_name[49],uint32_t id,const char*arg);
bool mod_world_query(const Game*g,const char*ns,const char*target,const char*prop,float*out){
    if(!g||!target||!prop||!out)return false;
#define GET(P,V) if(eq(prop,P)){*out=(float)(V);return true;}
    if(eq(target,"flag"))return mod_world_flag(g,ns,prop,out);
    if(eq(target,"world")){
        GET("clock",g->time);GET("moon-phase",moon_phase(g->time));GET("moon-light",moon_light(g->time));GET("regions-visited",exploration_count(&g->exploration));GET("rings-cleared",deeds_ring_count(g));GET("charted-fraction",deeds_chart_fraction(g));GET("kills",g->defeated);GET("weather",weather_at(region_at(g->hero.body.pos),g->time).kind);GET("weather-strength",weather_at(region_at(g->hero.body.pos),g->time).strength);GET("gravity",g->gravity);GET("ambient-pressure",g->ambient_pressure);GET("ambient-temperature",g->ambient_temperature);GET("ambient-humidity",g->ambient_humidity);GET("ambient-wind",g->ambient_wind);GET("temperature",g->temperature);GET("humidity",g->humidity);GET("pressure",g->pressure);GET("wind",g->wind);GET("mode",g->mode);GET("creatures",g->creature_count);GET("objects",g->object_count);
        unsigned active=0;for(int i=0;i<MAX_FIELDS;i++)active+=g->fields[i].active;GET("active-weaves",active);
        return false;
    }
    int town=town_index(target);if(town>=0){const Town*t=g->towns+town;GET("population",t->population);GET("food",t->food);GET("tools",t->tools);GET("trust",t->trust);GET("suspicion",t->suspicion);GET("wealth",t->wealth);GET("army",t->army);GET("weapons",t->weapons);GET("armor",t->armor);GET("hunger",t->hunger);GET("road-level",t->road_level);GET("devotion",t->devotion);GET("destroyed",t->destroyed);return false;}
    if(!strncmp(target,"weave:",6)&&target[6]>='0'&&target[6]<'0'+MAX_FIELDS&&!target[7]){const Field*f=g->fields+(target[6]-'0');GET("active",f->active);if(!f->active)return false;GET("radius",f->radius);GET("height",f->height);GET("power",f->power);GET("life",f->life);GET("element",f->element);GET("flow",f->flow);GET("shape",f->shape);GET("x",f->pos.x);GET("y",f->pos.y);GET("z",f->pos.z);return false;}
    Hit h;if(!find(g,target,&h))return false;
    char custom[49];if(custom_key(custom,h.entity.id,prop))return mod_world_flag(g,ns,custom,out);
    GET("id",h.entity.id);GET("kind",h.entity.kind);GET("subtype",h.entity.subtype);GET("x",h.entity.position.x);GET("y",h.entity.position.y);GET("z",h.entity.position.z);GET("terrain-height",terrain_height(g->terrain,h.entity.position.x,h.entity.position.z));GET("region",region_at(h.entity.position));
    const Body*b=entity_body(g,h);if(b){GET("mass",b->mass);GET("radius",b->radius);GET("friction",b->friction);GET("gravity-scale",b->gravity_scale);GET("mass-scale",b->base_mass>0?b->mass/b->base_mass:1);GET("friction-scale",b->base_friction>0?b->friction/b->base_friction:1);Vec3 momentum=vmul(b->velocity,b->mass);if(source_physics_active(g)){if(h.entity.kind==MOD_ENTITY_HERO)momentum=g->source_hero_momentum;else if(h.entity.kind==MOD_ENTITY_ACTOR&&g->source_kinetic_foe[h.slot].seed==g->creatures[h.slot].seed)momentum=g->source_kinetic_foe[h.slot].momentum;}GET("momentum-x",momentum.x);GET("momentum-y",momentum.y);GET("momentum-z",momentum.z);GET("grounded",b->grounded);}
    switch(h.entity.kind){
    case MOD_ENTITY_HERO:GET("hp",g->hero.hp*hp_scale(g));GET("max-hp",100*hp_scale(g));GET("ink",g->hero.ink);GET("max-ink",g->hero.max_ink);GET("mon",g->hero.coins);GET("coins",g->hero.coins);GET("praise",g->deeds.praise);GET("might",g->hero.rank);GET("rank",g->hero.rank);GET("rice",g->hero.rice);GET("pots",g->hero.pots);GET("ward-until",g->hero.ward_until);break;
    case MOD_ENTITY_ACTOR:{const Creature*c=g->creatures+h.slot;GET("hp",c->hp);GET("max-hp",c->max_hp);GET("hostile",c->hostile);GET("sapient",c->sapient);GET("town",c->town);GET("relation",c->relation);GET("harmony",c->harmony);GET("element",c->element);GET("wet",elemental_wet(g,c));GET("frozen",elemental_frozen(g,c));GET("burning",elemental_burning(g,c));GET("marked",elemental_marked(g,c));break;}
    case MOD_ENTITY_COLD:{const ColdCitizen*c=g->cold_people+h.slot;GET("hp",c->hp);GET("town",c->town);GET("relation",c->relation);break;}
    case MOD_ENTITY_OBJECT:{const WorldObject*o=g->objects+h.slot;GET("lit",o->radiance>0);GET("bloom",o->growth>0);GET("growth",o->growth);GET("radiance",o->radiance);GET("hp",o->integrity);GET("movable",o->movable);GET("element",o->element);break;}
    case MOD_ENTITY_BUILDING:{const Building*bld=g->buildings+h.slot;GET("hp",bld->hp);GET("max-hp",bld->max_hp);GET("town",bld->town);break;}
    case MOD_ENTITY_PROJECTILE:{const Projectile*p=g->shots+h.slot;GET("life",p->life);GET("power",p->power);GET("element",p->element);break;}
    case MOD_ENTITY_LOOT:GET("amount",g->loot[h.slot].amount);break;
    case MOD_ENTITY_REWARD:GET("amount",g->source_rewards[h.slot].amount);break;
    case MOD_ENTITY_MONUMENT:GET("hp",g->chronicle.monuments[h.slot].hp);break;
    default:break;
    }
#undef GET
    return false;
}
static bool whole(float v){return isfinite(v)&&v==truncf(v);}
static bool point_valid(Vec3 p){return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z)&&fabsf(p.x)<=TERRAIN_SIZE*.5f&&fabsf(p.z)<=TERRAIN_SIZE*.5f&&fabsf(p.y)<512;}
static bool add_int(int*dst,float value,int max){if(!whole(value)||fabsf(value)>max||*dst<0)return false;double n=(double)*dst+value;if(n<0||n>max)return false;*dst=(int)n;return true;}
static bool gain(Game*g,const char*resource,float value){
    if(!isfinite(value)||fabsf(value)>100000)return false;
    if(eq(resource,"hp")||eq(resource,"heart")){g->hero.hp=clampf(g->hero.hp+value/hp_scale(g),0,100);return true;}
    if(eq(resource,"ink")){g->hero.ink=clampf(g->hero.ink+value,0,g->hero.max_ink);return true;}
    if(eq(resource,"mon")||eq(resource,"coins"))return add_int(&g->hero.coins,value,100000000);
    if(eq(resource,"praise")){if(!whole(value)||g->deeds.praise+value<0||g->deeds.praise+value>UINT16_MAX)return false;g->deeds.praise=(uint16_t)(g->deeds.praise+value);return true;}
    if(eq(resource,"rice"))return add_int(&g->hero.rice,value,1000000);
    if(eq(resource,"pots"))return add_int(&g->hero.pots,value,1000000);
    for(int i=0;i<MATERIAL_COUNT;i++)if(eq(resource,material_names[i]))return add_int(&g->hero.materials[i],value,1000000);
    return false;
}
static bool custom_key(char key_name[49],uint32_t id,const char*arg){if(!id||strncmp(arg,"custom-",7)||!token(arg+7,30))return false;return snprintf(key_name,49,"prop_%u_%s",id,arg+7)<49;}
static bool set_prop(Game*g,Hit h,const char*arg,float value){
    switch(h.entity.kind){
    case MOD_ENTITY_ACTOR:{Creature*c=g->creatures+h.slot;
        if(eq(arg,"hp")&&value>0&&value<=c->max_hp){c->hp=value;return true;}
        if(eq(arg,"harmony")&&value>=0&&value<=1){c->harmony=value;return true;}
        if(eq(arg,"hostile")&&(value==0||value==1)&&!c->citizen&&!c->soldier){c->hostile=value!=0;return true;}
        if(eq(arg,"relation")&&whole(value)&&value>=-100&&value<=100){c->relation=(int16_t)value;return true;}
        if(eq(arg,"yaw")&&fabsf(value)<=LEAF_TAU*10){c->yaw=value;return true;}
        return false;}
    case MOD_ENTITY_OBJECT:{WorldObject*o=g->objects+h.slot;
        if((eq(arg,"lit")||eq(arg,"radiance"))&&value>=0&&value<=1){o->radiance=value;return true;}
        if((eq(arg,"bloom")||eq(arg,"growth"))&&value>=0&&value<=1){o->growth=value;return true;}
        if(eq(arg,"movable")&&(value==0||value==1)&&!o->shrine){o->movable=value!=0;return true;}
        if(eq(arg,"hp")&&value>0&&value<=1000){o->integrity=value;return true;}
        return false;}
    case MOD_ENTITY_COLD:{ColdCitizen*c=g->cold_people+h.slot;if(eq(arg,"relation")&&whole(value)&&value>=-100&&value<=100){c->relation=(int16_t)value;return true;}return false;}
    case MOD_ENTITY_HERO:if(eq(arg,"hp")&&value>=0&&value<=100*hp_scale(g)){g->hero.hp=value/hp_scale(g);return true;}if(eq(arg,"ink")&&value>=0&&value<=g->hero.max_ink){g->hero.ink=value;return true;}return false;
    default:return false;
    }
}
static bool move_entity(Game*g,Hit h,Vec3 p){
    if(!point_valid(p))return false;p.y=terrain_height(g->terrain,p.x,p.z)+fmaxf(0,p.y);
    switch(h.entity.kind){
    case MOD_ENTITY_ACTOR:{Creature*c=g->creatures+h.slot;if(c->citizen||c->soldier||c->boss_anchored)return false;c->body.pos=p;c->body.velocity=V3(0,0,0);return true;}
    case MOD_ENTITY_OBJECT:{WorldObject*o=g->objects+h.slot;if(!o->movable)return false;o->body.pos=p;o->body.velocity=V3(0,0,0);return true;}
    case MOD_ENTITY_HERO:g->hero.body.pos=p;g->hero.body.velocity=V3(0,0,0);source_hero_clear_physics(g);return true;
    default:return false;
    }
}
static uint32_t entity_allocate(Game*g){uint32_t id=source_entity_create(g);return id?id:source_living_allocate(g);}
static uint32_t actor_hash(const char*qualified){uint32_t h=2166136261u;for(const char*s="actor";*s;s++)h=(h^(unsigned char)*s)*16777619u;for(;*qualified;qualified++)h=(h^(unsigned char)*qualified)*16777619u;return h?h:1;}
static const char*const species_names[]={"tanuki","serpent","human","fox","deer","crane","wolf","wisp","guardian","otter","lantern-moth","briar-maw","paper-mantis","glass-wisp","archive-warden","red-sentinel","astronomer","redactor","imp","shell","spitter","dash","open-parenthesis","rival-gama","rival-kon","rival-fukuro","rival-daruma","hare","songbird","hawk","great-asterisk","kakko-body","comma","tilde","dagger","ampersand","moth-spirit","frog"};
static const char*const object_names[]={"lantern","sprout","stone","log","water","ember","arcane-stone","invention","crate","barrel","pot","withered"};
static bool spawn_entity(Game*g,const char*ns,const char*kind,const char*arg,float value,Vec3 p){
    if(!point_valid(p)||value<0||value>1000)return false;
    char q[98];bool hostile=eq(arg,"hostile");if(*arg&&!hostile&&!key(q,ns,arg))return false;
    for(unsigned i=0;i<sizeof object_names/sizeof *object_names;i++)if(eq(kind,object_names[i])){
        int slot=0;while(slot<g->object_count&&g->objects[slot].active)slot++;if(slot==MAX_OBJECTS)return false;
        if(*arg&&!hostile){if(!token(arg,40))return false;char alias[49],name[98];snprintf(alias,sizeof alias,"entity_%s",arg);if(!key(name,ns,alias))return false;bool exists=false;for(unsigned j=0;j<g->mod_world.flag_count;j++)if(eq(name,g->mod_world.flags[j].name)){exists=true;break;}if(!exists&&g->mod_world.flag_count>=MOD_WORLD_FLAGS)return false;}
        if(slot==g->object_count)g->object_count++;
        g->source_object_ids[slot]=entity_allocate(g);if(*arg&&!hostile)mod_world_alias(g,ns,arg,g->source_object_ids[slot]);g->object_rotation[slot]=(Quat){0,0,0,1};g->source_arcane_pending[slot]=0;
        p.y=terrain_height(g->terrain,p.x,p.z)+fmaxf(0,p.y);
        bool movable=i==OBJECT_STONE||i==OBJECT_LOG||i==OBJECT_ARCANE_STONE||i==OBJECT_CRATE||i==OBJECT_BARREL||i==OBJECT_POT;
        g->objects[slot]=(WorldObject){.body={.pos=p,.mass=value>0?value:1,.friction=movable?2:9,.radius=.3f,.gravity_scale=1},.kind=i,.active=true,.movable=movable,.integrity=20};
        if(i==OBJECT_WATER||i==OBJECT_EMBER){g->objects[slot].element=i==OBJECT_WATER?WATER:FIRE;g->objects[slot].element_time=1e6f;}return true;
    }
    for(unsigned i=0;i<sizeof species_names/sizeof *species_names;i++)if(eq(kind,species_names[i])){
        if(i==KAKKO_BODY)return false;bool sapient=i==TANUKI||i==SERPENT||i==HUMAN||i==FOX||i==OTTER;
        hostile=hostile||(i>=LANTERN_MOTH&&i<=OPEN_PARENTHESIS)||(i>=GREAT_ASTERISK&&i<=AMPERSAND);
        Creature*c=game_spawn(g,(Species)i,p,hostile,sapient&&!hostile,-1);if(!c)return false;
        int k=c-g->creatures;if(!g->source_actor_ids[k].id)g->source_actor_ids[k].id=entity_allocate(g);
        if(*arg&&!eq(arg,"hostile")){char *sep=strchr(q,'/');if(sep)*sep='.';c->mod_actor=actor_hash(q);}mod_combat_init_actor(g,c);if(value>0)c->hp=c->max_hp=value;return true;
    }
    return false;
}
static bool remove_entity(Game*g,Hit h){
    switch(h.entity.kind){
    case MOD_ENTITY_ACTOR:{Creature*c=g->creatures+h.slot;if(c->citizen||c->soldier||c->shrine||c->boss_anchored)return false;c->alive=false;c->hp=0;g->source_actor_ids[h.slot].id=0;return true;}
    case MOD_ENTITY_OBJECT:if(g->objects[h.slot].shrine)return false;g->objects[h.slot].active=false;g->source_object_ids[h.slot]=0;return true;
    case MOD_ENTITY_PROJECTILE:g->shots[h.slot].active=false;g->source_shot_ids[h.slot]=0;return true;
    case MOD_ENTITY_LOOT:g->loot[h.slot].active=false;g->source_loot_ids[h.slot]=0;return true;
    case MOD_ENTITY_REWARD:g->source_rewards[h.slot].active=false;g->source_reward_ids[h.slot]=0;return true;
    default:return false;
    }
}
static bool town_add(Game*g,int town,const char*prop,float value){
    if(town<0||!whole(value)||fabsf(value)>100000)return false;Town*t=g->towns+town;
    if(eq(prop,"trust")&&t->trust+value>=-10000&&t->trust+value<=10000){community_source_reputation(g,town,(int)value);return true;}
    if(eq(prop,"food"))return add_int(&t->food,value,100000000);if(eq(prop,"tools"))return add_int(&t->tools,value,100000000);if(eq(prop,"wealth"))return add_int(&t->wealth,value,100000000);
    if(eq(prop,"weapons"))return add_int(&t->weapons,value,100000000);if(eq(prop,"armor"))return add_int(&t->armor,value,100000000);
    return false;
}
bool mod_world_action(Game*g,const char*ns,const char*op,const char*target,const char*arg,float value,Vec3 p){
    if(!g||!g->terrain||!token(ns,48)||!op||!target||!arg||!isfinite(value))return false;
    if(eq(op,"note")){const char*text=*arg?arg:target;if(!*text||strlen(text)>=sizeof g->notice)return false;game_notice(g,text);return true;}
    if(eq(op,"flag"))return strncmp(target,"entity_",7)&&strncmp(target,"prop_",5)&&flag_set(g,ns,target,value);
    if(eq(op,"story"))return story_add(g,ns,target);
    if(eq(op,"gain"))return gain(g,target,value);
    if(eq(op,"spend")||eq(op,"spend-ink")){
        if(value<0||value>100000)return false;if(g->mode==SANDBOX&&(!g->creative.initialized||g->creative.infinite_ink))return true;
        if(g->hero.ink<value)return false;g->hero.ink-=value;if(value>0&&g->mode==STORY){g->glyph_clock.paid=true;g->glyph_clock.spent_at=g->time;}return true;
    }
    if(eq(op,"ward")){if(value<0||value>3600)return false;g->hero.ward_until=g->time+value;return true;}
    if(eq(op,"spawn"))return spawn_entity(g,ns,target,arg,value,p);
    if(eq(op,"town-add"))return town_add(g,town_index(target),arg,value);
    if(eq(op,"flourish")){
        static const char*const kinds[]={"burst","ring","shock","pillar","bolt","beam","slash","claw","heal","sigil","fissure","dome","runes","fire","water","ice","fracture","steam","tempest","flash","text"};
        static const char*const hues[]={"gold","fire","spark","moon","bolt","leaf","ink","blood","earth","dust","mirror","tide","frost","steam","storm"};
        int k=-1,h=-1;for(int i=0;i<SV_COUNT;i++)if(eq(target,kinds[i]))k=i;for(int i=0;i<SV_HUE_COUNT;i++)if(eq(arg,hues[i]))h=i;
        if(!point_valid(p)||k<0||h<0||value<=0||value>20)return false;p.y+=terrain_height(g->terrain,p.x,p.z);source_vfx_emit(g,k,h,p,p,value,.6f,0);return true;
    }
    Hit h;if(!find(g,target,&h))return false;
    if(eq(op,"set")||eq(op,"set-prop")){char name[49];if(custom_key(name,h.entity.id,arg))return flag_set(g,ns,name,value);return set_prop(g,h,arg,value);}
    if(eq(op,"move"))return move_entity(g,h,p);
    if(eq(op,"remove"))return remove_entity(g,h);
    if(eq(op,"damage")){
        if(value<=0||value>1000||h.entity.kind!=MOD_ENTITY_ACTOR)return false;
        unsigned flags=eq(arg,"pierce")?DAMAGE_PIERCE:0;if(*arg&&!flags)return false;
        game_damage_status(g,g->creatures+h.slot,g->terrain->reference_grid?4*value:value,flags);return true;
    }
    return false;
}
bool mod_world_batch(Game*g,const char*ns,const ModWorldAction*actions,unsigned count,Vec3 fallback){
    if(!g||!g->terrain||(!actions&&count)||count>MOD_WORLD_BATCH_LIMIT)return false;if(!count)return true;
    /* The bounded batch is committed only after all effects validate, including
       capacity and ink. Most event actions take the no-allocation fast path. */
    if(count==1){const ModWorldAction*a=actions;return mod_world_action(g,ns,a->op,a->target,a->arg,a->value,a->has_position?a->position:fallback);}
    Game *copy=malloc(sizeof *copy);Terrain *terrain=malloc(sizeof *terrain);if(!copy||!terrain){free(copy);free(terrain);return false;}
    *copy=*g;*terrain=*g->terrain;copy->terrain=terrain;bool ok=true;
    for(unsigned i=0;i<count&&ok;i++){const ModWorldAction*a=actions+i;ok=mod_world_action(copy,ns,a->op,a->target,a->arg,a->value,a->has_position?a->position:fallback);}
    if(ok){Terrain*orig=g->terrain;*orig=*terrain;*g=*copy;g->terrain=orig;}free(copy);free(terrain);return ok;
}
