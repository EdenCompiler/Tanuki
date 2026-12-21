#include "photo.h"
#include <math.h>

/* Source photo.lisp: the camera works on a private clock, never world time. */
void photo_begin(PhotoMode *p,const CameraRig *rig) {
    *p=(PhotoMode){.yaw=rig->yaw+LEAF_PI,.pitch=rig->pitch,.distance=7,.lift=1,.fov=.85f,.shutter=-10};
}
static float axis(const Input *in,Key neg,Key pos) {
    return (float)in->down[pos]-(float)in->down[neg];
}
void photo_step(PhotoMode *p,const Input *in,float dt) {
    dt=fmaxf(0,dt);p->clock+=dt;
    float rate=dt*(in->down[KEY_SHIFT]?.3f:1);
    p->yaw=remainderf(p->yaw+1.5f*rate*axis(in,KEY_LEFT,KEY_RIGHT)+in->mouse_dx*.012f,LEAF_TAU);
    p->pitch=clampf(p->pitch+rate*axis(in,KEY_DOWN,KEY_UP),-.1f,1.45f);
    p->distance=clampf(p->distance+9*rate*axis(in,KEY_W,KEY_S),2,86);
    p->lift=clampf(p->lift+2.5f*rate*axis(in,KEY_F,KEY_R),-.5f,4.5f);
    p->fov=clampf(p->fov+.6f*rate*axis(in,KEY_Z,KEY_X),.3f,1.5f);
    if(in->pressed[KEY_TAB])p->filter=(p->filter+1)%PHOTO_FILTER_COUNT;
    if(in->pressed[KEY_T])p->sky=(p->sky+1)%7;
    if(in->pressed[KEY_V])p->cast_pose=!p->cast_pose;
    if(in->pressed[KEY_H])p->hide_ui=!p->hide_ui;
    if(in->pressed[KEY_ENTER]||in->pressed[KEY_SPACE])p->shutter=p->clock;
}
TanukiCamera photo_camera(const PhotoMode *p,const CameraRig *rig,const Terrain *terrain) {
    Vec3 target=vadd(rig->focus,V3(0,p->lift-1,0));
    float ground_distance=p->distance*cosf(p->pitch);
    Vec3 eye=vadd(target,V3(ground_distance*sinf(p->yaw),p->distance*sinf(p->pitch),ground_distance*cosf(p->yaw)));
    eye.y=fmaxf(eye.y,terrain_height(terrain,eye.x,eye.z)+.6f);
    return (TanukiCamera){eye,target,p->fov};
}
PhotoLook photo_look(unsigned f) {
    const PhotoLook rows[]={
        {0,-1,-1,-1,-1,0,0,{1,1,1,1}},
        {1.06f,1.4f,.3f,-1,.7f,0,0,{1,1,1,1}},
        {1.1f,0,.65f,.07f,-1,0,0,{1,.96f,.88f,1}},
        {0,1.15f,.5f,-1,-1,0,0,{1.12f,.9f,.74f,1}},
        {0,.85f,.55f,-1,.8f,0,0,{.78f,.9f,1.15f,1}},
        {1.12f,1.1f,.5f,-1,1.1f,.03f,.003f,{1,1,1,1}}
    };
    return rows[f<PHOTO_FILTER_COUNT?f:0];
}
const char *photo_filter_name(unsigned f) {
    const char *const names[]={"Natural","Vivid","Ink wash","Dusk","Moonlit","Dream"};
    return names[f<PHOTO_FILTER_COUNT?f:0];
}
const char *photo_sky_name(unsigned s) {return s&&s<=6?weather_name((WeatherKind)(s-1)):"Auto";}
Weather photo_weather(const PhotoMode *p,Weather current) {
    return p->sky&&p->sky<=6?(Weather){(WeatherKind)(p->sky-1),p->sky>1?.65f:0}:current;
}
bool photo_clean(const PhotoMode *p){return p->hide_ui||p->clock-p->shutter<.6f;}
float photo_flash(const PhotoMode *p){float t=p->clock-p->shutter;return t>0&&t<.25f?.8f*(1-t/.25f):0;}
