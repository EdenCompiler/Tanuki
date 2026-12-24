#include "../Tanuki/creative.h"
#include "../Tanuki/magic.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

int main(void) {
    Game *g=calloc(1,sizeof *g);
    Terrain *terrain=calloc(1,sizeof *terrain);
    assert(g && terrain);
    game_init(g,terrain,12345678,TANUKI,SANDBOX);
    assert(g->creative.initialized && g->creative.infinite_ink && g->creative.invulnerable);
    for(int i=0;i<g->creature_count;i++)assert(!g->creatures[i].alive || !g->creatures[i].hostile);
    assert(g->hero.rank==5 && g->hero.coins==9999);
    creative_set_ink(g,false);
    assert(!g->creative.infinite_ink && g->hero.max_ink<1000);
    creative_cycle_climate(g,1);creative_cycle_climate(g,1);
    assert(g->creative.climate==CREATIVE_STORM);
    assert(creative_weather(g,(Weather){WEATHER_CLEAR,0}).kind==WEATHER_RAIN);
    creative_apply_climate(g);
    assert(g->ambient_humidity>65 && g->ambient_wind>=14);
    Vec3 initial=g->hero.body.pos;
    assert(creative_teleport(g,V3(24,0,23)));
    assert(xzdist(initial,g->hero.body.pos)>5);
    assert(creative_place_object(g,OBJECT_STONE));
    assert(creative_place_creature(g,IMP,true));
    assert(g->creative.spawn_count==2);
    g->fields[0].active=true;g->shots[0].active=true;g->gravity=.1f;
    creative_reset_effects(g);
    assert(!g->fields[0].active && !g->shots[0].active && g->gravity==1.f);
    creative_clear_placements(g);
    assert(!g->creative.spawn_count);
    for(int i=0;i<g->creature_count;i++)assert(!g->creatures[i].alive||!g->creatures[i].creative_spawn);
    g->creative.invulnerable=false;g->creative.ai_paused=true;
    g->hero.hp=45;g->hero.ink=8;
    creative_tick(g);
    assert(g->hero.hp==45 && g->hero.ink==8);
    free(g);free(terrain);
    puts("Creative laboratory isolation, climate, spawn/clear, safe teleport and effect reset passed.");
}
