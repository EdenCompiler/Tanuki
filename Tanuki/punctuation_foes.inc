/* Native model-DSL translation of margin-creatures.lisp and creatures.lisp.
 * The same source joints drive every skin, glowing mark and limb. */
static const Color fen_ink={.10f,.22f,.26f,1},fen_belly={.30f,.50f,.48f,1},fen_glow={.55f,1,.80f,1},
    dune_ink={.34f,.16f,.22f,1},dune_glow={1,.62f,.35f,1},ink_gold={1,.77f,.30f,1},
    scale_violet={.18f,.10f,.26f,1},ember={1,.55f,.20f,1};
static void margin_glow_part(Mesh *m,BeastJoint j,const char *asset,Vec3 at,Vec3 rotation,Vec3 scale,Color c,float emission){
    size_t start=m->count;ink_part(m,j,asset,at,rotation,scale,c,1,0);
    LeafSurface glow=*leaf_surface_preset("glow");glow.emission=clampf(emission,0,1);
    mesh_surface_range(m,start,&glow,false);
}
static void margin_ring(Mesh *m,BeastJoint j,Vec3 at,Vec3 rotation,float r,Color c,float emission){
    margin_glow_part(m,j,"ring",at,rotation,V3(r,1,r),c,emission);
}
static void margin_comma(Mesh *m,BeastJoint world,FoePose p){
    float t=p.clock,cr=p.crouch,lu=p.lunge,hop=.30f*fabsf(sinf(t*7))*p.walk,wag=.22f*sinf(t*6);
    Vec3 at=V3(0,.64f+hop-.12f*cr,.50f*lu),turn=V3(.90f*lu-.35f*cr,0,0);
    BeastJoint body=joint(world,at,turn);
    ink_sculpt(m,body,SC_CLOTH_BODY,V3(0,0,0),V3(.42f,.40f*(1-.3f*cr),.42f),fen_ink,p.flash);
    ink_part(m,body,"egg",V3(0,-.08f,.20f),V3(0,0,0),V3(.27f,.25f,.22f),fen_belly,.80f,p.flash);
    margin_glow_part(m,body,"drop",V3(0,.32f,-.04f),V3(0,0,0),V3(.10f,.12f,.10f),fen_glow,.80f);
    for(int s=-1;s<=1;s+=2){
        rig_glow(m,body,V3(s*.16f,.10f,.34f),V3(.10f,.12f,.06f),fen_glow,.80f+.2f*cr-.55f*p.stun);
        if(p.stun<.5f)ink_part(m,body,"egg",V3(s*.16f,.10f,.39f),V3(0,0,0),V3(.04f,.07f,.02f),ink_black,1,0);
        Vec3 foot=V3(s*.17f,.07f+.12f*hop,.10f);
        Vec3 hip=ink_local(at,turn,V3(s*.16f,-.22f,.05f));
        ink_limb(m,world,hip,foot,.082f,.056f,fen_ink,p.flash);
        ink_sculpt(m,world,SC_PAW,foot,V3(.10f,.07f,.15f),ink_black,0);
    }
    rig_glow(m,body,V3(0,-.10f,.39f),V3(.14f,.02f+.09f*fmaxf(cr,lu),.04f),ember,.55f+.45f*fmaxf(cr,lu));
    const Vec3 tail[]={V3(0,-.20f,-.26f),V3(wag,-.52f,-.46f),V3(1.4f*wag,-.76f,-.22f),V3(.8f*wag,-.70f,.10f)};
    const float rad[]={.20f,.15f,.09f,.035f};
    for(int j=0;j<3;j++)ink_limb(m,body,tail[j],tail[j+1],rad[j],rad[j+1],fen_ink,p.flash);
}
static void margin_tilde(Mesh *m,BeastJoint world,FoePose p){
    float t=p.clock,cr=p.crouch,lu=p.lunge,ph=t*(3+3*p.walk),amp=.30f*(1-.8f*cr)*(1-.6f*p.stun);
    BeastJoint body=joint(world,V3(0,.95f+.06f*sinf(t*2)-.20f*cr,.70f*lu),V3(.60f*lu-.25f*cr,0,0));
    Vec3 point[7];
    const float radius[]={.07f,.14f,.21f,.25f,.21f,.14f,.07f};
    for(int k=0;k<7;k++)point[k]=V3(-.96f+.32f*k,amp*sinf(ph+k),0);
    for(int k=0;k<6;k++)ink_limb(m,body,point[k],point[k+1],radius[k],radius[k+1],dune_ink,p.flash);
    BeastJoint face=joint(body,point[3],V3(0,0,0));
    for(int s=-1;s<=1;s+=2){
        rig_glow(m,body,point[s<0?1:5],V3(.05f,.05f,.05f),dune_glow,.85f);
        ink_eye(m,face,V3(s*.10f,.05f,.22f),V3(.08f,.10f,.05f),p,true);
        ink_part(m,body,"cone",vadd(point[s<0?2:4],V3(0,-.30f,0)),V3(0,0,0),V3(.06f,.50f,.06f),dune_ink,.80f,0);
    }
    rig_glow(m,face,V3(0,-.08f,.23f),V3(.12f,.015f+.08f*fmaxf(cr,lu),.03f),ember,.45f+.55f*fmaxf(cr,lu));
}
static void dagger_blade(Mesh *m,BeastJoint body,Vec3 at,Vec3 rot,Vec3 scale,Color c,float flash){
    size_t start=m->count;ink_part(m,body,"pyramid",at,rot,scale,c,.60f,flash);
    LeafSurface metal=*leaf_surface_preset("iron");metal.emission=clampf(.20f+flash*.35f,0,.75f);
    mesh_surface_range(m,start,&metal,false);
}
static void margin_dagger(Mesh *m,BeastJoint world,FoePose p){
    float t=p.clock,cr=p.crouch,lu=p.lunge;
    BeastJoint body=joint(world,V3(0,1.15f+.08f*sinf(t*3)-.35f*p.stun-.25f*lu,.90f*lu),
        V3(-LEAF_PI*.5f*lu+.5f*cr,.15f*sinf(t*1.7f),0));
    dagger_blade(m,body,V3(0,0,0),V3(LEAF_PI,0,0),V3(.17f,1.05f,.06f),RGB(.66f,.72f,.86f),p.flash);
    dagger_blade(m,body,V3(0,-.05f,0),V3(LEAF_PI,LEAF_PI*.25f,0),V3(.06f,.95f,.17f),RGB(.85f,.90f,1),p.flash);
    ink_part(m,body,"box",V3(0,.04f,0),V3(0,0,0),V3(.46f,.045f,.08f),ink_body,.80f,p.flash);
    for(int s=-1;s<=1;s+=2)ink_part(m,body,"sphere",V3(s*.46f,.04f,0),V3(0,0,0),V3(.07f,.07f,.07f),ink_belly,.80f,p.flash);
    ink_part(m,body,"cylinder",V3(0,.05f,0),V3(0,0,0),V3(.055f,.42f,.055f),ink_belly,.80f,p.flash);
    ink_part(m,body,"sphere",V3(0,.52f,0),V3(0,0,0),V3(.10f,.10f,.10f),ink_body,.80f,p.flash);
    ink_eye(m,body,V3(0,.07f,.08f),V3(.08f,.07f,.04f),p,false);
}
static void margin_asterisk(Mesh *m,BeastJoint world,FoePose p){
    float cr=p.crouch,st=p.stun,t=p.clock,reach=.95f+.35f*cr-.12f*st;
    float y=2.1f+.12f*sinf(t*1.6f)-.30f*st,glow=.2f+1.4f*cr+p.flash;
    BeastJoint star=joint(world,V3(0,y,0),V3(0,0,.35f*t+2.5f*cr));
    ink_part(m,star,"sphere",V3(0,0,0),V3(0,0,0),V3(.78f,.78f,.78f),ink_body,.80f,p.flash);
    margin_glow_part(m,star,"torus",V3(0,0,0),V3(LEAF_PI/2,0,0),V3(.50f,.50f,.50f),ink_gold,.5f+glow);
    for(int k=0;k<8;k++){
        BeastJoint arm=joint(star,V3(0,0,0),V3(0,0,LEAF_TAU*k/8));
        ink_part(m,arm,"cone",V3(0,.5f,0),V3(0,0,0),V3(.24f,reach,.24f),k%2?ink_belly:ink_body,.80f,p.flash+.3f*glow);
        if(!(k%2))rig_glow(m,arm,V3(0,.5f+reach,0),V3(.09f,.09f,.09f),ink_gold,.6f+glow);
    }
    /* The eye is attached to the stable root, not the spinning star. */
    float open=fmaxf(.1f,1-.9f*st);
    rig_glow(m,world,V3(0,y,.55f),V3(.40f,.34f*open,.18f),RGB(.98f,.95f,.85f),.5f+.5f*cr);
    ink_part(m,world,"egg",V3(0,y,.69f),V3(0,0,0),V3(.15f,.22f*open,.07f),ink_black,1,0);
}
static void margin_ampersand(Mesh *m,BeastJoint world,FoePose p){
    float t=p.clock,call=fmaxf(p.crouch,p.lunge),hover=.18f+.10f*sinf(t*2.2f);
    float raise=-2.5f+2.2f*call,glow=.9f+2*call;
    BeastJoint body=joint(world,V3(0,hover,0),V3(0,0,0));
    ink_part(m,body,"egg",V3(0,.80f,0),V3(0,0,0),V3(.74f,.68f,.62f),ink_body,.80f,p.flash);
    ink_part(m,body,"sphere",V3(0,1.70f,.04f),V3(0,0,0),V3(.46f,.42f,.40f),ink_body,.80f,p.flash);
    margin_ring(m,body,V3(0,.80f,.52f),V3(LEAF_PI/2,0,0),.46f,ink_gold,glow);
    margin_ring(m,body,V3(0,1.70f,.36f),V3(LEAF_PI/2,0,0),.26f,ink_gold,glow);
    ink_part(m,body,"horn",V3(-.55f,.20f,-.10f),V3(0,0,1+.09f*sinf(t*4)),V3(.75f,1,.75f),ink_black,.80f,0);
    ink_part(m,body,"horn",V3(.30f,2,-.05f),V3(0,0,-.9f+.12f*sinf(t*4+.5f)),V3(.45f,.55f,.45f),ink_black,.80f,0);
    for(int s=-1;s<=1;s+=2){
        ink_eye(m,body,V3(s*.17f,1.75f,.37f),V3(.07f,.08f,.05f),p,false);
        BeastJoint arm=joint(body,V3(s*.66f,1.15f,0),V3(0,0,-s*raise));
        ink_limb(m,arm,V3(0,0,0),V3(0,.68f,0),.13f,.09f,ink_body,p.flash);
        rig_glow(m,arm,V3(0,.68f,0),V3(.13f,.13f,.13f),ink_gold,glow);
    }
    if(call>.15f)for(int k=0;k<3;k++){
        float a=t*4+LEAF_TAU*k/3;
        rig_glow(m,world,V3(1.2f*cosf(a),hover+((float[]){1.4f,1,1.7f})[k],1.2f*sinf(a)),
                 V3(.09f,.09f,.09f),RGB(.7f,.4f,1),1);
    }
    margin_ring(m,world,V3(0,.05f,0),V3(0,0,0),.9f,RGB(.30f,.15f,.50f),.5f);
}
/* The source uses a true open parabola stroke, not half a torus.
 * Preserve the two separate tips and taper; both glyphs share the cache. */
