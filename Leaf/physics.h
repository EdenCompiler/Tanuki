#ifndef LEAF_PHYSICS_H
#define LEAF_PHYSICS_H
#include <stddef.h>
#include "math.h"
typedef struct {
    Vec3 pos, velocity;
    float mass, friction, radius;
    float gravity_scale, gravity_time, mass_time, friction_time, base_mass, base_friction;
    bool grounded;
} Body;
typedef float (*HeightFn)(const void *, float, float);
void body_step(Body *b, Vec3 force, HeightFn ground, const void *context, float dt);
void body_step_traction(Body *b, Vec3 force, HeightFn ground, const void *context, float dt,
                        float traction);
void body_override(Body *b, int field, float value, float seconds);
/* Character locomotion: source exponential target velocity plus independently
   decaying external momentum. Body remains the collision/impulse interface. */
typedef struct {Vec3 motor,drift,last_velocity,last_position;float mass;bool ready;} BodyDrive;
void body_drive_step(Body *b,BodyDrive *drive,Vec3 target,float rate,float gravity,
                     float dt,float traction,bool jumped,float fall_cap,HeightFn ground,const void *context);
void body_drive_finish(Body *b,BodyDrive *drive);
bool leaf_circle_push(Vec3 *p,float radius,float x,float z,float obstacle_radius);
Vec3 leaf_resolve_circles(Vec3 p,float radius,const float *packed,size_t count);
bool body_overlap(Body *a, Body *b);
/* Resolves horizontal contact; returns normal closing speed before the impulse. */
float body_contact(Body *a, Body *b, bool static_b, float restitution);
/* Returns the first entry fraction, or -1 when the segment misses. */
float sweep_circle(Vec3 from, Vec3 to, float radius, Vec3 center);
bool circle_box(Vec3 p, float radius, Vec3 center, Vec3 half);
/* Matter solver uses metres, kg, and momentum units. Returns false for a
   sleeping grounded body; timed overrides still advance. */
typedef struct {float gravity,bounce,momentum_cap;} PropPhysics;
bool body_prop_step(Body *b,Vec3 force,HeightFn ground,const void *context,float dt,
                    float traction,PropPhysics spec);
#endif
