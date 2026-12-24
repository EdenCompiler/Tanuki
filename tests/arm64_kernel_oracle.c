/* Freestanding Linux ARM64 oracle runner. Link both this port's LLVM object
   and the independently emitted original Lisp LLVM object (no libc or APK).
   QEMU user mode validates ISA execution, not handset performance. */
typedef unsigned long size_t;
#define DECL(name,args) void leaf_native_##name args;void leaf_##name args
DECL(distance_xz,(size_t,float*,const float*,const float*,float,float));
DECL(blend,(size_t,float*,const float*,const float*,float));
DECL(integrate,(size_t,float*,const float*,const float*,float));
DECL(scale_add,(size_t,float*,const float*,const float*,float));
DECL(morph_accumulate,(size_t,float*,const float*,float));
DECL(affine_mesh,(size_t,float*,const float*,const float*,const float*));
static float a[8191*12],b[8191*12],x[8191*12],y[8191*12];
static int equal(size_t n){const unsigned char *p=(const unsigned char*)x,*q=(const unsigned char*)y;
    for(size_t i=0;i<n*4;i++)if(p[i]!=q[i])return 0;return 1;}
static void copy(size_t n){for(size_t i=0;i<n;i++)x[i]=y[i]=a[i];}
static int run(void){
    size_t sizes[]={0,1,2,3,4,7,15,31,63,64,65,511,1024,4096,8191};
    for(size_t i=0;i<8191*12;i++){a[i]=((int)(i*73%211)-105)*.03125f;b[i]=((int)(i*37%127)-63)*.0078125f;}
    for(unsigned k=0;k<sizeof sizes/sizeof *sizes;k++){
        size_t n=sizes[k];const float w=.137f;
        leaf_native_distance_xz(n,x,a,b,-1.2f,.8f);leaf_distance_xz(n,y,a,b,-1.2f,.8f);if(!equal(n))return 1;
        leaf_native_blend(n,x,a,b,w);leaf_blend(n,y,a,b,w);if(!equal(n))return 2;
        leaf_native_integrate(n,x,a,b,w);leaf_integrate(n,y,a,b,w);if(!equal(n))return 3;
        leaf_native_scale_add(n,x,a,b,w);leaf_scale_add(n,y,a,b,w);if(!equal(n))return 4;
        copy(n*12);leaf_native_morph_accumulate(n,x,b,w);leaf_morph_accumulate(n,y,b,w);if(!equal(n*12))return 5;
        float m[16]={2,0,0,0,0,3,0,0,0,0,4,0,3,4,5,1},inv[16]={.5f,0,0,0,0,1.f/3.f,0,0,0,0,.25f,0,0,0,0,1};
        if(n)a[3]=a[4]=a[5]=0;
        copy(n*12);leaf_native_affine_mesh(n,x,a,m,inv);leaf_affine_mesh(n,y,a,m,inv);if(!equal(n*12))return 6;
    }return 0;
}
void _start(void){
    register long status __asm__("x0")=run();
    register long syscall __asm__("x8")=93;
    __asm__ volatile("svc #0"::"r"(status),"r"(syscall):"memory");
    __builtin_unreachable();
}
