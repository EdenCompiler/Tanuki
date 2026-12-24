/* The R9 regional registry, lunar clock, seasons and weather, without runtime Lisp. */
#include "climate.h"
#include "landmarks.h"
#include <limits.h>

enum { SEASON_SECONDS = 240, WEATHER_SECONDS = 150, LUNAR_SECONDS = 640 };

const ValleyRegion valley_regions[REGION_COUNT] = {
    [REGION_WILDS] = {"NONE", "The Wilds", "", 0, 0, 0, {0, 0, 0, 0}, 1},
    [REGION_HOLLOW] = {"HOLLOW", "The Hollow", "The valley where the sentence began.",
                       0, 0, 104, {0, 0, 0, 0}, 1},
    [REGION_COMMA] = {"COMMA-MARSH", "The Comma Marsh",
                      "The sentence pauses here, and the mud remembers every breath.",
                      -150, -40, 58, {.40f, .58f, .50f, 1}, 1.8f},
    [REGION_DUNES] = {"ELLIPSIS-DUNES", "The Ellipsis Dunes",
                      "...and the sentence trails off into long gold hills.",
                      155, 45, 58, {.95f, .72f, .50f, 1}, 1.3f},
    [REGION_PEAKS] = {"FOOTNOTE-PEAKS", "The Footnote Peaks",
                      "Everything up here is a note on something else.",
                      -20, 160, 56, {.75f, .85f, .98f, 1}, 1.5f},
    [REGION_WOOD] = {"QUOTATION-WOOD", "The Quotation Wood",
                     "Every tree here says what another tree said, only a little later.",
                     -110, 112, 52, {.50f, .58f, .30f, 1}, 1.4f},
    [REGION_BARRENS] = {"ASTERISK-BARRENS", "The Asterisk Barrens",
                        "A star was drawn here, but nobody wrote the note it pointed to.",
                        110, -112, 56, {.55f, .38f, .50f, 1}, 1.6f},
    [REGION_DOJO] = {"MOON-DOJO", "The Moon Dojo", "A floor of pale light where rivals are made.",
                     96, 140, 38, {.28f, .32f, .55f, 1}, .7f},
    [REGION_ORCHARD] = {"MOONPETAL-ORCHARD", "Moonpetal Orchard",
                        "Silver blossoms and the lanternmakers of Petalbrook.",
                        -310, -95, 102, {.72f, .48f, .65f, 1}, 1.25f},
    [REGION_STEPPE] = {"AMBER-STEPPE", "Amber Steppe",
                       "Red sandstone and the caravan settlement of Sunreed.",
                       320, 100, 103, {.96f, .62f, .35f, 1}, 1.2f},
    [REGION_TUNDRA] = {"WHITEPINE-TUNDRA", "Whitepine Tundra",
                       "High snowy ridges shelter Whitepine's hearths and watchposts.",
                       -80, 330, 101, {.73f, .86f, .98f, 1}, 1.55f},
    [REGION_FEN] = {"LOTUS-FEN", "Lotus Fen",
                    "Reedy pools, willow groves and the dry islands of Lotus Landing.",
                    185, -310, 104, {.42f, .67f, .60f, 1}, 1.7f},
    [REGION_BASIN] = {"GOLDEN-BASIN", "Golden Basin",
                      "The grain belt: windbreaks, wheat terraces, mills and granaries.",
                      -535, 260, 114, {.83f, .72f, .47f, 1}, .9f},
    [REGION_CRAGS] = {"IRONWOOD-CRAGS", "Ironwood Crags",
                      "Copper-colored ridges shelter Ironvale's stoneworkers and toolsmiths.",
                      535, -260, 114, {.69f, .54f, .41f, 1}, 1.1f},
    [REGION_JADE] = {"JADE-COAST", "Jade Coast",
                     "Rainy coastal forests, river estuaries and steep jade mountains.",
                     1250, -530, 365, {.40f, .72f, .62f, 1}, .85f},
    [REGION_SABLE] = {"SABLE-REACH", "Sable Reach",
                      "Arid mesas, deep slot canyons and a vast saltwater inlet.",
                      -1240, -480, 360, {.87f, .57f, .32f, 1}, .92f},
    [REGION_CROWN] = {"CROWNLANDS", "Crownlands",
                      "High alpine cordilleras, glacial lakes and deep cavern passages.",
                      20, 1330, 300, {.68f, .82f, .95f, 1}, .72f},
};
_Static_assert(REGION_COUNT <= 32, "Exploration mask must hold all regions");

