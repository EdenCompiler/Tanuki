#include "../Tanuki/mod_api.h"
#include "../Tanuki/mod_world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define rmdir _rmdir
#else
#include <unistd.h>
#endif
static void cleanup(void){
    remove("build/mod-portable-test/living-garden/source.tanukimod");remove("build/mod-portable-test/living-garden/mod.mc");
    rmdir("build/mod-portable-test/living-garden");rmdir("build/mod-portable-test");remove("build/garden-roundtrip.tanukimod");
}
int main(void){
    cleanup();char err[160]={0};
    ModRegistry*r=calloc(1,sizeof*r),*import=calloc(1,sizeof*import),*loaded=calloc(1,sizeof*loaded);
    Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(r&&import&&loaded&&g&&t);
    assert(mod_load_file(r,"examples/mods/living-garden/mod.mc",err));assert(r->events.count==3);
    assert(mod_pack_portable("examples/mods/living-garden/mod.mc","build/garden-roundtrip.tanukimod",err));
    FILE*f=fopen("build/garden-roundtrip.tanukimod","rb");assert(f);fseek(f,0,SEEK_END);size_t n=(size_t)ftell(f);rewind(f);
    unsigned char*b=malloc(n);assert(b&&fread(b,1,n,f)==n);fclose(f);
    assert(!memcmp(b,"TANUKIMC",8)&&b[12]==3);
    b[n-1]^=1;assert(!mod_import_portable(import,"build/mod-portable-test",b,n,err)&&!import->count);b[n-1]^=1;
    assert(!mod_import_portable(import,"build/mod-portable-test",b,n-1,err)&&!import->count);
    assert(mod_load_file(import,"build/garden-roundtrip.tanukimod",err));assert(import->events.count==3);
    memset(import,0,sizeof*import);
    assert(mod_import_portable(import,"build/mod-portable-test",b,n,err));assert(import->events.count==3&&import->object_count==1);
    assert(!mod_import_portable(import,"build/mod-portable-test",b,n,err)&&import->count==1);
    mod_discover(loaded,"build/mod-portable-test");assert(loaded->count==1&&loaded->events.count==3);
    assert(!strcmp(mod_ext_translate(&loaded->extension,mod_active_mask(loaded),"pt-br","Living Garden"),"Jardim Vivo"));
    game_init(g,t,0,TANUKI,STORY);mod_apply(loaded,g);
    ModWorldEntity lantern;assert(mod_world_entity(g,"living-garden.lantern",&lantern));int coins=g->hero.coins;
    mod_step(loaded,g);float v=0;assert(mod_world_flag(g,"living-garden","awakened",&v)&&v==1);
    g->hero.body.pos=V3(4,0,8);g->deeds.drums++;mod_step(loaded,g);
    assert(g->hero.coins==coins+3);assert(mod_event_state_get(&g->mod_event_state,"living-garden","visited",&v)&&v==1);
    assert(mod_world_query(g,"living-garden","living-garden.lantern","radiance",&v)&&v==1);
    g->deeds.drums++;mod_step(loaded,g);assert(g->hero.coins==coins+3);
    assert(game_save(g,"build/garden-roundtrip-save.dat"));memset(g,0,sizeof*g);assert(game_load(g,t,"build/garden-roundtrip-save.dat"));remove("build/garden-roundtrip-save.dat");
    g->time+=3;g->deeds.drums++;mod_step(loaded,g);assert(g->hero.coins==coins+6);
    assert(mod_world_flag(g,"living-garden","awakened",&v)&&v==1);
    free(b);free(r);free(import);free(loaded);free(g);free(t);cleanup();
    puts("ModC portable multi-file archive, corruption rejection, native install/reload, event-driven lantern and save persistence passed.");return 0;
}
