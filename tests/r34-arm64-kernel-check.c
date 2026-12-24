/* Freestanding AArch64 execution fixture. No Android framework or libc needed.
 * Compile with -ffp-contract=off -fno-math-errno. It compares the exact object
 * built into the APK against independent scalar expressions. */
typedef unsigned long u64;
void *memcpy(void *d, const void *s, u64 n){ volatile unsigned char *a=d; const unsigned char *b=s; for(u64 i=0;i<n;i++)a[i]=b[i]; return d; }
extern int leaf_kernel_abi(void);
extern void leaf_distance_xz(u64,float*,const float*,const float*,float,float);
extern void leaf_blend(u64,float*,const float*,const float*,float);
extern void leaf_affine_mesh(u64,float*,const float*,const float*,const float*);
extern void leaf_morph_accumulate(u64,float*,const float*,float);
#define N 513
static float a[N],b[N],o[N],v[N*12],d[N*12],delta[N*6];
static int test(void) {
 if(leaf_kernel_abi()!=2)return 1;
 for(int i=0;i<N;i++){a[i]=(i-256)*.125f;b[i]=((i*7)%311-150)*.25f;}
 leaf_distance_xz(N,o,a,b,1.25f,-2.5f);
 for(int i=0;i<N;i++){float x=a[i]-1.25f,z=b[i]+2.5f;if(o[i]!=__builtin_sqrtf(x*x+z*z))return 2;}
 leaf_blend(N,o,a,b,.375f);
 for(int i=0;i<N;i++)if(o[i]!=a[i]+(b[i]-a[i])*.375f)return 3;
 const float m[16]={1.25f,0,0,0,0,.5f,0,0,0,0,-2,0,1.5f,-3,2,1};
 const float inv[16]={.8f,0,0,0,0,2,0,0,0,0,-.5f,0,-1.2f,6,1,1};
 for(int i=0;i<N;i++)for(int j=0;j<12;j++)v[i*12+j]=d[i*12+j]=(i+j+1)*.03125f;
 for(int j=3;j<6;j++)v[j]=d[j]=0;
 leaf_affine_mesh(N,d,v,m,inv);
 for(int i=0;i<N;i++){
  const float *s=v+12*i,*p=d+12*i;
  for(int j=0;j<3;j++){float e=((s[0]*m[j]+s[1]*m[j+4])+s[2]*m[j+8])+m[j+12];if(p[j]!=e)return 4;}
  float x=s[3]*inv[0]+s[4]*inv[1]+s[5]*inv[2];
  float y=s[3]*inv[4]+s[4]*inv[5]+s[5]*inv[6];
  float z=s[3]*inv[8]+s[4]*inv[9]+s[5]*inv[10];
  float len=__builtin_sqrtf((x*x+y*y)+z*z);
  if(p[3]!=(len<1e-9f?0:x/len)||p[4]!=(len<1e-9f?1:y/len)||p[5]!=(len<1e-9f?0:z/len))return 5;
  for(int j=6;j<12;j++)if(p[j]!=s[j])return 6;
 }
 for(int i=0;i<N;i++)for(int j=0;j<6;j++)delta[i*6+j]=(i-j)*.0001f;
 for(int i=0;i<N*12;i++)d[i]=v[i];
 leaf_morph_accumulate(N,d,delta,-.75f);
 for(int i=0;i<N;i++)for(int j=0;j<12;j++){
  float expect=j<6?v[i*12+j]+(-.75f)*delta[i*6+j]:v[i*12+j];
  if(d[i*12+j]!=expect)return 7;
 }
 return 0;
}
void _start(void){
 register long x0 asm("x0")=test();
 register long x8 asm("x8")=93;
 asm volatile("svc 0"::"r"(x0),"r"(x8):"memory");
 __builtin_unreachable();
}
