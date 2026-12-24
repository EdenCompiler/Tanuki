#ifndef TANUKI_RAILWAY_H
#define TANUKI_RAILWAY_H
#include "world.h"
#include "../Leaf/path.h"
typedef struct {
    int a, b;
    ArcPath rail;
    Vec3 plan[91]; /* Source plan clearance uses 90 planar segments. */
    bool source;
} RailRoute;
typedef struct {
    RailRoute routes[2];
    uint32_t seed;
    int grid_cells;
    bool ready;
} Railway;
extern const Landmark rail_stations[3];
void railway_generate(Railway *r, const Terrain *t);
typedef struct {Vec3 pos;float yaw,distance,wait;int direction;bool stopped;} RailTrainPose;
RailTrainPose railway_train_pose(const RailRoute *r,float clock,float offset);
const char *railway_ticket_block(const Game *g,int from,int to);
float railway_station_height(const Railway *r,int station);
bool railway_surface(const Railway *r,const Game *g,Vec3 p,float *height);
bool railway_resolve(Game *g,Body *body,Vec3 before);
bool railway_available(const Game *g, int route);
bool railway_clearance(const Railway *r,const Game *g,float x,float z,float radius);
int railway_near_station(const Game *g, float reach);
bool railway_ride(Game *g, int from, int to);
void railway_render_track(const Railway *r, const Game *g, Mesh *m, Vec3 focus, float range);
void railway_render_trains(const Railway *r, const Game *g, Mesh *m, Vec3 focus, float range);
#endif
