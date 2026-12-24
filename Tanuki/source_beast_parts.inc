/* Shared renderer for the generated R39 articulated model programs. */
static BeastSourcePartSink source_beast_sink;static void*source_beast_user;
static Mesh source_beast_filigree[2];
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
static void source_beast_piece(Mesh*m,BeastJoint j,const char*key,Vec3 s,Color c,const char*surface,float emission){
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
    joint_finish(m,first,j);
}
static void source_beast_limb(Mesh*m,BeastJoint root,Vec3 a,Vec3 b,float radius,float end,bool muscle,Color color,const char*surface){
    // Source model nodes are evaluated in the same local unit coordinate
    // space; apply the whole actor root only after all limb placements.
    LeafLimbPlacement p;if(!leaf_limb_placement(a,b,radius,end,muscle,&p))return;
    char key[64];leaf_unit_name(p.choice.index,key);
    source_beast_piece(m,(BeastJoint){p.origin,p.x,p.y,p.z,root.lite},key,p.scale,color,surface,0);
}
#include "r39_beast_art.inc"
bool beast_source_art(Mesh*m,Species species,ModelRoot r,FoePose pose,unsigned stage,bool lite){
    BeastJoint root={V3(0,0,0),V3(1,0,0),V3(0,1,0),V3(0,0,1),lite};
    size_t first=m?m->count:0;
    switch(species){
    case LANTERN_MOTH:source_lantern_moth_model(m,root,pose,stage);break;
    case BRIAR_MAW:source_briar_maw_model(m,root,pose,stage);break;
    case PAPER_MANTIS:source_paper_mantis_model(m,root,pose,stage);break;
    case GLASS_WISP:source_glass_wisp_model(m,root,pose,stage);break;
    case ARCHIVE_WARDEN:source_jade_warden_model(m,root,pose,stage);break;
    case RED_SENTINEL:source_crimson_sentinel_model(m,root,pose,stage);break;
    case ASTRONOMER:source_astronomer_model(m,root,pose,stage);break;
    default:return false;
    }
    if(m&&m->count>first){
        BeastJoint world={r.origin,vmul(rotate_y(V3(1,0,0),r.yaw),r.scale),V3(0,r.scale,0),vmul(rotate_y(V3(0,0,1),r.yaw),r.scale),lite};
        joint_finish(m,first,world);
    }
    return true;
}
