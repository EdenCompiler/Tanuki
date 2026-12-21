#include "elemental.h"
#include "water_magic.h"
#include "objects.h"

float water_magic_height(const Terrain *t,float x,float z){
    return fmaxf(WATER_LEVEL,terrain_height(t,x,z));
}
bool water_source_near(const Game *g,Vec3 origin,float reach,Vec3 *source){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return false;
    float nearest=reach+.01f;Vec3 found={0};
    /* Deterministic concentric sampling, from the feet outward. Every point
       is tested against the actual water-bearing heightfield. */
    for(int ring=0;ring<=(int)ceilf(reach*2);ring++){
        float r=fminf(reach,ring*.5f);int n=ring?24:1;
        for(int k=0;k<n;k++){
            float a=k*LEAF_TAU/n;Vec3 p=vadd(origin,V3(r*cosf(a),0,r*sinf(a)));
            WaterSample s=water_sample(g->terrain,p.x,p.z);
            if(s.depth<.12f)continue;p.y=s.level;
            if(fabsf(origin.y-p.y)>3.5f||r>=nearest)continue;found=p;nearest=r;
        }
        if(nearest<=reach)break;
    }
    if(nearest>reach)return false;
    if(source)*source=found;return true;
}
float water_field_borrow(const Game *g,const Field *f){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return 0;
    float count=0,wet=0,depth=0;
    for(int z=-3;z<=3;z++)for(int x=-3;x<=3;x++){
        Vec3 p=V3(f->pos.x+x*f->radius/3,WATER_LEVEL,f->pos.z+z*f->radius/3);
        p.y=water_magic_height(g->terrain,p.x,p.z);if(!field_contains_world(g,f,p))continue;count++;
        WaterSample s=water_sample(g->terrain,p.x,p.z);
        if(s.depth>=.10f){wet++;depth+=fminf(1,s.depth);}
    }
    if(wet<1||count<1)return 0;
    return clampf(.60f+1.35f*wet/count+.45f*depth/wet,.60f,2.4f);
}
void water_field_react(Game *g,Field *f){
    if(f->element!=FIRE&&f->element!=COLD&&f->element!=CHARGE)return;
    float borrow=water_field_borrow(g,f);if(!borrow)return;
    float prior=g->field_dose_time[f-g->fields];
    field_deposit_matter(g,f,WATER,fminf(prior>0?prior:f->life,borrow));
}
bool water_ice_at(const Game *g,Vec3 point){
    if(point.y>WATER_LEVEL+.2f||terrain_height(g->terrain,point.x,point.z)>=WATER_LEVEL-.015f)return false;
    for(int i=0;i<MAX_DOSES;i++){
        const Dose *d=&g->doses[i];
        if(d->life>0&&d->element==ICE&&fabsf(d->pos.y-WATER_LEVEL)<.08f&&xzdist(d->pos,point)<d->radius)return true;
    }
    return false;
}
void water_magic_body(Game *g,Body *b,float dt){
    if(b->pos.y<=WATER_LEVEL+.08f&&b->velocity.y<=0&&water_ice_at(g,b->pos)){
        b->pos.y=WATER_LEVEL+.045f;b->velocity.y=0;b->grounded=true;return;
    }
    water_body_step(g->terrain,b,dt);
}
void water_wet_creature(Game *g,Creature *c){
    if(c->body.pos.y>WATER_LEVEL+.04f||water_ice_at(g,c->body.pos))return;
    if(!water_sample(g->terrain,c->body.pos.x,c->body.pos.z).wet)return;
    /* A wet environment is a continuing source, but a reaction happens only
       once per changed element, not a damage chain every frame. */
    if(c->element==NONE||c->element==FIRE||c->element==COLD||c->element==CHARGE)
        world_apply_element(g,c,WATER,1);
    elemental_refresh_wet(g,c);
}
