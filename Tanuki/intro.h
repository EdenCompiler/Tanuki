#ifndef TANUKI_INTRO_H
#define TANUKI_INTRO_H
#include "world.h"

#define INTRO_DURATION 33.f
typedef enum {
    INTRO_VALLEY,
    INTRO_TRADE,
    INTRO_THEFT,
    INTRO_COURT,
    INTRO_WAKE,
    INTRO_CHO,
    INTRO_HANDOFF
} IntroShot;
typedef struct {
    IntroShot shot;
    float time, progress, age, fov, light, fade, bars, title_alpha, haze;
    Vec3 eye, target;
    Color fog;
    const char *subtitle, *location;
} IntroFrame;

/* Film time is independent of world simulation, including fast-forward. */
float intro_advance(float clock, float dt, bool advance, bool skip);
void intro_frame(const Game *g, float clock, IntroFrame *frame);
void intro_models(const Game *g, const IntroFrame *frame, Mesh *mesh);
void intro_particles(const Game *g, const IntroFrame *frame, Mesh *mesh);
/* Sets the original stone-circle starting pose; nothing in the scene is saved. */
void intro_finish(Game *g);

#endif
