#include "model_architecture.h"
#include "room_plan.h"
#include "room_contents.h"
#include "dungeons.h"
#include "../Leaf/grammar.h"
#include "../Leaf/geometry.h"
#include "../Leaf/shapes.h"
#include "../Leaf/mesh_bank.h"
#include "../Leaf/mesh_pack.h"
#include "../Leaf/surface.h"
#include <string.h>
#include <stdio.h>

typedef struct {ArchitecturePartSink sink;void *context;Mat4 root;int town,theme,variant;BuildingKind role;
    uint32_t seed;Color wall,roof,wood,trim,stone;const char *wall_surface,*roof_surface;} Architect;
static Mat4 translation(float x,float y,float z){Mat4 m=mat_identity();m.m[12]=x;m.m[13]=y;m.m[14]=z;return m;}
static Mat4 scaling(float x,float y,float z){Mat4 m=mat_identity();m.m[0]=x;m.m[5]=y;m.m[10]=z;return m;}
static Mat4 rotation(Vec3 axis,float a){return transform_matrix((Transform){V3(0,0,0),V3(1,1,1),quat_axis(axis,a)});}
static Mat4 at(Mat4 m,float x,float y,float z){return mat_mul(m,translation(x,y,z));}
static Mat4 turn(Mat4 m,float angle){return mat_mul(m,rotation(V3(0,1,0),angle));}
static void part(Architect *a,Mat4 root,const char *key,float x,float y,float z,float sx,float sy,float sz,
                 Color tint,const char *surface,float yaw,float pitch,float roll,float emission){
    Mat4 m=at(root,x,y,z);m=turn(m,yaw);m=mat_mul(m,rotation(V3(1,0,0),pitch));m=mat_mul(m,rotation(V3(0,0,1),roll));
    a->sink(a->context,key,mat_mul(m,scaling(sx,sy,sz)),tint,surface,emission);
}
#define P(K,X,Y,Z,SX,SY,SZ,C,M) part(a,root,K,X,Y,Z,SX,SY,SZ,C,M,0,0,0,0)
#define BOX(X,Y,Z,W,H,D,C,M) P("box",X,Y,Z,(W)*.5f,(H)*.5f,(D)*.5f,C,M)
static const LeafGrammarModule modules[]={{"blank",1.30f,.55f,3.25f},{"round",1.48f,.65f,3.25f},{"arch",1.48f,.65f,3.25f},{"narrow",1.48f,.65f,3.25f},{"wide",1.48f,.65f,3.25f}};
static LeafGrammar token(const char *name){return (LeafGrammar){.kind=GRAMMAR_MODULE,.as.name=name};}
static void facade(Architect *a,Mat4 root,float width,float height,uint32_t seed,const char *forced){
    LeafGrammarLayout layout={0};
    LeafGrammar blank=token("blank"),round=token("round"),arch=token("arch"),narrow=token("narrow"),wide=token("wide");
    LeafGrammarChoice windows[3];size_t n=0;
    if(a->theme==0){windows[n++]=(LeafGrammarChoice){a->variant%2?2:4,&round};windows[n++]=(LeafGrammarChoice){a->variant%2?3:1,&arch};
        if(a->variant%2){LeafGrammarChoice q=windows[0];windows[0]=windows[1];windows[1]=q;}}
    else if(a->theme==1){windows[n++]=(LeafGrammarChoice){4,&arch};windows[n++]=(LeafGrammarChoice){1,&narrow};windows[n++]=(LeafGrammarChoice){1,&wide};}
    else if(a->theme==2){windows[n++]=(LeafGrammarChoice){3,&narrow};windows[n++]=(LeafGrammarChoice){2,&wide};windows[n++]=(LeafGrammarChoice){1,&round};}
    else{windows[n++]=(LeafGrammarChoice){4,&wide};windows[n++]=(LeafGrammarChoice){2,&round};windows[n++]=(LeafGrammarChoice){1,&narrow};}
    LeafGrammar window={.kind=GRAMMAR_PICK,.as.pick={windows,n}};
    LeafGrammarChoice p[]={{4,&window},{2,&blank}},store_p[]={{2,&window},{1,&blank}};
    LeafGrammar pick={.kind=GRAMMAR_PICK,.as.pick={p,2}},store_pick={.kind=GRAMMAR_PICK,.as.pick={store_p,2}};
    LeafGrammar seq[]={blank,store_pick,blank};
    LeafGrammar rule=forced?token(forced):a->role==STOREHOUSE?(LeafGrammar){.kind=GRAMMAR_SEQ,.as.seq={seq,3}}:
        (LeafGrammar){.kind=GRAMMAR_REPEAT,.as.repeat={2,3,&pick}};
    if(!grammar_layout(&rule,modules,5,width,seed,16,&layout)){
        LeafGrammarTokens fallback={0};int count=(int)fmaxf(1,ceilf(width/2.6f));
        if(count>LEAF_GRAMMAR_LIMIT)return;
        for(int i=0;i<count;i++)fallback.names[fallback.count++]=forced&&strcmp(forced,"blank")?forced:
            (forced||((seed+(unsigned)i)%4==0))?"blank":"arch";
        if(!grammar_fit(&fallback,modules,5,width,&layout))return;
    }
    static const char *const walls[]={"ARCHITECT-WALL-SOLID","ARCHITECT-WALL-ROUND","ARCHITECT-WALL-ARCH","ARCHITECT-WALL-NARROW","ARCHITECT-WALL-WIDE"};
    static const char *const frames[]={NULL,"ARCHITECT-FRAME-ROUND","ARCHITECT-FRAME-ARCH","ARCHITECT-FRAME-NARROW","ARCHITECT-FRAME-WIDE"};
    static const char *const inserts[]={NULL,"ARCHITECT-INSERT-ROUND","ARCHITECT-INSERT-ARCH","ARCHITECT-INSERT-NARROW","ARCHITECT-INSERT-WIDE"};
    for(size_t i=0;i<layout.count;i++){
        LeafModuleSpan s=layout.spans[i];float w=s.width,x=s.start+.5f*w-.5f*width;
        unsigned k=0;for(unsigned j=1;j<5;j++)if(!strcmp(s.name,modules[j].name))k=j;
        P(walls[k],x,.5f*height,0,w,height,1,a->wall,a->wall_surface);
        if(k){
            P(frames[k],x,.5f*height,.095f,w,height,1,a->trim,"timber");
            part(a,root,inserts[k],x,.5f*height,.035f,w,height,1,RGB(.96f,.73f,.30f),"paper",0,0,0,.45f);
            if(a->theme==2||a->theme==3)BOX(x,.59f*height,.10f,.045f*w,.48f*height,.08f,a->wood,"timber");
        }
        if(a->theme!=1)BOX(x-.5f*w,.5f*height,.08f,.13f,height,.14f,a->wood,"timber");
    }
    BOX(0,.08f,.09f,width,.16f,.17f,a->wood,"timber");
    BOX(0,height-.08f,.09f,width,.16f,.17f,a->wood,"timber");
}
static void entrance(Architect *a,Mat4 root,float width,float h,float gap,float door,uint32_t seed){
    float side=.5f*(width-gap);
    for(int sign=-1;sign<=1;sign+=2){
        float x=sign*(.5f*gap+.5f*side);
        if(side>1.30f)facade(a,at(root,x,0,0),side,h,seed+(sign<0?1:2),a->role==SHOP?"wide":"arch");
        else BOX(x,.5f*h,0,side,h,.14f,a->wall,"painted-plaster");
        BOX(sign*(.5f*gap+.045f),.5f*door,.065f,.09f,door,.18f,a->trim,"timber");
    }
    BOX(0,door+.5f*(h-door),0,gap,h-door,.14f,a->wall,"painted-plaster");
    BOX(0,door+.045f,.10f,gap+.15f,.12f,.19f,a->wood,"timber");
}
static void shell(Architect *a,Mat4 root,float w,float d,float h,bool round,unsigned sides,float gap,float door,uint32_t seed,bool upper){
    for(unsigned i=0;i<sides;i++){
        Mat4 m;float width;
        if(round){
            float r=.5f*w,apothem=r*cosf(LEAF_PI/sides),angle=LEAF_TAU*i/sides;
            m=turn(at(mat_mul(root,scaling(1,1,d/w)),apothem*sinf(angle),0,apothem*cosf(angle)),angle);
            width=2*r*sinf(LEAF_PI/sides);
        }else{
            LeafArchScope scope={root,w,h,d},face;
            static const LeafScopeFace order[]={SCOPE_FRONT,SCOPE_RIGHT,SCOPE_BACK,SCOPE_LEFT};
            if(!scope_face(&scope,order[i],&face))continue;m=face.root;width=face.width;
        }
        if(i==0&&!upper)entrance(a,m,width,h,gap,door,seed);
        else facade(a,m,width,h,leaf_hash2((int32_t)seed,(int32_t)i),round?((seed+i)%4==0?"blank":i%2==0?"round":"arch"):NULL);
    }
}
static void roof_at(Architect *a,Mat4 root,RoofStyle style,bool round,float y,float w,float d,float h){
    static const char *keys[]={"ROOF-GABLE","ROOF-GAMBREL","ROOF-SWEPT","ROOF-BARREL","ROOF-SHED","ROOF-MONITOR","ARCHITECT-HIP","ROOF-BELL","ROOF-LOTUS","ROOF-CAP","ARCHITECT-PYRAMID"};
    float x=round?.5f*w+.31f:w+.50f,z=round?.5f*d+.31f:d+.50f;
    P(keys[style],0,y,0,x,h,z,a->roof,a->roof_surface);
}
static void chimney(Architect *a,Mat4 root,float x,float z,float top,float h){
    BOX(x,top+.5f*h,z,.48f,h,.55f,a->stone,"painted-brick");
    BOX(x,top+h+.07f,z,.66f,.14f,.69f,a->trim,"painted-cutstone");
}
static bool building_parts(const Building *b,ArchitecturePartSink sink,void *context,int cutaway){
    if(!b||!sink||!room_is_source(b)||b->town>=TOWN_COUNT||!b->built||b->hp<=0)return false;
    RoomPlan p=room_plan(b);Vec3 raw=room_blueprint(b);float w=raw.x,d=raw.z;
    uint32_t seed=room_arch_seed(b);unsigned v=room_variant(b),town=b->town;
    static const float walls[6][4][3]={{{.92,.72,.53},{.86,.62,.55},{.87,.81,.62},{.67,.81,.73}},
        {{.76,.45,.29},{.91,.68,.43},{.71,.37,.32},{.84,.58,.37}},{{.81,.82,.75},{.67,.75,.78},{.74,.63,.50},{.84,.72,.65}},
        {{.61,.79,.64},{.82,.76,.49},{.69,.75,.54},{.66,.80,.79}},{{.94,.79,.54},{.89,.67,.39},{.78,.81,.62},{.88,.77,.63}},
        {{.46,.47,.52},{.66,.50,.40},{.52,.57,.55},{.62,.54,.66}}};
    static const float roofs[6][4][3]={{{.60,.25,.36},{.42,.48,.55},{.75,.40,.29},{.42,.38,.66}},
        {{.34,.47,.46},{.47,.35,.30},{.36,.40,.49},{.54,.39,.33}},{{.39,.50,.56},{.33,.36,.45},{.55,.37,.36},{.41,.52,.45}},
        {{.25,.48,.44},{.61,.53,.27},{.33,.60,.45},{.43,.36,.31}},{{.68,.35,.23},{.49,.53,.37},{.58,.34,.39},{.53,.42,.28}},
        {{.30,.35,.38},{.47,.30,.43},{.36,.44,.48},{.55,.39,.30}}};
    static const int themes[]={0,1,2,3,0,1};
    Architect ctx={.sink=sink,.context=context,.town=town,.theme=themes[town],.variant=v,.role=b->role,.seed=seed,
        .wall=RGB(walls[town][v][0],walls[town][v][1],walls[town][v][2]),.roof=RGB(roofs[town][v][0],roofs[town][v][1],roofs[town][v][2]),
        .wood=town==5?RGB(.29f,.27f,.32f):RGB(.40f,.24f,.17f),.trim=town==3?RGB(.81f,.69f,.38f):RGB(.82f,.53f,.31f),
        .stone=town==5?RGB(.40f,.40f,.46f):RGB(.53f,.48f,.41f),
        .wall_surface=town==5?"painted-cutstone":town==1?"painted-brick":town==3?"timber":"painted-plaster",
        .roof_surface=town==3&&v%2==0?"painted-thatch":town==5||town==1||town==2?"painted-slate":"painted-shingles"};
    Architect *a=&ctx;
    Mat4 root=transform_matrix((Transform){b->pos,V3(p.sx,p.sy,p.sz),quat_axis(V3(0,1,0),b->yaw)});
    float deck=p.deck/p.sy,level=p.level/p.sy,upper=p.upper_height/p.sy;
    float gap=p.gap/p.sx,door=p.door_height/p.sy,front=.5f*d*(p.round?cosf(LEAF_PI/p.sides):1);
    float top=deck+level+(p.upper&&!p.round?upper:0);
    static const float rises[]={1.62f,1.90f,2.10f,1.82f,.77f,1.65f,1.64f,1.64f,1.64f,1.64f,1.64f};
    float roofh=1.23f*(p.roof==ROOF_GABLE&&town==2?2.56f:rises[p.roof]);
    if(cutaway>=0){
        /* Keep the selected storey roofless for the native indoor camera.
           Wall scopes, openings, tint and geometry are otherwise the same
           source shell, never substituted by approximate window rectangles. */
        if(cutaway==1){
            if(!p.upper)return false;
            float s=p.round?.61f:1;
            shell(a,at(root,0,deck+level+(p.round?.10f:0),0),w*s,d*s,upper,p.round,p.sides,gap,door,seed+17,true);
        }else shell(a,at(root,0,deck,0),w,d,level,p.round,p.sides,gap,door,seed,false);
        return true;
    }
    if(town==3){
        BOX(0,deck-.13f,0,w+.28f,.26f,d+.28f,a->wood,"timber");
        for(int x=-1;x<=1;x+=2)for(int z=-1;z<=1;z+=2){
            P("cylinder",x*.42f*w,0,z*.41f*d,.17f,deck,.17f,a->wood,"timber");
            part(a,root,"box",x*.42f*w,.5f*deck,z*.41f*d,.08f,.08f,.41f,a->trim,"timber",0,0,.32f,0);
        }
        part(a,root,"ARCHITECT-STAIRS",0,0,.5f*d+.45f,1.4f,deck,.90f,a->wood,"timber",LEAF_PI,0,0,0);
    }else if(p.round)P("cylinder",0,0,0,.5f*w,deck,.5f*d,a->stone,"painted-cutstone");
    else BOX(0,.5f*deck,0,w+.12f,deck,d+.12f,a->stone,"painted-cutstone");
    shell(a,at(root,0,deck,0),w,d,level,p.round,p.sides,gap,door,seed,false);
    if(p.upper&&p.round){
        P("cylinder",0,deck+level-.08f,0,.5f*w+.19f,.17f,.5f*d+.19f,a->roof,a->roof_surface);
        shell(a,at(root,0,deck+level+.10f,0),w*.61f,d*.61f,upper,true,p.sides,gap,door,seed+17,true);
        roof_at(a,root,p.roof,true,deck+level+.10f+upper,w*.61f,d*.61f,roofh);
        P("SCULPTOR-FINIAL",0,deck+level+upper+roofh+.12f,0,.53f,.67f,.53f,a->trim,"glaze");
    }else{
        if(p.upper){
            shell(a,at(root,0,deck+level,0),w,d,upper,false,p.sides,gap,door,seed+17,true);
            BOX(0,deck+level,0,w+.12f,.14f,d+.12f,a->wood,"timber");
        }
        roof_at(a,root,p.roof,p.round,top,w,d,roofh);
    }
    if(town==5){
        chimney(a,root,-.27f*w,-.21f*d,top,1.9f+roofh);
        if(b->role==WORKSHOP||b->role==HALL)chimney(a,root,.23f*w,-.20f*d,top,1.4f+roofh);
        P("ARCHITECT-EMBLEM-STEPPE",0,deck+1.85f,.5f*d+.16f,.64f,.64f,1,a->trim,"gold");
        part(a,root,"pyramid",.33f*w,1.15f,.5f*d+.21f,.23f,.49f,.23f,RGB(.31f,.77f,.82f),"glaze",0,0,0,.22f);
    }else if(town==2){
        chimney(a,root,.24f*w,-.25f*d,top,1.15f+roofh);
        for(int s=-1;s<=1;s+=2)part(a,root,"box",s*.31f*w,deck+.55f*level,.5f*d+.15f,.09f,.40f*level,.08f,a->wood,"timber",0,0,s*.35f,0);
        if(p.upper)BOX(0,deck+level+.25f,.5f*d+.23f,.73f*w,.17f,.66f,a->wood,"timber");
    }else if(town==1){
        chimney(a,root,.31f*w,-.21f*d,top,.95f+roofh+.21f*v);
        if(b->role==STOREHOUSE||b->role==WORKSHOP||b->role==HALL)chimney(a,root,-.30f*w,-.22f*d,top,1.45f+roofh);
        P("PAINTED-PLAQUE",0,deck+2.25f,.5f*d+.17f,1.40f,.38f,.55f,a->trim,"painted-brick");
        P("PRECISION-GEAR",.30f*w,top+.36f,.5f*d+.18f,.52f,.52f,.52f,a->stone,"iron");
    }else if(town==4){
        chimney(a,root,-.29f*w,-.20f*d,top,.65f+roofh);
        if(b->role==HALL||b->role==WORKSHOP||b->role==STOREHOUSE){
            part(a,root,"disc",0,top+.55f*roofh,.5f*d+.29f,.50f,.50f,.50f,a->trim,"timber",0,1.5708f,0,0);
            for(int i=0;i<4;i++){float angle=.38f+i*LEAF_PI/2;
                part(a,root,"PAINTED-BEAM",-.67f*sinf(angle),top+.55f*roofh+.67f*cosf(angle),.5f*d+.39f,.12f,.56f,.043f,a->wood,"timber",0,0,angle,0);}
        }
    }else if(town==0){
        for(int s=-1;s<=1;s+=2){
            P("FOUNDRY-LANTERN-CAGE",s*.30f*w,deck+1.5f,.42f*d+.21f,.36f,.42f,.36f,a->wood,"timber");
            part(a,root,"egg",s*.30f*w,deck+1.5f,.42f*d+.21f,.11f,.15f,.11f,RGB(.98f,.68f,.34f),"paper",0,0,0,.22f);}
    }else if(town==3)P("FOUNDRY-LOTUS",0,top+roofh,0,.52f,.54f,.52f,a->trim,"glaze");
    if(town==3||b->role==SHOP||b->role==WORKSHOP||v%2==0){
        float z=front+.21f,pw=fminf(w-.6f,2.1f+.48f*v);
        BOX(0,deck+2.48f,z,pw,.12f,.62f,a->trim,town==1||town==2||town==4?"cloth":"timber");
        for(int s=-1;s<=1;s+=2)P("cylinder",s*.44f*pw,deck,z+.26f,.085f,2.47f,.085f,a->wood,"timber");
        if(b->role==SHOP||b->role==WORKSHOP)P("PAINTED-PLAQUE",0,deck+1.75f,z+.34f,1.08f,.32f,.45f,a->trim,"timber");
    }
    if(b->role==HOME){float x=w*(seed%2==0?-.29f:.29f),z=.5f*d+.12f;
        BOX(x,deck+.23f,z,.88f,.24f,.28f,a->wood,"timber");
        for(unsigned i=0;i<2+v;i++)P("tuft",x+i*.20f-.27f,deck+.35f,z,.15f,.24f,.15f,
            town==1||town==2||town==4?RGB(.49f,.65f,.31f):RGB(.74f,.50f,.58f),"leaf");
    }
    return true;
}
#undef BOX
#undef P
bool model_source_building_parts(const Building *b,ArchitecturePartSink sink,void *context){
    return building_parts(b,sink,context,-1);
}
typedef struct {char key[48];Mesh full,compact;bool loaded,tried_low;} CachedKit;
static CachedKit kit[64];static unsigned kit_count;
static const Mesh *kit_mesh(const char *key){
    /* Neutral shapes are native immutable source-equivalent catalogue units. */
    if(key[0]>='a'&&key[0]<='z')return leaf_unit_mesh_cached(key);
    unsigned i;for(i=0;i<kit_count;i++)if(!strcmp(kit[i].key,key))break;
    if(i==kit_count){if(kit_count>=64)return NULL;snprintf(kit[i].key,sizeof kit[i].key,"%s",key);kit_count++;}
    CachedKit *k=&kit[i];
    if(!k->loaded){
        if(!leaf_reference_mesh(key,&k->full))return NULL;
        k->loaded=true;
    }
    /* Retain opening/frame topology and hard profiles; only simplify dense
       decorative sculpts once and reuse the result on economical devices. */
    if(leaf_unit_mesh_economy_enabled()&&k->full.count>9000&&strncmp(key,"ARCHITECT-WALL",14)&&strncmp(key,"ARCHITECT-FRAME",15)&&strncmp(key,"ARCHITECT-INSERT",16)){
        if(!k->tried_low){k->tried_low=true;leaf_mesh_reduce_relative(&k->full,.12f,&k->compact);}
        if(k->compact.count)return &k->compact;
    }
    return &k->full;
}
void model_architecture_cache_destroy(void){
    for(unsigned i=0;i<kit_count;i++){mesh_free(&kit[i].full);mesh_free(&kit[i].compact);}
    memset(kit,0,sizeof kit);kit_count=0;
}
typedef struct {Mesh *mesh;bool complete;} BuildParts;
static Vec3 apply_matrix(Mat4 m,Vec3 p){
    return V3(m.m[0]*p.x+m.m[4]*p.y+m.m[8]*p.z+m.m[12],
              m.m[1]*p.x+m.m[5]*p.y+m.m[9]*p.z+m.m[13],
              m.m[2]*p.x+m.m[6]*p.y+m.m[10]*p.z+m.m[14]);
}
static void emit_mesh(void *context,const char *key,Mat4 mat,Color tint,const char *surface,float emissive){
    BuildParts *state=context;if(!state->complete)return;
    const Mesh *source=kit_mesh(key);if(!source||!source->count){state->complete=false;return;}
    Mesh *m=state->mesh;size_t first=m->count,n=source->count;
    Vertex *out=mesh_extend(m,n);if(!out){state->complete=false;return;}
    Vec3 x=V3(mat.m[0],mat.m[1],mat.m[2]),y=V3(mat.m[4],mat.m[5],mat.m[6]),z=V3(mat.m[8],mat.m[9],mat.m[10]);
    Vec3 nx=vcross(y,z),ny=vcross(z,x),nz=vcross(x,y);
    float sign=vdot(nx,x)<0?-1:1;
    for(size_t i=0;i<n;i++){
        Vertex v=source->v[i];v.position=apply_matrix(mat,v.position);
        v.normal=vunit(vmul(vadd(vmul(nx,v.normal.x),vadd(vmul(ny,v.normal.y),vmul(nz,v.normal.z))),sign));
        v.color=RGBA(v.color.r*tint.r,v.color.g*tint.g,v.color.b*tint.b,v.color.a*tint.a);out[i]=v;
    }
    const char *material=surface;
    LeafPaintPattern pigment=0;
    if(!strcmp(surface,"painted-brick")){material="stone";pigment=LEAF_PAINT_BRICK;}
    else if(!strcmp(surface,"painted-cutstone")){material="stone";pigment=LEAF_PAINT_CUTSTONE;}
    else if(!strcmp(surface,"painted-plaster")){material="paper";pigment=LEAF_PAINT_PLASTER;}
    else if(!strcmp(surface,"painted-thatch")){material="straw";pigment=LEAF_PAINT_THATCH;}
    else if(!strcmp(surface,"painted-slate")){material="stone";pigment=LEAF_PAINT_SLATE;}
    else if(!strcmp(surface,"painted-shingles")){material="timber";pigment=LEAF_PAINT_SHINGLE;}
    else if(!strcmp(surface,"wood")||!strcmp(surface,"timber"))pigment=LEAF_PAINT_TIMBER;
    else if(!strcmp(surface,"stone"))pigment=LEAF_PAINT_STONE;
    else if(!strcmp(surface,"tile")){material="stone";pigment=LEAF_PAINT_STONE;}
    else if(!strcmp(surface,"straw"))pigment=LEAF_PAINT_STRAW;
    else if(!strcmp(surface,"cloth"))pigment=LEAF_PAINT_CLOTH;
    const LeafSurface *preset=leaf_surface_preset(material);
    if(preset){LeafSurface s=*preset;s.emission=emissive;mesh_surface_range(m,first,&s,false);}
    if(pigment)mesh_architecture_pigment(m,first,pigment);
}
bool model_source_building_exterior(Mesh *m,const Building *b){
    size_t first=m->count;
    BuildParts state={m,true};
    if(!model_source_building_parts(b,emit_mesh,&state)||!state.complete||m->failed){m->count=first;m->failed=false;return false;}
    return true;
}

