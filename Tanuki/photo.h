#ifndef TANUKI_PHOTO_H
#define TANUKI_PHOTO_H
#include "camera.h"
#include "climate.h"
#include "../Leaf/input.h"
typedef enum { PHOTO_NATURAL, PHOTO_VIVID, PHOTO_INK, PHOTO_DUSK, PHOTO_MOONLIT, PHOTO_DREAM, PHOTO_FILTER_COUNT } PhotoFilter;
typedef struct {
    float yaw,pitch,distance,lift,fov,clock,shutter;
    unsigned filter,sky,count; /* sky 0 = current climate, 1..6 = WeatherKind + 1 */
    bool cast_pose,hide_ui;
} PhotoMode;
typedef struct { float exposure,saturation,vignette,grain,bloom,radial,aberration; Color tint; } PhotoLook;
void photo_begin(PhotoMode *p,const CameraRig *rig);
void photo_step(PhotoMode *p,const Input *in,float dt);
TanukiCamera photo_camera(const PhotoMode *p,const CameraRig *rig,const Terrain *terrain);
PhotoLook photo_look(unsigned filter);
const char *photo_filter_name(unsigned filter);
const char *photo_sky_name(unsigned sky);
Weather photo_weather(const PhotoMode *p,Weather current);
bool photo_clean(const PhotoMode *p);
float photo_flash(const PhotoMode *p);
#endif
