#include "../Leaf/native_kernel.h"
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"usage: leaf-kernelc INPUT.leafk OUTPUT.c|OUTPUT.ll\n");return 2;}
    FILE *in=fopen(argv[1],"rb");if(!in)return 2;
    if(fseek(in,0,SEEK_END)){fclose(in);return 2;}long n=ftell(in);
    if(n<1||n>1048576||fseek(in,0,SEEK_SET)){fclose(in);return 2;}
    char *src=malloc((size_t)n+1);if(!src){fclose(in);return 2;}
    if(fread(src,1,(size_t)n,in)!=(size_t)n){free(src);fclose(in);return 2;}fclose(in);src[n]=0;
    if(memchr(src,0,(size_t)n)){free(src);return 2;}
    /* Stage into temporary stream. Invalid source cannot replace the output. */
    FILE *tmp=tmpfile();LeafKernelReport r={0};
    size_t name_len=strlen(argv[2]);bool llvm=name_len>=3&&!strcmp(argv[2]+name_len-3,".ll");
    bool ok=tmp&&(llvm?leaf_kernel_compile_llvm(src,tmp,&r):leaf_kernel_compile_c(src,tmp,&r));free(src);
    if(!ok){fprintf(stderr,"%s\n",r.error);if(tmp)fclose(tmp);return 1;}
    rewind(tmp);FILE *out=fopen(argv[2],"wb");if(!out){fclose(tmp);return 2;}
    char buf[4096];size_t used;while((used=fread(buf,1,sizeof buf,tmp))>0)if(fwrite(buf,1,used,out)!=used){ok=false;break;}
    fclose(tmp);if(fclose(out))ok=false;
    printf("%u kernels, %u SSA nodes, %u shared expressions, %u folded constants, %u ordered output lanes\n",r.kernels,r.nodes,r.reused,r.folded,r.outputs);
    return ok?0:1;
}
