#include "matter_props.h"
#include "models.h"
#include "room_plan.h"
#include "../Leaf/organic.h"
#include "../Leaf/surface.h"
#include "../Leaf/animation.h"
#include "../Leaf/volume_fx.h"
#include <string.h>
static const MatterShape stone={.62f,.86f,2.6f,.65f,.22f,true,1.15f};
static const MatterShape crate={.72f,.94f,1.45f,1.20f,.15f,false,2.45f};
static const MatterShape barrel={.58f,1.10f,1.1f,.85f,.26f,false,2.10f};
static const MatterShape pot={.45f,.78f,.8f,.8f,.30f,false,.57f};
static const MatterShape arcane={.68f,1.10f,1.6f,.50f,.38f,true,1.25f};
static const MatterShape timber_log={.30f,.38f,1.1f,.85f,.20f,true,1.85f};
const MatterShape *matter_shape(ObjectKind k){
    switch(k){case OBJECT_STONE:return &stone;case OBJECT_CRATE:return &crate;
    case OBJECT_BARREL:return &barrel;case OBJECT_POT:return &pot;
    case OBJECT_ARCANE_STONE:return &arcane;case OBJECT_LOG:return &timber_log;default:return NULL;}
}
void matter_configure(WorldObject *o,ObjectKind kind,Vec3 p){
    const MatterShape *s=matter_shape(kind);
    *o=(WorldObject){.body={.pos=p,.gravity_scale=1,.grounded=true,.mass=s?s->mass:1,
        .radius=s?s->radius:.25f,.friction=s?s->friction:3},.kind=kind,.active=true,.movable=s!=NULL,.integrity=kind==OBJECT_POT?10:kind==OBJECT_BARREL?24:20};
}
static bool clear_ground(const Game *g,Vec3 p,float radius){
    if(p.y<.15f||opening_prop_blocks(g->terrain,p,radius+.3f))return false;
    if(hypotf(p.x,p.z)<60&&opening_walk_distance(p.x,p.z)<2.5f)return false;
    float dx=terrain_height(g->terrain,p.x+.5f,p.z)-terrain_height(g->terrain,p.x-.5f,p.z);
    float dz=terrain_height(g->terrain,p.x,p.z+.5f)-terrain_height(g->terrain,p.x,p.z-.5f);
    if(dx*dx+dz*dz>.055f)return false;
    for(int i=0;i<g->building_count;i++){
        const Building *b=&g->buildings[i];if(xzdist(p,b->pos)>15)continue;
        Vec3 q=room_local(b,p);
        if(fabsf(q.x)<b->width*.5f+radius+.6f&&fabsf(q.z)<b->length*.5f+radius+.6f)return false;
    }
    for(int i=0;i<g->object_count;i++)if(g->objects[i].active&&xzdist(g->objects[i].body.pos,p)<2.25f)return false;
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&xzdist(g->creatures[i].body.pos,p)<2.25f)return false;
    return true;
}
void matter_install_world(Game *g){
    static const struct {float x,z;ObjectKind kinds[2];} anchors[]={
        {0,5.1f,{OBJECT_CRATE,OBJECT_STONE}},{-73,-22,{OBJECT_STONE,OBJECT_BARREL}},
        {-235,-94,{OBJECT_STONE,OBJECT_CRATE}},{-296,-91,{OBJECT_CRATE,OBJECT_POT}},
        {-76,313,{OBJECT_STONE,OBJECT_BARREL}},{109,324,{OBJECT_STONE,OBJECT_STONE}},
        {304,95,{OBJECT_BARREL,OBJECT_CRATE}},{175,-298,{OBJECT_POT,OBJECT_BARREL}},
        {100,-350,{OBJECT_STONE,OBJECT_CRATE}}};
    if((!g->seed||g->terrain->reference_grid)&&(g->mode==STORY||g->mode==SANDBOX)){
        /* Original ordered search winners for the fixed authored world:
           retain the source anchor, radius step and angular step rather
           than baking objects or inventing another RNG sequence. */
        static const uint8_t radius_step[9][2]={{2,3},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0}};
        static const uint8_t angle_step[9][2]={{0,12},{0,4},{0,6},{1,8},{0,4},{0,3},{1,3},{0,4},{0,4}};
        for(unsigned a=0;a<9;a++)for(unsigned k=0;k<2;k++){
            if(g->object_count>=MAX_OBJECTS-8)return;
            unsigned ri=radius_step[a][k],ai=angle_step[a][k];
            /* 10m seed templates have different opening collision polygons
               from the authored 5m desktop terrain; both source placements
               are protected from seed variation. */
            if(a==0&&g->terrain->reference_grid&&g->terrain->reference_cells==360){
                ri=k?1:0;ai=k?4:11;
            }
            float d=5.5f+2*ri,angle=ai*LEAF_TAU/16;
            Vec3 p=V3(anchors[a].x+d*sinf(angle),0,anchors[a].z+d*cosf(angle));
            p.y=terrain_height(g->terrain,p.x,p.z);
            int n=g->object_count++;matter_configure(&g->objects[n],anchors[a].kinds[k],p);
            g->object_rotation[n]=quat_axis(V3(0,1,0),angle);
        }
        return;
    }
    bool replaced[MAX_OBJECTS]={0};
    for(unsigned a=0;a<sizeof anchors/sizeof anchors[0];a++)for(int k=0;k<2;k++){
        ObjectKind kind=anchors[a].kinds[k];const MatterShape *s=matter_shape(kind);bool found=false;
        for(float d=5.5f;d<=13.5f&&!found;d+=2)for(int j=0;j<16;j++){
            float angle=(j+k*3)*LEAF_TAU/16;
            Vec3 p=V3(anchors[a].x+d*sinf(angle),0,anchors[a].z+d*cosf(angle));
            p.y=terrain_height(g->terrain,p.x,p.z);
            if(!clear_ground(g,p,s->radius))continue;
            int n=-1;
            if(g->mode==STORY){
                /* The original C quest needs its reserved object slots.
                   Reuse mundane town prop slots, never shrine/quest props
                   or the authored opening glyphcraft practice objects. */
                float nearest=70;
                for(int q=0;q<g->object_count;q++){
                    WorldObject *o=&g->objects[q];float range=xzdist(o->body.pos,V3(anchors[a].x,0,anchors[a].z));
                    if(!replaced[q]&&o->active&&o->movable&&!o->shrine&&
                       (o->kind==OBJECT_STONE||o->kind==OBJECT_LOG)&&
                       hypotf(o->body.pos.x,o->body.pos.z)>70&&range<nearest){nearest=range;n=q;}
                }
                if(n<0)continue;
            }else{
                if(g->object_count>=MAX_OBJECTS-8)return;
                n=g->object_count++;
            }
            replaced[n]=true;matter_configure(&g->objects[n],kind,p);
            g->object_rotation[n]=quat_axis(V3(0,1,0),angle);
            found=true;break;
        }
    }
}
void matter_roll(Game *g,int i,Vec3 before){
    WorldObject *o=&g->objects[i];const MatterShape *s=matter_shape(o->kind);
    if(!s||!s->rolls||!o->body.grounded)return;
    Vec3 delta=vsub(o->body.pos,before);delta.y=0;float d=vlen(delta);
    if(d<.0001f)return;
    Quat old=g->object_rotation[i];if(fabsf(old.x)+fabsf(old.y)+fabsf(old.z)+fabsf(old.w)<.001f)old=(Quat){0,0,0,1};
    g->object_rotation[i]=quat_compose(quat_axis(vunit(V3(delta.z,0,-delta.x)),d/fmaxf(.1f,o->body.radius)),old);
}
static Vec3 rock_surface(float u,float v,void *ctx){
    (void)ctx;float a=u*LEAF_TAU,b=(v-.5f)*LEAF_PI;
    Vec3 n=V3(cosf(b)*cosf(a),sinf(b),cosf(b)*sinf(a));
    float shape=1+.12f*sinf(4.1f*n.x+3.2f*n.z)*cosf(3.5f*n.y)+.055f*sinf(7*n.y+5*n.z);
    return vmul(n,shape);
}
static Color rock_paint(Vec3 p,Vec3 n,float u,float v,void *ctx){
    (void)n;(void)u;(void)v;(void)ctx;float f=clampf(.6f+.4f*leaf_fbm(p.x*4,p.z*4,2),0,1);
    return color_mix(RGB(.65f,.61f,.54f),RGB(.90f,.87f,.77f),f);
}
bool matter_model(Mesh *m,const WorldObject *o,Quat rotation,float time){
    const MatterShape *s=matter_shape(o->kind);
    if(!s||o->kind==OBJECT_LOG)return false;
    Vec3 p=o->body.pos;float r=o->body.radius,h=s->height*r/s->radius;
    if(fabsf(rotation.x)+fabsf(rotation.y)+fabsf(rotation.z)+fabsf(rotation.w)<.001f)rotation=(Quat){0,0,0,1};
    ModelRoot root={p,0,1};Color wood=RGB(.56f,.31f,.19f),dark=RGB(.28f,.16f,.13f);
    static Mesh rock,barrel_mesh,pot_mesh,crate_mesh;
    if(o->kind==OBJECT_STONE||o->kind==OBJECT_ARCANE_STONE){
        if(!rock.count)mesh_parametric(&rock,rock_surface,rock_paint,NULL,24,14);
        size_t first=m->count;
        mesh_append_pose(m,&rock,(Transform){vadd(p,V3(0,h*.5f,0)),V3(r*.98f,h*.5f,r*.94f),rotation},
            o->kind==OBJECT_ARCANE_STONE?RGB(.77f,.42f,1):o->element==FIRE?RGB(1,.67f,.44f):RGB(.82f,.81f,.77f));
        mesh_surface_range(m,first,leaf_surface_preset("stone"),false);
        if(o->kind==OBJECT_ARCANE_STONE)mesh_ring(m,vadd(p,V3(0,h*.46f+.03f*sinf(time*8),0)),r*1.04f,.026f,24,RGB(.82f,.63f,1));
        return true;
    }
    if(o->kind==OBJECT_CRATE){
        if(!crate_mesh.count){
            mesh_beveled_box(&crate_mesh,V3(0,.47f,0),V3(.47f,.46f,.47f),.032f,0,wood);
            for(int i=0;i<4;i++){
                float a=i*LEAF_TAU/4;ModelRoot f={rotate_y(V3(0,0,.49f),a),a,1};
                for(int k=0;k<2;k++)mesh_box(&crate_mesh,model_point(f,V3(0,k?.83f:.11f,0)),V3(.48f,.045f,.035f),a,dark);
                model_bone(&crate_mesh,f,V3(-.37f,.13f,.02f),V3(.37f,.83f,.02f),.039f,.039f,RGB(.72f,.46f,.28f));
            }
            mesh_architecture_pigment(&crate_mesh,0,LEAF_PAINT_TIMBER);
        }
        mesh_append_pose(m,&crate_mesh,(Transform){p,V3(r/s->radius,r/s->radius,r/s->radius),rotation},RGB(1,1,1));
    }else{
        Mesh *asset=o->kind==OBJECT_BARREL?&barrel_mesh:&pot_mesh;
        if(!asset->count){
            if(o->kind==OBJECT_BARREL){
                LathePoint profile[]={{0,0},{.78f,0},{.91f,.10f},{1,.45f},{.96f,.75f},{.8f,.92f},{.77f,1},{0,1}};
                mesh_revolve_profile(asset,profile,8,24,true,NULL,NULL);
            }else{
                LathePoint profile[]={{0,0},{.52f,0},{.79f,.09f},{1,.40f},{.95f,.65f},{.62f,.82f},{.66f,.94f},{.62f,1},{.43f,1},{.42f,.88f},{.64f,.62f},{.70f,.32f},{.46f,.12f},{0,.12f}};
                mesh_revolve_profile(asset,profile,14,24,true,NULL,NULL);
            }
        }
        size_t first=m->count;
        mesh_append_pose(m,asset,(Transform){p,V3(r*.94f,h,r*.94f),rotation},o->kind==OBJECT_BARREL?wood:RGB(.75f,.41f,.29f));
        mesh_surface_range(m,first,leaf_surface_preset(o->kind==OBJECT_BARREL?"wood":"jade"),false);
        if(o->kind==OBJECT_BARREL){
            for(int k=0;k<3;k++)mesh_ring(m,vadd(p,V3(0,h*(.13f+.36f*k),0)),r*(k==1?.95f:.86f),.025f,24,RGB(.46f,.47f,.49f));
        }
    }
    (void)root;return true;
}

