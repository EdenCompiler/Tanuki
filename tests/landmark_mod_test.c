#include "../Tanuki/landmarks.h"
#include "../Tanuki/mod_api.h"
#include "../Tanuki/settings.h"
#include "../Tanuki/localization.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/objects.h"
#include "fixtures/object_reference_v103.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static void canonical_objects(Game *g,Terrain *t){
    game_init(g,t,0,TANUKI,STORY);
    unsigned matched=0;float worst=0;
    for(unsigned i=0;i<sizeof source_objects_v103/sizeof *source_objects_v103;i++){
        SourceObjectRef r=source_objects_v103[i];Vec3 pos=V3(r.x,r.y,r.z);bool found=false;
        if(r.kind==255){
            for(int j=0;j<g->creature_count;j++){
                Creature *c=&g->creatures[j];
                if(c->species==WISP&&c->shrine==r.shrine&&xzdist(c->body.pos,pos)<.001f){
                    assert(!c->hostile&&c->harmony==0);found=true;worst=fmaxf(worst,fabsf(c->body.pos.y-r.y));break;
                }
            }
        }else for(int j=0;j<g->object_count;j++){
            WorldObject *o=&g->objects[j];
            if((int)o->kind==r.kind&&o->shrine==r.shrine&&(o->role==SHRINE_PLINTH)==(bool)r.plinth&&xzdist(o->body.pos,pos)<.001f){
                found=true;float delta=vlen(vsub(o->body.pos,pos));if(delta>.002f)fprintf(stderr,"Y gap %u kind %d expected %.6f actual %.6f\n",i,r.kind,r.y,o->body.pos.y);worst=fmaxf(worst,delta);
                if(!r.shrine&&o->movable){Quat q=g->object_rotation[j];assert(fabsf(q.y*sinf(r.yaw*.5f)+q.w*cosf(r.yaw*.5f))>.99999f);}
                break;
            }
        }
        if(!found)fprintf(stderr,"Source object missing %u type %d shrine %d (%.4f, %.4f)\n",i,r.kind,r.shrine,r.x,r.z);
        assert(found);matched++;
    }
    assert(worst<.12f); /* Two original court samples differ by ~11 cm in native terrain. */
    /* The opening architecture lamps must not be spellable targets. */
    for(int i=0;i<g->object_count;i++){
        WorldObject *o=&g->objects[i];
        assert(!(o->kind==OBJECT_LANTERN&&xzdist(o->body.pos,V3(0,0,8))<20));
    }
    WorldObject *tree=objects_nearest(g,OBJECT_WITHERED,500);
    assert(tree&&tree->growth==0);
    g->hero.body.pos=tree->body.pos;g->hero.rank=3;g->hero.ink=g->hero.max_ink=10;
    Spell spell;SpellError err;assert(spell_compile(MANDALA,"inscribe BloomTree\ngrowth of nearest-tree becomes 1",&spell,&err));
    int xp=g->hero.xp;
    assert(spell_cast(g,&spell,&err)&&tree->growth==1&&g->hero.xp>xp);
    printf("Original %u core shrine/body/tree references, max position error %.6fm; real tree spell applied.\n",matched,worst);
}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=malloc(sizeof *t);ModRegistry *r=calloc(1,sizeof *r);
    assert(g&&t&&r);canonical_objects(g,t);game_init(g,t,12345678,TANUKI,STORY);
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
