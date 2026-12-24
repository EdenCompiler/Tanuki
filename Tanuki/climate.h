#ifndef TANUKI_CLIMATE_H
#define TANUKI_CLIMATE_H

#include "gear.h"
#include "../Leaf/lighting.h"
#include "../Leaf/particles.h"

typedef enum { SPRING, SUMMER, AUTUMN, WINTER } Season;
typedef enum { WEATHER_CLEAR, WEATHER_RAIN, WEATHER_SNOW, WEATHER_MIST,
               WEATHER_DUST, WEATHER_BLOSSOM } WeatherKind;

typedef struct {
    const char *key, *name, *blurb;
    float x, z, radius;
    Color fog;
    float haze;
} ValleyRegion;

typedef struct {
    WeatherKind kind;
    float strength;
} Weather;

typedef struct {
    float pressure, humidity, temperature, shear;
} AirClimate;

typedef struct {
    Color fog;
    float density, light;
    Weather weather;
} ValleySky;


extern const ValleyRegion valley_regions[REGION_COUNT];

Season season_at(float clock);
const char *season_name(Season season);
int season_day(float clock);
int season_year(float clock);
void season_weights(float clock, float weights[4]);
int season_yield(float clock, Material material);
float season_regrowth(float clock);
int season_stock(Season season, Material material, int base);
float moon_light(float clock);
int moon_phase(float clock);
const char *moon_name(float clock);
float moon_ink_factor(float clock);
RegionId region_at(Vec3 pos);
Weather weather_at(RegionId region, float clock);
Weather weather_at_ironvale(float clock);
AirClimate climate_air(RegionId region, float clock);
const char *weather_name(WeatherKind kind);
float weather_flash(Weather weather, float clock);
LeafAtmosphere valley_atmosphere(Vec3 pos,float clock,Weather weather,bool living_cycle);
ValleySky valley_sky(Vec3 pos, float clock, bool enabled, bool day_cycle);
bool climate_weather_emitter(Weather weather,Vec3 focus,LeafEmitter *out);
void climate_particles(Mesh *m, Vec3 focus, Vec3 view_right, Weather weather, float clock, bool low_end);
void climate_ambient_motes(Mesh *m,const Game *g,Vec3 focus,Vec3 right,Vec3 up,bool low);
bool exploration_enter(Exploration *exploration, RegionId id, bool *first_visit);
int exploration_count(const Exploration *exploration);

#endif
