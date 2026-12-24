#ifndef LEAF_FIXED_STEP_H
#define LEAF_FIXED_STEP_H
#include "input.h"
typedef struct {
    double accumulator;
    Input pending;
    unsigned dropped;
} LeafFixedStep;
void leaf_fixed_reset(LeafFixedStep *s);
/* Merge pending input edges, clamp the backlog to two fixed simulation steps.
   One-shot inputs are consumed after the first step; held input persists. */
unsigned leaf_fixed_offer(LeafFixedStep *s,const Input *input,double elapsed);
bool leaf_fixed_take(LeafFixedStep *s,Input *input,float *dt);
#endif
