#include "../Leaf-mobile/touch.h"
#include "../Leaf/fixed_step.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void target_press(Touch *t,TouchAction a,int id,int w,int h){
    TouchTarget z=touch_target(a,w,h);
    float vx=z.x+z.w*.5f,vy=z.y+z.h*.5f;
    assert(touch_action_at(vx,vy,w,h)==a);
    touch_press(t,id,vx*w/1280.f,vy*h/720.f,w,h,true);
}
int main(void){
    const int resolutions[][2]={{1280,720},{1612,720},{1920,1080},{2400,1080},{960,720}};
    for(unsigned r=0;r<sizeof resolutions/sizeof *resolutions;r++){
        int w=resolutions[r][0],h=resolutions[r][1];
        for(int a=TOUCH_ATTACK;a<TOUCH_COUNT;a++){
            Touch t;touch_init(&t);target_press(&t,(TouchAction)a,42,w,h);
            Input in=touch_frame(&t);assert(in.touch_buttons==(1u<<a));
            touch_release(&t,42);assert(!touch_frame(&t).touch_buttons);
        }
    }
    Touch t;touch_init(&t);
    touch_press(&t,4,130,550,1280,720,true);
    touch_motion(&t,4,180,450,1280,720);
    touch_press(&t,8,720,350,1280,720,true);
    touch_motion(&t,8,760,374,1280,720);
    target_press(&t,TOUCH_ATTACK,9,1280,720);
    target_press(&t,TOUCH_JUMP,10,1280,720);
    Input in=touch_frame(&t);
    assert(in.touch_stick&&in.touch_y>.7f&&in.touch_x>.3f&&in.down[KEY_SHIFT]);
    assert(hypotf(in.touch_x,in.touch_y)<=1.0001f);
    assert(in.mouse_dx==40&&in.mouse_dy==24&&in.attack&&in.pressed[KEY_SPACE]&&in.down[KEY_SPACE]);
    LeafFixedStep step;leaf_fixed_reset(&step);assert(leaf_fixed_offer(&step,&in,.075)==2);
    float dt;Input frame;
    assert(leaf_fixed_take(&step,&frame,&dt)&&frame.attack&&frame.touch_stick&&frame.mouse_dy==24);
    assert(leaf_fixed_take(&step,&frame,&dt)&&!frame.attack&&frame.touch_stick&&frame.mouse_dy==0&&frame.down[KEY_SPACE]);
    touch_release(&t,9);assert(touch_frame(&t).down[KEY_SPACE]);
    touch_release(&t,4);in=touch_frame(&t);assert(!in.touch_stick&&!in.down[KEY_SHIFT]&&!in.touch_y);
    touch_release(&t,10);assert(!touch_frame(&t).down[KEY_SPACE]);
    touch_release(&t,8);
    target_press(&t,TOUCH_SLOT3,11,1280,720);assert(touch_frame(&t).pressed[KEY_3]);touch_release(&t,11);
    target_press(&t,TOUCH_PAUSE,11,1280,720);assert(touch_frame(&t).pressed[KEY_ESC]);touch_release(&t,11);
    TouchTarget b=touch_back_target();touch_press(&t,1,b.x+3,b.y+3,1280,720,false);assert(touch_frame(&t).click);
    puts("mobile touch layout, multi-pointer capture, menu actions and fixed-step transfer: OK");
}
