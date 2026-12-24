#include "economy.h"
#include "resources.h"
#include "climate.h"
#include "community.h"
#include "gear.h"
#include "models.h"
#include "railway.h"
#include <stdio.h>

enum { PATCH_RADIUS=10, FOREST_TREES=8, QUARRY_ROCKS=6 };
static int kind(int i){return i%2;}
static int town(int i){return i/2;}
static bool world_mode(const Game *g){return g->mode==STORY||g->mode==SANDBOX;}
static Vec3 member(const Game *g,int i,int k){
    const ResourcePatch *p=&g->resources[i];
    int count=kind(i)==RESOURCE_TIMBER?FOREST_TREES:QUARRY_ROCKS;
    float angle=k*LEAF_TAU/count+.43f*(i%7),r=4.6f+1.6f*(k%2);
    Vec3 q=vadd(p->pos,V3(r*sinf(angle),0,r*cosf(angle)));
    q.y=terrain_height(g->terrain,q.x,q.z);return q;
}
static float member_stock(const ResourcePatch *p,int count,int k){
    return clampf(p->stock*count/(float)p->capacity-k,0,1);
}
void resources_init(Game *g){
    if(!world_mode(g))return;
    Railway railway={0};railway_generate(&railway,g->terrain);
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++){
        ResourcePatch *p=&g->resources[i];if(p->initialized)continue;
        Vec3 c=town_defs[town(i)].pos;float rotation=leaf_unit(leaf_hash2(g->seed,i))*LEAF_TAU;
        float best=1e9f;Vec3 pick={0};bool found=false;
        for(int ring=0;ring<4&&!found;ring++){
            for(int k=0;k<24;k++){
                float a=rotation+k*LEAF_TAU/24,r=82+ring*24;
                Vec3 q=vadd(c,V3(r*sinf(a),0,r*cosf(a)));
                q.y=terrain_height(g->terrain,q.x,q.z);
                if(q.y<WATER_LEVEL+.6f||railway_clearance(&railway,g,q.x,q.z,13))continue;
                bool clear=true;
                for(int j=0;j<g->building_count;j++){
                    const Building *b=&g->buildings[j];
                    if(xzdist(q,b->pos)<PATCH_RADIUS+.5f*hypotf(b->width,b->length)+3){clear=false;break;}
                }
                for(int j=0;j<i;j++)if(g->resources[j].initialized&&xzdist(q,g->resources[j].pos)<26)clear=false;
                if(!clear)continue;
                float variation=0;
                for(int j=0;j<8;j++){
                    float y=terrain_height(g->terrain,q.x+7*cosf(j*LEAF_TAU/8),q.z+7*sinf(j*LEAF_TAU/8));
                    if(y<WATER_LEVEL+.25f){clear=false;break;}
                    variation+=fabsf(y-q.y);
                }
                if(clear&&variation<best){best=variation;pick=q;found=true;}
            }
        }
        if(found){p->pos=pick;p->capacity=kind(i)==RESOURCE_TIMBER?96:360;p->stock=p->capacity;p->initialized=true;}
    }
}
static int harvest(Game *g,int i,int requested){
    ResourcePatch *p=&g->resources[i];if(!p->initialized)return 0;
    TownResearch *r=&g->polity.research[town(i)];
    uint8_t *warehouse=kind(i)==RESOURCE_TIMBER?&r->wood:&r->stone;
    int n=(int)fminf(p->stock,fminf(requested,250-*warehouse));
    if(n<=0)return 0;
    p->stock-=n;p->harvested=(uint16_t)fminf(65535,p->harvested+n);*warehouse+=n;
    return n;
}
void resources_town_tick(Game *g,int t){
    if(!world_mode(g)||t<0||t>=TOWN_COUNT)return;
    ResourcePatch *forest=&g->resources[2*t];Town *v=&g->towns[t];
    if(forest->initialized&&forest->stock<forest->capacity){
        Season season=season_at(g->time);
        int growth=season==SPRING?4:season==SUMMER?2:season==AUTUMN?2:1;
        forest->stock=(uint16_t)fminf(forest->capacity,forest->stock+growth);
    }
    /* Source civic-growth-step credits the aggregate wood/stone itself.
       Keep the physical patches available, but do not credit twice. */
    if(g->terrain->reference_grid||v->destroyed||!v->population||v->hunger>=CIVIC_FAMINE)return;
    /* The original Lisp production rate is a maximum, not an infinite
       faucet. Physical resources and free warehouse space limit the yield. */
    if(forest->stock>=12)harvest(g,2*t,(int)fminf(forest->stock-3,fmaxf(1,v->population/4)));
    harvest(g,2*t+1,(int)fmaxf(1,v->population/6));
}
float resources_food_capacity(const Game *g,int habitat){
    if(habitat<0||habitat>=HABITAT_COUNT)return 0;
    const Habitat *h=&g->ecology.habitats[habitat];float factor=1;
    for(int i=0;i<RESOURCE_PATCH_COUNT;i+=2){
        const ResourcePatch *p=&g->resources[i];if(!p->initialized)continue;
        float d=xzdist(h->center,p->pos),overlap=1-smoothstep(65,155,d);
        factor=fminf(factor,1-.50f*overlap*(1-p->stock/(float)p->capacity));
    }
    return h->food_cap*factor;
}
bool resources_clearance(const Game *g,float x,float z,float radius){
    if(!world_mode(g))return false;
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++){
        const ResourcePatch *p=&g->resources[i];
        if(p->initialized&&hypotf(p->pos.x-x,p->pos.z-z)<PATCH_RADIUS+radius)return true;
    }
    return false;
}
bool resources_blocks(const Game *g,Vec3 pos,float radius){
    if(!resources_clearance(g,pos.x,pos.z,radius))return false;
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++){
        const ResourcePatch *p=&g->resources[i];
        if(!p->initialized||xzdist(pos,p->pos)>PATCH_RADIUS+radius)continue;
        int n=kind(i)==RESOURCE_TIMBER?FOREST_TREES:QUARRY_ROCKS;
        for(int j=0;j<n;j++)if(member_stock(p,n,j)>.2f){
            Vec3 q=member(g,i,j);float r=kind(i)==RESOURCE_TIMBER?.45f:1.25f;
            if(pos.y<q.y+2.8f&&xzdist(pos,q)<r+radius)return true;
        }
    }
    return false;
}
void resources_field(Game *g,const Field *field){
    if(!world_mode(g)||!field->active||field->element!=FIRE||field->power<1)return;
    for(int i=0;i<RESOURCE_PATCH_COUNT;i+=2){
        ResourcePatch *p=&g->resources[i];
        if(!p->initialized||!p->stock||p->burn_ready>g->time||xzdist(field->pos,p->pos)>field->radius+8)continue;
        for(int k=0;k<FOREST_TREES;k++)if(member_stock(p,FOREST_TREES,k)>0&&field_contains_world(g,field,member(g,i,k))){
            int loss=(int)fminf(p->stock,12);
            p->stock-=loss;p->burn_ready=g->time+2;
            game_burst(g,p->pos,RGB(.78f,.42f,.17f),8);
            break;
        }
    }
}
int resources_near(const Game *g,float reach){
    int best=-1;
    if(!world_mode(g))return best;
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++){
        const ResourcePatch *p=&g->resources[i];
        if(!p->initialized)continue;
        float d=xzdist(g->hero.body.pos,p->pos);
        if(d<reach){reach=d;best=i;}
    }
    return best;
}
const char *resources_hint(const Game *g){
    int i=resources_near(g,4.5f);if(i<0)return NULL;
    const ResourcePatch *p=&g->resources[i];
    if(kind(i)==RESOURCE_STONE)return p->stock?"Quarry stone for settlement":"Inspect exhausted quarry";
    return p->stock>2?"Gather timber for settlement":"Replant grove (1 fiber)";
}
bool resources_interact(Game *g){
    int i=resources_near(g,4.5f);if(i<0)return false;
    ResourcePatch *p=&g->resources[i];int t=town(i);char msg[128];
    if(g->towns[t].destroyed){game_notice(g,"The settlement is abandoned.");return true;}
    if(kind(i)==RESOURCE_TIMBER&&p->stock<=2){
        if(g->hero.materials[BRIAR_FIBER]<1){game_notice(g,"A fiber cutting is needed to replant the grove.");return true;}
        g->hero.materials[BRIAR_FIBER]--;p->stock=(uint16_t)fminf(p->capacity,p->stock+3);
        game_notice(g,"A new sapling! The grove will recover with the seasons.");return true;
    }
    int amount=harvest(g,i,kind(i)==RESOURCE_TIMBER?12:18);
    if(amount==0){game_notice(g,p->stock?"The warehouse is full.":"This quarry is exhausted.");return true;}
    g->towns[t].trust++;
    snprintf(msg,sizeof msg,"%d %s delivered to %s. Trust +1.",amount,kind(i)==RESOURCE_TIMBER?"timber":"stone",town_defs[t].name);
    game_notice(g,msg);game_burst(g,p->pos,RGB(.73f,.62f,.38f),7);
    if(!p->stock)community_record(g,CIVIC_REPAIR,t,kind(i)==RESOURCE_TIMBER?"Local timber grove was depleted.":"Local stone quarry was exhausted.");
    return true;
}
bool resources_valid(const ResourcePatch *p){
    return !p->initialized||(p->capacity>0&&p->capacity<=360&&p->stock<=p->capacity&&
        isfinite(p->pos.x)&&isfinite(p->pos.y)&&isfinite(p->pos.z)&&isfinite(p->burn_ready));
}
/* Derived directly from the same tree and quarry stock that drives geometry.
   Camera proxies are independent of the renderer cache and update on harvest. */
