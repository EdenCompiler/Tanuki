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
/* Original continuous disc sweep. Packed circles are x,z,r in source order. */
typedef struct {Vec3 pos;bool hit;} DiscSweep;
typedef struct {float time,x,z;bool hit;} DiscContact;
DiscContact leaf_disc_contact(Vec3 from,Vec3 delta,float radius,const float *packed,size_t count,DiscContact best);
void leaf_disc_slide_contact(Vec3 *point,Vec3 *delta,DiscContact contact);
DiscSweep leaf_sweep_disc_slide(Vec3 from,Vec3 delta,float radius,const float *packed,size_t count);
Vec3 leaf_clamp_world_circle(Vec3 p,float radius);
typedef DiscSweep (*BodySweepFn)(const void *context,Vec3 from,Vec3 delta,float radius);
typedef struct {float gravity,bounce,traction,wade_limit,world_radius;} SourcePropSpec;
/* Source laws preserve horizontal momentum on mass changes, not vertical velocity. */
void body_source_override(Body *b,int field,float value,float seconds,bool conserve_horizontal);
void body_source_expire(Body *b,float dt,bool conserve_horizontal);
Vec3 body_source_momentum_step(Vec3 *momentum,float mass_scale,float friction_scale,float dt);
bool body_source_prop_step(Body *b,HeightFn ground,BodySweepFn sweep,const void *context,float dt,SourcePropSpec spec);
float body_source_pair(Body *a,Body *b,HeightFn ground,BodySweepFn sweep,const void *context,float cap_a,float cap_b);
void body_source_push(Body *b,Vec3 impulse,float cap);
Vec3 body_source_player_velocity(Vec3 velocity,Vec3 old_drift,Vec3 target,float rate,float mass,float friction,bool grounded,Vec3 drift,float dt);
void body_source_player_vertical(Body *b,float before_y,float floor,float gravity,bool jumping,bool sailing,float dt);

typedef Vec3 (*BodyResolveFn)(const void *context,Vec3 point,float radius);
typedef bool (*BodyCragFn)(const void *context,float x,float z);
typedef struct {Vec3 pos,drive,velocity;bool blocked;} SourceFoeMotion;
SourceFoeMotion body_source_foe_motion(Vec3 from,Vec3 old_drive,Vec3 target,Vec3 *momentum,
    float mass,float friction,float dt,float radius,bool active,HeightFn ground,BodyResolveFn resolve,BodyCragFn crag,const void *context);
#endif