/* Source room-mark-parts and room-door-parts: the opening remains a
 * physically separate, live animated leaf, never baked into the facade. */
static Mat4 building_source_root(const Building *b,RoomPlan p){
    return transform_matrix((Transform){b->pos,V3(p.sx,p.sy,p.sz),quat_axis(V3(0,1,0),b->yaw)});
}
#define P(K,X,Y,Z,SX,SY,SZ,C,M) part(a,root,K,X,Y,Z,SX,SY,SZ,C,M,0,0,0,0)
#define BOX(X,Y,Z,W,H,D,C,M) P("box",X,Y,Z,(W)*.5f,(H)*.5f,(D)*.5f,C,M)
bool model_source_room_mark(Mesh *m,const Building *b){
    if(!room_is_source(b))return false;
    if(b->role!=SHOP&&b->role!=WORKSHOP&&b->role!=STOREHOUSE&&b->role!=HALL)return true;
    RoomPlan p=room_plan(b);Vec3 raw=room_blueprint(b);Mat4 root=building_source_root(b,p);
    BuildParts state={m,true};Architect ctx={.sink=emit_mesh,.context=&state};Architect *a=&ctx;
    Color wood=RGB(.32f,.20f,.17f),color=b->role==SHOP?RGB(.30f,.65f,.43f):b->role==WORKSHOP?RGB(.55f,.33f,.20f):
        b->role==STOREHOUSE?RGB(.76f,.59f,.26f):RGB(.35f,.36f,.69f);
    float z=room_front(p,false)/p.sz+.31f,deck=p.deck/p.sy;
    float sx=.33f*raw.x*(p.round?2*sinf(LEAF_PI/p.sides):1),sy=deck+2.03f,zz=z+.22f;
    BOX(sx,sy+.60f,zz,.10f,.10f,.65f,wood,"timber");BOX(sx,sy,zz,.88f,.65f,.14f,wood,"timber");
    BOX(sx,sy,zz+.09f,.77f,.54f,.06f,color,"painted-plaster");
    if(b->role==SHOP){
        P("egg",sx,sy-.035f,zz+.16f,.19f,.17f,.055f,RGB(1,.82f,.40f),"gold");
        part(a,root,"torus",sx,sy+.11f,zz+.16f,.085f,.085f,.08f,RGB(1,.87f,.54f),"gold",0,1.5708f,0,0);
        for(int i=0;i<7;i++)BOX((i-3)*.37f,deck+p.door_height/p.sy+.18f,z+.35f,.37f,.085f,1.05f,i%2?RGB(.94f,.82f,.56f):color,"cloth");
    }else if(b->role==WORKSHOP){
        part(a,root,"box",sx-.06f,sy-.027f,zz+.15f,.215f,.0375f,.0375f,RGB(.94f,.82f,.60f),"timber",0,0,-.72f,0);
        part(a,root,"box",sx+.09f,sy+.105f,zz+.15f,.115f,.055f,.0375f,RGB(.88f,.90f,.92f),"timber",0,0,.85f,0);
    }else if(b->role==STOREHOUSE){
        BOX(sx-.14f,sy-.05f,zz+.15f,.20f,.23f,.075f,RGB(.96f,.80f,.40f),"timber");
        BOX(sx+.14f,sy-.05f,zz+.15f,.20f,.23f,.075f,RGB(.96f,.80f,.40f),"timber");
    }else{
        BOX(sx,sy-.012f,zz+.15f,.08f,.42f,.075f,RGB(.94f,.78f,.41f),"timber");
        BOX(sx+.115f,sy+.12f,zz+.15f,.27f,.15f,.075f,RGB(.94f,.78f,.41f),"timber");
    }
    return state.complete;
}
bool model_source_room_door(Mesh *m,const Building *b,float angle){
    if(!room_is_source(b))return false;
    RoomPlan p=room_plan(b);float gap=p.gap/p.sx,h=p.door_height/p.sy;
    Mat4 root=turn(at(building_source_root(b,p),-.5f*gap,p.deck/p.sy,room_front(p,false)/p.sz+.045f),angle);
    BuildParts state={m,true};Architect ctx={.sink=emit_mesh,.context=&state};Architect *a=&ctx;
    BOX(.5f*gap,.5f*h,0,gap-.075f,h-.065f,.11f,RGB(.49f,.27f,.16f),"timber");
    BOX(.5f*gap,.27f*h,.065f,gap-.12f,.07f,.05f,RGB(.32f,.18f,.12f),"timber");
    BOX(.5f*gap,.74f*h,.065f,gap-.12f,.07f,.05f,RGB(.32f,.18f,.12f),"timber");
    P("sphere",gap-.19f,.51f*h,.092f,.06f,.06f,.055f,RGB(.85f,.65f,.29f),"gold");
    return state.complete;
}
#undef BOX
#undef P