static float safe_clock(float clock) { return isfinite(clock) && clock > 0 ? clock : 0; }

Season season_at(float clock) {
    return (Season)((int)(fmodf(safe_clock(clock), 4 * SEASON_SECONDS) / SEASON_SECONDS));
}
const char *season_name(Season season) {
    static const char *const names[] = {"Spring", "Summer", "Autumn", "Winter"};
    return (unsigned)season < 4 ? names[season] : names[0];
}
int season_day(float clock) { return 1 + (int)(fmodf(safe_clock(clock), SEASON_SECONDS) / 120); }
int season_year(float clock) {
    double year = 1 + floor((double)safe_clock(clock) / (4 * SEASON_SECONDS));
    return year < INT_MAX ? (int)year : INT_MAX;
}
void season_weights(float clock, float weights[4]) {
    Season s = season_at(clock);
    float fade = smoothstep(220, 240, fmodf(safe_clock(clock), SEASON_SECONDS));
    for (int i = 0; i < 4; ++i)
        weights[i] = 0;
    weights[s] = 1 - fade;
    weights[(s + 1) % 4] = fade;
}
int season_yield(float clock, Material m) {
    switch (season_at(clock)) {
    case SUMMER: return m == RICE_GRAIN || m == BRIAR_FIBER ? 4 : 3;
    case AUTUMN: return m == RICE_GRAIN || m == MOTH_DUST || m == FOLDED_PAPER ? 5 : 3;
    case WINTER:
        if (m == RICE_GRAIN || m == BRIAR_FIBER || m == MOTH_DUST)
            return 1;
        return m == MOON_GLASS || m == IRON_SCALE ? 4 : 3;
    default: return 3;
    }
}
float season_regrowth(float clock) {
    static const float seconds[] = {90, 80, 75, 130};
    return seconds[season_at(clock)];
}
int season_stock(Season season, Material m, int base) {
    long long quantity = base;
    if (season == SUMMER && (m == RICE_GRAIN || m == BRIAR_FIBER))
        quantity += 3;
    else if (season == AUTUMN && (m == RICE_GRAIN || m == MOTH_DUST || m == FOLDED_PAPER))
        quantity += 4;
    else if (season == WINTER) {
        if (m == RICE_GRAIN || m == BRIAR_FIBER || m == MOTH_DUST)
            quantity -= quantity / 2 + (quantity > 0 && quantity % 2);
        else if (m == MOON_GLASS || m == IRON_SCALE)
            quantity += 2;
    }
    return quantity < 1 ? 1 : quantity > INT_MAX ? INT_MAX : (int)quantity;
}
float moon_light(float clock) {
    return .5f * (1 + cosf(LEAF_TAU * (fmodf(safe_clock(clock), LUNAR_SECONDS) / LUNAR_SECONDS)));
}
int moon_phase(float clock) {
    return (int)(.5f + 8 * (fmodf(safe_clock(clock), LUNAR_SECONDS) / LUNAR_SECONDS)) % 8;
}
const char *moon_name(float clock) {
    static const char *const names[] = {"Full moon", "Waning gibbous", "Last quarter",
        "Waning crescent", "New moon", "Waxing crescent", "First quarter", "Waxing gibbous"};
    return names[moon_phase(clock)];
}
float moon_ink_factor(float clock) { return .7f + .3f * moon_light(clock); }
RegionId region_at(Vec3 pos) {
    RegionId found = REGION_WILDS;
    float depth2 = 1;
    for (RegionId i = REGION_HOLLOW; i < REGION_COUNT; ++i) {
        const ValleyRegion *r = &valley_regions[i];
        float x = pos.x-r->x, z = pos.z-r->z;
        float d2 = (x*x + z*z) / (r->radius*r->radius);
        if (d2 < depth2) {
            depth2 = d2;
            found = i;
        }
    }
    return found;
}

