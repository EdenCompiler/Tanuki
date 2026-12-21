#include "../Tanuki/resources.h"
#include "../Tanuki/gear.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++)assert(g->resources[i].initialized&&resources_valid(&g->resources[i]));
    ResourcePatch *forest=&g->resources[0],*quarry=&g->resources[1];
    TownResearch *r=&g->polity.research[0];int stock=forest->stock,wood=r->wood;
    g->hero.body.pos=forest->pos;
    assert(resources_interact(g)&&forest->stock==stock-12&&r->wood==wood+12);
    float healthy=resources_food_capacity(g,0);
    while(forest->stock>2)assert(resources_interact(g));
    assert(forest->stock==0&&r->wood==wood+stock);
    /* The nearby habitat loses carrying capacity, without changing the base cap. */
    float depleted=resources_food_capacity(g,0);assert(depleted<healthy&&g->ecology.habitats[0].food_cap>0);
    g->hero.materials[BRIAR_FIBER]=1;
    assert(resources_interact(g)&&forest->stock==3&&g->hero.materials[BRIAR_FIBER]==0);
    assert(resources_food_capacity(g,0)>depleted);
    g->hero.body.pos=quarry->pos;int stone=r->stone;quarry->stock=18;
    assert(resources_interact(g)&&quarry->stock==0&&r->stone==stone+18);
    int before=forest->stock;g->towns[0].destroyed=true;resources_town_tick(g,0);
    assert(forest->stock>before&&quarry->stock==0);
    Field f={.pos=forest->pos,.radius=12,.height=4,.power=4,.element=FIRE,.shape=DISC,.active=true};
    before=forest->stock;resources_field(g,&f);assert(forest->stock<before);
    before=forest->stock;resources_field(g,&f);assert(forest->stock==before);
    assert(game_save(g,"build/resources-save.bin")&&game_load(g,t,"build/resources-save.bin"));
    assert(forest->stock==before&&quarry->stock==0);
    printf("Resources: 12 deterministic sites, exact warehouse transfer, grove depletion/replant, finite quarry, regrowth, habitat carrying capacity, burning and save verified.\n");
    remove("build/resources-save.bin");free(t);free(g);return 0;
}
