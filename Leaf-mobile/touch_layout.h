#ifndef LEAF_MOBILE_TOUCH_LAYOUT_H
#define LEAF_MOBILE_TOUCH_LAYOUT_H
#include <stdbool.h>
/* One virtual layout shared by rendering and Android pointer routing.
   Horizontal radius/offset scaling preserves circular targets on wide screens. */
typedef enum {
    TOUCH_NONE, TOUCH_ATTACK, TOUCH_CAST, TOUCH_DODGE, TOUCH_JUMP, TOUCH_DRUM,
    TOUCH_INTERACT, TOUCH_SLOT1, TOUCH_SLOT2, TOUCH_SLOT3, TOUCH_SLOT4, TOUCH_SLOT5,
    TOUCH_INVENTORY, TOUCH_JOURNAL, TOUCH_BOOK, TOUCH_DRAW, TOUCH_PAUSE, TOUCH_MAP,
    TOUCH_RICE, TOUCH_INK, TOUCH_HINT, TOUCH_COUNT
} TouchAction;
typedef struct {float x,y,w,h;bool round;} TouchTarget;
static inline float touch_aspect(int w,int h){
    float k=w>0&&h>0?1280.f*h/(720.f*w):1.f;
    return k<.55f?.55f:k>1.33f?1.33f:k;
}
static inline TouchTarget touch_center(float x,float y,float w,float h,bool round){
    return (TouchTarget){x-w*.5f,y-h*.5f,w,h,round};
}
static inline TouchTarget touch_target(TouchAction a,int w,int h){
    float k=touch_aspect(w,h);
    switch(a){
    case TOUCH_ATTACK:return touch_center(1280-86*k,548,102*k,102,true);
    case TOUCH_CAST:return touch_center(1280-86*k,426,82*k,82,true);
    case TOUCH_DODGE:return touch_center(1280-192*k,646,80*k,80,true);
    case TOUCH_JUMP:return touch_center(1280-80*k,666,78*k,78,true);
    case TOUCH_DRUM:return touch_center(1280-202*k,526,76*k,76,true);
    case TOUCH_INTERACT:return touch_center(1280-201*k,421,78*k,78,true);
    case TOUCH_SLOT1:case TOUCH_SLOT2:case TOUCH_SLOT3:case TOUCH_SLOT4:case TOUCH_SLOT5:
        return touch_center(358+(a-TOUCH_SLOT1)*108,668,98,68,false);
    case TOUCH_INVENTORY:return touch_center(357,46,96,64,false);
    case TOUCH_JOURNAL:return touch_center(465,46,100,64,false);
    case TOUCH_BOOK:return touch_center(573,46,100,64,false);
    case TOUCH_DRAW:return touch_center(681,46,100,64,false);
    case TOUCH_HINT:return touch_center(789,46,96,64,false);
    case TOUCH_PAUSE:return touch_center(975,46,68,64,false);
    case TOUCH_MAP:return (TouchTarget){1020,14,244,194,false};
    case TOUCH_RICE:return touch_center(77,320,108,66,false);
    case TOUCH_INK:return touch_center(195,320,108,66,false);
    default:return (TouchTarget){0};
    }
}
static inline bool touch_contains(TouchTarget t,float x,float y){
    if(t.w<=0||t.h<=0)return false;
    float dx=(x-t.x-t.w*.5f)/(t.w*.5f),dy=(y-t.y-t.h*.5f)/(t.h*.5f);
    return t.round?dx*dx+dy*dy<=1:dx>=-1&&dx<=1&&dy>=-1&&dy<=1;
}
static inline TouchAction touch_action_at(float x,float y,int w,int h){
    for(int a=TOUCH_ATTACK;a<TOUCH_COUNT;++a)
        if(touch_contains(touch_target((TouchAction)a,w,h),x,y))return (TouchAction)a;
    return TOUCH_NONE;
}
static inline bool touch_stick_zone(float x,float y,int w,int h){
    return x>=0&&x<330*touch_aspect(w,h)&&y>=366&&y<=720;
}
static inline TouchTarget touch_back_target(void){return (TouchTarget){1152,12,112,58,false};}
#endif
