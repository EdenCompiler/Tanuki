/* The four small enemies in creatures.lisp. Each local part of the
 * original DSL maps to a cached Leaf unit mesh or authored sculpt; joints
 * and contact points remain in a single articulated coordinate system. */
static void ink_paint(Mesh *m,size_t start,float retain,float flash){
    LeafSurface ink=*leaf_surface_preset("ink");
    ink.emission=clampf(flash*.35f,0,.55f);
    mesh_surface_range(m,start,&ink,false);
    mesh_retain_color(m,start,retain);
}
static void ink_part(Mesh *m,BeastJoint parent,const char *unit,Vec3 p,Vec3 turn,
                     Vec3 size,Color color,float retain,float flash){
    const Mesh *shape=leaf_unit_mesh_cached(unit);
    BeastJoint j=joint(parent,p,turn);
    size_t start=m->count;
    if(shape){
        mesh_append_pose(m,shape,(Transform){V3(0,0,0),size,quat_axis(V3(0,1,0),0)},color);
        joint_finish(m,start,j);
    }else rig_egg(m,j,V3(0,0,0),size,color);
    ink_paint(m,start,retain,flash);
}
static void ink_sculpt(Mesh *m,BeastJoint j,GameSculpt shape,Vec3 p,Vec3 size,
                       Color color,float flash){
    size_t start=m->count;
    if(j.lite&&(shape==SC_PAW||shape==SC_FIST)){
        const Mesh *src=game_sculpt_compact(shape);
        if(src){mesh_append_pose(m,src,(Transform){p,size,quat_axis(V3(0,1,0),0)},color);joint_finish(m,start,j);}
        else rig_sculpt(m,j,shape,p,size,color);
    }else rig_sculpt(m,j,shape,p,size,color);
    ink_paint(m,start,.80f,flash);
}
static void ink_limb(Mesh *m,BeastJoint j,Vec3 a,Vec3 b,float r,float tip,Color c,float flash){
    size_t start=m->count;rig_bone(m,j,a,b,r,tip,c);ink_paint(m,start,.80f,flash);
}
static void ink_eye(Mesh *m,BeastJoint j,Vec3 at,Vec3 size,FoePose pose,bool pupil){
    Color yellow=RGB(1,.9f,.35f);
    rig_glow(m,j,at,size,yellow,.82f+.18f*pose.crouch-.55f*pose.stun);
    if(pupil&&pose.stun<.5f)
        ink_part(m,j,"egg",vadd(at,V3(0,0,size.z*.82f)),V3(0,0,0),
                 V3(size.x*.40f,size.y*.58f,size.z*.34f),RGB(.05f,.03f,.08f),1,0);
}
static Vec3 ink_local(Vec3 origin,Vec3 turn,Vec3 p){return vadd(origin,rig_rotate(p,turn));}
static void ink_stars(Mesh *m,BeastJoint world,FoePose pose,float radius,float y){
    if(pose.stun<=.5f)return;
    for(int i=0;i<3;i++){
        float a=pose.clock*6+LEAF_TAU*i/3;
        rig_glow(m,world,V3(radius*cosf(a),y,radius*sinf(a)),V3(.065f,.065f,.065f),RGB(1,.90f,.35f),1);
    }
}
static const Color ink_body={.20f,.10f,.30f,1},ink_belly={.42f,.28f,.52f,1},
                   ink_black={.05f,.03f,.08f,1},ink_bone={.92f,.86f,.72f,1};
/* Tag only render-bound glow triangles; the workshop keeps the original
   opaque emulation. Ground correction runs before separating the ranges. */