#define P(K,X,Y,Z,SX,SY,SZ,C,M) part(a,root,K,X,Y,Z,SX,SY,SZ,C,M,0,0,0,0)
bool model_source_structure(Mesh *m,ModelRoot r,SourceStructure kind,int town,float clock){
    size_t first=m->count;BuildParts state={m,true};Architect ctx={.sink=emit_mesh,.context=&state};Architect *a=&ctx;
    Mat4 root=transform_matrix((Transform){r.origin,V3(r.scale,r.scale,r.scale),quat_axis(V3(0,1,0),r.yaw)});
    static const unsigned themes[]={0,1,2,3,0,1};
    unsigned theme=town>=0&&town<6?themes[town]:0;
    Color roof=theme==0?RGB(.52f,.25f,.37f):theme==1?RGB(.70f,.31f,.17f):theme==2?RGB(.67f,.80f,.87f):RGB(.19f,.37f,.36f);
    bool human=town>=0&&town<6&&town_defs[town].human;
    const char *emblems[]={"ARCHITECT-EMBLEM-ORCHARD","ARCHITECT-EMBLEM-STEPPE","ARCHITECT-EMBLEM-SNOW","ARCHITECT-EMBLEM-FEN"};
    Color wood=RGB(.35f,.24f,.16f),white=RGB(1,1,1);
    switch(kind){
    case SOURCE_PAVILION:{
        wood=RGB(.50f,.25f,.17f);
        Color stone=RGB(.44f,.39f,.38f);roof=RGB(.32f,.22f,.25f);
        for(int x=-1;x<=1;x+=2)for(int z=-1;z<=1;z+=2){
            P("SCULPTOR-STONE-BASE",x*2.1f,.01f,z*1.7f,.49f,.40f,.49f,stone,"stone");
            P("cylinder",x*2.1f,.22f,z*1.7f,.20f,2.85f,.20f,wood,"timber");
        }
        for(int i=-1;i<=1;i+=2){P("box",0,2.96f,i*1.7f,2.46f,.16f,.19f,wood,"timber");P("box",i*2.1f,2.96f,0,.15f,.15f,1.95f,wood,"timber");}
        P("FRONTIER-ROOF",0,3,0,2.85f,.76f,2.28f,roof,"tile");
        part(a,root,"cylinder",0,3.93f,-2.30f,.12f,4.60f,.12f,RGB(.57f,.34f,.20f),"timber",0,1.5708f,0,0);
        P("cylinder",0,.08f,-.65f,.78f,.50f,.78f,wood,"timber");
        P("cylinder",0,.52f,-.65f,1.06f,.12f,1.06f,RGB(.68f,.43f,.26f),"timber");
        for(int i=-1;i<=1;i++)P("frustum",i*.48f,.66f,-.58f,.17f,.18f,.17f,RGB(.63f,.78f,.63f),"glaze");
        part(a,root,"egg",0,2.54f,1.6f,.32f,.45f,.32f,RGB(.97f,.67f,.36f),"paper",0,0,0,.38f);break;}
    case SOURCE_FERRY:
        P("box",0,.16f,0,3.8f,.17f,2.2f,RGB(.46f,.32f,.19f),"timber");
        for(int i=0;i<6;i++)P("cylinder",(i%3)*3.f-3,0,i<3?-1.8f:1.8f,.13f,1.5f,.13f,RGB(.32f,.22f,.16f),"timber");
        part(a,root,"box",0,2.6f,-.5f,1.35f,1.1f,.06f,RGB(.84f,.64f,.32f),"cloth",0,.08f,0,0);
        P("cylinder",0,.2f,-.6f,.11f,4.1f,.11f,RGB(.37f,.24f,.16f),"timber");break;
    case SOURCE_CAVE:{
        Color rock=town==1?RGB(.57f,.34f,.23f):town==2?RGB(.48f,.59f,.65f):RGB(.32f,.43f,.33f);
        Color gem=town==1?RGB(1,.61f,.25f):town==2?RGB(.52f,.89f,1):RGB(.35f,1,.65f);
        P("CAVERN-OUTER",0,0,0,1,1,1,rock,"stone");P("CAVERN-INNER",0,0,0,1,1,1,shade(rock,.72f),"stone");
        for(int i=0;i<12;i++)part(a,root,"BOULDER-A",(i%2?1:-1)*(5+.8f*sinf(i)),1.9f,i*2.5f-13.5f,2,2.7f,2.9f,rock,"stone",i*1.7f,.20f,.12f,0);
        for(int i=0;i<16;i++){
            part(a,root,"cone",2.5f*sinf(i*2.3f),3.8f,i*1.7f-13,.25f,.55f+.22f*sinf(i),.30f,rock,"stone",0,LEAF_PI,0,0);
            P("cone",(i%2?1:-1)*3.35f,0,i*1.7f-13,.31f,.5f+.24f*cosf(i),.31f,rock,"stone");
        }
        for(int i=0;i<7;i++)part(a,root,"pyramid",(i%2?1:-1)*2.6f,.46f,i*3.3f-10,.45f,.95f,.35f,gem,"glaze",i*.6f,0,.25f,.5f+.1f*sinf(clock));break;}
    case SOURCE_STALL:
        P("box",0,.72f,0,1.75f,.65f,.85f,wood,"timber");
        for(int x=-1;x<=1;x+=2){P("box",x*1.55f,1.50f,.65f,.10f,1.5f,.10f,wood,"timber");P("frustum",x*.9f,1.39f,.1f,.31f,.36f,.31f,RGB(.82f,.65f,.38f),"straw");}
        P("FRONTIER-ROOF",0,2.75f,0,2.08f,.55f,1.4f,roof,"cloth");
        P("egg",.9f,1.78f,.1f,.27f,.18f,.25f,RGB(.96f,.94f,.77f),"paper");
        P("egg",-.9f,1.70f,.12f,.23f,.28f,.23f,RGB(.35f,.61f,.53f),"glaze");
        for(int i=0;i<3;i++){float x=i*.52f-.52f;P("box",x,1.35f,-.28f,.23f,.15f,.28f,RGB(.56f,.39f,.24f),"timber");
            if(theme==0)P("egg",x,1.56f,-.28f,.18f,.16f,.19f,RGB(.94f,.63f,.30f),"paper");
            else if(theme==1)P("egg",x,1.55f,-.28f,.18f,.18f,.21f,RGB(.74f,.52f,.34f),"stone");
            else if(theme==2)part(a,root,"pyramid",x,1.60f,-.28f,.15f,.30f,.16f,RGB(.47f,.83f,.95f),"glaze",i*.7f,.12f,.2f,0);
            else P("egg",x,1.62f,-.28f,.22f,.25f,.19f,RGB(.81f,.73f,.52f),"cloth");}
        P(emblems[theme],0,2.52f,1.17f,.52f,.52f,.7f,white,"glaze");break;
    case SOURCE_GATE:
        P("FOUNDRY-GATE",0,0,0,1,1,1,roof,"timber");
        for(int s=-1;s<=1;s+=2){
            P("FOUNDRY-ARCH-TRIM",0,0,s*.41f,1,1,1,RGB(.78f,.60f,.37f),"timber");
            P("box",s*4.02f,.2f,0,.86f,.22f,.58f,RGB(.57f,.50f,.45f),"stone");
            P("SCULPTOR-VINE-PANEL",s*4.14f,2.12f,.47f,1,1,1,white,"timber");
            part(a,root,"SCULPTOR-VINE-PANEL",s*4.14f,2.12f,-.47f,1,1,1,white,"timber",LEAF_PI,0,0,0);
            P("SCULPTOR-FINIAL",s*3.95f,5.51f,.30f,.74f,.74f,.74f,white,"glaze");
            part(a,root,"egg",s*4.f,3.45f,.63f,.28f,.36f,.28f,RGB(1,.67f,.35f),"paper",0,0,0,.70f);}
        P(emblems[theme],0,7.73f,.50f,1,1,1,white,"glaze");
        part(a,root,"SCULPTOR-MOON-RELIEF",0,7.73f,-.50f,1,1,1,white,"glaze",LEAF_PI,0,0,0);break;
    case SOURCE_GARDEN:{
        Color leaf=theme==2?RGB(.58f,.72f,.49f):RGB(.38f,.66f,.29f),border=RGB(.52f,.35f,.24f);
        P("box",0,.06f,0,3.3f,.08f,2.6f,RGB(.40f,.28f,.20f),"matte");
        for(int s=-1;s<=1;s+=2){
            P("box",s*3.2f,.16f,0,.12f,.12f,2.6f,border,"timber");
            P("box",0,.16f,s*2.55f,3.3f,.12f,.12f,border,"timber");
            P("box",s*1.55f,.20f,0,.32f,.14f,2.1f,leaf,"matte");
            P("egg",s*1.55f,.34f,1.3f,.43f,.25f,.42f,leaf,"matte");}
        P("box",0,.20f,0,.34f,.14f,2.1f,leaf,"matte");P("egg",0,.34f,-1.1f,.44f,.25f,.40f,leaf,"matte");
        P("ORGANIC-GARDEN-TREE",0,.18f,-1.1f,1,1,1,RGB(.96f,.93f,.90f),"bark");
        P("CROWN",-1.01f,2.46f,-.95f,.77f,.40f,.65f,leaf,"leaf");P("CROWN",.99f,2.32f,-.82f,.76f,.38f,.61f,leaf,"leaf");
        P("CROWN",.15f,2.97f,-1.08f,.81f,.48f,.72f,leaf,"leaf");P("CROWN",.36f,2.47f,-1.95f,.60f,.36f,.58f,leaf,"leaf");
        for(int i=0;i<5;i++){
            part(a,root,"ORGANIC-LEAF",.61f,2.52f,-.42f,.75f,.75f,.75f,white,"storybook-default",i*1.25664f,.55f,.52f,0);
            part(a,root,"ORGANIC-LEAF",-.62f,2.47f,-.60f,.70f,.70f,.70f,white,"storybook-default",i*1.25664f,.60f,-.52f,0);}
        break;}
    case SOURCE_LANTERN:
        if(human){
            Color iron=RGB(.22f,.25f,.26f);
            P("cylinder",0,0,0,.22f,.12f,.22f,RGB(.23f,.24f,.25f),"iron");
            P("cylinder",0,0,0,.065f,2.2f,.065f,RGB(.20f,.23f,.26f),"iron");
            P("box",.13f,2.16f,0,.20f,.035f,.045f,iron,"iron");
            part(a,root,"egg",.32f,2.02f,0,.15f,.24f,.15f,RGB(.92f,.75f,.38f),"glaze",0,0,0,.5f);
            P("dome",.32f,2.20f,0,.21f,.13f,.21f,iron,"iron");P("torus",.32f,1.85f,0,.15f,.07f,.15f,iron,"iron");
        }else{
            P("SCULPTOR-STONE-BASE",0,0,0,1,1,1,white,"stone");
            P("cylinder",0,.35f,0,.12f,2,.12f,RGB(.34f,.22f,.15f),"timber");
            part(a,root,"egg",0,2.62f,0,.34f,.38f,.34f,RGB(1,.74f,.32f),"paper",0,0,0,.5f+.4f*sinf(.2f*clock));
            P("FOUNDRY-LANTERN-CAGE",0,2.62f,0,1,1,1,RGB(.43f,.29f,.20f),"timber");
            P("FOUNDRY-LOTUS",0,2.14f,0,1,1,1,RGB(.72f,.37f,.39f),"glaze");
            P("SCULPTOR-LANTERN-CAP",0,2.99f,0,1,1,1,white,"glaze");P("SCULPTOR-FINIAL",0,3.48f,0,.38f,.38f,.38f,white,"glaze");
        }break;
    case SOURCE_WELL:
        if(human){
            Color stone=RGB(.52f,.46f,.43f);wood=RGB(.35f,.23f,.17f);
            P("cylinder",0,0,0,1.66f,.22f,1.66f,stone,"stone");
            P("disc",0,.42f,0,1.10f,1,1.10f,RGB(.30f,.53f,.60f),"matte");
            P("torus",0,.65f,0,1.28f,.55f,1.28f,RGB(.74f,.66f,.55f),"stone");
            for(int x=-1;x<=1;x+=2)P("box",x*1.30f,1.6f,0,.14f,1.55f,.14f,wood,"timber");
            P("box",0,2.95f,0,1.51f,.16f,.16f,wood,"timber");P("FRONTIER-ROOF",0,3.05f,0,1.8f,.70f,1.14f,roof,"timber");
            P("cylinder",0,1.17f,0,.04f,1,.04f,RGB(.66f,.49f,.31f),"timber");P("frustum",0,.43f,0,.36f,.45f,.36f,wood,"timber");
        }else{
            Color glow=theme==3?RGB(.54f,.92f,.68f):theme==1?RGB(.96f,.65f,.28f):RGB(.63f,.65f,.98f);
            float h=1.52f+.13f*sinf(clock*1.8f);
            P("cylinder",0,0,0,1.62f,.23f,1.62f,RGB(.55f,.46f,.43f),"stone");
            P("torus",0,.49f,0,1.25f,.28f,1.25f,RGB(.70f,.62f,.49f),"stone");
            part(a,root,"disc",0,.44f,0,1.12f,1,1.12f,glow,"glaze",0,0,0,.20f);
            for(int i=0;i<4;i++){float angle=i*LEAF_TAU/4,x=1.23f*sinf(angle),z=1.23f*cosf(angle);
                P("PRECISION-FLUTED",x,0,z,.13f,1.10f,.13f,RGB(.67f,.58f,.45f),"stone");
                part(a,root,"egg",x,1.2f,z,.16f,.25f,.16f,glow,"glaze",0,0,0,.9f);}
            part(a,root,"torus",0,h,0,.86f,.045f,.86f,glow,"glaze",clock*.4f,.18f,.15f,1.15f);
            part(a,root,"egg",0,h,0,.29f,.58f,.29f,glow,"glaze",clock*.5f,0,0,1.2f);
            part(a,root,"torus",0,h+.62f,0,.52f,.035f,.52f,RGB(.90f,.72f,.37f),"gold",0,.25f,.1f,.35f);
        }break;
    case SOURCE_FARM:{
        Color crop=theme==3?RGB(.44f,.65f,.23f):RGB(.84f,.66f,.27f);
        float growth=.28f+.72f*smoothstep(0,17,fmodf(clock,20));
        P("box",0,.045f,0,4.6f,.05f,3.1f,RGB(.29f,.18f,.10f),"stone");
        for(int i=0;i<6;i++)P("box",0,.12f,i*.96f-2.4f,4.4f,.075f,.30f,RGB(.41f,.27f,.15f),"timber");
        for(int i=0;i<54;i++)part(a,root,"tuft",i%9*.96f-3.84f,.18f,i/9*.96f-2.4f,.30f,growth*(.65f+.07f*sinf(i+clock*.6f)),.30f,crop,"leaf",.8f*(i%5),0,0,0);
        for(int i=0;i<4;i++)P("cylinder",i%2?4.7f:-4.7f,0,i<2?-3.2f:3.2f,.08f,.65f,.08f,RGB(.47f,.29f,.15f),"timber");break;}
    }
    if(!state.complete||m->failed){m->count=first;m->failed=false;return false;}return true;
}
#undef P

