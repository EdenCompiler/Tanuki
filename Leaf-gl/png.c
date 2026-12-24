#include "png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void be32(uint8_t b[4],uint32_t x){
    b[0]=(uint8_t)(x>>24);b[1]=(uint8_t)(x>>16);b[2]=(uint8_t)(x>>8);b[3]=(uint8_t)x;
}
static uint32_t crc_add(uint32_t crc,const uint8_t *p,size_t n){
    while(n--){crc^=*p++;for(int i=0;i<8;i++)crc=(crc>>1)^(0xedb88320u&-(crc&1u));}
    return crc;
}
static bool chunk(FILE *f,const char tag[4],const uint8_t *data,uint32_t n){
    uint8_t b[4];be32(b,n);
    if(fwrite(b,1,4,f)!=4||fwrite(tag,1,4,f)!=4||(n&&fwrite(data,1,n,f)!=n))return false;
    uint32_t crc=crc_add(0xffffffffu,(const uint8_t*)tag,4);
    crc=crc_add(crc,data,n)^0xffffffffu;be32(b,crc);
    return fwrite(b,1,4,f)==4;
}
bool leaf_png_write(const char *path,const uint8_t *rgba,int w,int h){
    if(!path||!rgba||w<1||h<1||w>8192||h>8192)return false;
    size_t row=(size_t)w*3+1,n=row*h,cap=n+(n/65535+1)*5+6;
    uint8_t *raw=malloc(n),*z=malloc(cap);
    if(!raw||!z){free(raw);free(z);return false;}
    uint32_t a=1,b=0;
    for(int y=0;y<h;y++){
        raw[y*row]=0;
        for(int x=0;x<w;x++)memcpy(raw+y*row+1+x*3,rgba+4*((size_t)(h-1-y)*w+x),3);
    }
    size_t p=0;
    z[p++]=0x78;z[p++]=0x01;
    for(size_t off=0;off<n;){
        uint16_t block=(uint16_t)(n-off>65535?65535:n-off),inv=(uint16_t)~block;
        z[p++]=(uint8_t)(off+block==n);
        z[p++]=(uint8_t)block;z[p++]=(uint8_t)(block>>8);z[p++]=(uint8_t)inv;z[p++]=(uint8_t)(inv>>8);
        memcpy(z+p,raw+off,block);p+=block;
        for(size_t q=0;q<block;q++){a=(a+raw[off+q])%65521u;b=(b+a)%65521u;}
        off+=block;
    }
    be32(z+p,b<<16|a);p+=4;
    FILE *f=fopen(path,"wb");bool ok=false;
    if(f){
        static const uint8_t sig[]={137,80,78,71,13,10,26,10};
        uint8_t header[13]={0};be32(header,w);be32(header+4,h);header[8]=8;header[9]=2;
        ok=fwrite(sig,1,8,f)==8&&chunk(f,"IHDR",header,13)&&chunk(f,"IDAT",z,(uint32_t)p)&&chunk(f,"IEND",NULL,0);
        ok=fclose(f)==0&&ok;
    }
    free(raw);free(z);return ok;
}
