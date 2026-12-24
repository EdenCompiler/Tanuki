#include "rivals.h"
#include "hero_models.h"
#include "../Leaf/surface.h"
#include "../Leaf/fxgeo.h"
bool rival_species(Species s){return s>=RIVAL_GAMA&&s<=RIVAL_DARUMA;}
RivalMove rival_move(AttackKind k){
    switch(k){
    case ATTACK_CHARGE:return (RivalMove){3,11,.60f,.45f,.80f,.65f};
    case ATTACK_LEAP:return (RivalMove){0,10,.90f,.50f,1,.55f};
    case ATTACK_SWEEP:return (RivalMove){0,4.2f,.60f,.40f,.90f,.70f};
    case ATTACK_FAN:return (RivalMove){4,22,.70f,.10f,1.10f,.80f};
    case ATTACK_NOVA:return (RivalMove){0,7,1,.20f,1.20f,0};
    case ATTACK_RAIN:return (RivalMove){2,18,.95f,.55f,1,.55f};
    case ATTACK_BLINK:return (RivalMove){5,22,.50f,.12f,.35f,.60f};
    default:return (RivalMove){0,0,.7f,.4f,.9f,.65f};
    }
}
float rival_lunge(Species s){const float v[]={16,17,12,13};return rival_species(s)?v[s-RIVAL_GAMA]:0;}
float rival_keep(Species s){const float v[]={3.5f,6,9,4};return rival_species(s)?v[s-RIVAL_GAMA]:0;}
Color rival_hue(Species s){const Color v[]={{.48f,.83f,.48f,1},{1,.52f,.20f,1},{.62f,.77f,1,1},{.91f,.31f,.43f,1}};return rival_species(s)?v[s-RIVAL_GAMA]:v[0];}
Vec3 rival_rain_spot(const Creature *c,unsigned i){
    if(!i)return c->tele_origin;
    float a=LEAF_TAU*leaf_unit(leaf_hash2((int32_t)c->seed,3+7*i+c->attack_index));
    return vadd(c->tele_origin,V3(1.7f*cosf(a),0,1.7f*sinf(a)));
}
Vec3 rival_ring_clamp(Vec3 p,float margin){
    float d=hypotf(p.x,p.z),r=15-margin;
    if(d>r){p.x*=r/d;p.z*=r/d;}
    return p;
}
bool rival_kinematic(const Game *g,const Creature *c){
    if(!rival_species(c->species)||c->attack>=0)return false;
    const RivalStrike *s=&g->rival_strikes[c-g->creatures];
    return s->seed==c->seed&&s->active&&(c->attack_kind==ATTACK_LEAP||c->attack_kind==ATTACK_CHARGE);
}
void rival_strike_visual(Mesh *m,const Game *g,const Creature *c){
    if(!rival_species(c->species))return;
    const RivalStrike *s=&g->rival_strikes[c-g->creatures];
    if(!s->active||s->seed!=c->seed||c->attack>=0)return;
    Color hue=rival_hue(c->species);
    if(c->attack_kind==ATTACK_RAIN){
        for(unsigned i=0;i<s->pulses;i++){
            float age=s->elapsed-.14f*(i+1);
            if(age<0||age>.50f)continue;
            float fade=1-age/.50f;
            Vec3 p=rival_rain_spot(c,i);p.y=terrain_height(g->terrain,p.x,p.z)+.06f;
            Color halo=hue;halo.a=.18f*fade;
            leaf_fx_ring(m,p,1.7f,.12f,age,halo);
            for(int j=0;j<4;j++){
                float a=LEAF_TAU*j/4+.65f*age;
                Vec3 from=vadd(p,V3(.55f*cosf(a),0,.55f*sinf(a)));
                Vec3 to=vadd(p,V3(.17f*cosf(a),3.7f*fade,.17f*sinf(a)));
                Color light=hue;light.a=.72f*fade;mesh_tube(m,from,to,.11f,.025f,8,light);
            }
        }
    }else if(c->attack_kind==ATTACK_SWEEP||c->attack_kind==ATTACK_NOVA){
        Vec3 p=c->tele_origin;p.y=terrain_height(g->terrain,p.x,p.z)+.12f;
        float r=(c->attack_kind==ATTACK_NOVA?6:2.9f)*smoothstep(0,.2f,s->elapsed);
        hue.a=.65f*(1-clampf(s->elapsed/rival_move(c->attack_kind).strike,0,1));
        leaf_fx_ring(m,p,fmaxf(.2f,r),.17f,0,hue);
    }
}