typedef struct {
    WeatherKind kind;
    unsigned char weight;
} WeatherOption;
static const WeatherOption climates[REGION_COUNT][5] = {
    [REGION_HOLLOW] = {{WEATHER_CLEAR,6},{WEATHER_RAIN,2},{WEATHER_MIST,1},{WEATHER_BLOSSOM,2}},
    [REGION_COMMA] = {{WEATHER_MIST,4},{WEATHER_RAIN,3},{WEATHER_CLEAR,1}},
    [REGION_DUNES] = {{WEATHER_CLEAR,5},{WEATHER_DUST,3}},
    [REGION_PEAKS] = {{WEATHER_SNOW,5},{WEATHER_MIST,2},{WEATHER_CLEAR,2}},
    [REGION_WOOD] = {{WEATHER_RAIN,3},{WEATHER_CLEAR,3},{WEATHER_MIST,2},{WEATHER_BLOSSOM,1}},
    [REGION_BARRENS] = {{WEATHER_CLEAR,3},{WEATHER_MIST,2},{WEATHER_DUST,1}},
    [REGION_DOJO] = {{WEATHER_CLEAR,8},{WEATHER_BLOSSOM,1}},
    [REGION_ORCHARD] = {{WEATHER_BLOSSOM,5},{WEATHER_RAIN,2},{WEATHER_CLEAR,4}},
    [REGION_STEPPE] = {{WEATHER_DUST,4},{WEATHER_CLEAR,6}},
    [REGION_TUNDRA] = {{WEATHER_SNOW,6},{WEATHER_MIST,2},{WEATHER_CLEAR,2}},
    [REGION_FEN] = {{WEATHER_MIST,4},{WEATHER_RAIN,3},{WEATHER_CLEAR,2}},
};
static int region_salt(RegionId region) {
    int salt = 7;
    for (const char *c = valley_regions[region].key; *c; ++c)
        salt = (salt * 31 + (unsigned char)*c) % 100003;
    return salt;
}
static Weather weather_at_salt(RegionId region, float clock,int salt_override) {
    if ((unsigned)region >= REGION_COUNT)
        region = REGION_WILDS;
    clock = safe_clock(clock);
    float phase = fmodf(clock, WEATHER_SECONDS) / WEATHER_SECONDS;
    /* Reduce only the hash coordinate modulo 2^32; the season uses the full clock. */
    double tick = floor((double)clock / WEATHER_SECONDS);
    uint32_t turn = (uint32_t)fmod(tick, 4294967296.0);
    Season season = season_at((float)(tick * WEATHER_SECONDS));
    WeatherOption options[7];
    int n = 0;
    if (region == REGION_DUNES || region == REGION_STEPPE) {
        if (season == SUMMER) {
            options[n++] = (WeatherOption){WEATHER_CLEAR,3};
            options[n++] = (WeatherOption){WEATHER_DUST,8};
        }
    }
    if (!n) {
        for (int i = 0; climates[region][i].weight != 0; ++i)
            options[n++] = climates[region][i];
        if (!n) {
            options[n++] = (WeatherOption){WEATHER_CLEAR,5};
            options[n++] = (WeatherOption){WEATHER_RAIN,1};
        }
        if (region != REGION_DUNES && region != REGION_STEPPE) {
            if (season == WINTER) {
                options[n++] = (WeatherOption){WEATHER_SNOW,7};
                options[n++] = (WeatherOption){WEATHER_MIST,2};
            } else if (season == SUMMER)
                options[n++] = (WeatherOption){WEATHER_CLEAR,5};
            else if (season == AUTUMN) {
                options[n++] = (WeatherOption){WEATHER_MIST,4};
                options[n++] = (WeatherOption){WEATHER_RAIN,3};
            }
        }
    }
    int total = 0, salt = salt_override>=0?salt_override:region_salt(region);
    for (int i = 0; i < n; ++i)
        total += options[i].weight;
    float roll = leaf_unit(leaf_hash2((int32_t)turn, salt)) * total;
    WeatherKind selected = options[0].kind;
    for (int i = 0; i < n; ++i) {
        roll -= options[i].weight;
        if (roll < 0) {
            selected = options[i].kind;
            break;
        }
    }
    float fade = smoothstep(0,.2f,phase) * (1 - smoothstep(.8f,1,phase));
    float power = .55f + .45f * leaf_unit(leaf_hash2((int32_t)(turn + 977u), salt));
    return (Weather){selected, selected == WEATHER_CLEAR ? 0 : fade * power};
}
Weather weather_at(RegionId region,float clock){return weather_at_salt(region,clock,-1);}
Weather weather_at_ironvale(float clock){
    /* The R39 habitat uses :IRONVALE, while the map labels the biome
       :IRONWOOD-CRAGS. Both have default climate but distinct hash salts. */
    int salt=7;for(const char *c="IRONVALE";*c;c++)salt=(salt*31+*c)%100003;
    return weather_at_salt(REGION_CRAGS,clock,salt);
}
AirClimate climate_air(RegionId region, float clock) {
    if (region == REGION_WILDS)
        region = REGION_HOLLOW;
    Weather weather = weather_at(region, clock);
    bool dry = region == REGION_STEPPE || region == REGION_DUNES || region == REGION_BARRENS;
    bool cold = region == REGION_PEAKS || region == REGION_TUNDRA;
    bool wet = region == REGION_COMMA || region == REGION_FEN;
    bool wet_sky = weather.kind == WEATHER_RAIN || weather.kind == WEATHER_SNOW ||
                   weather.kind == WEATHER_MIST;
    bool windy = weather.kind == WEATHER_RAIN || weather.kind == WEATHER_DUST ||
                 weather.kind == WEATHER_SNOW;
    float humidity = dry ? 35 : wet ? 75 : cold ? 55 : 60;
    float temp = dry ? 30 : cold ? 2 : wet ? 21 : 18;
    humidity += roundf(weather.strength * (weather.kind == WEATHER_RAIN ? 18
                                          : weather.kind == WEATHER_MIST ? 10
                                          : weather.kind == WEATHER_SNOW ? 5
                                          : weather.kind == WEATHER_DUST ? -8 : 0));
    return (AirClimate){1012-roundf(weather.strength*(wet_sky ? 8 : 2)),
                       clampf(humidity,25,92) * .01f,
                       temp + roundf(3 * (2*moon_light(clock)-1)),
                       6 + roundf(weather.strength*(windy ? 8 : 3))};
}

