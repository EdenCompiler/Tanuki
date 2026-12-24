#include "../Leaf/native_kernel.h"
#include "../Leaf/native_kernels.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef LEAF_COMPARE_LISP_NATIVE
void leaf_distance_xz(size_t,float*,const float*,const float*,float,float);
void leaf_blend(size_t,float*,const float*,const float*,float);
void leaf_integrate(size_t,float*,const float*,const float*,float);
void leaf_scale_add(size_t,float*,const float*,const float*,float);
void leaf_morph_accumulate(size_t,float*,const float*,float);
void leaf_affine_mesh(size_t,float*,const float*,const float*,const float*);
#endif
static void equivalent(const float *a,const float *b,size_t n){assert(!memcmp(a,b,n*sizeof(float)));}
static void sizes(size_t n){
    size_t cap=n?n:1,n12=cap*12;
    float *a=calloc(n12,sizeof(float)),*b=calloc(n12,sizeof(float)),*x=calloc(n12,sizeof(float)),*y=calloc(n12,sizeof(float));
    assert(a&&b&&x&&y);
    for(size_t i=0;i<n12;i++){a[i]=((int)((i*73)%211)-105)*.03125f;b[i]=((int)((i*37)%127)-63)*.0078125f;}
    float w=.137f;
    leaf_native_distance_xz(n,x,a,b,-1.2f,.8f);
#ifdef LEAF_COMPARE_LISP_NATIVE
    leaf_distance_xz(n,y,a,b,-1.2f,.8f);
#else
    for(size_t i=0;i<n;i++){float dx=a[i]+1.2f,dz=b[i]-.8f;y[i]=sqrtf(dx*dx+dz*dz);}
#endif
    equivalent(x,y,n);
    leaf_native_blend(n,x,a,b,w);
#ifdef LEAF_COMPARE_LISP_NATIVE
    leaf_blend(n,y,a,b,w);
#else
    for(size_t i=0;i<n;i++)y[i]=a[i]+(b[i]-a[i])*w;
#endif
    equivalent(x,y,n);
    leaf_native_integrate(n,x,a,b,w);
#ifdef LEAF_COMPARE_LISP_NATIVE
    leaf_integrate(n,y,a,b,w);
#else
    for(size_t i=0;i<n;i++)y[i]=a[i]+b[i]*w;
#endif
    equivalent(x,y,n);
    leaf_native_scale_add(n,x,a,b,w);
#ifdef LEAF_COMPARE_LISP_NATIVE
    leaf_scale_add(n,y,a,b,w);
#else
    for(size_t i=0;i<n;i++)y[i]=a[i]+b[i]*w;
#endif
    equivalent(x,y,n);
    memcpy(x,a,n12*4);memcpy(y,a,n12*4);
    leaf_native_morph_accumulate(n,x,b,w);
#ifdef LEAF_COMPARE_LISP_NATIVE
    leaf_morph_accumulate(n,y,b,w);
#else
    for(size_t i=0;i<n;i++)for(int k=0;k<6;k++)y[i*12+k]=a[i*12+k]+w*b[i*6+k];
#endif
    equivalent(x,y,n12);
    float matrix[16]={2,0,0,0,0,3,0,0,0,0,4,0,3,4,5,1},
          inverse[16]={.5f,0,0,0,0,1.f/3.f,0,0,0,0,.25f,0,0,0,0,1};
    if(n){a[3]=a[4]=a[5]=0;} /* Exact zero-normal fallback. */
    memcpy(x,a,n12*4);memcpy(y,a,n12*4);
    leaf_native_affine_mesh(n,x,a,matrix,inverse);
#ifdef LEAF_COMPARE_LISP_NATIVE
    leaf_affine_mesh(n,y,a,matrix,inverse);
#else
    for(size_t i=0;i<n;i++){float *p=a+12*i,*v=y+12*i;
        v[0]=p[0]*2+3;v[1]=p[1]*3+4;v[2]=p[2]*4+5;
        float nx=p[3]*.5f,ny=p[4]*(1.f/3.f),nz=p[5]*.25f,len=sqrtf(nx*nx+ny*ny+nz*nz);
        v[3]=len<1e-9f?0:nx/len;v[4]=len<1e-9f?1:ny/len;v[5]=len<1e-9f?0:nz/len;
    }
#endif
    equivalent(x,y,n12);
    free(a);free(b);free(x);free(y);
}
int main(void){
    size_t n[]={0,1,2,3,4,7,15,31,63,64,65,511,1024,4096,8191};
    for(size_t i=0;i<sizeof n/sizeof *n;i++)sizes(n[i]);
    const char *valid="(kernel constants (a) () 1 (output 0 (+ (* 2 3) (+ a a))))";
    LeafKernelReport r;FILE *f=tmpfile();assert(f&&leaf_kernel_compile_c(valid,f,&r));
    assert(r.kernels==1&&r.folded&&r.reused);fclose(f);
    f=tmpfile();assert(f&&leaf_kernel_compile_llvm(valid,f,&r));fclose(f);
    const char *bad[]={"(kernel x (a a) () 1 (output 0 a))","(kernel x (a) () 1 (output 1 a))",
        "(kernel x (a) () 2 (output 0 (lane a 2 3)))",
        "(kernel x (a) () 1 (output 0 (unknown a)))","(kernel x (a) () 1 (output 0 a) (output 0 a))",
        "(kernel x (a) () 1 (output 0 (lane out 1 0)))"};
    for(size_t i=0;i<sizeof bad/sizeof *bad;i++){f=tmpfile();assert(f&&!leaf_kernel_compile_c(bad[i],f,&r)&&r.error[0]);fclose(f);}
#ifdef LEAF_COMPARE_LISP_NATIVE
    puts("PASS: original Lisp LLVM object versus native C compiler: 6 kernels, 15 sizes, exact f32 bytes and untouched lanes.");
#else
    puts("PASS: 6 native kernels, 15 sizes, exact f32, constant folding, CSE and rejection of malformed programs.");
#endif
}