/* Shared authored model, combat wrapper only: source rivals.lisp. */
void rival_model_pose(Mesh *m,const Creature *c,ModelRoot root,FoePose pose,bool lite){
    const MarginFolk roles[]={FOLK_GAMA,FOLK_KON,FOLK_FUKURO,FOLK_DARUMA};
    if(!rival_species(c->species))return;
    size_t start=m->count;
    model_margin_folk_pose(m,root,roles[c->species-RIVAL_GAMA],pose.clock,0,lite);
    float lean=.2f*pose.crouch-.55f*pose.lunge+.1f*pose.recover;
    float wobble=.2f*pose.stun*sinf(pose.clock*14);
    float lift=c->species==RIVAL_FUKURO?.45f+.12f*sinf(pose.clock*2.4f):0;
    lift+=.09f*fabsf(sinf(pose.clock*9))*pose.walk;
    Quat spin=quat_compose(quat_axis(V3(1,0,0),lean),quat_axis(V3(0,0,1),wobble));
    Mat4 local=transform_matrix((Transform){V3(0,lift*root.scale,0),V3(1,1,1),spin});
    for(size_t i=start;i<m->count;i++){
        Vertex *v=&m->v[i];Vec3 p=rotate_y(vsub(v->position,root.origin),-root.yaw),n=rotate_y(v->normal,-root.yaw);
        Vec3 q=V3(local.m[0]*p.x+local.m[4]*p.y+local.m[8]*p.z,local.m[1]*p.x+local.m[5]*p.y+local.m[9]*p.z,local.m[2]*p.x+local.m[6]*p.y+local.m[10]*p.z);
        Vec3 nn=V3(local.m[0]*n.x+local.m[4]*n.y+local.m[8]*n.z,local.m[1]*n.x+local.m[5]*n.y+local.m[9]*n.z,local.m[2]*n.x+local.m[6]*n.y+local.m[10]*n.z);
        v->position=vadd(root.origin,rotate_y(vadd(q,V3(0,lift*root.scale,0)),root.yaw));
        v->normal=vunit(rotate_y(nn,root.yaw));
    }
    foe_root_deform(m,start,root,pose);
}
void rival_tell_mesh(Mesh *m,const Game *g,const Creature *c,FoePose pose){
    if(!rival_species(c->species)||!c->alive)return;
    float height=c->species==RIVAL_GAMA?1.5f:c->species==RIVAL_DARUMA?2.0f:2.3f;
    Color hue=rival_hue(c->species);
    Vec3 p=c->body.pos;p.y=terrain_height(g->terrain,p.x,p.z)+.09f;
    hue.a=.72f+.25f*pose.crouch;
    size_t start=m->count;
    leaf_fx_ring(m,p,.4f+.5f*height,.10f,0,hue);
    if(pose.crouch>.03f){
        Vec3 orb=vadd(c->body.pos,V3(0,height+.5f+.2f*pose.crouch,0));float size=.55f*pose.crouch;
        mesh_ellipsoid(m,orb,V3(size,size,size),0,16,8,hue);
    }
    if(pose.stun>.5f)for(int i=0;i<3;i++){
        float a=5*pose.clock+i*LEAF_TAU/3;
        mesh_ellipsoid(m,vadd(c->body.pos,V3(.6f*cosf(a),height+.35f,.6f*sinf(a))),V3(.08f,.08f,.08f),0,10,5,RGB(1,.78f,.35f));
    }
    LeafSurface mat=*leaf_surface_preset("glow");mat.emission=.8f;
    mesh_surface_range(m,start,&mat,false);mesh_retain_color(m,start,1);
}
