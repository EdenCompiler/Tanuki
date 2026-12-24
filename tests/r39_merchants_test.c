#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/hud_state.h"
#include "../Tanuki/combat.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
typedef struct {int rank,item,ok,mon,praise,maxhp,hp,ink,might,rice,pots,bought;} ShopCase;
#include "fixtures/r39_merchants.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned bad=0;int rank=0;
    for(unsigned i=0;i<sizeof shop_cases/sizeof *shop_cases;i++){
        const ShopCase *q=shop_cases+i;if(rank!=q->rank){
            rank=q->rank;game_init(g,t,0,TANUKI,STORY);magic_promote(g,rank);g->hero.coins=100;g->deeds.praise=80;g->hero.rice=g->hero.pots=2;
        }
        bool ok=source_shop_buy(g,q->item);int hp,max;hud_health(g,&hp,&max);
        if(ok!=q->ok||g->hero.coins!=q->mon||g->deeds.praise!=q->praise||max!=q->maxhp||hp!=q->hp||
           (int)g->hero.max_ink!=q->ink||g->source_shop_bought[2]!=q->might||g->hero.rice!=q->rice||g->hero.pots!=q->pots||g->source_shop_bought[q->item]!=q->bought){
            fprintf(stderr,"rank %d row %u item %d: ok %d/%d mon %d/%d praise %d/%d hp %d/%d max %d/%d ink %.0f/%d might %d/%d rice %d/%d pots %d/%d count %d/%d\n",rank,i,q->item,ok,q->ok,g->hero.coins,q->mon,g->deeds.praise,q->praise,hp,q->hp,max,q->maxhp,g->hero.max_ink,q->ink,g->source_shop_bought[2],q->might,g->hero.rice,q->rice,g->hero.pots,q->pots,g->source_shop_bought[q->item],q->bought);bad++;
        }
    }
    assert(source_might_bonus(g)==8.f);
    g->hero.hp=100;combat_reset(g);g->time=10;
    assert(combat_receive(g,NULL,V3(0,0,0),20));assert(g->hero.hp>80&&g->hero.hp<100);
    assert(game_save(g,"build/r39-shop.dat")&&game_load(g,t,"build/r39-shop.dat"));remove("build/r39-shop.dat");assert(source_might_bonus(g)==8.f);
    game_init(g,t,0,TANUKI,STORY);SourceFolkTalk talk;
    assert(source_folk_begin(g,0,&talk)&&talk.count==5&&!talk.shop&&talk.first&&!strcmp(talk.lines[2].speaker,"Cho"));
    assert(!source_folk_finish(g,&talk)&&(g->source_story_flags&1));
    assert(source_folk_begin(g,0,&talk)&&talk.shop&&talk.count==1);
    g->shrine_solved=7;assert(source_folk_begin(g,0,&talk)&&talk.count==7&&talk.gift);
    assert(source_folk_finish(g,&talk)&&(g->source_folk_flags&SOURCE_LEAF));
    assert(source_folk_begin(g,0,&talk)&&talk.count==4&&!talk.gift);
    g->deeds.won=true;assert(source_folk_begin(g,0,&talk)&&talk.call&&talk.count==5);source_folk_finish(g,&talk);
    assert(g->source_folk_flags&SOURCE_MARGINS);
    g->hero.body.pos.y+=10;g->hero.body.grounded=false;g->hero.body.velocity.y=-6;
    game_step(g,(MoveInput){.vertical=1},.05f);
    assert(g->hero.body.velocity.y>=-1.71f);
    int start=g->deeds.praise;for(int j=2;j<=5;j++){
        assert(source_folk_begin(g,j,&talk)&&talk.first);assert(source_folk_finish(g,&talk)==(j==3));
        assert(source_folk_begin(g,j,&talk)&&!talk.first);source_folk_finish(g,&talk);
        g->shrine_solved|=1u<<(j+2);assert(source_folk_begin(g,j,&talk)&&!talk.first);
    }
    assert(g->deeds.praise==start+4);
    printf("%zu source purchases across ranks 1, 3 and 5, %u mismatches. Six named NPCs, first meetings, shop access, leaf gift and Margins unlock exercised.\n",sizeof shop_cases/sizeof *shop_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
