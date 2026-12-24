#ifndef TANUKI_MODEL_MILITARY_H
#define TANUKI_MODEL_MILITARY_H
#include "world.h"

typedef struct {
    int town;
    ModelRoot root;
    float walk,swing;
} MilitaryCampFigure;

/* Original border camp displays up to three visual-only troops per side.
 * No creatures, targets or colliders are created for these ceremonial figures. */
size_t military_camp_figures(const Game *g,int front,MilitaryCampFigure out[6]);
float military_walk_angle(float clock,uint32_t id,bool striking);
void model_military_soldier(Mesh *m,ModelRoot root,int town,bool human,bool armored,
                            bool armed,float walk,float swing,bool lite);
void model_military_soldier_shared(Mesh *m,ModelRoot root,int town,bool human,bool armored,
                                   bool armed,float walk,bool lite);
void model_military_cache_destroy(void);
void model_military_camp(Mesh *m,const Game *g,int front,Vec3 focus);
#endif
