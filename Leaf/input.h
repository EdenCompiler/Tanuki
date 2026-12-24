#ifndef LEAF_INPUT_H
#define LEAF_INPUT_H
#include <stdbool.h>
#include <stdint.h>
typedef enum {
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_ENTER,
    KEY_ESC,
    KEY_BACKSPACE,
    KEY_W,
    KEY_A,
    KEY_S,
    KEY_D,
    KEY_Q,
    KEY_E,
    KEY_SPACE,
    KEY_SHIFT,
    KEY_CTRL,
    KEY_K,
    KEY_M,
    KEY_I,
    KEY_TAB,
    KEY_F3,
    KEY_F5,
    KEY_F8,
    KEY_F9,
    KEY_1,
    KEY_2,
    KEY_3,
    KEY_4,
    KEY_5,
    KEY_6,
    KEY_C,
    KEY_V,
    KEY_F6,
    KEY_F7,
    KEY_J,
    KEY_DELETE,
    KEY_HOME,
    KEY_END,
    KEY_F1,
    KEY_F2,
    KEY_F4,
    KEY_F10,
    KEY_F11,
    KEY_F12,
    KEY_P,
    KEY_R,
    KEY_B,
    KEY_G,
    KEY_T,
    KEY_Z,
    KEY_Y,
    KEY_H,
    KEY_F,
    KEY_U,
    KEY_X,
    KEY_0,
    KEY_7,
    KEY_8,
    KEY_9,
    KEY_COUNT
} Key;
typedef struct {
    bool down[KEY_COUNT], pressed[KEY_COUNT], quit;
    float mx, my, mouse_dx, mouse_dy;
    bool click, attack, cast, interact, dodge, mobile;
    float touch_x, touch_y, touch_turn;
    float touch_origin_x,touch_origin_y;
    uint32_t touch_buttons;
    bool touch_stick;
    char text[128];
} Input;
#endif