/* Room furniture uses the same scaled room-layout as collision, but the
 * source model recipes operate in local metres before the entity transform. */
#define P(K,X,Y,Z,SX,SY,SZ,C,M) part(a,root,K,X,Y,Z,SX,SY,SZ,C,M,0,0,0,0)
#define BOX(X,Y,Z,W,H,D,C,M) P("box",X,Y,Z,(W)*.5f,(H)*.5f,(D)*.5f,C,M)
static void furniture_table(Architect *a,Mat4 root,float x,float z,float w,float d,float h,Color wood,Color plank){
    BOX(x,h,z,w,.08f,d,plank,"timber");
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2)
        BOX(x+i*.41f*w,.5f*h,z+j*.39f*d,.09f,h,.09f,wood,"timber");
}
bool model_source_furniture_parts(const Building *b,int floor,ArchitecturePartSink sink,void *context){
    if(!b||!sink||!room_is_source(b)||!b->built||b->hp<=0||floor<0||floor>1)return false;
    RoomPlan p=room_plan(b);if(floor==1&&!p.upper)return false;
    Vec3 raw=room_blueprint(b);
    float scale=room_scale(p,floor==1), w=raw.x*scale,d=raw.z*scale;
    float f=floor==1?p.upper_floor/p.sy:p.deck/p.sy+.035f;
    Mat4 root=at(building_source_root(b,p),0,f,0);
    Architect ctx={.sink=sink,.context=context};Architect *a=&ctx;
    Color wood=RGB(.43f,.26f,.16f),plank=RGB(.67f,.44f,.25f),
          linen=b->town==3?RGB(.43f,.69f,.65f):b->town==5?RGB(.62f,.54f,.70f):RGB(.76f,.45f,.39f),
          stone=RGB(.52f,.54f,.56f),gold=RGB(.91f,.72f,.37f);
    if(p.round){
        float c=cosf(LEAF_PI/p.sides);P("cylinder",0,-.065f,0,.5f*w*c,.065f,.5f*d*c,plank,"timber");
    }else BOX(0,-.045f,0,w-.18f,.09f,d-.18f,plank,"timber");
    BOX(0,.008f,.20f*d,fminf(2.55f,.37f*w),.025f,fminf(2.65f,.36f*d),linen,"cloth");
    RoomContents contents=room_contents(b,floor);
    for(size_t k=0;k<contents.count;k++){
        RoomSlot s=contents.slots[k];
        float x=s.x/p.sx,z=s.z/p.sz,width=s.width/p.sx,depth=s.depth/p.sz;
        switch(s.kind){
        case ROOM_BED:
            BOX(x,.21f,z,width,.23f,depth,wood,"timber");
            BOX(x,.40f,z,width-.07f,.15f,depth-.08f,RGB(.86f,.83f,.70f),"cloth");
            BOX(x,.50f,z+.14f,width-.08f,.10f,depth*.65f,linen,"cloth");
            P("egg",x,.54f,z-.34f*depth,.39f*width,.09f,.23f,RGB(.95f,.91f,.80f),"cloth");
            BOX(x,.53f,z-.5f*depth,width,.63f,.09f,wood,"timber");break;
        case ROOM_TABLE:
            furniture_table(a,root,x,z,width,depth,.57f,wood,plank);
            P("frustum",x-.12f,.64f,z,.12f,.17f,.12f,stone,"glaze");
            P("egg",x+.19f,.67f,z,.10f,.08f,.10f,gold,"glaze");break;
        case ROOM_PARTITION:
            BOX(x,.80f,z,width,1.60f,depth,RGB(.87f,.77f,.59f),"painted-plaster");
            BOX(x,1.62f,z,width+.08f,.11f,depth+.04f,wood,"timber");
            for(int i=-1;i<=1;i+=2)BOX(x+i*.49f*width,.80f,z,.13f,1.62f,depth+.03f,wood,"timber");break;
        case ROOM_HEARTH:
            BOX(x,.22f,z,width,.44f,depth,stone,"painted-brick");
            BOX(x,.72f,z-.18f,width,1,.18f,stone,"painted-brick");
            BOX(x,1.18f,z,width+.12f,.15f,depth+.15f,plank,"timber");
            BOX(x,.49f,z+.1f,.67f*width,.48f,.12f,RGB(.20f,.13f,.12f),"iron");
            part(a,root,"sphere",x,.48f,z+.20f,.25f,.15f,.12f,RGB(1,.50f,.18f),"glaze",0,0,0,.60f);break;
        case ROOM_DISPLAY:
            furniture_table(a,root,x,z,width,depth,.74f,wood,plank);
            BOX(x,.80f,z,.65f*width,.10f,.72f*depth,linen,"cloth");
            for(int i=0;i<3;i++)P("frustum",x+(i-1)*.27f,.88f,z,.12f,.23f,.12f,i%2?linen:gold,"glaze");break;
        case ROOM_STOOL:furniture_table(a,root,x,z,width,depth,.39f,wood,plank);break;
        case ROOM_BENCH:furniture_table(a,root,x,z,width,depth,.37f,wood,plank);break;
        case ROOM_COUNTER:
            BOX(x,.43f,z,width,.86f,depth,wood,"timber");
            BOX(x,.90f,z,width+.08f,.11f,depth+.12f,plank,"timber");
            for(int i=0;i<4;i++)P("egg",x+(i-1.5f)*.37f,1.04f,z,.13f,.13f,.13f,i%2?linen:gold,"glaze");break;
        case ROOM_GOODS:case ROOM_SHELF:
            BOX(x,.87f,z-.45f*depth,width,1.74f,.08f,wood,"timber");
            for(int i=-1;i<=1;i+=2)BOX(x+i*(.5f*width-.045f),.87f,z,.09f,1.74f,depth,wood,"timber");
            for(int i=0;i<3;i++){float y=.24f+i*.51f;
                BOX(x,y,z+.04f,width-.08f,.06f,depth+.14f,plank,"timber");
                for(int j=0;j<2;j++)P((i+j)%2?"cylinder":"frustum",x+(j?1:-1)*.22f*width,y+.035f,z,.12f,.23f,.12f,(i+j)%2?linen:gold,"glaze");
            }break;
        case ROOM_CHEST:
            BOX(x,.23f,z,width,.46f,depth,wood,"timber");
            BOX(x,.48f,z,width,.09f,depth,plank,"timber");
            BOX(x,.31f,z+.51f*depth,.14f,.14f,.04f,gold,"gold");break;
        case ROOM_WORKBENCH:
            furniture_table(a,root,x,z,width,depth,.71f,wood,plank);
            BOX(x+.20f,.81f,z,.34f,.13f,.12f,stone,"iron");
            BOX(x-.19f,.78f,z,.28f,.065f,.07f,wood,"timber");break;
        case ROOM_ANVIL:
            BOX(x,.21f,z,.48f,.42f,.50f,wood,"timber");
            BOX(x,.45f,z,.50f,.18f,.41f,stone,"iron");
            BOX(x,.61f,z,width,.17f,.33f,RGB(.33f,.35f,.40f),"iron");
            part(a,root,"cone",x+.34f,.60f,z,.18f,.39f,.14f,stone,"iron",0,0,-1.5708f,0);break;
        case ROOM_CRATE:
            BOX(x,.30f,z,width,.60f,depth,plank,"timber");
            BOX(x,.32f,z+.51f*depth,width,.09f,.045f,wood,"timber");break;
        case ROOM_SACK:
            P("egg",x,.32f,z,.50f*width,.34f,.50f*depth,RGB(.84f,.71f,.47f),"straw");break;
        case ROOM_COUNCIL:
            furniture_table(a,root,x,z,width,depth,.72f,wood,plank);
            for(int i=-1;i<=1;i++)P("egg",x+i*.48f,.82f,z,.12f,.04f,.09f,gold,"gold");break;
        case ROOM_STAIRS:
            if(floor==0)part(a,root,"ARCHITECT-STAIRS",x,0,z,width,p.level/p.sy,depth,wood,"timber",LEAF_PI,0,0,0);
            else BOX(x,.038f,z,width,.075f,depth,wood,"timber");break;
        }
    }
    float y=(floor?p.upper_height:p.level)/p.sy-.32f;
    P("FOUNDRY-LANTERN-CAGE",0,y,0,.25f,.30f,.25f,wood,"timber");
    part(a,root,"egg",0,y,0,.11f,.12f,.11f,RGB(1,.80f,.45f),"paper",0,0,0,.22f);
    return true;
}
bool model_source_room_furniture(Mesh *m,const Building *b,int floor){
    size_t first=m->count;BuildParts state={m,true};
    if(!model_source_furniture_parts(b,floor,emit_mesh,&state)||!state.complete||m->failed){
        m->count=first;m->failed=false;return false;
    }return true;
}
bool model_source_building_cutaway(Mesh *m,const Building *b,int floor){
    size_t first=m->count;BuildParts state={m,true};
    if(!building_parts(b,emit_mesh,&state,floor)||!state.complete||m->failed||
        !model_source_room_furniture(m,b,floor)){
        m->count=first;m->failed=false;return false;
    }return true;
}
#undef BOX
#undef P

