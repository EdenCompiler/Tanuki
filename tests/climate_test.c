#include "../Tanuki/climate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST(condition) do {                                                          \
    if (!(condition)) {                                                               \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                 \
        return EXIT_FAILURE;                                                          \
    }                                                                                 \
} while (0)

int main(void) {
    TEST(season_at(0) == SPRING && season_at(239) == SPRING);
    TEST(season_at(240) == SUMMER && season_at(480) == AUTUMN);
    TEST(season_at(720) == WINTER && season_at(960) == SPRING);
    TEST(season_year(959) == 1 && season_year(960) == 2 && season_day(121) == 2);
    float weights[4];
    season_weights(470, weights);
    TEST(weights[SUMMER] == .5f && weights[AUTUMN] == .5f);
    season_weights(950, weights);
    TEST(weights[WINTER] == .5f && weights[SPRING] == .5f);
    TEST(season_yield(240, BRIAR_FIBER) == 4 && season_yield(480, RICE_GRAIN) == 5);
    TEST(season_yield(720, MOTH_DUST) == 1 && season_yield(720, MOON_GLASS) == 4);
    TEST(season_stock(WINTER, RICE_GRAIN, 7) == 3 && season_stock(WINTER, RICE_GRAIN, 1) == 1);
    TEST(season_stock(SUMMER, BRIAR_FIBER, 6) == 9 && season_regrowth(720) == 130);
    TEST(moon_phase(320) == 4 && moon_light(320) < .0001f && moon_ink_factor(320) == .7f);
    TEST(!strcmp(moon_name(640), "Full moon") && moon_ink_factor(640) == 1);
    TEST(region_at(V3(0, 0, -3)) == REGION_HOLLOW);
    TEST(region_at(V3(-150, 0, -40)) == REGION_COMMA);
    TEST(region_at(V3(96, 0, 140)) == REGION_DOJO);
    TEST(region_at(V3(1750, 0, -1700)) == REGION_WILDS);
    TEST(region_at(V3(1250, 0, -530)) == REGION_JADE);
    Exploration exploration = {0};
    bool first;
    TEST(!exploration_enter(&exploration, REGION_HOLLOW, &first) && first);
    TEST(exploration_enter(&exploration, REGION_ORCHARD, &first) && first);
    TEST(!exploration_enter(&exploration, REGION_ORCHARD, &first) && !first);
    TEST(!exploration_enter(&exploration, REGION_WILDS, &first) && !first);
    TEST(exploration_enter(&exploration, REGION_ORCHARD, &first) && !first);
    TEST(exploration_count(&exploration) == 2);
    TEST(weather_at(REGION_HOLLOW, 0).strength == 0 && weather_at(REGION_HOLLOW, 150).strength == 0);
    int weather_seen = 0;
    for (int turn = 0; turn < 40; ++turn)
        for (int r = 0; r < REGION_COUNT; ++r) {
            float clock = 150.f * turn + 75.f;
            Weather first_weather = weather_at(r, clock), later_weather = weather_at(r, clock);
            TEST(first_weather.kind == later_weather.kind && first_weather.strength == later_weather.strength);
            TEST(first_weather.strength >= 0 && first_weather.strength <= 1);
            TEST(weather_at(r, clock - 75).strength == 0);
            if (first_weather.kind != WEATHER_CLEAR)
                TEST(first_weather.strength >= .55f);
            if ((r == REGION_DUNES || r == REGION_STEPPE) && r != REGION_WILDS)
                TEST(first_weather.kind == WEATHER_CLEAR || first_weather.kind == WEATHER_DUST);
            weather_seen |= 1 << first_weather.kind;
        }
    TEST(weather_seen == 63);
    AirClimate steppe = climate_air(REGION_STEPPE, 0), fen = climate_air(REGION_FEN, 0);
    TEST(steppe.humidity < fen.humidity && steppe.temperature > fen.temperature);
    TEST(steppe.pressure == 1012 && steppe.shear == 6);
    float day = 716;
    ValleySky sky = valley_sky(V3(0, 0, 0), day, false, false);
    TEST(sky.density > .0065f && sky.weather.kind == WEATHER_CLEAR);
    TEST(weather_flash((Weather){WEATHER_RAIN,.95f},7.39f) > 0);
    TEST(weather_flash((Weather){WEATHER_SNOW,.95f},7.39f) == 0);
    Mesh mesh = {0};
    climate_particles(&mesh,V3(1,2,3),V3(1,0,0),(Weather){WEATHER_RAIN,.95f},0,false);
    TEST(mesh.count > 0 && !mesh.failed);
    size_t full = mesh.count;
    mesh_clear(&mesh);
    climate_particles(&mesh,V3(1,2,3),V3(1,0,0),(Weather){WEATHER_RAIN,.95f},0,true);
    TEST(mesh.count < full && mesh.count > 0 && !mesh.failed);
    Game *game=calloc(1,sizeof *game);
    Terrain *terrain=calloc(1,sizeof *terrain);
    TEST(game&&terrain&&terrain_generate(terrain,12345678));
    game->terrain=terrain;game->time=3;
    game->hero.body.pos=V3(-111,terrain_height(terrain,-111,109),109);
    mesh_clear(&mesh);
    climate_ambient_motes(&mesh,game,game->hero.body.pos,V3(1,0,0),V3(0,1,0),false);
    TEST(mesh.count>0&&mesh.count<=146*10*9);
    full=mesh.count;
    bool feather=false;
    for(size_t i=0;i<mesh.count;i++) {
        TEST(isfinite(mesh.v[i].position.x)&&isfinite(mesh.v[i].position.y)&&isfinite(mesh.v[i].position.z));
        feather|=mesh.v[i].color.a==0;
    }
    TEST(feather);
    mesh_clear(&mesh);
    climate_ambient_motes(&mesh,game,game->hero.body.pos,V3(1,0,0),V3(0,1,0),true);
    TEST(mesh.count>0&&mesh.count<full);
    free(game);free(terrain);
    mesh_free(&mesh);
    puts("Climate tests passed: region discovery, deterministic R9 weather, seasons, forage, air, moon and particles.");
    return EXIT_SUCCESS;
}
