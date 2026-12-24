#include "../Tanuki/hero_models.h"
#include "../Tanuki/rivals.h"
#include "../Tanuki/sculpts.h"
#include "../Tanuki/encounters.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

static float min_y(const Mesh *m){float y=1e6f;for(size_t i=0;i<m->count;i++)y=fminf(y,m->v[i].position.y);return y;}
int main(void){
    const MarginFolk roles[]={FOLK_GAMA,FOLK_KON,FOLK_FUKURO,FOLK_DARUMA};
    ModelRoot root={V3(0,0,0),0,1};Mesh npc={0},boss={0};
    assert(hero_models_init());
    for(unsigned i=0;i<4;i++){
        Creature c={.species=RIVAL_GAMA+i,.alive=true,.hp=100,.max_hp=100};
        FoePose pose=FoePose_rest();pose.clock=1;pose.emerge=1;
        model_margin_folk_pose(&npc,root,roles[i],1,0,true);
        rival_model_pose(&boss,&c,root,pose,true);
        assert(npc.count==boss.count&&npc.count>1000&&!boss.failed);
        for(size_t j=0;j<npc.count;j++){
            Vertex a=npc.v[j],b=boss.v[j];
            assert(isfinite(b.position.x)&&isfinite(b.position.y)&&isfinite(b.position.z));
            assert(a.color.r==b.color.r&&a.color.g==b.color.g&&a.color.b==b.color.b);
        }
        if(i==2)assert(min_y(&boss)-min_y(&npc)>.3f); /* the entire stump and body hover */
        Vec3 old=boss.v[boss.count/2].position;size_t sample=boss.count/2;mesh_clear(&boss);pose.crouch=.8f;
        rival_model_pose(&boss,&c,root,pose,true);
        assert(vlen(vsub(old,boss.v[sample].position))>.001f);
        printf("Shared %u: %zu vertices; pose transform and materials verified.\n",i,npc.count);
        mesh_clear(&npc);mesh_clear(&boss);
    }
    Game *g=calloc(1,sizeof(*g));Terrain *t=malloc(sizeof(*t));assert(g&&t);
    game_init(g,t,37,TANUKI,ARENA);trial_mesh(&npc,g);
    assert(npc.count>10000&&!npc.failed);
    size_t lamps=0;float top=0;for(size_t j=0;j<npc.count;j++){Vertex v=npc.v[j];lamps+=v.surface[2]>120;top=fmaxf(top,v.position.y-terrain_height(t,v.position.x,v.position.z));}
    assert(lamps>100&&top>3.5f);
    printf("Dojo sculpted gates and lamps: %zu emissive vertices, %.2fm height.\n",lamps,top);
    mesh_free(&npc);mesh_free(&boss);free(g);free(t);hero_models_destroy();game_sculpt_destroy();
}
