#include "touch.h"
#include "touch_layout.h"
#include "../Leaf/math.h"
#include <string.h>
#include <math.h>
void touch_init(Touch *t){
    memset(t,0,sizeof *t);t->joystick=t->look=-1;
    for(int i=0;i<TOUCH_COUNT;++i)t->buttons[i]=-1;
    t->input.mobile=true;
}
static void button_press(Touch *t,TouchAction a,int id){
    if(t->buttons[a]>=0)return;
    t->buttons[a]=id;t->input.touch_buttons|=1u<<a;
    switch(a){
    case TOUCH_ATTACK:t->input.attack=true;break;
    case TOUCH_CAST:t->input.cast=true;break;
    case TOUCH_DODGE:t->input.dodge=true;break;
    case TOUCH_JUMP:t->input.pressed[KEY_SPACE]=t->input.down[KEY_SPACE]=true;break;
    case TOUCH_DRUM:t->input.pressed[KEY_U]=true;break;
    case TOUCH_INTERACT:t->input.interact=true;break;
    case TOUCH_INVENTORY:t->input.pressed[KEY_I]=true;break;
    case TOUCH_JOURNAL:t->input.pressed[KEY_J]=true;break;
    case TOUCH_BOOK:t->input.pressed[KEY_K]=true;break;
    case TOUCH_DRAW:t->input.pressed[KEY_F1]=true;break;
    case TOUCH_PAUSE:t->input.pressed[KEY_ESC]=true;break;
    case TOUCH_MAP:t->input.pressed[KEY_M]=true;break;
    case TOUCH_RICE:t->input.pressed[KEY_X]=true;break;
    case TOUCH_INK:t->input.pressed[KEY_Z]=true;break;
    case TOUCH_HINT:t->input.pressed[KEY_H]=true;break;
    default:
        if(a>=TOUCH_SLOT1&&a<=TOUCH_SLOT5)t->input.pressed[KEY_1+a-TOUCH_SLOT1]=true;
        break;
    }
}
void touch_press(Touch *t,int id,float x,float y,int w,int h,bool play){
    if(w<=0||h<=0)return;
    float vx=x*1280.f/w,vy=y*720.f/h;
    t->input.mx=x;t->input.my=y;
    if(!play){t->input.click=true;return;}
    TouchAction action=touch_action_at(vx,vy,w,h);
    if(action!=TOUCH_NONE){button_press(t,action,id);return;}
    if(t->joystick<0&&touch_stick_zone(vx,vy,w,h)){
        float k=touch_aspect(w,h);
        t->joystick=id;
        /* Floating stick follows touchdown, but keeps its ring on screen. */
        t->input.touch_origin_x=clampf(vx,84*k,246*k);
        t->input.touch_origin_y=clampf(vy,450,628);
        t->origin_x=t->input.touch_origin_x*w/1280.f;
        t->origin_y=t->input.touch_origin_y*h/720.f;
        t->input.touch_stick=true;
        touch_motion(t,id,x,y,w,h);
        return;
    }
    if(t->look<0&&(!touch_stick_zone(vx,vy,w,h))){
        t->look=id;t->last_x=x;t->last_y=y;
    }
}
void touch_motion(Touch *t,int id,float x,float y,int w,int h){
    if(w<=0||h<=0)return;
    if(id==t->joystick){
        float radius=h*72.f/720.f;
        float dx=(x-t->origin_x)/radius,dy=(t->origin_y-y)/radius;
        float d=hypotf(dx,dy),amount=clampf((d-.12f)/.88f,0,1);
        t->input.touch_x=d>.0001f?dx*amount/d:0;
        t->input.touch_y=d>.0001f?dy*amount/d:0;
        t->input.down[KEY_SHIFT]=d>=1.18f;
    }
    if(id==t->look){
        /* Accumulate all motion events, including vertical orbit. */
        t->input.mouse_dx+=clampf((x-t->last_x)*1280.f/w,-360,360);
        t->input.mouse_dy+=clampf((y-t->last_y)*720.f/h,-280,280);
        t->last_x=x;t->last_y=y;
    }
}
void touch_release(Touch *t,int id){
    if(id==t->joystick){
        t->joystick=-1;t->input.touch_stick=false;
        t->input.touch_x=t->input.touch_y=0;t->input.down[KEY_SHIFT]=false;
    }
    if(id==t->look){t->look=-1;t->input.touch_turn=0;}
    for(int a=1;a<TOUCH_COUNT;++a)if(t->buttons[a]==id){
        t->buttons[a]=-1;t->input.touch_buttons&=~(1u<<a);
        if(a==TOUCH_JUMP)t->input.down[KEY_SPACE]=false;
    }
}
Input touch_frame(Touch *t){
    Input in=t->input;
    t->input.click=t->input.attack=t->input.cast=t->input.interact=t->input.dodge=false;
    t->input.touch_turn=t->input.mouse_dx=t->input.mouse_dy=0;
    memset(t->input.pressed,0,sizeof t->input.pressed);t->input.text[0]=0;
    return in;
}