static Mesh parenthesis_cache[2];
static void margin_parenthesis(Mesh *m,BeastJoint j,bool close,Vec3 p,Vec3 turn,float scale,Color c,float emission){
    Mesh *shape=&parenthesis_cache[close?1:0];
    if(!shape->count){
        Vec3 points[33];float radius[33],side=close?1:-1;
        for(int k=0;k<33;k++){
            float u=k/32.f,y=2*u-1;
            points[k]=V3(side*(.60f*(1-y*y)-.30f),y,0);
            radius[k]=.035f+.105f*sinf(LEAF_PI*u);
        }
        mesh_sweep(shape,points,radius,33,12,RGB(1,1,1));
    }
    size_t start=m->count;
    mesh_append_pose(m,shape,(Transform){V3(0,0,0),V3(scale,scale,scale),quat_axis(V3(0,1,0),0)},c);
    joint_finish(m,start,joint(j,p,turn));
    LeafSurface glow=*leaf_surface_preset("glow");glow.emission=clampf(emission,0,1);
    mesh_surface_range(m,start,&glow,false);mesh_retain_color(m,start,1);
}
static Vec3 deformed_head_point(ModelRoot r,Vec3 at,FoePose p){
    float life=lerpf(.25f,1,p.emerge)*(1-.96f*p.dying),recoil=.11f*p.flash;
    float breath=.018f*sinf(2.7f*p.clock)*(1-p.lunge),sx=life*(1+.35f*recoil+breath),sy=life*(1-recoil-.6f*breath);
    return model_point(r,V3(at.x*sx,at.y*sy-1.1f*(1-p.emerge)-.30f*p.dying,at.z*sx-.60f*recoil));
}
static void margin_head(Mesh *m,const Creature *c,ModelRoot r,BeastJoint world,FoePose p){
    float cr=p.crouch,lu=p.lunge,gp=p.gape,t=p.clock,agape=fmaxf(gp,fmaxf(.80f*cr,.90f*lu));
    Vec3 at=V3(0,3.2f+.12f*sinf(t*1.6f)+.50f*cr-1.60f*lu-.50f*gp,-.70f*cr+1.70f*lu);
    BeastJoint skull=joint(world,at,V3(-.45f*cr+.75f*lu-.55f*gp,0,0));
    size_t first=m->count;
    ink_part(m,skull,"sphere",V3(0,0,0),V3(0,0,0),V3(.95f,.72f,1.25f),scale_violet,.85f,p.flash);
    ink_part(m,skull,"egg",V3(0,-.08f,1.10f),V3(LEAF_PI/2,0,0),V3(.60f,.95f,.40f),scale_violet,.85f,p.flash);
    BeastJoint jaw=joint(skull,V3(0,-.30f,.35f),V3(.95f*agape,0,0));
    ink_part(m,jaw,"egg",V3(0,-.05f,.85f),V3(LEAF_PI/2,0,0),V3(.55f,.98f,.20f),ink_body,.85f,p.flash);
    if(agape>.05f)rig_glow(m,skull,V3(0,-.28f,1.05f),V3(.52f,.02f+.30f*agape,.72f),ember,.5f+.5f*agape);
    for(int s=-1;s<=1;s+=2){
        rig_glow(m,skull,V3(s*.20f,.05f,1.95f),V3(.07f,.05f,.05f),ember,.85f);
        rig_glow(m,skull,V3(s*.58f,.28f,.72f),V3(.16f,.12f,.14f),gp>.5f?ink_bone:RGB(1,.90f,.35f),1-.55f*p.stun);
        ink_part(m,skull,"claw",V3(s*.30f,-.40f,1.58f),V3(LEAF_PI,0,0),V3(.34f,.34f,.34f),ink_bone,.70f,0);
        ink_part(m,skull,"horn",V3(s*.42f,.62f,-.35f),V3(-.90f,0,-s*.40f),V3(.62f,.80f,.62f),ink_bone,.70f,0);
    }
    ink_part(m,skull,"horn",V3(0,.72f,-.10f),V3(-.7f,0,0),V3(.55f,.65f,.55f),ink_bone,.70f,0);
    margin_parenthesis(m,skull,false,V3(0,.50f,1.03f),V3(0,0,0),.25f,ink_gold,1);
    foe_root_deform(m,first,r,p);
    /* The source nine-joint arch follows the head. Its last joint is
       exactly the animated skull root, even during the bite or death. */
    Vec3 start=c->boss_anchored?vadd(c->boss_anchor,V3(0,1.2f,0)):model_point(r,V3(0,.20f,-.80f));
    Vec3 end=deformed_head_point(r,at,p),path[10];
    for(int k=0;k<10;k++){
        float u=k/9.f;path[k]=vlerp(start,end,u);
        path[k].y+=(2.6f*sinf(LEAF_PI*fminf(1,1.15f*u))*p.emerge+.25f*sinf(t*1.4f+2.2f*u)*sinf(LEAF_PI*u));
    }
    for(int k=0;k<9;k++){
        float a=lerpf(1.05f,.62f,k/9.f)*r.scale,b=lerpf(1.05f,.62f,(k+1)/9.f)*r.scale;
        size_t part=m->count;Color stain=k%2?RGB(.24f,.14f,.34f):scale_violet;
        mesh_tube(m,path[k],path[k+1],a,b,world.lite?10:16,stain);
        if(k>0)mesh_ellipsoid(m,path[k],V3(a*.94f,a*.94f,a*.94f),0,world.lite?10:16,world.lite?6:9,stain);
        ink_paint(m,part,.85f,p.flash);
    }
    if(gp>.5f||c->gape>0){
        margin_ring(m,world,V3(0,.15f,0),V3(0,0,0),1.9f,RGB(1,.85f,.40f),.8f+.2f*sinf(t*5));
    }
}
static void margin_kakko(Mesh *m,BeastJoint world,FoePose p){
    float grow=clampf(p.emerge*(1-.98f*p.dying),.03f,1),t=p.clock;
    ink_part(m,world,"sphere",V3(0,-.4f*(1-grow),0),V3(0,0,0),V3(4.4f*grow,1.9f*grow,4.4f*grow),scale_violet,.90f,0);
    ink_part(m,world,"sphere",V3(0,1.5f*grow,0),V3(0,0,0),V3(2.6f*grow,grow,2.6f*grow),RGB(.24f,.14f,.34f),.90f,0);
    margin_ring(m,world,V3(0,.10f,0),V3(0,0,0),6.5f*grow,RGB(.7f,.35f,1),1);
    margin_ring(m,world,V3(0,.12f,0),V3(0,t*.5f,0),5*grow,RGB(1,.5f,.4f),.8f);
    margin_parenthesis(m,world,true,V3(0,3.6f+.15f*sinf(t*1.5f),0),V3(0,t*.60f,0),1.2f*grow,RGB(1,.9f,.5f),1);
}
static bool source_punctuation_foe(Mesh *m,const Creature *c,ModelRoot root,FoePose pose,bool lite){
    BeastJoint world={root.origin,vmul(rotate_y(V3(1,0,0),root.yaw),root.scale),V3(0,root.scale,0),
                     vmul(rotate_y(V3(0,0,1),root.yaw),root.scale),lite};
    switch(c->species){
    case COMMA:margin_comma(m,world,pose);break;
    case TILDE:margin_tilde(m,world,pose);break;
    case DAGGER:margin_dagger(m,world,pose);break;
    case GREAT_ASTERISK:margin_asterisk(m,world,pose);break;
    case AMPERSAND:margin_ampersand(m,world,pose);break;
    case OPEN_PARENTHESIS:margin_head(m,c,root,world,pose);break;
    case KAKKO_BODY:margin_kakko(m,world,pose);break;
    default:return false;
    }
    return true;
}
