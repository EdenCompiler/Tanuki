#ifndef LEAF_FRAME_PLAN_H
#define LEAF_FRAME_PLAN_H
#include "model.h"

/* Render-only data. Stable actor identities are used to prevent LOD history
   leaking to a newly spawned creature occupying a recycled game slot. */
typedef struct {
    Vec3 eye,forward,right,up;
    float half_width,half_height;
    int height;
} LeafFrameView;
typedef struct {
    uint32_t id,key;
    Vec3 center;
    float radius;
    bool visible,important,urgent;
    float pixels,distance,priority;
} LeafFrameSubject;
typedef struct {uint32_t key;uint8_t detail;bool ready;} LeafFrameLod;
typedef struct {
    size_t ink_budget,detail_budget,total_budget;
    size_t ink_vertices,plain_vertices;
    unsigned subjects,inked,detail[3],offscreen;
} LeafFrameStats;
void leaf_frame_subject(LeafFrameSubject *subject,LeafFrameView view);
void leaf_frame_sort(LeafFrameSubject *subjects,size_t count);
int leaf_frame_detail(const LeafFrameSubject *subject,LeafFrameLod *history,bool low,
                      size_t already_built);
LeafFrameStats leaf_frame_budget(bool low);
bool leaf_frame_wants_ink(const LeafFrameSubject *subject,const LeafFrameStats *stats);
bool leaf_frame_commit(LeafFrameStats *stats,Mesh *ink,Mesh *plain,Mesh *built,
                       size_t start,int detail,const LeafFrameSubject *subject);
#endif
