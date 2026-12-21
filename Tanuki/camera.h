#ifndef TANUKI_CAMERA_H
#define TANUKI_CAMERA_H
#include "world.h"
#include "models.h"

/* Orbit state belongs to the local presentation, not the simulation/save. */
typedef struct {
    Vec3 focus, last_position;
    float yaw, pitch, close, landed, body_yaw, sampled_yaw;
    float obstruction_distance,shoulder,step_dt,visible_fraction;
    bool ready;
} CameraRig;
typedef struct { Vec3 eye, target; float fov; } TanukiCamera;

void camera_reset(CameraRig *rig, const Hero *hero);
void camera_reset_game(CameraRig *rig,const Game *game);
void camera_opening(CameraRig *rig,const Hero *hero);
float camera_look(CameraRig *rig, float hero_aim, float turn, float tilt, float dt);
void camera_step(CameraRig *rig, const Game *game, float dt, bool casting, bool hard_landing,
                 bool action_facing);
TanukiCamera camera_orbit(const CameraRig *rig, const Game *game, float shake);
TanukiCamera camera_social(const Game *game, Vec3 hero, Vec3 other, float other_height);
void camera_clear_boom(const Game *game, TanukiCamera *view);
void camera_clear_exploration(CameraRig *rig,const Game *g,const SceneryOccluders *ambient,const SceneryOccluders *dynamic,TanukiCamera *view);
float camera_subject_visibility(const Game *g,const SceneryOccluders *ambient,const SceneryOccluders *dynamic,Vec3 eye);
void camera_clear_scenery(const SceneryOccluders *scenery,TanukiCamera *view);
#endif
