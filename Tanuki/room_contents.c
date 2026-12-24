#include "room_contents.h"
#include <string.h>
static void add(RoomContents *r,RoomFurniture k,float x,float z,float w,float d){
    if(r->count<16)r->slots[r->count++]=(RoomSlot){k,x,z,w,d};
}
RoomContents room_contents(const Building *b,int floor){
    RoomContents r={0};RoomPlan p=room_plan(b);
    float scale=room_scale(p,floor==1),w=b->width*scale,d=b->length*scale;
    if(p.source){w/=p.sx;d/=p.sz;}
    float x=w*(p.round?.20f:.26f),front=d*.14f,back=d*(p.round?-.20f:-.27f);
    BuildingKind role=floor==1?HOME:b->role;
    switch(role){
    case HOME:
        add(&r,ROOM_BED,-x,back,fminf(1.45f,w*.25f),fminf(2.05f,d*.33f));
        add(&r,ROOM_TABLE,x,back,1.38f,1.05f);add(&r,ROOM_STOOL,x,back+1.15f,.55f,.55f);
        add(&r,ROOM_SHELF,x,front,1.10f,.46f);add(&r,ROOM_CHEST,-x,front,1.10f,.55f);
        add(&r,ROOM_HEARTH,x,-d*.40f,1.05f,.55f);add(&r,ROOM_BENCH,-x,front+1,.60f,1.15f);
        if(w>=7&&d>=6.5f)for(int i=-1;i<=1;i+=2)add(&r,ROOM_PARTITION,i*w*.32f,-d*.06f,w*.30f,.16f);
        break;
    case SHOP:
        add(&r,ROOM_COUNTER,0,back,w*.60f,.64f);
        if(p.source){
            add(&r,ROOM_GOODS,-x,back-.85f,1.45f,.48f);add(&r,ROOM_GOODS,x,back-.85f,1.45f,.48f);
            add(&r,ROOM_SHELF,-x,front,1.25f,.45f);add(&r,ROOM_CHEST,x,front,1.15f,.55f);
            add(&r,ROOM_DISPLAY,x,0,1.10f,.68f);add(&r,ROOM_DISPLAY,-x,0,1.10f,.68f);
        }else{
            for(int i=-1;i<=1;i+=2){add(&r,ROOM_GOODS,i*x,back-.85f,1.45f,.48f);add(&r,ROOM_DISPLAY,i*x,0,1.10f,.68f);}
            add(&r,ROOM_SHELF,-x,front,1.25f,.45f);add(&r,ROOM_CHEST,x,front,1.15f,.55f);}
        break;
    case WORKSHOP:
        add(&r,ROOM_WORKBENCH,-x,back,1.25f,.75f);add(&r,ROOM_ANVIL,x,back,.80f,.60f);
        add(&r,ROOM_SHELF,-x,front,.72f,.38f);add(&r,ROOM_CHEST,x,front,.75f,.48f);break;
    case STOREHOUSE:
        add(&r,ROOM_GOODS,0,-d*.42f,1.15f,.34f);
        for(int i=0;i<4+(int)(room_variant(b)&1);i++)add(&r,i&1?ROOM_SACK:ROOM_CRATE,
                    i&1?x:-x,back+(i/2)*.84f,.75f,.67f);
        break;
    case HALL:
        add(&r,ROOM_COUNCIL,0,back,w*.59f,1.04f);
        add(&r,ROOM_BENCH,-x,front,.65f,1.08f);add(&r,ROOM_BENCH,x,front,.65f,1.08f);
        add(&r,ROOM_SHELF,-x,back-.72f,.66f,.30f);break;
    default:break;
    }
    if(p.source){
        if(p.upper){float upper=room_scale(p,true);
            add(&r,ROOM_STAIRS,-.27f*b->width*upper/p.sx,.04f*b->length*upper/p.sz,
                floor?.82f:.95f,floor?.82f:2.05f);}
        for(size_t i=0;i<r.count;i++){RoomSlot *q=&r.slots[i];q->x*=p.sx;q->z*=p.sz;q->width*=p.sx;q->depth*=p.sz;}
    }
    return r;
}
static float source_slot_distance(RoomPlan p,RoomSlot s,Vec3 q){
    float w=s.width/p.sx,d=s.depth/p.sz;int n=(int)fmaxf(1,ceilf(fmaxf(w,d)/.58f));
    float best=1e20f,r=.45f*fminf(w,d)*fmaxf(p.sx,p.sz);
    for(int i=0;i<n;i++){float u=(i+.5f)/n-.5f;
        float x=s.x+(w>d?u*s.width:0),z=s.z+(w>d?0:u*s.depth);
        best=fminf(best,hypotf(q.x-x,q.z-z)-r);
    }
    return best;
}
static float slot_distance(RoomSlot s,Vec3 p){
    /* Exact rounded rectangle, rather than a giant circle around a bench.
       Side and corner clearance match the generated local object footprint. */
    float dx=fmaxf(0,fabsf(p.x-s.x)-s.width*.5f),
          dz=fmaxf(0,fabsf(p.z-s.z)-s.depth*.5f);
    return hypotf(dx,dz);
}
bool room_furniture_blocks(const Building *b,int floor,Vec3 local,float radius){
    RoomContents r=room_contents(b,floor);
    RoomPlan p=room_plan(b);for(size_t i=0;i<r.count;i++)if((p.source?source_slot_distance(p,r.slots[i],local):slot_distance(r.slots[i],local))<radius)return true;
    return false;
}
bool room_furniture_occludes(const Building *b,int floor,Vec3 eye,Vec3 target){
    RoomPlan p=room_plan(b);float deck=floor?p.upper_floor:p.deck;
    RoomContents r=room_contents(b,floor);
    for(size_t j=0;j<r.count;j++){
        RoomSlot s=r.slots[j];float height=s.kind==ROOM_SHELF||s.kind==ROOM_GOODS?1.80f:
            s.kind==ROOM_PARTITION?1.69f:s.kind==ROOM_HEARTH?1.25f:
            s.kind==ROOM_COUNTER?1.f:s.kind==ROOM_TABLE||s.kind==ROOM_DISPLAY||s.kind==ROOM_COUNCIL||s.kind==ROOM_WORKBENCH?.93f:.65f;
        for(int k=0;k<12;k++){
            Vec3 q=vlerp(eye,target,k/13.f);
            if(q.y<deck+height+.10f&&slot_distance(s,q)<.10f)return true;
        }
    }
    return false;
}
bool room_furniture_crossed(const Building *b,int floor,Vec3 before,Vec3 after,float radius){
    RoomContents r=room_contents(b,floor);
    for(size_t i=0;i<r.count;i++){
        RoomSlot s=r.slots[i];
        RoomPlan p=room_plan(b);float d0=p.source?source_slot_distance(p,s,before):slot_distance(s,before),d1=p.source?source_slot_distance(p,s,after):slot_distance(s,after);
        /* Allow an already-overlapping spawn to leave, but not walk farther
           into a solid. Collision is evaluated per slot, not per whole room. */
        if(d1<radius&&d0>=radius)return true;
        if(d1<radius&&d0<radius&&d1+.001f<d0)return true;
    }
    return false;
}
bool room_service_slot(const Building *b,int floor,RoomSlot *out){
    RoomFurniture kind=floor==1?ROOM_BED:b->role==SHOP?ROOM_COUNTER:b->role==WORKSHOP?ROOM_WORKBENCH:
        b->role==HALL?ROOM_COUNCIL:b->role==STOREHOUSE?ROOM_CRATE:ROOM_BED;
    RoomContents r=room_contents(b,floor);
    for(size_t i=0;i<r.count;i++)if(r.slots[i].kind==kind){if(out)*out=r.slots[i];return true;}
    return false;
}
size_t room_window_bays(const Building *b,float w,float h,unsigned face,bool door,LeafOpening out[2]){
    RoomPlan p=room_plan(b);if(w<1.25f||h<2.1f)return 0;
    int n=door||p.round?1:w>5?2:1;
    for(int i=0;i<n;i++){
        unsigned v=room_variant(b)+face+(unsigned)i;
        LeafOpeningKind kind=b->town==0?((v&1)?OPENING_ARCH:OPENING_ROUND):
            b->town==3?OPENING_ARCH:OPENING_RECT;
        float width=door&&b->role==SHOP?1.08f:p.round?.78f:.90f;
        if(b->town==3)width*=1.18f;if(b->town==2)width*=.78f;
        width=fminf(width,w*.55f/n);
        out[i]=(LeafOpening){kind,(i-(n-1)*.5f)*w*.38f,.04f*h,width,fminf(1.04f,h*.40f),20};
    }
    return (size_t)n;
}

const Building *room_service_at(const Game *g,BuildingKind *role){
    int floor;const Building *b=game_room_at(g,g->hero.body.pos,&floor);RoomSlot slot;
    if(!b||!room_service_slot(b,floor,&slot))return NULL;
    Vec3 p=room_local(b,g->hero.body.pos);
    if(slot_distance(slot,p)>1.12f)return NULL;
    if(role)*role=floor==1?HOME:b->role;
    return b;
}
const char *room_service_hint(BuildingKind role){
    switch(role){case SHOP:return "E Trade at counter";case WORKSHOP:return "E Use workbench";
    case HALL:return "E Read town ledger";case STOREHOUSE:return "E Inspect supplies";
    default:return "E Rest";}
}
