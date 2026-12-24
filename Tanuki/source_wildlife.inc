/* Authored R39 wildlife-models.lisp and frontier.lisp part hierarchy.
 * Each joint is rigid, except the source's nine cached wing skins. The
 * same immutable mesh nodes feed renderer instances and CPU expansion. */
typedef struct {Vec3 p;Quat q;float s;} WildNode;
static Vec3 wild_qpoint(Quat q,Vec3 p){
    Vec3 u=V3(q.x,q.y,q.z);
    return vadd(p,vmul(vcross(u,vadd(vcross(u,p),vmul(p,q.w))),2));
}
static WildNode source_wild_node(WildNode parent,Vec3 p,Vec3 rot){
    Quat q=quat_compose(quat_axis(V3(0,1,0),rot.y),
           quat_compose(quat_axis(V3(1,0,0),rot.x),quat_axis(V3(0,0,1),rot.z)));
    return (WildNode){vadd(parent.p,wild_qpoint(parent.q,vmul(p,parent.s))),quat_compose(parent.q,q),parent.s};
}
static void source_wild_part(Mesh*m,WildNode node,const Mesh*asset,Vec3 p,Vec3 rot,Vec3 size,Color color){
    WildNode n=source_wild_node(node,p,rot);
    wildlife_instance(m,asset,(Transform){n.p,vmul(size,n.s),n.q},color);
}
static void source_wild_unit(Mesh*m,WildNode node,const char*key,Vec3 p,Vec3 rot,Vec3 size,Color color){
    source_wild_part(m,node,leaf_unit_mesh_cached(key),p,rot,size,color);
}
static Quat source_wild_basis(Vec3 x,Vec3 y,Vec3 z){
    Quat q;float trace=x.x+y.y+z.z,s;
    if(trace>0){s=2*sqrtf(trace+1);q=(Quat){(y.z-z.y)/s,(z.x-x.z)/s,(x.y-y.x)/s,s*.25f};}
    else if(x.x>y.y&&x.x>z.z){s=2*sqrtf(fmaxf(0,1+x.x-y.y-z.z));q=(Quat){s*.25f,(y.x+x.y)/s,(z.x+x.z)/s,(y.z-z.y)/s};}
    else if(y.y>z.z){s=2*sqrtf(fmaxf(0,1+y.y-x.x-z.z));q=(Quat){(y.x+x.y)/s,s*.25f,(z.y+y.z)/s,(z.x-x.z)/s};}
    else{s=2*sqrtf(fmaxf(0,1+z.z-x.x-y.y));q=(Quat){(z.x+x.z)/s,(z.y+y.z)/s,s*.25f,(x.y-y.x)/s};}
    return q;
}
static void source_wild_limb(Mesh*m,WildNode root,Vec3 a,Vec3 b,float radius,float end,bool muscle,Color color){
    LeafLimbPlacement p;if(!leaf_limb_placement(a,b,radius,end,muscle,&p))return;
    char key[64];const Mesh*asset=leaf_unit_mesh_cached(leaf_unit_name(p.choice.index,key));
    Quat rot=quat_compose(root.q,source_wild_basis(p.x,p.y,p.z));
    wildlife_instance(m,asset,(Transform){vadd(root.p,wild_qpoint(root.q,vmul(p.origin,root.s))),vmul(p.scale,root.s),rot},color);
}
const Mesh*model_source_wild_head_mesh(Species species,int detail){
    int index=species==FOX?0:species==WOLF?1:2;Mesh*m=&source_wild_heads[index][detail];
    if(!m->count){
        Color c=index==0?RGB(.94f,.57f,.27f):index==1?RGB(.48f,.49f,.52f):RGB(.68f,.47f,.29f);
        resident_face_detail(m,index,(ModelRoot){V3(0,0,0),0,1},c,detail);
    }
    return m->count?m:NULL;
}
static void source_wild_quad(Mesh*m,WildNode root,Species species,float clock,float moving,float walk,int detail){
    bool deer=species==DEER,wolf=species==WOLF,lite=detail<2;
    Color fur=deer?RGB(.65f,.40f,.24f):wolf?RGB(.37f,.40f,.43f):RGB(.85f,.37f,.13f);
    Color belly=wolf?RGB(.64f,.65f,.62f):RGB(.92f,.79f,.58f),white=RGB(1,1,1),antler=RGB(.70f,.59f,.43f);
    QuadRig q=quad_rig(species);float bob=moving*.036f*fabsf(sinf(walk*5.8f)),gait=walk/1.5f;
    WildNode spine=source_wild_node(root,V3(0,q.spine+bob,0),V3(0,0,0));
    source_wild_part(m,spine,quad_torso_mesh(species,detail),V3(0,0,0),V3(0,0,0),V3(1,1,1),fur);
    WildNode head=source_wild_node(spine,V3(0,q.head_y,q.head_z),V3(.09f*sinf(clock*1.7f),0,0));
    source_wild_unit(m,spine,"egg",V3(0,.56f*q.head_y,q.head_z-.11f),V3(-.21f,0,0),V3(deer?.155f:.21f,.83f*q.head_y,.24f),fur);
    source_wild_part(m,head,model_source_wild_head_mesh(species,detail),V3(0,0,0),V3(0,0,0),V3(.83f,.83f,.83f),white);
    source_wild_unit(m,head,"egg",V3(0,deer?-.12f:-.074f,wolf?.478f:deer?.471f:.423f),V3(0,0,0),V3(.054f,.040f,.033f),RGB(.14f,.10f,.085f));
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,head,"ear",V3(i*.16f,.20f,-.025f),V3(0,0,i*(deer?-.46f:-.20f)),V3(deer?.14f:.10f,deer?.24f:.16f,.07f),fur);
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,head,"egg",V3(i*.18f,.28f,.018f),V3(0,0,i*(deer?-.46f:-.25f)),V3(.045f,.095f,.023f),belly);
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,head,"egg",V3(i*(deer?.139f:.158f),.045f,.225f),V3(0,i*.62f,0),V3(.035f,.045f,.017f),RGB(.075f,.055f,.04f));
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,head,"sphere",V3(i*(deer?.137f:.152f),.063f,.244f),V3(0,0,0),V3(.008f,.01f,.006f),RGB(.99f,.94f,.80f));
    if(deer){
        for(int i=1;i>=-1;i-=2)source_wild_limb(m,head,V3(i*.095f,.17f,-.02f),V3(i*.215f,.50f,-.08f),.030f,.014f,false,antler);
        for(int i=1;i>=-1;i-=2)source_wild_limb(m,head,V3(i*.095f,.17f,-.02f),V3(i*.055f,.41f,.08f),.025f,.008f,false,antler);
    }
    WildNode tail=source_wild_node(spine,V3(0,-.035f,-.55f),V3(0,.32f*sinf(clock*3.5f),0));
    source_wild_unit(m,tail,"egg",V3(0,.025f,deer?-.11f:-.33f),V3(-.17f,0,0),V3(deer?.09f:.15f,deer?.12f:.17f,deer?.18f:.47f),fur);
    if(!deer)source_wild_unit(m,tail,"egg",V3(0,.05f,-.66f),V3(0,0,0),V3(.102f,.10f,.17f),belly);
    for(int i=0;i<4;i++){
        Vec3 hip;LeafTwoBone leg=quad_leg(q,i,bob,gait*1.65f,moving,(ModelRoot){V3(0,0,0),0,1},NULL,&hip);
        source_wild_limb(m,root,hip,leg.knee,q.radius,q.radius*.72f,true,fur);
        source_wild_limb(m,root,leg.knee,leg.ankle,q.radius*.72f,q.radius*.52f,true,fur);
        source_wild_part(m,root,game_sculpt_mesh(deer?SC_HOOF:SC_PAW,lite),vadd(leg.ankle,V3(0,-.04f,.055f)),V3(0,0,0),V3(.09f,.095f,.135f),RGB(.26f,.18f,.13f));
    }
}
static void source_wild_hare(Mesh*m,WildNode root,float clock,float moving,bool lite){
    Color fur=RGB(.78f,.67f,.52f),white=RGB(1,1,1);
    float hop=moving*.20f*fabsf(sinf(7*clock));
    WildNode body=source_wild_node(root,V3(0,.30f+hop,0),V3(0,0,0));
    source_wild_part(m,body,game_sculpt_mesh(SC_HARE_BODY,lite),V3(0,0,0),V3(0,0,0),V3(1,1,1),white);
    for(int i=1;i>=-1;i-=2)source_wild_part(m,body,game_sculpt_mesh(SC_HARE_EAR,lite),V3(i*.108f,.37f,.27f),V3(-.13f+.13f*sinf(7*clock),0,-i*.14f),V3(1,1,1),white);
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,body,"egg",V3(i*.136f,.293f,.431f),V3(0,i*.49f,0),V3(.032f,.043f,.012f),RGB(.08f,.055f,.05f));
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,body,"sphere",V3(i*.124f,.311f,.443f),V3(0,0,0),V3(.009f,.010f,.005f),RGB(1,.96f,.86f));
    source_wild_unit(m,body,"egg",V3(0,.207f,.532f),V3(0,0,0),V3(.029f,.019f,.009f),RGB(.19f,.08f,.09f));
    for(int i=0;i<4;i++){
        bool front=i<2;float side=(i&1)?-1.f:1.f;
        Vec3 hip=V3(side*(front?.12f:.15f),.32f+hop,front?.20f:-.17f);
        float reach=moving*.12f*sinf(clock*14+(front?0:LEAF_PI));
        Vec3 foot=V3(side*(front?.115f:.175f),.07f+.64f*hop,(front?.30f:-.05f)+reach);
        LeafTwoBone leg=leaf_solve_two_bone(hip,foot,V3(side*.16f,.16f,front?-.13f:.36f),front?.18f:.22f,front?.19f:.22f);
        source_wild_limb(m,root,hip,leg.knee,front?.065f:.115f,.055f,true,fur);
        source_wild_limb(m,root,leg.knee,leg.ankle,.055f,.04f,true,fur);
        source_wild_part(m,root,game_sculpt_mesh(SC_PAW,lite),vadd(leg.ankle,V3(0,-.02f,.043f)),V3(0,0,0),V3(.065f,.062f,front?.09f:.13f),fur);
    }
}
static void source_wild_bird(Mesh*m,WildNode root,float clock,bool hawk,bool lite){
    Color white=RGB(1,1,1),feather=hawk?RGB(.62f,.42f,.24f):RGB(.39f,.55f,.64f),claw=hawk?RGB(.76f,.54f,.21f):RGB(.51f,.29f,.15f);
    source_wild_part(m,root,game_sculpt_mesh(hawk?SC_HAWK_BODY:SC_SONGBIRD_BODY,lite),V3(0,0,0),V3(0,0,0),V3(1,1,1),white);
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,root,"egg",V3(i*(hawk?.106f:.108f),hawk?.195f:.123f,hawk?.451f:.408f),V3(0,i*(hawk?.63f:.65f),0),hawk?V3(.033f,.031f,.016f):V3(.024f,.030f,.008f),hawk?RGB(.91f,.69f,.25f):RGB(.07f,.045f,.05f));
    for(int i=1;i>=-1;i-=2)source_wild_unit(m,root,hawk?"egg":"sphere",hawk?V3(i*.126f,.195f,.465f):V3(i*.101f,.135f,.417f),hawk?V3(0,i*.63f,0):V3(0,0,0),hawk?V3(.016f,.018f,.010f):V3(.006f,.007f,.004f),hawk?RGB(.10f,.055f,.04f):RGB(1,.96f,.85f));
    source_wild_unit(m,root,hawk?"horn":"cone",V3(0,hawk?.131f:.07f,hawk?.47f:.44f),V3(hawk?1.96f:1.5708f,0,0),hawk?V3(.072f,.17f,.068f):V3(.06f,.16f,.06f),hawk?RGB(.83f,.57f,.20f):RGB(.93f,.60f,.20f));
    float wave=(hawk?.69f:.85f)*sinf(clock*(hawk?8:11)),phase=sinf(clock*(hawk?8:11)-(hawk?.55f:.65f));
    for(int i=1;i>=-1;i-=2){
        WildNode wing=source_wild_node(root,V3(i*(hawk?.17f:.14f),.01f,hawk?-.025f:-.01f),V3(0,0,i*wave));
        source_wild_part(m,wing,game_bird_wing(i<0,lite,phase),V3(0,0,0),V3(0,0,0),hawk?V3(1.47f,1.10f,1.29f):V3(1,1,1),hawk?feather:white);
    }
    if(hawk)for(int i=-2;i<=2;i++)source_wild_part(m,root,game_sculpt_mesh(SC_WING,lite),V3(.06f*i,-.015f,-.31f),V3(-1.75f,.20f*i,0),V3(.086f,.34f,.11f),feather);
    else source_wild_part(m,root,game_sculpt_mesh(SC_WING,lite),V3(0,0,-.29f),V3(-1.5708f,0,0),V3(.18f,.36f,.22f),feather);
    Vec3 ends[2];for(int k=0;k<2;k++){
        int i=k?-1:1;Vec3 a=hawk?V3(i*.095f,-.17f,-.04f):V3(i*.075f,-.12f,-.025f);
        ends[k]=vadd(a,hawk?V3(i*.02f,-.12f,-.04f):V3(i*.025f,-.10f,-.06f));
        source_wild_limb(m,root,a,ends[k],hawk?.026f:.018f,hawk?.019f:.014f,false,claw);
    }
    for(int k=0;k<2;k++)source_wild_part(m,root,game_sculpt_mesh(SC_PAW,lite),ends[k],V3(0,0,0),hawk?V3(.052f,.035f,.078f):V3(.035f,.022f,.052f),claw);
    if(hawk)for(int k=0;k<2;k++)source_wild_unit(m,root,"claw",vadd(ends[k],V3(0,-.025f,.068f)),V3(2.4f,0,0),V3(.020f,.069f,.020f),RGB(.16f,.11f,.08f));
}
bool model_source_wildlife(Mesh*m,Species species,ModelRoot r,float clock,float moving,float walk,int detail){
    detail=detail<0?0:detail>2?2:detail;
    WildNode root={r.origin,quat_axis(V3(0,1,0),r.yaw),r.scale};
    switch(species){
    case FOX:case WOLF:case DEER:source_wild_quad(m,root,species,clock,moving,walk,detail);return true;
    case HARE:source_wild_hare(m,root,clock,moving,detail<2);return true;
    case HAWK:case SONGBIRD:source_wild_bird(m,root,clock,species==HAWK,detail<2);return true;
    default:return false;
    }
}
