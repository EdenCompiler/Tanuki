#include "../Tanuki/community.h"
#include "../Tanuki/objects.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int find_resident(const Game *g, int town, Job job) {
    for (int i = 0; i < g->creature_count; ++i) {
        const Creature *c = &g->creatures[i];
        if (c->alive && c->citizen && c->town == town && c->job == job && !c->soldier)
            return i;
    }
    return -1;
}
static void workshop(Game *g, int town) {
    for (int i = 0; i < g->building_count; ++i) {
        Building *b = &g->buildings[i];
        if (b->town == town && b->role == WORKSHOP) {
            b->built = true;
            b->hp = 60;
            return;
        }
    }
    assert(g->building_count < MAX_BUILDINGS);
    g->buildings[g->building_count++] = (Building){.town = town, .role = WORKSHOP, .built = true, .hp = 60};
}
static void test_artifacts(Game *g, Terrain *t) {
    game_init(g, t, 5531, TANUKI, STORY);
    workshop(g, 0);
    workshop(g, 1);
    assert(!community_artifact_operate(g, 0));
    unsigned hseals = g->towns[1].artifacts.seals;
    int tools = g->towns[1].tools;
    assert(!community_artifact_powered(g, 1));
    Mesh before={0},after={0};
    Vec3 at=community_artifact_position(g,1);
    community_artifact_draw(&before,g,at,8);
    assert(before.count>200);
    size_t glowing=0;for(size_t i=0;i<before.count;i++)glowing+=before.v[i].surface[2]>220;
    assert(glowing==0);
    assert(community_artifact_operate(g, 1));
    community_artifact_draw(&after,g,at,8);
    assert(after.count==before.count);
    for(size_t i=0;i<after.count;i++)glowing+=after.v[i].surface[2]>220;
    assert(glowing>0);
    mesh_free(&before);mesh_free(&after);
    assert(!community_artifact_operate(g, 1));
    assert(community_artifact_powered(g, 1));
    assert(g->towns[1].artifacts.seals == hseals - 1 && g->towns[1].tools == tools + 1);

    community_tick(g);
    assert(g->polity.fronts[0].cargo > 0 && g->towns[1].artifacts.imported == 0);
    g->time += 20;
    community_tick(g);
    assert(g->towns[1].artifacts.imported > 0 && g->towns[0].artifacts.made > 0);
    g->towns[1].destroyed = true;
    g->time += 20;
    community_tick(g);
    assert(!g->polity.fronts[0].cargo && !g->towns[1].artifacts.seals && !community_artifact_powered(g, 1));
    Mesh destroyed={0};community_artifact_draw(&destroyed,g,at,8);assert(!destroyed.count);mesh_free(&destroyed);
}
static void test_fronts(Game *g, Terrain *t) {
    game_init(g, t, 1186, TANUKI, STORY);
    workshop(g, 0);
    workshop(g, 1);
    g->hero.body.pos = community_front_position(g, 0);
    assert(community_near_front(g, 6) == 0);
    assert(!community_front_negotiate(g, 0));
    g->hero.coins = 20;
    g->towns[0].trust = g->towns[1].trust = 20;
    for (int i = 0; i < 2; ++i) {
        g->towns[i].food = 20;
        g->towns[i].population = 65;
        for (int j = 0; j < 3; ++j) {
            Creature *c = game_spawn(g, FOX, town_defs[i].pos, false, true, i);
            assert(c);
            c->soldier = c->citizen = true;
            ++g->towns[i].army;
        }
    }
    g->polity.fronts[0].turn = 2;
    g->polity.fronts[0].tension = 78;
    community_tick(g);
    assert(g->border_war[0][1] && g->polity.fronts[0].phase == FRONT_SKIRMISH);
    assert(g->polity.fronts[0].animal_losses && g->polity.fronts[0].human_losses);
    assert(!g->polity.fronts[0].cargo);
    assert(!community_caravan_ship(g, 0, 1, 3, 0, 0, 0));

    assert(community_front_aid(g, 0, true));
    assert(g->towns[1].trust == 25 && g->towns[0].trust == 17 && g->hero.coins == 12);
    assert(community_front_negotiate(g, 0));
    assert(!g->border_war[0][1] && g->polity.fronts[0].truce == 6 && g->hero.coins == 7);
    assert(community_caravan_ship(g, 0, 1, 3, 0, 0, 0));
    const CivicEvent *latest = community_civic_event(g, 0);
    assert(latest && latest->kind == CIVIC_PLAYER && strstr(latest->text, "armistice"));

    const char *file = "polity-test-temp.sav";
    assert(game_save(g, file) && game_load(g, t, file));
    assert(g->polity.fronts[0].truce == 6 && g->polity.fronts[0].animal_losses);
    remove(file);
}
static void test_relationships(Game *g, Terrain *t) {
    game_init(g, t, 7104, TANUKI, STORY);
    char text[256];
    int j = find_resident(g, 0, JOB_HALL), guard = find_resident(g, 0, JOB_GATE);
    assert(j >= 0 && guard >= 0);
    g->hero.pots = 6;
    assert(resident_action(g, j, SOCIAL_TALK, text));
    assert(!resident_action(g, j, SOCIAL_TALK, text));
    assert(resident_action(g, j, SOCIAL_GIFT, text));
    assert(!resident_action(g, j, SOCIAL_GIFT, text));
    assert(resident_action(g, j, SOCIAL_ACCEPT, text));
    assert(resident_action(g, j, SOCIAL_FULFILL, text));
    assert(!resident_action(g, j, SOCIAL_ACCEPT, text));
    int rival_trust = g->towns[1].trust;
    assert(resident_action(g, j, SOCIAL_BRIDGE, text));
    assert(!resident_action(g, j, SOCIAL_SIDE, text));
    assert(g->towns[1].trust == rival_trust + 2 && g->towns[0].accord == 1);
    Creature *c = &g->creatures[j];
    int bond = c->relation;
    community_witness_magic(g, 0, c->body.pos);
    assert(c->magic_witness && c->relation < bond);

    assert(resident_action(g, guard, SOCIAL_ACCEPT, text));
    assert(!resident_action(g, guard, SOCIAL_FULFILL, text));
    unsigned killed = 0;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *raider = &g->creatures[i];
        if (raider->alive && raider->role == 253) {
            raider->alive = false;
            community_raid_defeat(g, raider);
            ++killed;
        }
    }
    assert(killed == 2 && g->towns[0].raids_cleared == 1);
    assert(resident_action(g, guard, SOCIAL_FULFILL, text));
}
static void test_research(Game *g, Terrain *t) {
    game_init(g,t,7104,TANUKI,STORY);
    workshop(g,0);
    Town *town = &g->towns[0];
    TownResearch *r = &g->polity.research[0];
    town->population = 17;
    town->food = 100;
    town->tools = 20;
    int tools = town->tools;
    game_economy(g);
    assert(r->project == 1 && r->tech[0].work == 0 && town->tools < tools);
    bool recorded = false;
    for (unsigned i=0; i<g->polity.event_count; ++i)
        recorded |= strstr(community_civic_event(g,i)->text,"began experiments") != NULL;
    assert(recorded);
    g->time = 8;
    community_tick(g);
    assert(r->tech[0].work == 0);
    for (int k=0;k<3;++k) {
        g->time = 36 + 120*k;
        community_tick(g);
    }
    CivicTechnology *tech = &r->tech[0];
    assert(!r->project && tech->completed && tech->prototype && town->inventions == 1);
    assert(community_food_factor(g,0) > 1.23f);
    char status[96];
    community_research_status(g,0,status,sizeof status);
    assert(strstr(status,"Blossom grafting"));
    WorldObject *prototype = &g->objects[tech->prototype-1];
    Projectile strike = {.pos=prototype->body.pos,.power=25};
    assert(object_shot_hit(g,&strike) && !prototype->active);
    assert(community_food_factor(g,0) == 1);
    community_tick(g);
    assert(r->project == 1);
    for (int k=0;k<3;++k) {
        g->time += 120;
        community_tick(g);
    }
    assert(town->inventions == 1 && community_food_factor(g,0) > 1.23f);
    assert(game_save(g,"polity-inventions.sav") && game_load(g,t,"polity-inventions.sav"));
    assert(g->towns[0].inventions == 1 && community_food_factor(g,0) > 1.23f);
    remove("polity-inventions.sav");
}
static void test_research_growth(Game *g, Terrain *t) {
    /* Ordinary simulation produces the institutions without hand-setting lots or stocks. */
    game_init(g,t,7104,TANUKI,STORY);
    for (int i=0;i<220;++i) {
        g->time += 20;
        game_economy(g);
    }
    for (int i=0;i<TOWN_COUNT;++i) {
        assert(g->towns[i].inventions == 2);
        assert(community_food_storage(g,i) == 260);
    }
    assert(community_trade_bonus(g,1) == 3 && community_tool_bonus(g,2) == 2);
}
static void test_heritage_attendance(Game *g,Terrain *t) {
    game_init(g,t,7104,TANUKI,STORY);
    const int sites[]={1,3,5,7}, towns[]={0,2,1,3};
    const TradeItem goods[]={TRADE_MOTH,TRADE_GLASS,TRADE_TOOLS,TRADE_FIBER};
    const char *jobs[]={"Potter","Carpenter","Smith","Scribe"};
    g->time=36;
    /* Isolate attendance from military procurement and the lower
       original founding reserve. Market tool stock is capped by inventory. */
    for(int j=0;j<4;j++){g->towns[towns[j]].population=8;g->towns[towns[j]].tools=60;}
    for(int j=0;j<4;j++) {
        int i=sites[j], town=towns[j];
        if(heritage_worker_index(g,i)<0)community_spawn_resident(g,town,j==3?3:4);
        int k=heritage_worker_index(g,i);
        assert(k>=0);
        Creature *c=&g->creatures[k];
        assert(!strcmp(resident_job(c),jobs[j]));
        Vec3 p=heritage_work_position(g,i);
        assert(fabsf(xzdist(p,heritage_site_position(g,i))-2.4f)<.001f);
        assert(xzdist(resident_destination(g,c),p)<.001f);
        c->body.pos=p;c->body.velocity=V3(0,0,0);
        assert(heritage_attended(g,i));
        assert(heritage_stock(g,i)==market_stock(g,town,goods[j]));
        int before=heritage_stock(g,i);
        g->towns[town].hunger=0;
        community_tick(g);
        assert(heritage_stock(g,i)==before+1);
        c=&g->creatures[k];c->body.velocity=V3(.2f,0,0);
        assert(!heritage_attended(g,i));
        before=heritage_stock(g,i);
        community_tick(g);
        assert(heritage_stock(g,i)==before);
        c->body.velocity=V3(0,0,0);
        g->time=2;assert(!heritage_attended(g,i));g->time=36;
        c->body.pos=p;
        g->hero.body.pos=heritage_site_position(g,i);
        assert(heritage_near(g,3.2f)==i);
        assert(heritage_interact(g,i)&&strstr(g->notice,"Ledger:"));
        assert(g->heritage_seen&(1u<<i));
        g->towns[town].trust=25;
        assert(heritage_interact(g,i)&&(g->heritage_renewed&(1u<<i)));
    }
    /* A real movement tick crosses from the home routine to the bench.
       This tests the native gameplay loop rather than assigning WORK state. */
    game_init(g,t,7104,TANUKI,SANDBOX);
    g->towns[0].population=8;
    if(heritage_worker_index(g,1)<0)community_spawn_resident(g,0,4);
    int k=heritage_worker_index(g,1);assert(k>=0);
    Creature *worker=&g->creatures[k];
    g->time=25;
    Vec3 target=heritage_work_position(g,1);
    Vec3 approach=vadd(target,V3(-3,0,0));
    worker->body.pos=V3(approach.x,terrain_height(t,approach.x,approach.z),approach.z);
    worker->body.velocity=V3(0,0,0);
    g->hero.body.pos=vadd(target,V3(0,0,-6));
    bool arrived=false;
    for(int tick=0;tick<240;tick++) {
        game_step(g,(MoveInput){0},.05f);
        if(heritage_attended(g,1)) {arrived=true;break;}
    }
    assert(arrived);
    assert(xzdist(worker->body.pos,target)<.6f);
    puts("Heritage: four stable craft identities, 2.4m rotated work destinations, real attendance, live stock and restoration passed.");
}
int main(void) {
    Game *g = calloc(1, sizeof *g);
    Terrain *t = calloc(1, sizeof *t);
    assert(g && t);
    test_artifacts(g, t);
    test_fronts(g, t);
    test_relationships(g, t);
    test_research(g, t);
    test_research_growth(g, t);
    test_heritage_attendance(g,t);
    free(g);
    free(t);
    puts("Polity: artifact supply, military fronts, save/load, relationships, and research passed.");
    return 0;
}
