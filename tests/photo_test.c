#include "Tanuki/photo.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){
    Terrain *t=calloc(1,sizeof(*t));assert(t);
    CameraRig rig={.focus=V3(0,2,0),.yaw=.2f,.pitch=.3f};
    PhotoMode p;photo_begin(&p,&rig);assert(p.distance==7&&p.fov==.85f);
    Input i={0};i.down[KEY_RIGHT]=i.down[KEY_S]=i.down[KEY_R]=i.down[KEY_X]=true;i.down[KEY_SHIFT]=true;
    photo_step(&p,&i,1);assert(fabsf(p.distance-9.7f)<.001f&&fabsf(p.lift-1.75f)<.001f&&fabsf(p.fov-1.03f)<.001f);
    photo_step(&p,&i,100);assert(p.distance==86&&p.lift==4.5f&&p.fov==1.5f);
    i=(Input){0};i.pressed[KEY_TAB]=i.pressed[KEY_T]=true;
    for(unsigned x=1;x<=6;x++){photo_step(&p,&i,.1f);assert(p.filter==x%6&&p.sky==x%7);}
    assert(photo_look(PHOTO_INK).saturation==0&&photo_look(PHOTO_DREAM).radial>0);
    assert(photo_weather(&p,(Weather){WEATHER_RAIN,.4f}).kind==WEATHER_BLOSSOM);
    i=(Input){0};i.pressed[KEY_V]=i.pressed[KEY_ENTER]=true;
    photo_step(&p,&i,.1f);assert(p.cast_pose&&photo_clean(&p)&&photo_flash(&p)==0);
    photo_step(&p,&(Input){0},.1f);assert(photo_flash(&p)>0);
    photo_step(&p,&(Input){0},.6f);assert(!photo_clean(&p)&&photo_flash(&p)==0);
    TanukiCamera cam=photo_camera(&p,&rig,t);assert(cam.eye.y>=terrain_height(t,cam.eye.x,cam.eye.z)+.59f&&cam.fov==p.fov);
    free(t);puts("PASS: original photo controls, six filters, seven skies, isolated shutter, clamped lens and terrain-safe orbit.");
}