const char *weather_name(WeatherKind kind) {
    static const char *const labels[] = {"Clear", "Rain", "Snow", "Mist", "Dust", "Blossom-fall"};
    return (unsigned)kind < sizeof labels / sizeof *labels ? labels[kind] : labels[0];
}
float weather_flash(Weather weather, float clock) {
    if (weather.kind != WEATHER_RAIN || weather.strength <= .75f)
        return 0;
    float phase = fmodf(safe_clock(clock) + 3.7f, 11);
    float shape = phase < .18f ? .55f * sinf(LEAF_PI * (phase / .18f))
              : phase > .35f && phase < .6f ? .30f * sinf(LEAF_PI * ((phase - .35f) / .25f))
              : 0;
    return fminf(1, 2 * (weather.strength - .7f)) * shape;
}

static Color tint(Color a, Color b, float strength) {
    return RGBA(lerpf(a.r,b.r,strength), lerpf(a.g,b.g,strength), lerpf(a.b,b.b,strength), a.a);
}
ValleySky valley_sky(Vec3 pos, float clock, bool enabled, bool day_cycle) {
    clock = safe_clock(clock);
    float light = day_cycle ? .82f + .18f * sinf(clock * .010f + 1.4f) : 1;
    float seasonal[4];
    season_weights(clock, seasonal);
    float winter = seasonal[WINTER], autumn = seasonal[AUTUMN], summer = seasonal[SUMMER];
    ValleySky sky = {RGB(.77f*light,.84f*light,.77f*light), .0065f, light,
                     enabled ? weather_at(region_at(pos),clock) : (Weather){WEATHER_CLEAR,0}};
    float haze = 1;
    for (RegionId i = REGION_COMMA; i < REGION_COUNT; ++i) {
        const ValleyRegion *r = &valley_regions[i];
        float d = hypotf(pos.x-r->x,pos.z-r->z);
        float w = 1 - smoothstep(.45f*r->radius,r->radius,d);
        if (w > 0) {
            sky.fog = tint(sky.fog,shade(r->fog,.82f*light),.65f*w);
            haze += w * (r->haze - 1);
        }
    }
    sky.fog = tint(sky.fog, RGB(.45f,.53f,.65f),.23f*winter);
    sky.light *= 1 - .10f*winter - .04f*autumn;
    sky.density *= fmaxf(.3f,haze) * (1 + .2f*winter + .1f*summer);
    float n = sky.weather.strength;
    switch (sky.weather.kind) {
    case WEATHER_RAIN:
        sky.fog = shade(sky.fog,1-.3f*n);
        sky.light *= 1-.45f*n;
        sky.density *= 1+1.4f*n;
        break;
    case WEATHER_MIST:
        sky.fog = tint(sky.fog,RGB(.32f,.39f,.48f),.6f*n);
        sky.density *= 1+2.6f*n;
        break;
    case WEATHER_SNOW:
        sky.fog = tint(sky.fog,RGB(.43f,.51f,.66f),.5f*n);
        sky.density *= 1+.9f*n;
        break;
    case WEATHER_DUST:
        sky.fog = tint(sky.fog,RGB(.56f,.4f,.23f),.6f*n);
        sky.density *= 1+1.2f*n;
        break;
    default: break;
    }
    sky.light += weather_flash(sky.weather,clock);
    return sky;
}