static void imp_glow(Mesh *m,BeastJoint j,Vec3 pos,Vec3 size,Color color,float energy,bool split){
    size_t first=m->count;
    rig_glow(m,j,pos,size,color,clampf(energy*.48f,0,1));
    if(split){
        leaf_glow_style_range(m,first,energy);
        for(size_t k=first;k<m->count;k++)m->v[k].art[2]=250;
    }
}
static void ink_imp(Mesh *m,BeastJoint world,FoePose p,bool split){
    float cr=p.crouch,lu=p.lunge,t=p.clock,w=p.walk;
    float gait=.5f*sinf(LEAF_TAU*p.distance/.95f);
    Vec3 at=V3(0,.50f+.08f*fabsf(sinf(t*8))*w-.10f*cr,.45f*lu),turn=V3(.9f*lu-.4f*cr,0,0);
    BeastJoint body=joint(world,at,turn);
    ink_sculpt(m,body,SC_CLOTH_BODY,V3(0,0,0),V3(.46f,.44f*(1-.25f*cr),.46f),ink_body,p.flash);
    ink_part(m,body,"egg",V3(0,-.10f,.22f),V3(0,0,0),V3(.29f,.27f,.24f),ink_belly,.80f,p.flash);
    imp_glow(m,body,V3(0,-.06f,.43f),V3(.16f,.025f+.10f*fmaxf(cr,lu),.04f),RGB(1,.55f,.20f),.8f+1.5f*fmaxf(cr,lu),split);
    for(int side=-1;side<=1;side+=2){
        imp_glow(m,body,V3(side*.17f,.14f,.38f),V3(.10f,.12f,.06f),RGB(1,.90f,.35f),1.8f+1.2f*cr-1.4f*p.stun,split);
        if(p.stun<.5f)ink_part(m,body,"egg",V3(side*.17f,.14f,.43f),V3(0,0,0),V3(.04f,.07f,.02f),ink_black,1,0);
        ink_part(m,body,"horn",V3(side*.19f,.36f,.04f),V3(-.30f,0,-side*.40f),V3(.40f,.30f,.40f),ink_bone,.70f,0);
        BeastJoint arm=joint(body,V3(side*.38f,-.02f,.10f),V3(-1.3f*cr-.9f*lu+.4f*side*gait*w,0,-side*.40f));
        Vec3 fist=V3(0,-.18f,.05f);
        ink_limb(m,arm,V3(0,0,0),fist,.075f,.062f,ink_body,p.flash);
        ink_sculpt(m,arm,SC_FIST,fist,V3(.10f,.12f,.10f),ink_body,p.flash);
        ink_part(m,arm,"claw",V3(0,-.27f,.07f),V3(2.6f,0,0),V3(.20f,.13f,.20f),ink_bone,.70f,0);
        float step=gait*side*w;
        Vec3 foot=V3(side*.18f,.08f+.10f*fmaxf(0,gait*side)*w,.30f*step);
        Vec3 hip=ink_local(at,turn,V3(side*.17f,-.26f,0));
        ink_limb(m,world,hip,foot,.092f,.063f,ink_body,0);
        ink_sculpt(m,joint(world,foot,V3(LEAF_PI*.5f,0,0)),SC_PAW,V3(0,0,0),V3(.11f,.17f,.08f),ink_black,0);
    }
    Vec3 tail0=V3(0,-.10f,-.40f),tail1=V3(leaf_secondary_wave(t,.10f,5.2f,.65f),-.17f,-.64f),
         tail2=V3(leaf_secondary_wave(t,.19f,5.2f,1.3f),-.30f,-.86f);
    ink_limb(m,body,tail0,tail1,.13f,.085f,ink_body,p.flash);
    ink_limb(m,body,tail1,tail2,.085f,.03f,ink_black,0);
    if(p.stun>.5f)for(int i=0;i<3;i++){
        float a=t*6+2.1f*i;
        imp_glow(m,world,V3(.45f*cosf(a),1.25f,.45f*sinf(a)),V3(.06f,.06f,.06f),RGB(1,.90f,.35f),2.5f,split);
    }
}
static void ink_shell(Mesh *m,BeastJoint world,FoePose p){
    const Color teal={.12f,.30f,.38f,1},sand={.86f,.74f,.45f,1};
    float cr=p.crouch,lu=p.lunge,open=1-p.guard,gait=sinf(LEAF_TAU*p.distance/1.4f);
    Vec3 at=V3(0,fmaxf(.25f,.50f+.75f*(cr-1.3f*lu)+.04f*fabsf(gait)*p.walk),0),turn=V3(-.18f*cr,0,0);
    BeastJoint body=joint(world,at,turn);
    ink_part(m,body,"egg",V3(0,.12f,0),V3(LEAF_PI/2,0,0),V3(.72f,.95f,.34f),RGB(1,.55f,.20f),.90f,.15f+.5f*open);
    for(int s=-1;s<=1;s+=2){
        BeastJoint half=joint(body,V3(s*.12f,.30f,0),V3(0,0,-s*.75f*open));
        ink_part(m,half,"sphere",V3(s*.38f,.06f,0),V3(0,0,0),V3(.52f,.50f,1.02f),teal,.75f,p.flash);
        ink_part(m,half,"egg",V3(s*.84f,-.06f,0),V3(LEAF_PI/2,0,0),V3(.09f,.88f,.12f),sand,.70f,0);
        if(s==1){
            rig_glow(m,half,V3(.16f,.56f,-.02f),V3(.07f,.05f,.56f),RGB(1,.83f,.28f),.5f+.5f*p.guard);
            for(int z=-1;z<=1;z+=2)rig_glow(m,half,V3(.30f,.54f,z*.56f),V3(.17f,.05f,.07f),RGB(1,.83f,.28f),.5f+.5f*p.guard);
        }
        for(int k=0;k<3;k++){
            float z=.55f-k*.55f;
            Vec3 step=foe_stride(p,1.4f,(k%2?.5f:0)+(s<0?.5f:0),.12f,.23f);
            Vec3 hip=ink_local(at,turn,V3(s*(k==1?.58f:.50f),-.09f,z));
            Vec3 foot=V3(s*(k==1?1.04f:.94f),.055f+step.y,z+step.z);
            LeafTwoBone leg=leaf_solve_two_bone(hip,foot,V3(s*.96f,at.y+.45f,z),.33f,.52f);
            ink_limb(m,world,hip,leg.knee,.10f,.085f,ink_black,0);
            ink_limb(m,world,leg.knee,leg.ankle,.085f,.05f,ink_black,0);
        }
        ink_eye(m,body,V3(s*.17f,.20f,1.34f),V3(.07f,.07f,.05f),p,false);
        ink_part(m,body,"claw",V3(s*.12f,.02f,1.38f),V3(1.3f,-s*.5f,0),V3(.20f,.26f,.20f),ink_bone,.70f,0);
    }
    ink_part(m,body,"egg",V3(0,.10f,1.08f),V3(LEAF_PI/2,0,0),V3(.34f,.36f,.30f),ink_black,.80f,p.flash);
}
static void ink_spitter(Mesh *m,BeastJoint world,FoePose p){
    float t=p.clock,cr=p.crouch,rc=p.recover;
    float lean=-.35f*cr+.35f*(rc>0?1-rc:0),sac=.24f*(1+.9f*cr-.5f*(rc>0?1-rc:0));
    BeastJoint base=joint(world,V3(0,.10f,0),V3(lean,0,.06f*sinf(t*2)));
    BeastJoint mid=joint(base,V3(0,.72f,0),V3(.10f+.30f*cr,0,0));
    BeastJoint top=joint(mid,V3(0,.74f,0),V3(.30f*cr,0,0));
    ink_limb(m,base,V3(0,0,0),V3(0,.72f,0),.17f,.125f,ink_body,p.flash);
    ink_limb(m,mid,V3(0,0,0),V3(0,.74f,0),.125f,.105f,ink_body,p.flash);
    size_t start=m->count;
    ink_part(m,top,"egg",V3(0,.05f,.12f),V3(0,0,0),V3(sac,sac,sac),RGB(.45f,.20f,.65f),1,0);
    LeafSurface emit=*leaf_surface_preset("glow");emit.emission=clampf(.4f+.6f*cr,0,1);mesh_surface_range(m,start,&emit,false);
    for(int s=-1;s<=1;s+=2){
        ink_eye(m,top,V3(s*.10f,.10f,.32f),V3(.06f,.07f,.04f),p,false);
        ink_part(m,base,"blade",V3(s*.12f,.95f,-.10f),V3(-.25f,0,-s*(.85f+.08f*sinf(t*4))),V3(.30f,.62f,.50f),RGB(.35f,.30f,.62f),.80f,0);
        ink_part(m,world,"cone",V3(s*.25f,.10f,s*.15f*sinf(t*6)*p.walk),V3(0,0,-s*.70f),V3(.07f,.22f,.07f),ink_black,.80f,0);
    }
    ink_part(m,top,"drop",V3(0,.36f,0),V3(0,0,0),V3(.12f,.17f,.12f),RGB(.78f,.80f,.88f),.70f,p.flash);
    ink_part(m,world,"cone",V3(0,.10f,-.28f*(1+.3f*sinf(t*6)*p.walk)),V3(-.70f,0,0),V3(.07f,.22f,.07f),ink_black,.80f,0);
}
static void ink_dash(Mesh *m,BeastJoint world,FoePose p){
    float t=p.clock,cr=p.crouch,lu=p.lunge,stretch=1+.28f*lu;
    float gait=sinf(LEAF_TAU*p.distance/2),y=.95f+.06f*fabsf(gait)*p.walk-.14f*cr;
    Vec3 at=V3(0,y,0),turn=V3(.10f*cr,0,0);
    BeastJoint body=joint(world,at,turn);
    ink_sculpt(m,body,SC_BEAST_BODY,V3(0,0,0),V3(.71f,.60f,1.20f*stretch),ink_body,p.flash);
    ink_part(m,body,"egg",V3(0,-.22f,.10f),V3(LEAF_PI/2,0,0),V3(.46f,1.10f*stretch,.30f),ink_belly,.80f,p.flash);
    rig_glow(m,body,V3(0,.50f,0),V3(.10f,.05f,1.35f*stretch),RGB(1,.82f,.28f),.65f+.35f*fmaxf(cr,lu));
    BeastJoint head=joint(body,V3(0,.16f,1.30f*stretch),V3(.60f*cr-.25f*lu,0,0));
    ink_part(m,head,"sphere",V3(0,0,.12f),V3(0,0,0),V3(.40f,.38f,.50f),ink_body,.80f,p.flash);
    ink_part(m,head,"egg",V3(0,-.08f,.55f),V3(LEAF_PI/2,0,0),V3(.24f,.34f,.20f),ink_belly,.80f,p.flash);
    ink_part(m,head,"horn",V3(0,.32f,.40f),V3(.55f,0,0),V3(.60f,.62f,.60f),ink_bone,.70f,0);
    for(int s=-1;s<=1;s+=2){
        ink_eye(m,head,V3(s*.22f,.12f,.32f),V3(.08f,.09f,.06f),p,false);
        ink_part(m,head,"ear",V3(s*.30f,.34f,-.10f),V3(-.2f,0,-s*.5f),V3(.12f,.17f,.07f),ink_black,.80f,0);
        for(int z=-1;z<=1;z+=2){
            FoePose gallop=p;gallop.walk=fmaxf(p.walk,lu);
            Vec3 step=foe_stride(gallop,2,s*z>0?0:.5f,.12f,.25f);
            float paw=(s==1&&z==1)?cr*fmaxf(0,sinf(t*17)):0;
            Vec3 hip=ink_local(at,turn,V3(s*.34f,-.09f,z*.95f*stretch));
            Vec3 foot=V3(s*.36f,.10f+step.y+.18f*paw,z*.95f*stretch+step.z+.22f*paw);
            LeafTwoBone leg=leaf_solve_two_bone(hip,foot,vadd(hip,V3(0,0,(float)z)),.40f,.38f);
            ink_limb(m,world,hip,leg.knee,z>0?.15f:.17f,.105f,ink_black,0);
            ink_limb(m,world,leg.knee,leg.ankle,.105f,.085f,ink_black,0);
            ink_sculpt(m,world,SC_HOOF,vadd(leg.ankle,V3(0,-.03f,.03f)),V3(.10f,.07f,.14f),ink_black,0);
        }
    }
    Vec3 t0=V3(0,.12f,-1.45f*stretch),t1=V3(leaf_secondary_wave(t,.14f,5.2f,.65f),.34f,-1.85f*stretch),
        t2=V3(leaf_secondary_wave(t,.26f,5.2f,1.3f),.50f,-2.20f*stretch);
    ink_limb(m,body,t0,t1,.12f,.09f,ink_black,0);
    ink_limb(m,body,t1,t2,.09f,.03f,ink_black,0);
    if(lu>.1f){
        for(int k=-1;k<=1;k++){
            size_t first=m->count;
            ink_part(m,world,"cone",V3(k*.4f,.55f+.20f*k,-2.15f),V3(-LEAF_PI/2,0,0),V3(k?.18f:.30f,2.4f*lu,.045f),RGB(.45f,.20f,.80f),1,0);
            LeafSurface glow=*leaf_surface_preset("glow");glow.emission=.8f;mesh_surface_range(m,first,&glow,false);
        }
    }
    ink_stars(m,world,p,.55f,1.9f);
}
static bool source_ink_foe(Mesh *m,const Creature *c,ModelRoot root,FoePose pose,bool lite,bool split){
    BeastJoint world={root.origin,vmul(rotate_y(V3(1,0,0),root.yaw),root.scale),V3(0,root.scale,0),
                     vmul(rotate_y(V3(0,0,1),root.yaw),root.scale),lite};
    switch(c->species){
    case IMP:ink_imp(m,world,pose,split);break;
    case SHELL:ink_shell(m,world,pose);break;
    case SPITTER:ink_spitter(m,world,pose);break;
    case DASH:ink_dash(m,world,pose);break;
    default:return false;
    }
    return true;
}
