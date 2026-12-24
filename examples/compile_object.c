/* Optional developer tool. LLVM C ABI is resolved at build time; shipped
   games link only the emitted machine-code object, not libLLVM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
typedef void *Ref;
#define FUN(ret,name,args) static ret (*name) args
FUN(Ref,LLVMContextCreate,(void));
FUN(void,LLVMContextDispose,(Ref));
FUN(int,LLVMParseIRInContext,(Ref,Ref,Ref *,char **));
FUN(void,LLVMDisposeModule,(Ref));
FUN(void,LLVMDisposeMessage,(char *));
FUN(int,LLVMGetTargetFromTriple,(const char *,Ref *,char **));
FUN(Ref,LLVMCreateTargetMachine,(Ref,const char *,const char *,const char *,int,int,int));
FUN(void,LLVMDisposeTargetMachine,(Ref));
FUN(Ref,LLVMCreateTargetDataLayout,(Ref));
FUN(char *,LLVMCopyStringRepOfTargetData,(Ref));
FUN(void,LLVMDisposeTargetData,(Ref));
FUN(void,LLVMSetTarget,(Ref,const char *));
FUN(void,LLVMSetDataLayout,(Ref,const char *));
FUN(Ref,LLVMCreatePassBuilderOptions,(void));
FUN(void,LLVMDisposePassBuilderOptions,(Ref));
FUN(Ref,LLVMRunPasses,(Ref,const char *,Ref,Ref));
FUN(char *,LLVMGetErrorMessage,(Ref));
FUN(void,LLVMDisposeErrorMessage,(char *));
FUN(int,LLVMTargetMachineEmitToFile,(Ref,Ref,char *,int,char **));
FUN(int,LLVMVerifyModule,(Ref,int,char **));
static int (*read_buffer)(const char *,Ref *,char **);
#define LOAD(name) do{*(void **)(&name)=dlsym(lib,#name);if(!name){fprintf(stderr,"LLVM symbol %s unavailable\n",#name);return 2;}}while(0)
static int init_target(void *lib,const char *prefix){
    static const char *suffix[]={"TargetInfo","Target","TargetMC","AsmPrinter"};
    for(int i=0;i<4;i++){char symbol[96];snprintf(symbol,sizeof symbol,"LLVMInitialize%s%s",prefix,suffix[i]);
        void (*fun)(void)=NULL;*(void **)(&fun)=dlsym(lib,symbol);if(!fun)return 0;fun();}
    return 1;
}
int main(int argc,char **argv){
    if(argc!=4){fprintf(stderr,"usage: leaf-objectc KERNELS.ll OUTPUT.o x86_64|arm64\n");return 2;}
    const char *triple,*arch;
    if(!strcmp(argv[3],"x86_64")){triple="x86_64-unknown-linux-gnu";arch="X86";}
    else if(!strcmp(argv[3],"arm64")){triple="aarch64-linux-android26";arch="AArch64";}
    else return 2;
    void *lib=NULL;const char *explicit_lib=getenv("LEAF_LLVM_LIBRARY");
    if(explicit_lib)lib=dlopen(explicit_lib,RTLD_NOW|RTLD_LOCAL);
    else {const char *names[]={"libLLVM-20.so","libLLVM-19.so","libLLVM-18.so","libLLVM-17.so","libLLVM.so"};
        for(unsigned i=0;!lib&&i<sizeof names/sizeof *names;i++)lib=dlopen(names[i],RTLD_NOW|RTLD_LOCAL);}
    if(!lib){fprintf(stderr,"LLVM shared library unavailable; use generated C backend.\n");return 2;}
    LOAD(LLVMContextCreate);LOAD(LLVMContextDispose);LOAD(LLVMParseIRInContext);LOAD(LLVMDisposeModule);LOAD(LLVMDisposeMessage);
    LOAD(LLVMGetTargetFromTriple);LOAD(LLVMCreateTargetMachine);LOAD(LLVMDisposeTargetMachine);
    LOAD(LLVMCreateTargetDataLayout);LOAD(LLVMCopyStringRepOfTargetData);LOAD(LLVMDisposeTargetData);
    LOAD(LLVMSetTarget);LOAD(LLVMSetDataLayout);LOAD(LLVMCreatePassBuilderOptions);LOAD(LLVMDisposePassBuilderOptions);
    LOAD(LLVMRunPasses);LOAD(LLVMGetErrorMessage);LOAD(LLVMDisposeErrorMessage);LOAD(LLVMTargetMachineEmitToFile);LOAD(LLVMVerifyModule);
    *(void **)(&read_buffer)=dlsym(lib,"LLVMCreateMemoryBufferWithContentsOfFile");
    if(!read_buffer||!init_target(lib,arch))return 2;
    Ref buffer=NULL,ctx=LLVMContextCreate(),mod=NULL,target=NULL,tm=NULL;char *msg=NULL;int result=1;
    if(read_buffer(argv[1],&buffer,&msg)||LLVMParseIRInContext(ctx,buffer,&mod,&msg))goto done;
    if(LLVMVerifyModule(mod,2,&msg))goto done;
    if(msg){LLVMDisposeMessage(msg);msg=NULL;}
    if(LLVMGetTargetFromTriple(triple,&target,&msg))goto done;
    /* CodeGenOptLevel Aggressive=3; RelocPIC=2; default code model=0. */
    tm=LLVMCreateTargetMachine(target,triple,"generic","",3,2,0);if(!tm)goto done;
    LLVMSetTarget(mod,triple);Ref layout=LLVMCreateTargetDataLayout(tm);char *data=LLVMCopyStringRepOfTargetData(layout);
    LLVMSetDataLayout(mod,data);LLVMDisposeMessage(data);LLVMDisposeTargetData(layout);
    Ref opts=LLVMCreatePassBuilderOptions();Ref err=LLVMRunPasses(mod,"default<O2>",tm,opts);LLVMDisposePassBuilderOptions(opts);
    if(err){char *text=LLVMGetErrorMessage(err);fprintf(stderr,"%s\n",text);LLVMDisposeErrorMessage(text);goto done;}
    if(LLVMTargetMachineEmitToFile(tm,mod,argv[2],1,&msg))goto done;
    printf("Leaf LLVM backend: emitted %s native object to %s\n",triple,argv[2]);result=0;
done:
    if(msg){if(result)fprintf(stderr,"%s\n",msg);LLVMDisposeMessage(msg);}
    if(tm)LLVMDisposeTargetMachine(tm);if(mod)LLVMDisposeModule(mod);LLVMContextDispose(ctx);dlclose(lib);return result;
}
