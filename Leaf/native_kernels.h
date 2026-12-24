#ifndef LEAF_NATIVE_KERNELS_H
#define LEAF_NATIVE_KERNELS_H
#include <stddef.h>
/* Checked by callers. Output does not alias any of the input arrays.
   No fast-math; untouched record lanes retain their bytes. */
void leaf_native_distance_xz(size_t n,float *out,const float *xs,const float *zs,float px,float pz);
void leaf_native_blend(size_t n,float *out,const float *a,const float *b,float weight);
void leaf_native_integrate(size_t n,float *out,const float *pos,const float *vel,float dt);
void leaf_native_scale_add(size_t n,float *out,const float *a,const float *b,float weight);
void leaf_native_morph_accumulate(size_t n,float *out,const float *delta,float weight);
void leaf_native_affine_mesh(size_t n,float *out,const float *src,const float *matrix,const float *inverse);
#endif
