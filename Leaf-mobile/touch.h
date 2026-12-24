#ifndef LEAF_MOBILE_TOUCH_H
#define LEAF_MOBILE_TOUCH_H
#include "../Leaf/input.h"
#include "touch_layout.h"
typedef struct {
    int joystick, look;
    float origin_x, origin_y, last_x, last_y;
    int buttons[TOUCH_COUNT];
    Input input;
} Touch;
void touch_init(Touch *t);
void touch_press(Touch *t, int id, float x, float y, int width, int height, bool playing);
void touch_motion(Touch *t, int id, float x, float y, int width, int height);
void touch_release(Touch *t, int id);
Input touch_frame(Touch *t);
#endif
