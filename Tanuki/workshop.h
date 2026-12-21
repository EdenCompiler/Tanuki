#ifndef TANUKI_WORKSHOP_H
#define TANUKI_WORKSHOP_H
#include "../Leaf/catalogue.h"
#include "world.h"
#include "mod_api.h"
#include "../Leaf/topology.h"

typedef struct {
    int pose, light, overlay, group, surface, outfit;
    bool spin, gallery;
    float clock, gallery_yaw, gallery_pitch;
    Vec3 low, high;
    MeshTopology topology;
    size_t triangles;
    int report_subject, report_pose;
    bool report_valid;
} WorkshopView;
void workshop_reset(WorkshopView *view);
const char *workshop_species_name(Species species);
#define WORKSHOP_POSE_COUNT 15
const char *workshop_pose_name(int pose);
const char *workshop_light_name(int light);
const char *workshop_overlay_name(int overlay);
void workshop_subject(Mesh *mesh, Species species, int pose, float clock, const uint8_t outfit[3]);
void workshop_mod_subject(Mesh *mesh, const ModModel *model);
int workshop_resident_count(void);
const char *workshop_resident_name(int index);
void workshop_resident_subject(Mesh *mesh,int index,int pose,float time);
void workshop_atelier_subject(Mesh *mesh, bool lit);
int workshop_forge_count(void);
const char *workshop_forge_name(int i);
bool workshop_forge_asset(int index,const LeafIndexedMesh **mesh,const LeafMaterialMaps **maps);
void workshop_forge_subject(Mesh *mesh,int i);
int workshop_unit_count(void);
const char *workshop_unit_name(int index);
void workshop_unit_subject(Mesh *mesh,int index);
bool workshop_rock_asset(const LeafIndexedMesh **mesh,const LeafMaterialMaps **maps);
int workshop_sculpt_count(void);
const char *workshop_sculpt_name(int index);
void workshop_sculpt_subject(Mesh *mesh,int index);
void workshop_destroy(void);
int workshop_surface_count(void);
const char *workshop_surface_name(int surface);
void workshop_surface(Mesh *mesh, int surface);
bool workshop_measure(WorkshopView *view, const Mesh *mesh, int subject);
void workshop_camera(const WorkshopView *view, Vec3 *eye, Vec3 *aim);
void workshop_stage(Mesh *mesh, const WorkshopView *view);
#endif
