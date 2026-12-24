#include "../Tanuki/community.h"
#include "../Tanuki/caravans.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) {
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,7104,TANUKI,STORY);g->hero.coins=200;
    int glass=market_stock(g,0,TRADE_GLASS);
    assert(glass==2);
    for(int i=0;i<glass;i++)assert(market_trade(g,0,TRADE_GLASS,true));
    assert(market_stock(g,0,TRADE_GLASS)==0);
    g->time=181;assert(market_stock(g,0,TRADE_GLASS)==0);
    int origin=market_stock(g,2,TRADE_GLASS);
    market_dispatch(g);
    int pending=market_incoming(g,0,TRADE_GLASS);
    assert(pending>0&&market_stock(g,2,TRADE_GLASS)==origin-pending);
    int slot=-1;
    for(int i=0;i<MAX_CARAVANS;i++)if(g->caravans[i].active&&g->market_cargo[i][TRADE_GLASS]){slot=i;break;}
    assert(slot>=0);
    g->journeys[slot].moving=true;community_deliver_cargo(g);
    assert(market_stock(g,0,TRADE_GLASS)==0);
    assert(game_save(g,"build/market-supply-save.bin")&&game_load(g,t,"build/market-supply-save.bin"));
    assert(market_incoming(g,0,TRADE_GLASS)==pending);
    community_damage_caravan(g,&g->caravans[slot],100);
    assert(!market_incoming(g,0,TRADE_GLASS)&&!market_stock(g,0,TRADE_GLASS));
    g->towns[0].trust=12;market_dispatch(g);
    pending=market_incoming(g,0,TRADE_GLASS);assert(pending>0);
    community_deliver_cargo(g);assert(market_stock(g,0,TRADE_GLASS)==pending);
    assert(!market_incoming(g,0,TRADE_GLASS));
    int tools=g->towns[0].tools;assert(market_trade(g,0,TRADE_TOOLS,true));
    assert(g->towns[0].tools==tools-1);
    assert(market_trade(g,0,TRADE_TOOLS,false)&&g->towns[0].tools==tools);
    g->towns[0].tools=0;assert(!market_stock(g,0,TRADE_TOOLS));
    g->towns[2].destroyed=true;
    while(market_stock(g,0,TRADE_GLASS))assert(market_trade(g,0,TRADE_GLASS,true));
    market_dispatch(g);assert(!market_incoming(g,0,TRADE_GLASS));
    printf("Markets: exact glass cargo, seasonal import exhaustion, saved shipment, destroyed cargo, supplier closure and conserved tools verified.\n");
    remove("build/market-supply-save.bin");free(t);free(g);return 0;
}
