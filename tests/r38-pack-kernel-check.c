/* Freestanding AArch64 bit-exact regression; generated kernels are Lisp IR. */
typedef unsigned long u64;
typedef unsigned int u32;
typedef unsigned char u8;
extern int leaf_pack_abi(void);
extern u64 leaf_near_xz(u64,u32*,float*,const float*,const float*,float,float,float,int);
static float xs[513],zs[513],ds[513];
extern void leaf_unpack_column(u64,u8*,const u8*,u64,u32);
extern int leaf_unpack_index_delta(u64,u32*,const u8*,u64);
#define N 513
static u8 col[N*4], dst[N*48], enc[N*5];
static u32 values[N], indices[N];
static u32 read32(const u8 *p) { return p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }
static int test(void) {
  if (leaf_pack_abi()!=1) return 1;
  leaf_unpack_column(0,dst,col,0,0);
  for (u32 mode=0;mode<4;mode++) {
    for (u64 i=0;i<N*48;i++) dst[i]=0x71;
    u32 prev=0;
    for (u64 i=0;i<N;i++) {
      u32 v=mode==3?0x80000001u:(0x80000000u^(u32)(i*0x9e3779b9u));
      values[i]=v;
      u32 q=mode==1?v^prev:mode==2?v-prev:v;
      if(mode!=3)for(u64 j=0;j<4;j++)col[j*N+i]=(u8)(q>>(8*j));
      else for(u64 j=0;j<4;j++)col[j]=(u8)(v>>(8*j));
      prev=v;
    }
    leaf_unpack_column(N,dst,col,7,mode);
    for(u64 i=0;i<N;i++){
      if(read32(dst+48*i+28)!=values[i])return 2;
      for(u64 j=0;j<48;j++)if((j<28||j>=32)&&dst[48*i+j]!=0x71)return 3;
    }
  }
  u64 p=0;u32 prev=0;
  for(u64 i=0;i<N;i++){
    u32 v=(i%5==0)?0xffffffffu:(u32)(i*13);
    long delta=(long)v-(long)prev;u64 z=delta<0?(u64)(-delta)*2-1:(u64)delta*2;
    while(z>=128){enc[p++]=(u8)((z&127)|128);z>>=7;}enc[p++]=(u8)z;
    values[i]=v;prev=v;
  }
  if(leaf_unpack_index_delta(N,indices,enc,p))return 4;
  for(u64 i=0;i<N;i++)if(indices[i]!=values[i])return 5;
  if(!leaf_unpack_index_delta(N,indices,enc,p-1))return 6;
  if(!leaf_unpack_index_delta(1,indices,enc,p))return 7;
  const u8 longcode[]={255,255,255,255,255,0};
  if(!leaf_unpack_index_delta(1,indices,longcode,6))return 8;
  if(leaf_unpack_index_delta(0,indices,enc,0))return 9;
  for(u64 i=0;i<N;i++){xs[i]=(float)((long)(i%51)-25)*0.5f;zs[i]=(float)((long)(i%53)-26)*0.25f;}
  xs[0]=3;zs[0]=4;xs[1]=0;zs[1]=0;
  for(int strict=0;strict<2;strict++){
    u64 count=leaf_near_xz(N,indices,ds,xs,zs,0,0,5,strict), j=0;
    for(u64 i=0;i<N;i++){
      float d=__builtin_sqrtf(xs[i]*xs[i]+zs[i]*zs[i]);
      if(strict?d<5:d<=5){if(j>=count||indices[j]!=i||ds[j]!=d)return 10;j++;}
    }
    if(j!=count)return 11;
  }
  return 0;
}
void _start(void){
  register long x0 asm("x0")=test(); register long x8 asm("x8")=93;
  asm volatile("svc 0"::"r"(x0),"r"(x8):"memory");__builtin_unreachable();
}
