#ifndef TANUKI_VILLAGE_PLAN_H
#define TANUKI_VILLAGE_PLAN_H

#include "world.h"

typedef struct {
    Vec3 a, b;
    float width; /* half width */
    uint8_t maturity;
} VillageStreet;
enum { VILLAGE_STREET_COUNT=9 };

static inline float village_yaw(int town) {
    Vec3 p=town_defs[town].pos;
    return atan2f(p.x,p.z);
}
static inline Vec3 village_world(int town,float x,float z) {
    Vec3 p=town_defs[town].pos; p.y=0;
    return vadd(p,rotate_y(V3(1.5f*x,0,1.5f*z),village_yaw(town)));
}
static inline VillageStreet village_street(int town,int n) {
    static const float segment[VILLAGE_STREET_COUNT][5]={
        {0,-58,0,53,3}, {0,-10.5f,0,10.5f,9.4f}, {-37,0,37,0,2.4f},
        {-18.5f,-49,-18.5f,49,2}, {18.5f,-49,18.5f,49,2},
        {-36,-37,36,-37,2}, {-36,-22,36,-22,2},
        {-36,22,36,22,2}, {-36,37,36,37,2}
    };
    const float *s=segment[n];
    return (VillageStreet){village_world(town,s[0],s[1]),village_world(town,s[2],s[3]),
                            1.25f*s[4],n<2?1:n<5?2:3};
}
static inline float village_segment_distance(Vec3 p, Vec3 a, Vec3 b) {
    Vec3 d=vsub(b,a);
    float t=clampf(vdot(vsub(p,a),d)/fmaxf(.001f,vdot(d,d)),0,1);
    return xzdist(p,vadd(a,vmul(d,t)));
}
void village_streetscape(Mesh *m,const Game *g,int town,Vec3 focus,float range);
#endif