/* R39 ruin-architecture: use authoritative collision wall segments, with
 * source tint noise, individual brick rows, exact arch frames and emblems. */
typedef struct {Color dark,stone,gold,accent;} RuinPalette;
static RuinPalette ruin_palette(int id){
    const RuinPalette p[]={
        {RGB(.39f,.49f,.37f),RGB(.62f,.66f,.49f),RGB(.91f,.71f,.36f),RGB(.31f,.67f,.51f)},
        {RGB(.55f,.30f,.19f),RGB(.84f,.59f,.36f),RGB(1,.74f,.31f),RGB(.85f,.33f,.20f)},
        {RGB(.32f,.44f,.52f),RGB(.66f,.75f,.80f),RGB(.67f,.94f,1),RGB(.41f,.65f,.84f)}};
    return p[id];
}
#define P(K,X,Y,Z,SX,SY,SZ,C,M) part(a,root,K,X,Y,Z,SX,SY,SZ,C,M,0,0,0,0)
#define BOX(X,Y,Z,W,H,D,C,M) P("box",X,Y,Z,(W)*.5f,(H)*.5f,(D)*.5f,C,M)
static void ruin_post(Architect *a,Mat4 root,RuinPalette p,float x,float z,float h){
    BOX(x,.24f,z,1.85f,.48f,1.85f,p.dark,"stone");
    P("cylinder",x,.48f,z,.64f,h-.85f,.64f,p.stone,"stone");
    BOX(x,h-.23f,z,1.65f,.46f,1.65f,p.dark,"stone");
    BOX(x,h,z,1.44f,.22f,1.44f,p.gold,"stone");
}
static void ruin_portal(Architect *a,Mat4 root,RuinPalette p,int id,float x,float z,float h){
    static const char *emblems[]={"ARCHITECT-EMBLEM-ORCHARD","ARCHITECT-EMBLEM-STEPPE","ARCHITECT-EMBLEM-SNOW"};
    P("ARCHITECT-FRAME-DOOR",x,.5f*h,z,9.6f,h,2.5f,p.gold,"stone");
    ruin_post(a,root,p,x-3.8f,z,h);ruin_post(a,root,p,x+3.8f,z,h);
    P(emblems[id],x,h+.48f,z+.64f,1.45f,1.45f,1.1f,p.gold,"gold");
}
static void ruin_wall(Architect *a,Mat4 root,RuinPalette p,RuinVisualWall wall){
    float dx=wall.bx-wall.ax,dz=wall.bz-wall.az,len=hypotf(dx,dz);
    float yaw=atan2f(-dz,dx);unsigned n=(unsigned)ceilf(len/2),rows=(unsigned)fmaxf(2,roundf(wall.height/.68f));
    float w=len/n,rh=wall.height/rows;
    for(unsigned row=0;row<rows;row++)for(unsigned i=0;i<n;i++){
        float f=(i+.5f)/n,h=row==rows-1?rh*(.65f+.34f*leaf_unit(leaf_hash2(i+77*row,(int)lrintf(wall.bx+wall.bz+100)))):rh;
        unsigned seed=leaf_hash2(i,19+row*91)%997;
        /* Original TINT adds a signed pigment value, not a multiplicative
           shade. Its independent green coefficient is preserved. */
        float k=.095f*(leaf_unit(leaf_hash2(seed*977,7))-.5f);
        Color color=RGB(p.stone.r+k,p.stone.g+1.3f*k,p.stone.b+k);
        part(a,root,"box",lerpf(wall.ax,wall.bx,f),row*rh+.5f*h,lerpf(wall.az,wall.bz,f),
             (w-.04f)*.5f,h*.5f,.605f,color,"stone",yaw,0,0,0);
    }
    float x=.5f*(wall.ax+wall.bx),z=.5f*(wall.az+wall.bz);
    part(a,root,"box",x,.16f,z,(len+.10f)*.5f,.16f,.775f,p.dark,"stone",yaw,0,0,0);
    part(a,root,"box",x,wall.height-.10f,z,len*.5f,.09f,.70f,p.dark,"stone",yaw,0,0,0);
}
bool model_source_ruin_parts(int id,ArchitecturePartSink sink,void *context){
    if(id<0||id>=3||!sink)return false;
    RuinPalette p=ruin_palette(id);Vec3 world=ruin_defs[id].pos;
    Mat4 root=translation(world.x,world.y,world.z);
    Architect ctx={.sink=sink,.context=context};Architect *a=&ctx;
    BOX(0,-.10f,0,28.30f,.18f,44.30f,p.dark,"stone");
    for(int z=-20;z<=20;z+=4)for(int x=-12;x<=12;x+=4)
        BOX(x,-.035f,z,3.91f,.07f,3.91f,((x/4+z/4)&1)?p.stone:p.dark,"tile");
    RuinVisualWall walls[15];size_t n=dungeon_visual_walls(id,walls);
    for(size_t i=0;i<n;i++)ruin_wall(a,root,p,walls[i]);
    float pass=0,gate=0;dungeon_visual_anchors(id,&pass,&gate,NULL,NULL);
    ruin_portal(a,root,p,id,0,22,5.8f);ruin_portal(a,root,p,id,pass,8,4.5f);ruin_portal(a,root,p,id,gate,-6,5.2f);
    for(int side=-1;side<=1;side+=2){
        ruin_post(a,root,p,side*12,-20,5.6f);ruin_post(a,root,p,side*12,-8,3.5f);ruin_post(a,root,p,side*12,10,3.4f);
    }
    P("disc",0,.009f,-15,7.2f,.07f,7.2f,p.accent,"tile");
    for(int i=0;i<12;i++){float angle=i*LEAF_TAU/12;
        part(a,root,"box",6.6f*sinf(angle),.016f,-15+6.6f*cosf(angle),.15f,.008f,.62f,p.gold,"gold",angle,0,0,0);}
    for(int s=-1;s<=1;s+=2){
        BOX(s*11,.33f,-18,1.9f,.66f,1.9f,p.dark,"stone");
        P("cylinder",s*11,.66f,-18,.63f,1.3f,.63f,p.stone,"stone");
        part(a,root,"sphere",s*11,2,-18,.40f,.40f,.40f,p.gold,"gold",0,0,0,.4f);
        if(id==0)for(int i=0;i<5;i++)P("sphere",s*11.55f,1+i*.38f,3+.2f*sinf(i),.32f,.44f,.27f,p.accent,"stone");
        if(id==2)part(a,root,"sphere",s*12,5.8f,-20,.53f,.42f,.53f,p.accent,"gold",0,0,0,.5f);
    }
    if(id==1)for(int i=0;i<5;i++)BOX(i*5-10,4.55f,-22,2.1f,.7f,1.42f,p.gold,"stone");
    return true;
}
bool model_source_ruin_static(Mesh *m,int id){
    size_t first=m->count;BuildParts state={m,true};
    if(!model_source_ruin_parts(id,emit_mesh,&state)||!state.complete||m->failed){
        m->count=first;m->failed=false;return false;
    }return true;
}
static void ruin_altar(Architect *a,Mat4 root,RuinPalette p,float x,float z,bool active,float clock){
    P("box",x,.31f,z,.95f,.32f,.70f,p.dark,"stone");
    P("box",x,.70f,z,.73f,.08f,.57f,p.gold,"gold");
    if(active)part(a,root,"sphere",x,1.15f+.14f*sinf(2.5f*clock),z,.32f,.42f,.32f,p.gold,"gold",0,0,0,.85f);
}
bool model_source_ruin_dynamic_parts(int id,bool unlocked,bool key_active,bool treasure_active,bool secret_found,float clock,ArchitecturePartSink sink,void *context){
    if(id<0||id>=3||!sink)return false;
    Architect ctx={.sink=sink,.context=context};Architect *a=&ctx;
    Vec3 world=ruin_defs[id].pos;Mat4 root=translation(world.x,world.y,world.z);RuinPalette p=ruin_palette(id);
    float gate=0,key=0,secret=0;dungeon_visual_anchors(id,NULL,&gate,&key,&secret);
    if(!unlocked){
        for(int i=-4;i<=4;i++)P("box",gate+i*.70f,1.95f,-6,.12f,1.94f,.16f,p.gold,"gold");
        P("box",gate,.55f,-6,3.15f,.11f,.19f,p.dark,"stone");P("box",gate,3.4f,-6,3.15f,.11f,.19f,p.dark,"stone");
    }
    ruin_altar(a,root,p,key,0,key_active,clock);ruin_altar(a,root,p,0,-20,treasure_active,clock);
    if(!secret_found){
        P("box",secret,.27f,19.5f,.55f,.30f,.40f,p.dark,"stone");P("box",secret,.59f,19.5f,.60f,.12f,.46f,p.gold,"gold");
    }
    return true;
}
bool model_source_ruin_dynamic(Mesh *m,int id,bool unlocked,bool key_active,bool treasure_active,bool secret_found,float clock){
    size_t first=m->count;BuildParts state={m,true};
    if(!model_source_ruin_dynamic_parts(id,unlocked,key_active,treasure_active,secret_found,clock,emit_mesh,&state)||!state.complete||m->failed){
        m->count=first;m->failed=false;return false;
    }return true;
}

#undef BOX
#undef P
