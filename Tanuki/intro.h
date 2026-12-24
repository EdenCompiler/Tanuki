#ifndef TANUKI_INTRO_H
#define TANUKI_INTRO_H
#include "world.h"
#include "poses.h"
#include "../Leaf/lighting.h"
#include "../Leaf/particles.h"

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
    LeafAtmosphere atmosphere;
    float exposure,bloom,grain,vignette,saturation;
    const char *subtitle, *location;
} IntroFrame;

/* Film time is independent of world simulation, including fast-forward. */
float intro_advance(float clock, float dt, bool advance, bool skip);
void intro_frame(const Game *g, float clock, IntroFrame *frame);
/* Pure source staging hooks. The renderer can hide only the authored
 * ceremony bystanders and court lanterns without mutating the world. */
typedef struct {Vec3 position;Color color;float radius;} IntroLight;
typedef struct {Vec3 position;float yaw,scale;PokoPose pose;} IntroActor;
IntroActor intro_hero(const Game *g,const IntroFrame *frame);
IntroActor intro_cho(const Game *g,const IntroFrame *frame);
Vec3 intro_trade_lamp_position(const Game *g,const IntroFrame *frame);
size_t intro_lights(const Game *g,const IntroFrame *frame,IntroLight *out,size_t capacity);
size_t intro_emitters(const Game *g,const IntroFrame *frame,LeafEmitter out[3]);
bool intro_hide_actor(const Game *g,const IntroFrame *frame,const Creature *actor);
bool intro_hide_object(const IntroFrame *frame,const WorldObject *object);
void intro_models(const Game *g, const IntroFrame *frame, Mesh *mesh);
void intro_models_split(const Game *g,const IntroFrame *frame,Mesh *body,Mesh *glow);
void intro_particles(const Game *g, const IntroFrame *frame, Mesh *mesh);
/* Sets the original stone-circle starting pose; nothing in the scene is saved. */
void intro_finish(Game *g);
/* Native camera conventions differ from Leaf's outward boom sign;
 * cinematic handoff explicitly provides the source framing. */
struct IntroHandoff {Vec3 eye,target;float yaw,pitch,fov;};
struct IntroHandoff intro_handoff(const Game *g);

#endif
