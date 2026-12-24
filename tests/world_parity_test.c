#include "../Tanuki/combat.h"
#include "../Tanuki/climate.h"
#include "../Tanuki/community.h"
#include "../Tanuki/ecology.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST(condition) do {                                                          \
    if (!(condition)) {                                                               \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                 \
        exit(EXIT_FAILURE);                                                           \
    }                                                                                 \
} while (0)

static Creature *resident(Game *g, Species s, bool female) {
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->alive && c->species == s && c->habitat == 1 && c->eco_female == female)
            return c;
    }
    return NULL;
}
static void test_wildlife(Game *g, Terrain *t) {
    game_init(g,t,12345678,TANUKI,STORY);
    int creatures = 0, predator = 0, habitats = 0;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (c->habitat) {
            TEST(c->alive && !c->sapient && c->body.pos.y > WATER_LEVEL);
            ++creatures;
            predator += c->species == FOX || c->species == WOLF || c->species == HAWK;
        }
    }
    for (int i = 0; i < HABITAT_COUNT; ++i)
        habitats += g->ecology.habitats[i].enabled;
    TEST(habitats == HABITAT_COUNT && creatures == habitats*12 && predator == habitats*2);
    Creature *mother = resident(g,HARE,true), *male = resident(g,HARE,false);
    TEST(mother && male && mother->age >= 120);
    Habitat *h = &g->ecology.habitats[0];
    mother->body.pos = male->body.pos = h->center;
    mother->thirst = male->thirst = 1;
    mother->hunger = male->hunger = 1;
    g->time = 80;
    ecology_tick(g,20);
    TEST(mother->gestation == 160 && mother->hunger < 1);
    g->time = 160;
    ecology_tick(g,20);
    TEST(g->ecology.births >= 1 && mother->gestation == 0);
    Creature *child = NULL;
    for (int i = 0; i < g->creature_count; ++i)
        if (g->creatures[i].eco_parent == (mother-g->creatures) &&
            g->creatures[i].eco_parent_seed == mother->seed)
            child = &g->creatures[i];
    TEST(child && child->alive && child->age == 0);

    /* A winter weather transition reduces spring and forage replenishment. */
    h->food = 0;
    h->water = 0;
    g->time = 750;
    ecology_tick(g,20);
    TEST(h->food < 2 && h->water <= 7);
}
static void test_wild_minds(Game *g,Terrain *t) {
    game_init(g,t,12345678,TANUKI,STORY);
    Creature *a=resident(g,HARE,true),*b=resident(g,HARE,false);
    Creature *wolf=NULL;
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].habitat&&g->creatures[i].species==WOLF) {
        wolf=&g->creatures[i];break;
    }
    TEST(a&&b&&wolf);
    for(int i=0;i<g->creature_count;i++)
        if(&g->creatures[i]!=a&&&g->creatures[i]!=b&&&g->creatures[i]!=wolf)g->creatures[i].alive=false;
    Vec3 p=g->ecology.habitats[0].center;
    a->body.pos=p;b->body.pos=vadd(p,V3(-8,0,0));wolf->body.pos=vadd(p,V3(8,0,0));
    g->hero.body.pos=vadd(p,V3(0,0,40));
    g->time=10;
    TEST(ecology_move(g,a,.01f));
    TEST(ecology_social(g,a)==WILD_SOCIAL_ALARM && ecology_memory_count(g,a,10)==1);
    g->time=11;TEST(ecology_move(g,b,.01f));
    TEST(ecology_social(g,b)==WILD_SOCIAL_ALERTED && ecology_memory_count(g,b,11)==1);
    int bi=(int)(b-g->creatures);
    TEST(g->wildlife_minds[bi].alarm_until==0 && !ecology_memory_count(g,b,140));
    wolf->alive=false;a->body.pos=vadd(p,V3(6,0,0));g->time=20;TEST(ecology_move(g,a,.01f));
    TEST(ecology_social(g,a)==WILD_SOCIAL_REMEMBERED);
    int ai=(int)(a-g->creatures);
    TEST(game_save(g,"/tmp/tanuki-wild-mind-v6.sav"));
    TEST(game_load(g,t,"/tmp/tanuki-wild-mind-v6.sav"));
    TEST(ecology_memory_count(g,&g->creatures[ai],20)==1);
    /* v5 files used an unchanged prefix, so upgrading preserves history,
       economy and actor identity while learning begins with empty minds. */
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},5,g->seed,(uint32_t)offsetof(Game,wildlife_minds)};
    FILE *f=fopen("/tmp/tanuki-wild-mind-v5.sav","wb");
    TEST(f&&fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1&&!fclose(f));
    TEST(game_load(g,t,"/tmp/tanuki-wild-mind-v5.sav"));
    TEST(!ecology_memory_count(g,&g->creatures[ai],20));
    remove("/tmp/tanuki-wild-mind-v6.sav");remove("/tmp/tanuki-wild-mind-v5.sav");
}
static void test_wild_packs(Game *g,Terrain *t) {
    game_init(g,t,12345678,TANUKI,STORY);
    Creature *lead=NULL,*follower=NULL,*deer=resident(g,DEER,true),*child=resident(g,DEER,false);
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].habitat&&g->creatures[i].species==WOLF) {
        if(!lead)lead=&g->creatures[i];else if(!follower)follower=&g->creatures[i];
    }
    TEST(lead&&follower&&deer&&child);
    for(int i=0;i<g->creature_count;i++)
        if(&g->creatures[i]!=lead&&&g->creatures[i]!=follower&&&g->creatures[i]!=deer&&&g->creatures[i]!=child)
            g->creatures[i].alive=false;
    Vec3 p=g->ecology.habitats[0].center;
    lead->body.pos=p;follower->body.pos=vadd(p,V3(-3,0,0));
    deer->body.pos=vadd(p,V3(10,0,0));child->body.pos=vadd(p,V3(-5,0,0));
    lead->hunger=follower->hunger=8;lead->thirst=follower->thirst=1;
    g->hero.body.pos=vadd(p,V3(0,0,40));g->time=4;child->alive=false;
    TEST(ecology_move(g,lead,.01f));
    TEST(lead->eco_target==(deer-g->creatures));
    TEST(ecology_move(g,follower,.01f));
    TEST(ecology_social(g,follower)==WILD_SOCIAL_PACK_FLANK);
    TEST(follower->eco_target==(deer-g->creatures) && xzdist(follower->eco_goal,deer->body.pos)>1);
    lead->alive=follower->alive=false;child->alive=true;child->age=4;
    child->eco_parent=(int16_t)(deer-g->creatures);child->eco_parent_seed=deer->seed;
    child->thirst=child->hunger=1;g->time=8;
    TEST(ecology_move(g,child,.01f));
    TEST(ecology_social(g,child)==WILD_SOCIAL_PARENT && child->eco_target==(deer-g->creatures));
}
static void test_market(Game *g, Terrain *t) {
    game_init(g,t,12345678,TANUKI,STORY);
    TEST(market_row_count(0,true)==7 && market_row_count(0,false)==5);
    TEST(market_row_item(0,true,0)==TRADE_MOTH);
    TEST(market_row_item(0,false,5)==TRADE_COUNT);
    TEST(market_stock(g,0,TRADE_MOTH)==12 && market_stock(g,1,TRADE_MOTH)==2);
    TEST(market_price(g,0,TRADE_MOTH,true)<market_price(g,1,TRADE_MOTH,true));
    TEST(market_block(g,1,TRADE_MOTH,true)!=NULL);
    TEST(!market_trade(g,1,TRADE_MOTH,true));
    TEST(market_held(g,TRADE_MOTH)==0 && market_restock_seconds(g)==180);
    TEST(!strcmp(market_role_name(0,TRADE_MOTH),"Local export"));
    TEST(market_block(g,0,TRADE_MOTH,true)==NULL);
    int money = g->hero.coins, purse = market_purse(g,0), cost = market_price(g,0,TRADE_MOTH,true);
    TEST(market_trade(g,0,TRADE_MOTH,true));
    TEST(g->hero.coins == money-cost && market_purse(g,0) == purse+cost);
    TEST(market_held(g,TRADE_MOTH)==1 && market_stock(g,0,TRADE_MOTH)==11);
    TEST(market_block(g,0,TRADE_MOTH,false)==NULL);
    TEST(market_block(g,0,TRADE_RICE,false)!=NULL);
    TEST(market_trade(g,0,TRADE_MOTH,false));
    TEST(g->hero.coins < money && market_stock(g,0,TRADE_MOTH)==12);
    int food = g->towns[0].food;
    TEST(!market_trade(g,0,TRADE_RICE,false));
    TEST(market_trade(g,0,TRADE_RICE,true) && g->towns[0].food == food-1);
    g->time = 540;
    TEST(market_stock(g,0,TRADE_MOTH)==16 && market_purse(g,0)==100);
    g->time = 720;
    TEST(market_stock(g,0,TRADE_MOTH)==6);
    int imported = market_stock(g,0,TRADE_GLASS), coins = market_purse(g,0);
    TEST(community_caravan_ship(g,2,0,8,0,0,0));
    community_deliver_cargo(g);
    TEST(market_stock(g,0,TRADE_GLASS)==imported && market_purse(g,0)==coins+8);
    faith_follow(g,2);
    TEST(g->hero.patron_faith==3);
    TEST(faith_offer(g,2) && g->hero.ward_until==g->time+45);
    TEST(!faith_offer(g,2));
    faith_follow(g,-1);
    TEST(g->hero.patron_faith==0);
}
static void test_claw(Game *g, Terrain *t) {
    game_init(g,t,0,TANUKI,TRAINING);
    for (int i = 0; i < g->creature_count; ++i)
        g->creatures[i].alive=false;
    g->hero.body.pos=V3(0,terrain_height(t,0,0),0);
    g->hero.yaw=0;
    Creature *front=game_spawn(g,WOLF,V3(0,0,2),true,false,-1);
    Creature *rear=game_spawn(g,WOLF,V3(0,0,-2),true,false,-1);
    TEST(front && rear);
    g->shots[0]=(Projectile){.pos=V3(0,0,-1),.active=true,.enemy=true,.life=2};
    game_attack(g);
    TEST(g->hero.combo==1 && front->hp==front->max_hp && rear->hp==rear->max_hp && g->shots[0].active);
    g->time+=.10f;combat_tick(g);TEST(front->hp==front->max_hp);
    g->time+=.04f;combat_tick(g);
    TEST(g->hero.combo==1 && front->hp<front->max_hp && rear->hp==rear->max_hp);
    float after=front->hp;combat_tick(g);TEST(front->hp==after);
    TEST(!g->shots[0].active);
    g->time+=.23f;combat_tick(g);
    game_attack(g);g->time+=.14f;combat_tick(g);
    TEST(g->hero.combo==2 && rear->hp==rear->max_hp);
    g->time+=.23f;combat_tick(g);
    game_attack(g);g->time+=.14f;combat_tick(g);
    TEST(g->hero.combo==3 && rear->hp<rear->max_hp && g->combat.strikes==3);
}
int main(void) {
    Game *game = malloc(sizeof *game);
    Terrain *terrain = malloc(sizeof *terrain);
    TEST(game && terrain);
    test_wildlife(game,terrain);
    test_wild_minds(game,terrain);
    test_wild_packs(game,terrain);
    test_market(game,terrain);
    test_claw(game,terrain);
    free(game);
    free(terrain);
    puts("World parity tests passed: habitats, gestation, parent links, expiring local alarm memories and v5/v6 saves, winter resources, trade, cargo, faith and directional melee.");
    return EXIT_SUCCESS;
}