/* Illustrated material volumes sit on the moving physical silhouette.
   Nothing is baked into the object's mesh or changes its collision. */
void matter_effects(Mesh *m,const Game *g,Vec3 focus,bool low){
    unsigned carriers=0;
    for(int i=0;i<g->object_count&&carriers<(low?10u:24u);i++){
        const WorldObject *o=&g->objects[i];const MatterShape *s=matter_shape(o->kind);
        if(!s||!o->active||!o->movable||o->element_time<=0||o->element==NONE||
           xzdist(o->body.pos,focus)>(low?22:36))continue;
        carriers++;
        float r=o->body.radius,h=s->height*r/s->radius,t=g->time;
        float fade=clampf(o->element_time/.4f,0,1);
        for(int k=0;k<(low?3:5);k++){
            float a=k*LEAF_TAU/(low?3:5)+i*.73f;
            float phase=fmodf(t*.8f+k*.37f,1);
            Vec3 p=vadd(o->body.pos,V3(r*.76f*sinf(a),h*.55f,r*.76f*cosf(a)));
            LeafVolumeKind kind=FX_VAPOR;
            Vec3 scale=V3(.24f,.32f,.24f);
            Color color=RGBA(.88f,.88f,.83f,.7f*fade);
            switch(o->element){
                case FIRE: kind=k%2?FX_FLAME_A:FX_FLAME_B;
                    p.y+=.08f*sinf(t*8+k);scale=V3(.32f,.57f,.32f);
                    color=RGBA(1,k%2?.46f:.77f,.13f,.87f*fade);break;
                case WATER: kind=FX_DROPLET;p.y+=.34f-.65f*phase;
                    scale=V3(.18f,.30f,.18f);color=RGBA(.17f,.55f,.90f,.83f*fade);break;
                case ICE: case COLD: kind=FX_ICE;
                    scale=V3(.24f,.38f,.24f);color=RGBA(.66f,.88f,.99f,.88f*fade);break;
                case CHARGE: case CONDUCTIVE: kind=(LeafVolumeKind)(FX_BOLT_0+(k+(int)(t*7))%3);
                    scale=V3(.38f,.54f,.38f);color=RGBA(.82f,.60f,1,.90f*fade);break;
                case STEAM: p.y+=phase*.65f;scale=V3(.30f+.22f*phase,.52f,.30f+.22f*phase);
                    color.a*=1-phase;break;
                default:continue;
            }
            leaf_volume_emit(m,&(LeafVolumeInstance){kind,leaf_volume_upright(p,a),scale,color,t,k,low});
        }
    }
}
