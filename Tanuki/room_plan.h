#ifndef TANUKI_ROOM_PLAN_H
#define TANUKI_ROOM_PLAN_H

#include "world.h"
#include "../Leaf/architecture.h"
#include "city.h"

/* The same seeded polygon controls the walls, roof, indoor camera and footing. */
typedef struct {
    float w, d, deck, level, upper_floor, upper_height, gap, door_height;
    uint8_t sides;
    RoofStyle roof;
    bool round, upper,source;
    float sx,sy,sz; /* source entity transform applied to the unscaled plan */
} RoomPlan;
static inline bool room_is_source(const Building *b){return b->source_room==0xA7&&b->role!=FARM&&b->role!=SHRINE;}
static inline uint32_t room_arch_seed(const Building *b){
    return room_is_source(b)&&b->role==HALL?80u+(unsigned)b->town%4u:b->seed;
}
static inline Vec3 room_blueprint(const Building *b){
    return village_blueprint((BuildingKind)b->role,b->source_cottage!=0,room_arch_seed(b));
}
static inline unsigned room_variant(const Building *b) {
    return leaf_hash2((int32_t)room_arch_seed(b),71)%4;
}
static inline RoofStyle room_roof(const Building *b) {
    static const RoofStyle style[6][4] = {
        {ROOF_BELL,ROOF_CAP,ROOF_LOTUS,ROOF_SWEPT}, {ROOF_SHED,ROOF_MONITOR,ROOF_GABLE,ROOF_GAMBREL},
        {ROOF_GABLE,ROOF_GAMBREL,ROOF_BARREL,ROOF_SWEPT}, {ROOF_SWEPT,ROOF_GABLE,ROOF_SHED,ROOF_HIP},
        {ROOF_GAMBREL,ROOF_GABLE,ROOF_HIP,ROOF_SHED}, {ROOF_BARREL,ROOF_GAMBREL,ROOF_MONITOR,ROOF_PYRAMID}
    };
    static const RoofStyle hall[] = {ROOF_BELL,ROOF_MONITOR,ROOF_GABLE,ROOF_HIP,ROOF_GAMBREL,ROOF_BARREL};
    unsigned t = b->town < TOWN_COUNT ? b->town : 0;
    if (b->role == HALL) return hall[t];
    if (b->role == WORKSHOP && (t==1 || t==5)) return ROOF_MONITOR;
    if (b->role == WORKSHOP && t==4) return ROOF_GAMBREL;
    return style[t][leaf_hash2((int32_t)room_arch_seed(b),29)%4];
}
static inline RoomPlan room_plan(const Building *b) {
    unsigned v=room_variant(b);
    RoofStyle s=room_roof(b);
    bool round=s==ROOF_BELL || s==ROOF_LOTUS || s==ROOF_CAP;
    float deck=b->town==3 ? .65f+.25f*v : .27f;
    float level=b->role==SHOP || b->role==WORKSHOP || b->role==STOREHOUSE || b->role==HALL
                   ? 3.6f : round ? 3 : 3.15f;
    uint8_t sides=round ? (v%2 ? 8 : 6) : 4;
    float face=round ? b->width*sinf(LEAF_PI/sides) : b->width;
    if(room_is_source(b)){
        Vec3 raw=room_blueprint(b);
        float sx=b->width/raw.x,sz=b->length/raw.z,sy=b->role==HALL?1.12f:sx;
        float raw_face=round?raw.x*sinf(LEAF_PI/sides):raw.x;
        bool upper=b->role==HALL||(((b->role==HOME&&!b->source_cottage)||b->role==SHOP)&&v>=2&&b->town!=3);
        return (RoomPlan){.w=b->width*.5f,.d=b->length*.5f,.deck=deck*sy,.level=level*sy,
            .upper_floor=(deck+level+(round?.16f:.06f))*sy,.upper_height=(round?2.65f:2.85f)*sy,
            .gap=fminf(1.95f,raw_face-.35f)*sx,.door_height=fminf(2.38f,level-.22f)*sy,
            .sides=sides,.roof=s,.round=round,.upper=upper,.source=true,.sx=sx,.sy=sy,.sz=sz};
    }
    return (RoomPlan){b->width/2,b->length/2,deck,level,deck+level+(round?.16f:.06f),
        round?2.65f:2.85f,fminf(1.95f,face-.35f),2.38f,sides,s,round,
        b->role==HALL || ((b->role==HOME || b->role==SHOP) && v>=2 && b->town!=3)};
}
static inline Vec3 room_local(const Building *b, Vec3 p) {
    return rotate_y(vsub(p,b->pos),-b->yaw);
}
static inline Vec3 room_world(const Building *b, Vec3 p) {
    return vadd(b->pos,rotate_y(p,b->yaw));
}
static inline float room_scale(RoomPlan p, bool upper) {
    return p.round && upper ? .61f : 1;
}
static inline float room_front(RoomPlan p, bool upper) {
    return p.d*room_scale(p,upper)*(p.round?cosf(LEAF_PI/p.sides):1);
}
static inline Vec3 room_corner(RoomPlan p, bool upper, unsigned i) {
    float s=room_scale(p,upper);
    if (!p.round) {
        return V3(((i+1)&2)?p.w:-p.w,0,(i&2)?-p.d:p.d);
    }
    float a=(2*(float)i-1)*LEAF_PI/p.sides;
    return V3(s*p.w*sinf(a),0,s*p.d*cosf(a));
}
static inline float room_signed_edge(Vec3 a,Vec3 b,Vec3 q) {
    float x=b.x-a.x,z=b.z-a.z;
    return (z*(q.x-a.x)-x*(q.z-a.z))/fmaxf(.001f,hypotf(x,z));
}
static inline bool room_contains(RoomPlan p, bool upper, Vec3 q, float margin) {
    if(p.source){
        float w=2*p.w*room_scale(p,upper),d=2*p.d*room_scale(p,upper);
        if(!p.round)return fabsf(q.x)<=w*.5f+margin&&fabsf(q.z)<=d*.5f+margin;
        float limit=.5f*cosf(LEAF_PI/p.sides)+margin/fminf(w,d);
        for(unsigned i=0;i<p.sides;i++){float a=LEAF_TAU*i/p.sides;
            if(q.x/w*sinf(a)+q.z/d*cosf(a)>limit)return false;}
        return true;
    }
    for(unsigned i=0;i<p.sides;++i)
        if(room_signed_edge(room_corner(p,upper,i),room_corner(p,upper,(i+1)%p.sides),q)<-margin)
            return false;
    return true;
}
static inline Vec3 room_stair(RoomPlan p) {
    float s=room_scale(p,true);
    return V3(-.54f*p.w*s,0,.08f*p.d*s);
}
static inline int room_display_floor(const Building *b, Vec3 eye_focus) {
    if (!b->built || b->hp<=0 || b->role==FARM) return -1;
    RoomPlan p=room_plan(b);
    Vec3 q=room_local(b,eye_focus);
    if (p.upper && q.y>=p.upper_floor-.18f && q.y<p.upper_floor+p.upper_height &&
        room_contains(p,true,q,-.02f)) return 1;
    if (q.y<=p.deck+p.level-.09f && room_contains(p,false,q,-.02f)) return 0;
    return -1;
}

typedef struct {float x,z,r;} RoomCircle;
size_t room_source_wall_circles(const Building *b,int floor,RoomCircle *out,size_t capacity);
size_t room_source_door_circles(const Building *b,RoomCircle out[5]);
const Building *game_room_at(const Game *g, Vec3 pos, int *floor);
const char *game_room_stairs_hint(const Game *g);
bool game_room_stairs(Game *g);
void game_room_resolve(Game *g, Body *body, Vec3 previous);

#endif