/* Source regions.lisp -> life-atmosphere -> weather -> seasons. Keep the
   original colored channels separate; the old scalar sky remains a fallback
   for non-illustrated rendering and legacy callers. */
LeafAtmosphere valley_atmosphere(Vec3 pos,float clock,Weather weather,bool living_cycle){
    LeafAtmosphere a=leaf_atmosphere_default();clock=safe_clock(clock);
    float lit=moon_light(clock),haze=1;
    a.sun=shade(RGB(1,.86f,.69f),.55f+.45f*lit);
    a.ambient=shade(RGB(.39f,.38f,.47f),.7f+.3f*lit);
    a.fog=RGB(.14f,.11f,.22f);a.horizon=RGB(.57f,.39f,.48f);
    a.zenith=RGB(.085f,.095f,.22f);a.water=RGB(.13f,.29f,.35f);
    a.stars=.8f+.7f*(1-lit);a.moon_size=.03f+.02f*lit;
    for(RegionId i=REGION_COMMA;i<REGION_COUNT;i++){
        const ValleyRegion *r=&valley_regions[i];
        float w=1-smoothstep(.45f*r->radius,r->radius,hypotf(pos.x-r->x,pos.z-r->z));
        if(w<=0)continue;
        a.fog=tint(a.fog,shade(r->fog,.55f),.74f*w);
        a.horizon=tint(a.horizon,shade(r->fog,1.7f),.8f*w);
        a.zenith=tint(a.zenith,shade(r->fog,.4f),.5f*w);
        a.water=tint(a.water,shade(r->fog,.5f),.6f*w);
        haze+=w*(r->haze-1);
    }
    /* The bundled Salt Flats region is appended after the stock regions
       in the canonical registry, including its atmospheric contribution. */
    float salt=1-smoothstep(.45f*44.f,44.f,hypotf(pos.x,pos.z+168));
    if(salt>0){
        Color c=RGB(.95f,.95f,.90f);
        a.fog=tint(a.fog,shade(c,.55f),.74f*salt);
        a.horizon=tint(a.horizon,shade(c,1.7f),.8f*salt);
        a.zenith=tint(a.zenith,shade(c,.4f),.5f*salt);
        a.water=tint(a.water,shade(c,.5f),.6f*salt);
        haze+=salt*(.60f-1);
    }
    a.density=.0065f*fmaxf(.3f,haze);
    if(living_cycle){
        float angle=LEAF_TAU*(fmodf(clock,120)/120-.25f),s=sinf(angle);
        float day=smoothstep(-.10f,.36f,s);
        a.sun_dir=vunit(V3(cosf(angle),fmaxf(.13f,fabsf(s)),.32f));
        a.sun=tint(RGB(.40f,.47f,.70f),RGB(1.18f,1.03f,.83f),day);
        a.ambient=tint(RGB(.19f,.23f,.37f),RGB(.54f,.56f,.57f),day);
        a.fog=tint(RGB(.15f,.17f,.30f),RGB(.53f,.68f,.75f),day);
        a.zenith=tint(RGB(.045f,.063f,.16f),RGB(.22f,.49f,.72f),day);
        a.horizon=tint(RGB(.18f,.20f,.35f),RGB(.72f,.81f,.87f),day);
        a.stars*=1-day;a.moon_size=.028f+.008f*(4*day*(1-day));
    }
    float n=clampf(weather.strength,0,1);
    switch(weather.kind){
    case WEATHER_RAIN:
        a.clouds[0]=.38f+.60f*n;a.clouds[1]=.94f;a.clouds[2]=.028f;a.clouds[3]=1.9f;
        a.density*=1+1.4f*n;a.sun=shade(a.sun,1-.45f*n);a.ambient=shade(a.ambient,1-.2f*n);
        a.fog=shade(a.fog,1-.3f*n);a.horizon=tint(a.horizon,RGB(.28f,.3f,.4f),.5f*n);a.stars*=1-.8f*n;break;
    case WEATHER_MIST:
        a.fog_layer[0]=1.5f;a.fog_layer[1]=.13f;a.fog_layer[2]=.19f;a.fog_layer[3]=.95f;
        a.clouds[0]=.69f;a.clouds[1]=.65f;a.clouds[2]=.028f;a.clouds[3]=.25f;
        a.density*=1+2.6f*n;a.fog=tint(a.fog,RGB(.32f,.39f,.48f),.6f*n);a.stars*=1-.6f*n;break;
    case WEATHER_SNOW:
        a.clouds[0]=.76f;a.clouds[1]=.86f;a.clouds[2]=.03f;a.clouds[3]=.65f;
        a.density*=1+.9f*n;a.fog=tint(a.fog,RGB(.43f,.51f,.66f),.5f*n);a.ambient=shade(a.ambient,1+.25f*n);break;
    case WEATHER_DUST:
        a.fog_layer[0]=2;a.fog_layer[1]=.10f;a.fog_layer[2]=.28f;a.fog_layer[3]=.9f;
        a.clouds[0]=.48f;a.clouds[1]=.50f;a.clouds[2]=.041f;a.clouds[3]=1.5f;
        a.density*=1+1.2f*n;a.fog=tint(a.fog,RGB(.56f,.40f,.23f),.6f*n);a.horizon=tint(a.horizon,RGB(.9f,.65f,.4f),.4f*n);break;
    default:break;
    }
    float seasons[4];season_weights(clock,seasons);
    float autumn=seasons[AUTUMN],winter=seasons[WINTER],summer=seasons[SUMMER];
    a.sun=tint(tint(a.sun,RGB(1.15f,.76f,.48f),.24f*autumn),RGB(.67f,.85f,1.13f),.26f*winter);
    a.ambient=tint(a.ambient,RGB(.34f,.41f,.53f),.27f*winter);
    a.fog=tint(a.fog,RGB(.45f,.53f,.65f),.23f*winter);a.density*=1+.2f*winter+.1f*summer;
    return a;
}

