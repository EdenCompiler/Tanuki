#include "../Tanuki/landmarks.h"
#include "../Tanuki/mod_api.h"
#include "../Tanuki/settings.h"
#include "../Tanuki/localization.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=malloc(sizeof *t);ModRegistry *r=calloc(1,sizeof *r);
    assert(g&&t&&r);game_init(g,t,12345678,TANUKI,STORY);
    int shards=0;for(int i=0;i<g->object_count;i++)if(g->objects[i].shrine==1){shards++;g->objects[i].radiance=1;}
    assert(shards==3);landmarks_tick(g);assert(g->shrine_solved&1);
    g->hero.body.pos=V3(lore_pages[0].x,0,lore_pages[0].z);
    assert(landmarks_collect(g,2)==0);assert(landmarks_lore_count(g)==1);assert(landmarks_collect(g,2)<0);
    char error[160];assert(mod_load_file(r,"examples/mods/moon-garden/mod.mc",error));
    assert(r->object_count==1&&r->lore_count==1&&r->quest_count==1&&r->spell_count==1);
    int stock=g->object_count;mod_apply(r,g);assert(g->object_count==stock+1);
    g->hero.body.pos=V3(8,0,8);assert(mod_find_lore(r,g,2)!=NULL);assert(mod_find_lore(r,g,2)==NULL);
    int coins=g->hero.coins;mod_step(r,g);assert(g->hero.coins==coins+3);mod_step(r,g);assert(g->hero.coins==coins+3);
    Settings config,read;settings_defaults(&config);config.language=1;config.hud=3;
    assert(settings_write(&config,"build/test-settings.cfg")&&settings_read(&read,"build/test-settings.cfg"));
    assert(read.language==1&&read.hud==3);remove("build/test-settings.cfg");
    assert(!strcmp(tanuki_localize("New Game",true),"Novo jogo"));
    free(r);free(t);free(g);puts("Landmark restoration, collectible lore, modular ModC and settings passed.");
}
