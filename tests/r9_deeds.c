#include "../Tanuki/deeds.h"
#include "../Tanuki/encounters.h"
#include "../Tanuki/landmarks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    Game *g = calloc(1, sizeof *g);
    Terrain *terrain = malloc(sizeof *terrain);
    assert(g && terrain);
    game_init(g, terrain, 12345, TANUKI, STORY);
    assert(!deeds_outfit_unlocked(g, 0, 1));
    for (int i = 0; i < 19; ++i)
        deeds_note(g, DEED_EVENT_CAST, 0);
    assert(!deeds_outfit_unlocked(g, 1, 1));
    deeds_note(g, DEED_EVENT_BOOK_CAST, 0);
    assert(g->deeds.casts == 20 && g->deeds.book_casts == 1);
    assert(deeds_outfit_next(g, 1, 1) && g->hero.outfit[1] == 1);
    deeds_note(g, DEED_EVENT_FOE, IMP);
    assert(deeds_earned(g, DEED_FIRST_BLOT));
    assert(g->deeds.imps == 1);
    assert(deeds_outfit_next(g, 0, 1) && g->hero.outfit[0] == 1);
    assert(!deeds_outfit_unlocked(g, 0, 3));
    g->ring_cleared = 7;
    deeds_refresh(g);
    assert(deeds_outfit_unlocked(g, 0, 3));
    assert(!deeds_earned(g, DEED_MARGIN_MASTER));
    g->lore_found = (1u << LORE_COUNT) - 1;
    deeds_refresh(g);
    assert(deeds_earned(g, DEED_BOOKWORM));
    unsigned praise = g->deeds.praise;
    deeds_refresh(g);
    assert(g->deeds.praise == praise);

    g->hero.body.pos = V3(-132, 0, -77);
    deeds_reveal(g);
    assert(deeds_chart_seen(g, -132, -77));
    assert(!deeds_chart_seen(g, 1500, -1500));
    float discovered = deeds_chart_fraction(g);
    deeds_reveal(g);
    assert(deeds_chart_fraction(g) == discovered);

    for (int i = 0; i < g->creature_count; i++)
        g->creatures[i].alive = false;
    g->object_count = 1;
    g->objects[0] = (WorldObject){.kind = OBJECT_LANTERN, .active = true, .integrity = 30};
    RewindSnapshot snapshot = {0};
    rewind_capture(&snapshot, g);
    g->objects[0].radiance = 1;
    g->hero.hp = 30;
    g->hero.coins = 77;
    Creature *foe = game_spawn(g, SHELL, g->hero.body.pos, true, false, -1);
    assert(foe);
    assert(!rewind_apply(&snapshot, g));
    assert(g->objects[0].radiance == 1);
    foe->alive = false;
    assert(rewind_apply(&snapshot, g));
    assert(g->objects[0].radiance == 0);
    assert(g->hero.hp == 30 && g->hero.coins == 77);
    assert(!rewind_apply(&snapshot, g));

    g->hero.body.grounded = true;
    g->hero.attack_cd = 0;
    foe->alive = true;
    foe->body.pos = vadd(g->hero.body.pos, V3(1, 0, 1));
    foe->shield = true;
    assert(drum_start(g));
    assert(drum_busy(g) && !drum_start(g));
    g->time += .42f;
    assert(!drum_tick(g));
    assert(foe->shield);
    g->time += .20f;
    float hp = foe->hp;
    assert(drum_tick(g) && !foe->shield && foe->hp < hp && foe->recover >= 3);
    assert(g->deeds.drums == 1);
    assert(!drum_tick(g));

    free(terrain);
    free(g);
    puts("R9 deeds, wardrobe gates, drum, chart and puzzle rewind passed.");
    return 0;
}
