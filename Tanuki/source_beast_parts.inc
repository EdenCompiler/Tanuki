/* Shared renderer for the generated R39 articulated model programs. */
static BeastSourcePartSink source_beast_sink;static void*source_beast_user;
static Mesh source_beast_filigree[2];
static bool redactor_source_mode,source_beast_split;
/* The exact procedural source meshes are already baked into the bundled
 * LMF6 archive. Decode lazily once, retaining the original indexed triangle
 * order and authored pigments. The low profile uses the source's authored
 * primitive LODs; all unique robes, hood, torso and staff remain exact. */
typedef struct {char key[48];Mesh mesh;} RedactorAsset;
static RedactorAsset redactor_assets[96];
static size_t redactor_asset_count;
const Mesh *beast_redactor_source_mesh(const char*key,bool lite){
    if(!key||!leaf_reference_count())return NULL;
    const char*lookup=key;
    if(lite){
        if(!strcmp(key,"sphere"))lookup="lite-sphere";
        else if(!strcmp(key,"egg"))lookup="lite-egg";
        else if(!strcmp(key,"drop"))lookup="lite-drop";
        else if(!strcmp(key,"torus"))lookup="lite-torus";
        else if(!strcmp(key,"cylinder"))lookup="lite-cylinder";
    }
    for(size_t i=0;i<redactor_asset_count;i++)if(!strcmp(redactor_assets[i].key,lookup))return &redactor_assets[i].mesh;
    if(redactor_asset_count>=sizeof redactor_assets/sizeof *redactor_assets)return NULL;
    RedactorAsset*a=&redactor_assets[redactor_asset_count];
    if(!leaf_reference_mesh(lookup,&a->mesh))return NULL;
    snprintf(a->key,sizeof a->key,"%s",lookup);redactor_asset_count++;
    return &a->mesh;
}
static bool source_redactor_geometry_ready(void){
    static const char*const keys[]={"redactor-robe","redactor-hood","redactor-torso","redactor-brush","redactor-staff-shaft","redactor-staff-tassel","closing-parenthesis","organic-hand-l","beast-filigree"};
    for(size_t i=0;i<sizeof keys/sizeof *keys;i++)if(!beast_redactor_source_mesh(keys[i],false))return false;
    return true;
}
static float source_redactor_angle(AttackKind attack,float cr,float lu){
    switch(attack){
    case ATTACK_SLASH:return 1.40f+.32f*cr+.12f*lu;
    case ATTACK_SLAM:return .16f-.65f*cr+2.13f*lu;
    case ATTACK_CHARGE:return .35f+.40f*cr+1.32f*lu;
    case ATTACK_EDICT:case ATTACK_ANNULUS:case ATTACK_FAN:return .13f-.42f*cr+.66f*lu;
    default:return .28f;
    }
}
void beast_source_part_sink(BeastSourcePartSink sink,void*user){source_beast_sink=sink;source_beast_user=user;}
static BeastJoint source_beast_joint(BeastJoint parent,Vec3 p,Vec3 rot){
    float cx=cosf(rot.x),sx=sinf(rot.x),cy=cosf(rot.y),sy=sinf(rot.y),cz=cosf(rot.z),sz=sinf(rot.z);
    Vec3 x=V3(cy*cz+sy*sx*sz,cx*sz,-sy*cz+cy*sx*sz),
         y=V3(-cy*sz+sy*sx*cz,cx*cz,sy*sz+cy*sx*cz),
         z=V3(sy*cx,-sx,cy*cx);
    return (BeastJoint){joint_point(parent,p),joint_direction(parent,x),joint_direction(parent,y),joint_direction(parent,z),parent.lite};
}
static Vec3 source_beast_torus(float u,float v,void*ignored){
    (void)ignored;float a=u*LEAF_TAU,b=v*LEAF_TAU,r=1+.045f*cosf(b);
    return V3(r*cosf(a),.045f*sinf(b),r*sinf(a));
}
static const Mesh*source_beast_asset(const char*k,bool lite){
    if(redactor_source_mode){const Mesh*exact=beast_redactor_source_mesh(k,lite);if(exact)return exact;}
    if(!strcmp(k,"beast-filigree")){
        Mesh*m=&source_beast_filigree[lite?1:0];
        if(!m->count)mesh_parametric(m,source_beast_torus,NULL,NULL,lite?24:48,lite?6:10);
        return m;
    }
    if(!strcmp(k,"npc-head-wolf"))return model_source_wild_head_mesh(WOLF,lite?0:2);
    const char*const keys[]={"creature-beast-body","creature-insect-body","creature-cloth-body","creature-paw","creature-fist","creature-hoof","creature-boot","creature-wing"};
    const GameSculpt shape[]={SC_BEAST_BODY,SC_INSECT_BODY,SC_CLOTH_BODY,SC_PAW,SC_FIST,SC_HOOF,SC_BOOT,SC_WING};
    for(unsigned i=0;i<sizeof shape/sizeof *shape;i++)if(!strcmp(k,keys[i]))return game_sculpt_mesh(shape[i],lite);
    return leaf_unit_mesh_cached(k);
}
static Mat4 source_beast_matrix(BeastJoint j,Vec3 s){
    return (Mat4){{j.x.x*s.x,j.x.y*s.x,j.x.z*s.x,0,
                   j.y.x*s.y,j.y.y*s.y,j.y.z*s.y,0,
                   j.z.x*s.z,j.z.y*s.z,j.z.z*s.z,0,j.p.x,j.p.y,j.p.z,1}};
}
static void source_beast_piece(Mesh*m,BeastJoint j,const char*key,Vec3 s,Color c,const char*surface,float emission,bool additive){
    if(source_beast_sink&&source_beast_sink(source_beast_user,key,source_beast_matrix(j,s),c,emission))return;
    if(!m)return;
    const Mesh*asset=source_beast_asset(key,j.lite);
    if(!asset||!asset->count)return;
    size_t first=m->count;
    mesh_append_pose(m,asset,(Transform){V3(0,0,0),s,quat_axis(V3(0,1,0),0)},c);
    const LeafSurface*mat=leaf_surface_preset(surface);
    if(mat){LeafSurface authored=*mat;authored.emission=clampf(emission,0,1);
        mesh_surface_range(m,first,&authored,false);}
    if(emission>0)mesh_retain_color(m,first,1);
    if(additive&&source_beast_split){
        leaf_glow_style_range(m,first,emission);
        for(size_t k=first;k<m->count;k++)m->v[k].art[2]=250;
    }
    joint_finish(m,first,j);
}
static void source_beast_limb(Mesh*m,BeastJoint root,Vec3 a,Vec3 b,float radius,float end,bool muscle,Color color,const char*surface){
    // Source model nodes are evaluated in the same local unit coordinate
    // space; apply the whole actor root only after all limb placements.
    LeafLimbPlacement p;if(!leaf_limb_placement(a,b,radius,end,muscle,&p))return;
    char key[64];leaf_unit_name(p.choice.index,key);
    source_beast_piece(m,(BeastJoint){p.origin,p.x,p.y,p.z,root.lite},key,p.scale,color,surface,0,false);
}
#include "r39_beast_art.inc"
bool beast_source_art_attack(Mesh*m,Species species,ModelRoot r,FoePose pose,unsigned stage,AttackKind attack,bool lite,bool split){
    if(species==REDACTOR&&m&&!source_redactor_geometry_ready())return false;
    redactor_source_mode=species==REDACTOR;source_beast_split=split;
    BeastJoint root={V3(0,0,0),V3(1,0,0),V3(0,1,0),V3(0,0,1),lite};
    size_t first=m?m->count:0;
    switch(species){
    case LANTERN_MOTH:source_lantern_moth_model(m,root,pose,stage,attack);break;
    case BRIAR_MAW:source_briar_maw_model(m,root,pose,stage,attack);break;
    case PAPER_MANTIS:source_paper_mantis_model(m,root,pose,stage,attack);break;
    case GLASS_WISP:source_glass_wisp_model(m,root,pose,stage,attack);break;
    case ARCHIVE_WARDEN:source_jade_warden_model(m,root,pose,stage,attack);break;
    case RED_SENTINEL:source_crimson_sentinel_model(m,root,pose,stage,attack);break;
    case ASTRONOMER:source_astronomer_model(m,root,pose,stage,attack);break;
    case REDACTOR:source_redactor_model(m,root,pose,stage,attack);break;
    default:redactor_source_mode=false;source_beast_split=false;return false;
    }
    redactor_source_mode=false;source_beast_split=false;
    if(m&&m->count>first){
        BeastJoint world={r.origin,vmul(rotate_y(V3(1,0,0),r.yaw),r.scale),V3(0,r.scale,0),vmul(rotate_y(V3(0,0,1),r.yaw),r.scale),lite};
        joint_finish(m,first,world);
    }
    return true;
}

bool beast_source_art(Mesh*m,Species species,ModelRoot r,FoePose pose,unsigned stage,bool lite){
    return beast_source_art_attack(m,species,r,pose,stage,ATTACK_SLASH,lite,false);
}
static void redactor_source_cache_destroy(void){
    for(size_t k=0;k<redactor_asset_count;k++)mesh_free(&redactor_assets[k].mesh);
    redactor_asset_count=0;
}