bool climate_weather_emitter(Weather weather,Vec3 p,LeafEmitter*out){
    float n=fmaxf(0,weather.strength);if(!out||n<.02f)return false;
    switch(weather.kind){
    case WEATHER_RAIN:*out=(LeafEmitter){.kind=LEAF_RAIN,.origin=p,.count=(unsigned)nearbyintf(80+420*n),.radius=13,.size=.04f,.speed=15,.gravity=.55f,.from=RGBA(.72f,.82f,1,.7f),.to=RGBA(.72f,.82f,1,.7f),.seed=31};return true;
    case WEATHER_SNOW:*out=(LeafEmitter){.kind=LEAF_SNOW,.origin=p,.count=(unsigned)nearbyintf(60+440*n),.radius=14,.size=.11f,.speed=13,.gravity=7,.from=RGBA(.95f,.97f,1,1),.to=RGBA(.95f,.97f,1,1),.seed=37};return true;
    case WEATHER_MIST:*out=(LeafEmitter){.kind=LEAF_SMOKE,.origin=vadd(p,V3(0,.4f,0)),.count=(unsigned)nearbyintf(8+22*n),.radius=14,.size=3.6f,.speed=.4f,.gravity=9,.from=RGBA(.82f,.86f,.92f,.22f*n),.to=RGBA(.82f,.86f,.92f,0),.seed=41};return true;
    case WEATHER_DUST:*out=(LeafEmitter){.kind=LEAF_SMOKE,.origin=vadd(p,V3(0,.3f,0)),.count=(unsigned)nearbyintf(10+30*n),.radius=15,.size=2.4f,.speed=.8f,.gravity=5,.from=RGBA(.88f,.72f,.5f,.3f*n),.to=RGBA(.8f,.6f,.4f,0),.seed=43};return true;
    case WEATHER_BLOSSOM:*out=(LeafEmitter){.kind=LEAF_PETAL,.origin=p,.count=(unsigned)nearbyintf(20+80*n),.radius=12,.size=.12f,.speed=9,.gravity=8,.from=RGBA(1,.58f,.76f,1),.to=RGBA(1,.85f,.9f,1),.seed=47};return true;
    default:return false;
    }
}
void climate_particles(Mesh *m,Vec3 focus,Vec3 view_right,Weather weather,float clock,bool low_end){
    LeafEmitter e;if(!isfinite(clock)||!climate_weather_emitter(weather,focus,&e))return;
    LeafParticlePass pass={view_right,V3(0,1,0),low_end?160:512,low_end};
    /* Preserve the shader's pure source simulation; a bounded CPU sample
       produces six vertices for each drop/flake and avoids expensive opaque meshes. */
    if(e.kind==LEAF_RAIN||e.kind==LEAF_SNOW){
        unsigned stride=(e.count+pass.remaining-1)/pass.remaining;if(stride<1)stride=1;
        for(unsigned i=0;i<e.count;i+=stride){LeafParticleSample q;if(!leaf_particle_sample(&e,clock,i,&q))continue;
            float dist=xzdist(focus,q.position);q.color.a*=smoothstep(1.5f,6,dist);if(q.color.a<.006f)continue;
            Vec3 side=vmul(view_right,q.size*(e.kind==LEAF_RAIN?.35f:1)),up=e.kind==LEAF_RAIN?vmul(q.axis,q.stretch):V3(0,q.size,0);
            Vec3 normal=vunit(vcross(side,up));Color edge=q.color;edge.a*=.12f;
            Vertex a={vsub(vsub(q.position,side),up),normal,edge},b={vadd(vsub(q.position,up),side),normal,edge},c={vadd(vadd(q.position,side),up),normal,q.color},d={vadd(vsub(q.position,side),up),normal,q.color};
            mesh_triangle(m,a,b,c);mesh_triangle(m,a,c,d);
        }
    }else leaf_emitter_paint(m,&pass,&e,clock);
}
/* Soft, stable, camera-facing storybook particles: original player,
   region and shrine layers, with a bounded budget on the low profile. */
