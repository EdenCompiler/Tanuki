#include "touch.h"
#include "../Leaf/math.h"
#include <string.h>
void touch_init(Touch *t) {
    memset(t, 0, sizeof *t);
    t->joystick = t->look = -1;
    t->input.mobile = true;
}
void touch_press(Touch *t, int id, float x, float y, int w, int h, bool play) {
    float vx = x * 1280 / w, vy = y * 720 / h;
    t->input.mx = x;
    t->input.my = y;
    t->input.click = true;
    if (!play)
        return;
    if (vx < 320 && vy > 360 && vy < 595 && t->joystick < 0) {
        t->joystick = id;
        t->origin_x = x;
        t->origin_y = y;
        t->input.click = false;
        return;
    }
    if (vx > 1060 && vy > 450) {
        t->input.click = false;
        if (vy < 512)
            t->input.cast = true;
        else if (vy < 570)
            t->input.attack = true;
        else if (vy < 623)
            t->input.dodge = true;
        else
            t->input.interact = true;
        return;
    }
    if (vx > 450 && vy > 160 && vy < 445 && t->look < 0) {
        t->look = id;
        t->last_x = x;
        t->input.click = false;
    }
}
void touch_motion(Touch *t, int id, float x, float y, int w, int h) {
    if (id == t->joystick) {
        float radius = .115f * fminf(w, h);
        t->input.touch_x = clampf((x - t->origin_x) / radius, -1, 1);
        t->input.touch_y = clampf((t->origin_y - y) / radius, -1, 1);
    }
    if (id == t->look) {
        t->input.touch_turn = clampf((x - t->last_x) * .12f, -6, 6);
        t->last_x = x;
    }
}
void touch_release(Touch *t, int id) {
    if (id == t->joystick) {
        t->joystick = -1;
        t->input.touch_x = t->input.touch_y = 0;
    }
    if (id == t->look) {
        t->look = -1;
        t->input.touch_turn = 0;
    }
}
Input touch_frame(Touch *t) {
    Input in = t->input;
    t->input.click = t->input.attack = t->input.cast = t->input.interact = t->input.dodge = false;
    t->input.touch_turn = 0;
    memset(t->input.pressed, 0, sizeof t->input.pressed);
    t->input.text[0] = 0;
    return in;
}
