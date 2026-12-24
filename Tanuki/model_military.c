#include "model_military.h"
#include "actor_pose.h"
#include "community.h"
#include "models.h"
#include "sculpts.h"
#include "../Leaf/shapes.h"
#include "../Leaf/surface.h"
#include "../Leaf/mesh_bank.h"

/* Source military-soldier-rig: parent joints rotate their descendants,
 * but never inherit a mesh's nonuniform scale. All geometry is fictional
 * display art, purely isolated from simulation/collision. */
typedef struct {Vec3 at; Quat rot;} Joint;
static Mesh faces[2];
static const Joint identity={{0,0,0},{0,0,0,1}};
static Quat qmul(Quat a,Quat b){
    return (Quat){a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
                  a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
                  a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
                  a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
static Vec3 qrotate(Quat q,Vec3 p) {
    Vec3 u=V3(q.x,q.y,q.z),t=vmul(vcross(u,p),2);
    return vadd(p,vadd(vmul(t,q.w),vcross(u,t)));
}
static Joint joint(Joint p,Vec3 at,Vec3 angle){
    Quat q=qmul(quat_axis(V3(0,1,0),angle.y),qmul(quat_axis(V3(1,0,0),angle.x),quat_axis(V3(0,0,1),angle.z)));
    return (Joint){vadd(p.at,qrotate(p.rot,at)),qmul(p.rot,q)};
}
static Color tunic(int town){
    Biome theme=town>=0&&town<TOWN_COUNT?town_defs[town].biome:MEADOW;
    return theme==ORCHARD?RGB(.52f,.25f,.37f):theme==STEPPE?RGB(.70f,.31f,.17f):
           theme==SNOW?RGB(.67f,.80f,.87f):RGB(.19f,.37f,.36f);
}
static void part(Mesh *m,ModelRoot r,Joint parent,const Mesh *shape,Vec3 at,Vec3 angle,
                 Vec3 scale,Color color,const char *surface,float emission){
    if(!shape)return;
    Joint p=joint(parent,at,angle);
    Transform t={model_point(r,p.at),vmul(scale,r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),p.rot)};
    size_t first=m->count;
    mesh_append_pose(m,shape,t,color);
    const LeafSurface *preset=leaf_surface_preset(surface);
    if(preset){LeafSurface material=*preset;material.emission=emission;mesh_surface_range(m,first,&material,false);}
}
static void limb(Mesh *m,ModelRoot r,Joint a,Joint b,float ra,float rb,Color color,const char *surface,bool lite){
    size_t first=m->count;
    if(lite){
        mesh_tube(m,a.at,b.at,ra,rb,6,color);
        for(size_t i=first;i<m->count;i++){
            m->v[i].position=model_point(r,m->v[i].position);
            m->v[i].normal=rotate_y(m->v[i].normal,r.yaw);
        }
    }
    else if(!leaf_append_joint_limb(m,r,a.at,b.at,ra,rb,true,color))model_bone(m,r,a.at,b.at,ra,rb,color);
    mesh_surface_range(m,first,leaf_surface_preset(surface),false);
}
#define Z V3(0,0,0)
#define UNIT(k,j,a,q,s,c,mat) part(m,r,j,leaf_unit_mesh_cached(k),a,q,s,c,mat,0)
float military_walk_angle(float clock,uint32_t id,bool striking){
    return striking?0:.28f*sinf(clock*8.f+(float)id);
}
void model_military_soldier(Mesh *m,ModelRoot r,int town,bool human,bool armored,
                            bool armed,float walk,float swing,bool lite){
    if(town<0||town>=TOWN_COUNT)return;
    Color cloth=tunic(town),metal=RGB(.46f,.50f,.49f),skin=human?RGB(.79f,.64f,.48f):RGB(.69f,.42f,.23f),
          wood=RGB(.45f,.24f,.13f),gold=RGB(1,.78f,.35f),bronze=RGB(.65f,.51f,.30f);
    Joint hips=joint(identity,V3(0,.83f,0),V3(0,0,.03f*walk));
    UNIT("egg",hips,V3(0,.23f,0),Z,V3(.24f,.31f,.15f),cloth,"cloth");
    if(armored){
        UNIT("egg",hips,V3(0,.25f,.08f),Z,V3(.257f,.25f,.12f),metal,"iron");
        for(int i=0;i<3;i++)UNIT("box",hips,V3(0,-.27f-i*.095f,.166f),Z,V3(.18f,.033f,.023f),RGB(.64f,.58f,.42f),"bronze");
    }
    UNIT("box",hips,V3(0,.03f,0),Z,V3(.24f,.047f,.153f),wood,"timber");
    Joint head=joint(hips,V3(0,.58f,.015f),Z);
    if(human)part(m,r,head,game_sculpt_mesh(SC_HUMAN_HEAD,lite),Z,Z,V3(.85f,.85f,.85f),RGB(1,1,1),"matte",0);
    else {
        /* The original R39 head is already distributed in the reference mesh bank. */
        Mesh *fox=&faces[lite?1:0];
        if(!fox->count)leaf_reference_mesh(lite?"NPC-HEAD-FOX-LOW":"NPC-HEAD-FOX",fox);
        if(fox->count)part(m,r,head,fox,Z,Z,V3(.85f,.85f,.85f),RGB(1,1,1),"matte",0);
        else {
            ModelRoot face={model_point(r,head.at),r.yaw,.51f*r.scale};
            if(!model_fox_head(m,face,skin,true))UNIT("egg",head,Z,Z,V3(.19f,.19f,.18f),skin,"matte");
        }
    }
    for(int s=-1;s<=1;s+=2)UNIT("egg",head,V3(s*.071f,.026f,.154f),Z,V3(.017f,.022f,.014f),RGB(.12f,.08f,.05f),"matte");
    if(armored){
        UNIT("dome",head,V3(0,.12f,-.008f),Z,V3(.20f,.15f,.20f),metal,"iron");
        UNIT("torus",head,V3(0,.124f,0),Z,V3(.20f,.025f,.19f),bronze,"bronze");
    }
    for(int s=-1;s<=1;s+=2){
        bool right=s<0;
        Joint shoulder=joint(hips,V3(s*.25f,.41f,0),V3(right?-1.35f*swing:-.20f,0,-s*.19f));
        Joint elbow=joint(shoulder,V3(0,-.23f,.04f),V3(right?-.35f+.70f*swing:-.65f,0,0));
        Joint hand=joint(elbow,V3(0,-.21f,.04f),Z);
        limb(m,r,shoulder,elbow,.075f,.057f,cloth,"cloth",lite);
        limb(m,r,elbow,hand,.055f,.044f,skin,"matte",lite);
        UNIT("egg",hand,Z,Z,V3(.059f,.075f,.045f),skin,"matte");
        if(armored)UNIT("egg",shoulder,Z,Z,V3(.12f,.10f,.11f),metal,"iron");
        if(!right){
            if(armed){
                UNIT("disc",hand,V3(0,.025f,.12f),V3(LEAF_PI/2,0,0),V3(.225f,.08f,.30f),cloth,"timber");
                UNIT("sphere",hand,V3(0,.025f,.155f),Z,V3(.064f,.064f,.041f),metal,"iron");
            }
            if(armored)UNIT("torus",hand,V3(0,.025f,.13f),V3(LEAF_PI/2,0,0),V3(.22f,.028f,.29f),metal,"iron");
        }else if(armed){
            Joint grip=joint(hand,V3(0,0,.025f),V3(0,0,-.22f));
            switch(town){
            case 5:
                UNIT("cylinder",grip,V3(0,-.10f,0),Z,V3(.034f,.22f,.034f),wood,"matte");
                UNIT("box",grip,V3(0,.14f,0),Z,V3(.15f,.028f,.033f),gold,"bronze");
                UNIT("box",grip,V3(0,.49f,0),Z,V3(.066f,.34f,.016f),metal,"iron");
                UNIT("cone",grip,V3(0,.83f,0),Z,V3(.069f,.15f,.018f),metal,"iron");break;
            case 2:
                UNIT("cylinder",grip,V3(0,-.22f,0),Z,V3(.031f,.82f,.031f),wood,"timber");
                UNIT("frustum",grip,V3(.075f,.57f,0),V3(0,0,-LEAF_PI/2),V3(.15f,.22f,.042f),metal,"iron");break;
            default:
                UNIT("cylinder",grip,V3(0,-.47f,0),Z,V3(.025f,1.27f,.025f),wood,"timber");
                UNIT("cone",grip,V3(0,.80f,0),Z,V3(.072f,.31f,.044f),metal,"iron");break;
            }
        }
        Joint hip=joint(hips,V3(s*.13f,-.06f,0),V3(s*walk,0,0));
        Joint knee=joint(hip,V3(0,-.34f,0),V3(-.3f*fabsf(walk),0,0));
        Joint ankle=joint(knee,V3(0,-.33f,0),Z);
        limb(m,r,hip,knee,.095f,.068f,RGB(.24f,.22f,.21f),"cloth",lite);
        limb(m,r,knee,ankle,.068f,.056f,armored?metal:wood,"timber",lite);
        UNIT("egg",ankle,V3(0,-.045f,.065f),Z,V3(.089f,.065f,.139f),wood,"matte");
    }
}
/* Source shares remote, noncombat poses in 1/128-radian buckets.
 * Keep the native cache intentionally bounded on mobile: immutable local
 * poses retain independent root transform, skin, equipment and grounding. */
typedef struct {Mesh local;int town,bucket;unsigned flags;uint32_t stamp;} MilitaryPoseCache;
static MilitaryPoseCache military_cache[8];
static uint32_t cache_clock;
void model_military_cache_destroy(void){
    for(unsigned i=0;i<8;i++){mesh_free(&military_cache[i].local);military_cache[i]=(MilitaryPoseCache){0};}
    for(unsigned i=0;i<2;i++)mesh_free(&faces[i]);
    cache_clock=0;
}
void model_military_soldier_shared(Mesh *m,ModelRoot r,int town,bool human,bool armored,bool armed,float walk,bool lite){
    const int bucket=(int)lrintf(walk*128);
    const unsigned flags=(unsigned)human|((unsigned)armored<<1)|((unsigned)armed<<2)|
                         ((unsigned)lite<<3)|((unsigned)leaf_unit_mesh_economy_enabled()<<4);
    unsigned chosen=0;
    for(unsigned i=0;i<8;i++){
        MilitaryPoseCache *p=&military_cache[i];
        if(p->local.count&&p->town==town&&p->bucket==bucket&&p->flags==flags){chosen=i;goto reuse;}
        if(p->stamp<military_cache[chosen].stamp)chosen=i;
    }
    MilitaryPoseCache *p=&military_cache[chosen];
    mesh_clear(&p->local);
    model_military_soldier(&p->local,(ModelRoot){V3(0,0,0),0,1},town,human,armored,armed,bucket/128.f,0,lite);
    if(p->local.failed||!p->local.count){mesh_clear(&p->local);model_military_soldier(m,r,town,human,armored,armed,walk,0,lite);return;}
    p->town=town;p->bucket=bucket;p->flags=flags;
reuse:
    military_cache[chosen].stamp=++cache_clock;
    mesh_append_pose(m,&military_cache[chosen].local,
        (Transform){r.origin,V3(r.scale,r.scale,r.scale),quat_axis(V3(0,1,0),r.yaw)},RGB(1,1,1));
}
size_t military_camp_figures(const Game *g,int front,MilitaryCampFigure out[6]){
    if(!g||!out||front<0||front>=BORDER_FRONT_COUNT||
       g->polity.fronts[front].phase==FRONT_WITHDRAWAL)return 0;
    int town[2];community_front_towns(front,&town[0],&town[1]);
    Vec3 origin=community_front_position(g,front);
    bool active=g->polity.fronts[front].phase==FRONT_SKIRMISH;
    size_t n=0;
    for(int j=0;j<2;j++){
        int side=j?1:-1,v=town[j];
        if(v<0||v>=TOWN_COUNT)continue;
        for(int i=0;i<3&&i<g->towns[v].army;i++){
            Vec3 p=vadd(origin,V3(side*(3.4f+.45f*sinf(g->time+i)),0,i*1.1f-1.f));
            p.y=terrain_height(g->terrain,p.x,p.z);
            out[n++]=(MilitaryCampFigure){v,{p,-side*.5f*LEAF_PI,1},.2f*sinf(g->time*3),
                                      active?fmaxf(0,sinf(g->time+i)):0};
        }
    }
    return n;
}
void model_military_camp(Mesh *m,const Game *g,int front,Vec3 focus){
    if(front<0||front>=BORDER_FRONT_COUNT)return;
    ModelRoot r={community_front_position(g,front),0,1};
    Color cloth=RGB(.50f,.38f,.25f),wood=RGB(.39f,.25f,.15f),paper=RGB(.88f,.78f,.52f);
    UNIT("box",identity,V3(0,.04f,0),Z,V3(2.9f,.04f,2.2f),cloth,"cloth");
    for(int s=-1;s<=1;s+=2){
        UNIT("cylinder",identity,V3(s*2.1f,0,-.5f),Z,V3(.10f,2.38f,.10f),wood,"timber");
        UNIT("box",identity,V3(s*2.1f+.36f,2.19f,-.5f),Z,V3(.34f,.28f,.025f),
             s<0?RGB(.43f,.68f,.46f):RGB(.77f,.35f,.25f),"cloth");
    }
    UNIT("box",identity,V3(0,.60f,0),Z,V3(.95f,.10f,.65f),wood,"timber");
    UNIT("box",identity,V3(0,.72f,0),Z,V3(.63f,.012f,.39f),paper,"paper");
    Color lamp=g->polity.fronts[front].phase==FRONT_SKIRMISH?RGB(1,.32f,.19f):RGB(.90f,.82f,.45f);
    part(m,r,identity,leaf_unit_mesh_cached("egg"),V3(0,1.2f,0),Z,V3(.12f,.18f,.12f),lamp,"matte",.8f);
    MilitaryCampFigure figures[6];
    size_t count=military_camp_figures(g,front,figures);
    for(size_t i=0;i<count;i++){
        MilitaryCampFigure f=figures[i];size_t first=m->count;
        model_military_soldier(m,f.root,f.town,town_defs[f.town].human,true,true,f.walk,f.swing,
                               xzdist(focus,f.root.origin)>18.f||leaf_unit_mesh_economy_enabled());
        actor_ground_pose(m,first,f.root.origin,terrain_height,g->terrain);
    }
}
#undef UNIT
#undef Z