static void mote(Mesh *m,Vec3 p,Vec3 right,Vec3 up,float radius,Color c,int sides) {
    Color rim=c;rim.a=0;Vec3 normal=vunit(vcross(right,up));
    for(int j=0;j<sides;j++) {
        float a=LEAF_TAU*j/sides,b=LEAF_TAU*(j+1)/sides;
        Vec3 x=vadd(vmul(right,radius*cosf(a)),vmul(up,radius*sinf(a)));
        Vec3 y=vadd(vmul(right,radius*cosf(b)),vmul(up,radius*sinf(b)));
        Vertex v={p,normal,c},i={vadd(p,vmul(x,.30f)),normal,c},k={vadd(p,vmul(y,.30f)),normal,c},
            o={vadd(p,x),normal,rim},q={vadd(p,y),normal,rim};
        mesh_triangle(m,v,i,k);mesh_triangle(m,i,o,q);mesh_triangle(m,i,q,k);
    }
}
static void drifting_motes(Mesh *m,Vec3 origin,Vec3 right,Vec3 up,float clock,
    unsigned seed,int count,float radius,float size,float height,Color a,Color b,bool low,bool leaf) {
    for(int i=0;i<count;i++) {
        unsigned h=leaf_hash2(seed,i);
        float phase=leaf_unit(h)*LEAF_TAU,angle=leaf_unit(leaf_hash(h+2))*LEAF_TAU;
        float r=sqrtf(leaf_unit(leaf_hash(h+9)))*radius,t=clock*.5f;
        float y=leaf?height*(1-fmodf(clock*.08f+phase/LEAF_TAU,1)):height+.8f*sinf(t+phase);
        Vec3 p=vadd(origin,V3(r*cosf(angle)+.65f*sinf(t+phase),y,r*sinf(angle)+.65f*cosf(t+phase)));
        Color c=tint(a,b,.5f+.5f*cosf(phase+t));c.a*=.5f+.45f*sinf(phase+t);
        float q=size*(.65f+.7f*leaf_unit(leaf_hash(h+11)));
        mote(m,p,leaf?vmul(right,.5f):right,up,q,c,low?6:10);
    }
}
void climate_ambient_motes(Mesh *m,const Game *g,Vec3 focus,Vec3 right,Vec3 up,bool low) {
    if(!g||!g->terrain||!isfinite(g->time)) return;
    Vec3 p=g->hero.body.pos; RegionId r=region_at(p);
    Color a=RGB(1,.90f,.55f),b=RGB(.72f,1,.80f);
    if(r==REGION_ORCHARD) {a=RGB(1,.72f,.82f);b=RGB(.96f,.55f,.66f);}
    if(r==REGION_PEAKS||r==REGION_TUNDRA||r==REGION_CROWN) {a=RGB(1,1,1);b=RGB(.76f,.86f,1);}
    drifting_motes(m,p,right,up,g->time,7,low?23:44,16,.12f,1.5f,a,b,low,false);
    drifting_motes(m,p,right,up,g->time,5,low?9:18,24,.095f,7,RGB(.55f,.8f,.4f),RGB(.9f,.6f,.35f),low,true);
    int visible=0;
    for(int i=0;i<SHRINE_COUNT&&visible<2;i++) {
        const ShrineDef *s=&shrine_defs[i];
        Vec3 at=V3(s->x,terrain_height(g->terrain,s->x,s->z),s->z);
        if(xzdist(at,focus)>34)continue;
        visible++;
        bool solved=(g->shrine_solved&(1u<<i))!=0;
        drifting_motes(m,at,right,up,g->time,i+10,low?18:42,solved?14:8,solved?.12f:.24f,1.6f,
            solved?RGB(1,.85f,.4f):RGBA(.25f,.08f,.35f,.4f),
            solved?RGB(.5f,1,.7f):RGBA(.02f,0,.05f,.1f),low,false);
    }
}
bool exploration_enter(Exploration *e, RegionId id, bool *first_visit) {
    *first_visit = false;
    if ((unsigned)id >= REGION_COUNT || id == e->current)
        return false;
    e->current = id;
    if (id == REGION_WILDS)
        return false;
    uint32_t bit = UINT32_C(1) << id;
    *first_visit = !(e->visited & bit);
    e->visited |= bit;
    return id != REGION_HOLLOW || !*first_visit;
}
int exploration_count(const Exploration *e) {
    int count = 0;
    for (int i = REGION_HOLLOW; i < REGION_COUNT; ++i)
        count += (e->visited >> i) & 1u;
    return count;
}
