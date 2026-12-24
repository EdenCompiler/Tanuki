#include "../Tanuki/model_military.h"
#include "../Tanuki/community.h"
#include "../Tanuki/actor_pose.h"
#include "../Leaf/mesh_bank.h"
#include "../Leaf/shapes.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* R39 living-world.lisp border-soldier-parts samples. In every phase,
 * measure independent X/Z placement, facing, gait and swing and ensure
 * visual formations never add active world entities. */
static void nearf(float a,float b){assert(fabsf(a-b)<.001f);}
static void finite_mesh(const Mesh *m){
    assert(m->count&&!m->failed&&m->count%3==0);
    for(size_t i=0;i<m->count;i++){
        Vec3 p=m->v[i].position,n=m->v[i].normal;
        assert(isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z)&&isfinite(n.x)&&isfinite(n.y)&&isfinite(n.z));
    }
}
int main(void){
    assert(leaf_reference_open("assets/reference-sculpts.lmf6"));
    leaf_unit_mesh_economy(true);
    Game *g=calloc(1,sizeof *g);Terrain *terrain=calloc(1,sizeof *terrain);assert(g&&terrain);
    g->terrain=terrain;g->mode=STORY;
    Mesh m={0};int turns=0;
    for(int f=0;f<BORDER_FRONT_COUNT;f++){
        int a,h;community_front_towns(f,&a,&h);
        for(int phase=0;phase<4;phase++){
            g->polity.fronts[f].phase=phase;
            g->towns[a].army=2;g->towns[h].army=4;
            for(int time=0;time<8;time++){
                g->time=time*.37f;
                MilitaryCampFigure figures[6];
                size_t n=military_camp_figures(g,f,figures);
                assert(n==(phase==FRONT_WITHDRAWAL?0u:5u));
                Vec3 camp=community_front_position(g,f);
                for(size_t j=0;j<n;j++){
                    int side=j<2?-1:1,i=j<2?(int)j:(int)j-2;
                    MilitaryCampFigure q=figures[j];
                    assert(q.town==(side<0?a:h));
                    nearf(q.root.origin.x,camp.x+side*(3.4f+.45f*sinf(g->time+i)));
                    nearf(q.root.origin.z,camp.z+i*1.1f-1);
                    nearf(q.root.origin.y,terrain_height(terrain,q.root.origin.x,q.root.origin.z));
                    nearf(q.root.yaw,-side*.5f*LEAF_PI);
                    nearf(q.walk,.2f*sinf(3*g->time));
                    nearf(q.swing,phase==FRONT_SKIRMISH?fmaxf(0,sinf(g->time+i)):0);
                }
                assert(g->creature_count==0);
                turns++;
            }
        }
        g->polity.fronts[f].phase=FRONT_WITHDRAWAL;
        mesh_clear(&m);model_military_camp(&m,g,f,community_front_position(g,f));finite_mesh(&m);
        size_t empty=m.count;
        unsigned luminous=0;for(size_t i=0;i<m.count;i++)luminous+=m.v[i].surface[2]>0;
        assert(luminous);
        g->polity.fronts[f].phase=FRONT_SKIRMISH;
        mesh_clear(&m);model_military_camp(&m,g,f,community_front_position(g,f));finite_mesh(&m);
        assert(m.count>empty&&g->creature_count==0);
    }
    unsigned variants=0;
    ModelRoot root={V3(0,0,0),0,1};
    for(int town=0;town<TOWN_COUNT;town++){
        size_t plain=0,with_armor=0,with_weapon=0;
        for(unsigned e=0;e<4;e++){
            mesh_clear(&m);
            model_military_soldier(&m,root,town,town_defs[town].human,e&1,e&2,.13f,.7f,true);
            finite_mesh(&m);
            if(e==0)plain=m.count;else if(e==1){with_armor=m.count;assert(with_armor>plain);}
            else if(e==2){with_weapon=m.count;assert(with_weapon>plain);}
            else assert(m.count>with_weapon&&m.count>with_armor);
            variants++;
        }
    }
    /* The source's 1/128-radian remote pose sharing keeps transforms,
       equipped silhouettes and materials independent of the cached root. */
    Mesh expected={0};
    for(int town=0;town<TOWN_COUNT;town++){
        ModelRoot pose={{3,1,-5},.53f,1};
        float gait=.137f,q=lrintf(gait*128)/128.f;
        mesh_clear(&expected);mesh_clear(&m);
        model_military_soldier(&expected,pose,town,town_defs[town].human,true,true,q,0,true);
        model_military_soldier_shared(&m,pose,town,town_defs[town].human,true,true,gait,true);
        assert(expected.count==m.count);
        for(size_t k=0;k<m.count;k++)assert(vlen(vsub(m.v[k].position,expected.v[k].position))<.001f);
        mesh_clear(&m);model_military_soldier_shared(&m,pose,town,town_defs[town].human,true,true,gait,true);
        assert(expected.count==m.count);
    }
    mesh_free(&expected);
    model_military_cache_destroy();
    nearf(military_walk_angle(2.4f,36,false),.28f*sinf(2.4f*8+36));
    nearf(military_walk_angle(2.4f,36,true),0);
    printf("%d source border formation samples; %u visible roster equipment variants; finite camp and connected pose meshes.\n",turns,variants);
    mesh_free(&m);leaf_reference_close();free(g);free(terrain);return 0;
}