void resources_camera_occluders(const Game *g,Vec3 focus,SceneryOccluders *out){
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++){
        const ResourcePatch *p=&g->resources[i];
        if(!p->initialized||xzdist(p->pos,focus)>30)continue;
        int n=kind(i)==RESOURCE_TIMBER?FOREST_TREES:QUARRY_ROCKS;
        for(int k=0;k<n&&out->count<SCENERY_OCCLUDER_LIMIT;k++){
            Vec3 q=member(g,i,k);float f=member_stock(p,n,k);
            if(f<=.05f)continue;
            SceneryOccluder proxy={0};
            if(kind(i)==RESOURCE_TIMBER){
                float s=.16f+.99f*f;
                proxy.min=vadd(q,V3(-1.55f*s,2.0f*s,-1.55f*s));
                proxy.max=vadd(q,V3(1.55f*s,4.55f*s,1.55f*s));
                proxy.base_min=vadd(q,V3(-.45f*s,0,-.45f*s));
                proxy.base_max=vadd(q,V3(.45f*s,2.85f*s,.45f*s));proxy.has_base=true;
            }else{
                proxy.min=vadd(q,V3(-1.35f,0,-1.25f));
                proxy.max=vadd(q,V3(1.35f,1.50f*f+.16f,1.25f));
            }
            out->boxes[out->count++]=proxy;
        }
    }
}
void resources_draw(Mesh *m,const Game *g,Vec3 focus,float range,bool low){
    for(int i=0;i<RESOURCE_PATCH_COUNT;i++){
        const ResourcePatch *p=&g->resources[i];if(!p->initialized||xzdist(p->pos,focus)>range+8)continue;
        int n=kind(i)==RESOURCE_TIMBER?FOREST_TREES:QUARRY_ROCKS;
        for(int k=0;k<n;k++){
            Vec3 q=member(g,i,k);float f=member_stock(p,n,k),yaw=i*.71f+k*2.4f;
            if(kind(i)==RESOURCE_TIMBER){
                if(f>.05f){
                    Biome biome=town_defs[town(i)].biome==SNOW?SNOW:ORCHARD;
                    model_tree(m,(ModelRoot){q,yaw,.16f+.99f*f},biome,(uint32_t)(g->seed+i*111+k),low?7:12);
                }else{
                    mesh_tube(m,q,vadd(q,V3(0,.33f,0)),.32f,.28f,10,RGB(.44f,.29f,.17f));
                    mesh_ellipsoid(m,vadd(q,V3(0,.33f,0)),V3(.28f,.045f,.28f),yaw,12,6,RGB(.76f,.59f,.34f));
                }
            }else if(f>.01f){
                mesh_beveled_box(m,vadd(q,V3(0,.56f*f,0)),V3(1.05f,.62f*f+.10f,.90f),.20f,yaw,RGB(.48f,.52f,.54f));
                mesh_beveled_box(m,vadd(q,V3(.32f,.96f*f,.18f)),V3(.53f,.40f*f+.08f,.48f),.12f,yaw+.6f,RGB(.62f,.66f,.65f));
            }else mesh_ellipsoid(m,vadd(q,V3(0,.035f,0)),V3(.86f,.055f,.75f),yaw,10,5,RGB(.39f,.35f,.30f));
        }
        /* Central work sign and visible output piles distinguish managed land. */
        Vec3 q=p->pos;mesh_tube(m,q,vadd(q,V3(0,1.3f,0)),.075f,.075f,8,RGB(.41f,.26f,.16f));
        mesh_beveled_box(m,vadd(q,V3(0,1.19f,0)),V3(.54f,.31f,.065f),.035f,0,kind(i)==RESOURCE_TIMBER?RGB(.39f,.64f,.32f):RGB(.56f,.60f,.67f));
        for(int j=0;j<3;j++){
            Vec3 a=vadd(q,V3(1.3f,.14f+j*.20f,-.65f)),b=vadd(a,V3(0,0,1.3f));
            if(kind(i)==RESOURCE_TIMBER)mesh_tube(m,a,b,.13f,.13f,9,RGB(.55f,.38f,.21f));
            else mesh_beveled_box(m,a,V3(.45f,.12f,.43f),.05f,.15f*j,RGB(.60f,.58f,.54f));
        }
    }
}
