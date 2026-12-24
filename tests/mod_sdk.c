#include "../Tanuki/mod_api.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void reject(ModRegistry *r, const char *input, const char *part) {
    int count = r->count, regions = r->region_count, waves = r->encounter_count;
    char diagnostic[160];
    assert(!mod_compile(r, input, diagnostic));
    assert(strstr(diagnostic, part));
    assert(r->count == count && r->region_count == regions && r->encounter_count == waves);
}
static int defeat_encounter_wave(Game *g) {
    int count = 0;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->hostile && c->mod_actor) {
            c->alive = false;
            ++count;
        }
    }
    return count;
}
int main(void) {
    ModRegistry *registry = calloc(1, sizeof *registry);
    Game *game = calloc(1, sizeof *game);
    Terrain *terrain = malloc(sizeof *terrain);
    char diagnostic[160];
    assert(registry && game && terrain);
    mod_discover(registry, "mods");
    assert(registry->count == 4 && registry->dialogue_count == 3);
    for (int i = 0; i < registry->count; ++i) {
        assert(!strcmp(registry->mods[i].author, "Dev"));
        assert(!strcmp(registry->mods[i].license, "MIT"));
    }
    assert(!mod_load_file(registry, "tests/fixtures/mod_sdk/cycle.mc", diagnostic));
    assert(strstr(diagnostic, "cyclic include"));
    assert(!mod_load_file(registry, "tests/fixtures/mod_sdk/duplicate.mc", diagnostic));
    assert(strstr(diagnostic, "Duplicate"));
    assert(!mod_load_file(registry, "tests/fixtures/mod_sdk/escape.mc", diagnostic));
    assert(strstr(diagnostic, "local .mc") && registry->count == 4);
    assert(mod_load_file(registry, "examples/mods/reed-watch/mod.mc", diagnostic));
    assert(registry->region_count == 3 && registry->encounter_count == 2);
    reject(registry, "mod bad { api = 4; subsystem world {} }", "require api = 5");
    reject(registry, "mod bad { api = 5; subsystem anything {} }", "Unknown ModC subsystem");
    reject(registry, "mod bad { api = 5; subsystem assets { encounter e {} } }", "not allowed");
    reject(registry, "mod bad { api = 5; dialogue d { actor = none; name = \"N\"; text = \"T\"; } }",
           "nonhostile creature");
    reject(registry, "mod bad { api = 4.5; }", "whole number");
    reject(registry, "mod bad { api = 6; quest q { name = \"N\"; description = \"D\"; "
                     "goal = region missing; coins = 0; xp = 0; } }", "Quest region");
    reject(registry, "mod bad { api = 6; encounter t { name = \"N\"; at = (0,0,0); "
                      "radius = 5; wave = wisp, 5 + imp, 4; } }", "Too many enemies");
    assert(mod_compile(registry, "mod appendage { api = 5; requires = \" reed-watch \"; }", diagnostic));
    assert(mod_is_active(registry, 5));
    registry->mods[4].enabled = false;
    assert(!mod_is_active(registry, 5) && !mod_region_at(registry, V3(40, 0, 31)));
    registry->mods[4].enabled = true;

    game_init(game, terrain, 12345678, TANUKI, STORY);
    mod_apply(registry, game);
    for (int i = 0; i < game->creature_count; ++i)
        if (game->creatures[i].mod_actor && game->creatures[i].species == OTTER) {
            game->hero.body.pos = game->creatures[i].body.pos;
            break;
        }
    const ModDialogue *dialogue = mod_find_dialogue(registry, game, 2);
    assert(dialogue && !strcmp(dialogue->name, "Vela"));
    const ModRegion *region = mod_region_at(registry, game->hero.body.pos);
    assert(region && !strcmp(region->name, "The Reed Bank"));
    mod_step(registry, game);
    int recorded = 0;
    for (int i = 0; i < 64; ++i) recorded += game->completed_mod_quests[i] != 0;
    mod_step(registry, game);
    int repeated = 0;
    for (int i = 0; i < 64; ++i) repeated += game->completed_mod_quests[i] != 0;
    assert(recorded && recorded == repeated);

    game->hero.body.pos = V3(55, 0, 31);
    int coins = game->hero.coins;
    mod_step(registry, game);
    mod_step(registry, game);
    assert(game_save(game, "build/mod-sdk-world.dat"));
    memset(game, 0, sizeof *game);
    assert(game_load(game, terrain, "build/mod-sdk-world.dat"));
    remove("build/mod-sdk-world.dat");
    mod_step(registry, game);
    assert(defeat_encounter_wave(game) == 2);
    mod_step(registry, game);
    assert(defeat_encounter_wave(game) == 1);
    assert(game->hero.coins == coins);
    mod_step(registry, game);
    mod_step(registry, game);
    assert(game->hero.coins == coins + 8 && defeat_encounter_wave(game) == 0);
    game->hero.body.pos = V3(-56, 0, -24);
    mod_step(registry, game);
    assert(defeat_encounter_wave(game) == 0); /* Meadow undiscovered. */
    for (int i = 0; i < game->creature_count; ++i)
        if (game->creatures[i].mod_actor && game->creatures[i].species == TANUKI) {
            game->hero.body.pos = game->creatures[i].body.pos;
            break;
        }
    const ModOffer *offer = mod_find_offer(registry, game, 3.5f, 0);
    assert(offer && !strcmp(offer->label, "Lantern Oil"));
    game->hero.coins = 0;
    assert(!mod_buy_offer(registry, game, offer) && mod_offer_remaining(game, offer) == 5);
    game->hero.coins = 100;
    float original_max = game->hero.max_ink;
    assert(mod_buy_offer(registry, game, offer));
    assert(game->hero.coins == 88 && game->hero.max_ink == original_max + 1);
    assert(game->hero.ink == game->hero.max_ink && mod_offer_remaining(game, offer) == 4);
    assert(game_save(game, "build/mod-sdk-world.dat"));
    assert(game_load(game, terrain, "build/mod-sdk-world.dat"));
    remove("build/mod-sdk-world.dat");
    assert(mod_offer_remaining(game, offer) == 4);
    for (int i = 0; i < 4; ++i) assert(mod_buy_offer(registry, game, offer));
    assert(mod_offer_remaining(game, offer) == 0 && !mod_buy_offer(registry, game, offer));
    mod_step(registry, game); /* Wick stands in the Meadow. */
    /* Discovery alone is not the source shrine prerequisite. */
    game->hero.body.pos=V3(-56,0,-24);mod_step(registry,game);
    assert(defeat_encounter_wave(game)==0);
    game->hero.body.pos=V3(-56,terrain_height(terrain,-56,-6),-6);
    game->hero.rank=3;game->hero.ink=game->hero.max_ink=20;
    Spell cast;SpellError err;
    assert(spell_compile(MANDALA,"inscribe HumMeadow\nhum all-lanterns\nlure all-moths",&cast,&err));
    assert(spell_cast(game,&cast,&err));
    unsigned perched=0,lit=0,bloom=0;
    for(int i=0;i<game->creature_count;i++)if(game->creatures[i].species==MOTH_SPIRIT&&game->creatures[i].harmony>=1)perched++;
    for(int i=0;i<game->object_count;i++){
        WorldObject *o=&game->objects[i];if(xzdist(o->body.pos,V3(-56,0,-6))>12)continue;
        lit+=o->kind==OBJECT_LANTERN&&o->radiance>=1;
        bloom+=o->kind==OBJECT_SPROUT&&o->growth>=1;
    }
    assert(perched==2&&lit==3&&bloom==3);
    const ModQuest *sanctuary=NULL;
    for(int i=0;i<registry->quest_count;i++)if(registry->quests[i].goal==QUEST_SANCTUARY)sanctuary=&registry->quests[i];
    assert(sanctuary);mod_step(registry,game);assert(!mod_quest_complete(game,sanctuary));
    game->shrine_solved|=1u<<2;mod_step(registry,game);assert(mod_quest_complete(game,sanctuary));
    assert(game_save(game,"build/mod-sanctuary.dat"));assert(game_load(game,terrain,"build/mod-sanctuary.dat"));
    remove("build/mod-sanctuary.dat");assert(mod_quest_complete(game,sanctuary));
    printf("Moth Meadow: %u lanterns, %u sprouts, %u perched moths. Core prerequisite and save verified.\n",lit,bloom,perched);
    game->hero.body.pos = V3(-56, 0, -24);
    assert(!mod_find_offer(registry, game, 3.5f, 0));
    mod_step(registry, game);
    assert(defeat_encounter_wave(game) == 3);
    mod_step(registry, game);
    assert(defeat_encounter_wave(game) == 5);
    mod_step(registry, game);
    bool found_deed = false;
    for (int i = 0; i < registry->quest_count; ++i)
        if (!strcmp(registry->quests[i].name, "Friend of Moths"))
            found_deed = mod_quest_complete(game, &registry->quests[i]);
    assert(found_deed);
    free(registry);
    free(game);
    free(terrain);
    puts("ModC 5/6 subsystems, saved merchants and gated encounters passed.");
}
