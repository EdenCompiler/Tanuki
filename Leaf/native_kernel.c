#include "native_kernel.h"
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
enum { MAX_PARAMS=32,MAX_NODES=2048,MAX_OUTPUTS=128,MAX_NAME=48,MAX_DEPTH=64 };
typedef enum { TOK_EOF,TOK_OPEN,TOK_CLOSE,TOK_NAME,TOK_BAD } Token;
typedef enum { CONSTANT,SCALAR,LOAD,ADD,SUB,MUL,DIV,SQRT,ABS,SELECT } Op;
typedef struct { Op op; int a,b,c,d,array,stride,lane; float value; } Node;
typedef struct {
    const char *source;unsigned line;
    Token token;char value[64];
    FILE *out;LeafKernelReport *report;
    char name[MAX_NAME],arrays[MAX_PARAMS][MAX_NAME],scalars[MAX_PARAMS][MAX_NAME];
    char defined[256][MAX_NAME]; unsigned defined_count;
    int na,ns,stride,nodes,no,lanes[MAX_OUTPUTS],results[MAX_OUTPUTS];
    bool inplace,failed,llvm;Node ir[MAX_NODES];
} Compiler;
static void error(Compiler *c,const char *fmt,...){
    if(c->failed)return;c->failed=true;
    int n=snprintf(c->report->error,sizeof c->report->error,"line %u: ",c->line);
    if(n<0||n>=(int)sizeof c->report->error)return;
    va_list a;va_start(a,fmt);vsnprintf(c->report->error+n,sizeof c->report->error-(size_t)n,fmt,a);va_end(a);
}
static void next(Compiler *c){
    const char *p=c->source;
    for(;;){
        while(*p&&isspace((unsigned char)*p)){if(*p=='\n')c->line++;p++;}
        if(*p!=';')break;while(*p&&*p!='\n')p++;
    }
    if(!*p)c->token=TOK_EOF;
    else if(*p=='('){c->token=TOK_OPEN;p++;}
    else if(*p==')'){c->token=TOK_CLOSE;p++;}
    else{size_t n=0;while(*p&&!isspace((unsigned char)*p)&&*p!='('&&*p!=')'&&*p!=';'){
        if(n+1<sizeof c->value)c->value[n++]=*p;else{error(c,"token is too long");c->token=TOK_BAD;return;}p++;}
        c->value[n]=0;c->token=TOK_NAME;}
    c->source=p;
}
static bool expect(Compiler *c,Token tok){if(c->token!=tok){error(c,"unexpected token");return false;}return true;}
static bool ident(const char *s){if(!isalpha((unsigned char)*s))return false;
    for(;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='_'&&*s!='-')return false;
    return true;
}
static bool name(Compiler *c,char out[MAX_NAME]){
    if(!expect(c,TOK_NAME)||!ident(c->value)||strlen(c->value)>=MAX_NAME){error(c,"invalid identifier");return false;}
    strcpy(out,c->value);for(char *p=out;*p;p++){if(*p=='-')*p='_';*p=(char)tolower((unsigned char)*p);}
    next(c);return true;
}
static bool integer(Compiler *c,int *out,int lo,int hi){
    if(!expect(c,TOK_NAME))return false;char *end;long n=strtol(c->value,&end,10);
    if(*end||n<lo||n>hi){error(c,"integer out of bounds");return false;}*out=(int)n;next(c);return true;
}
static int find(char a[MAX_PARAMS][MAX_NAME],int n,const char *s){for(int i=0;i<n;i++)if(!strcmp(a[i],s))return i;return -1;}
static int parameter(Compiler *c,const char *s){
    int a=find(c->arrays,c->na,s);if(a>=0)return a;
    return c->inplace&&!strcmp(s,"out")?c->na:-1;
}
static bool params(Compiler *c,char a[MAX_PARAMS][MAX_NAME],int *n){
    if(!expect(c,TOK_OPEN))return false;next(c);
    while(c->token==TOK_NAME&&!c->failed){
        if(*n>=MAX_PARAMS){error(c,"too many parameters");return false;}
        if(!name(c,a[*n]))return false;
        const char *s=a[*n];if(!strcmp(s,"n")||!strcmp(s,"out")||!strcmp(s,"i")||!strcmp(s,"next")||
            find(c->arrays,c->na,s)>=0||find(c->scalars,c->ns,s)>=0){error(c,"reserved or duplicate parameter");return false;}(*n)++;
    }
    if(!expect(c,TOK_CLOSE))return false;next(c);return true;
}
static bool same(Node a,Node b){
    uint32_t x,y;memcpy(&x,&a.value,4);memcpy(&y,&b.value,4);
    return a.op==b.op&&a.a==b.a&&a.b==b.b&&a.c==b.c&&a.d==b.d&&a.array==b.array&&a.stride==b.stride&&a.lane==b.lane&&x==y;
}
static int intern(Compiler *c,Node n){
    if(n.op>=ADD&&n.op<=SQRT&&c->ir[n.a].op==CONSTANT&&
        (n.op==SQRT||c->ir[n.b].op==CONSTANT)){
        float a=c->ir[n.a].value,b=n.op==SQRT?0:c->ir[n.b].value,result=0;
        bool valid=true;switch(n.op){case ADD:result=a+b;break;case SUB:result=a-b;break;
            case MUL:result=a*b;break;case DIV:if(b==0)valid=false;else result=a/b;break;
            case SQRT:if(a<0)valid=false;else result=sqrtf(a);break;default:valid=false;}
        if(valid&&isfinite(result)){n=(Node){.op=CONSTANT,.value=result};c->report->folded++;}
    }
    for(int i=0;i<c->nodes;i++)if(same(c->ir[i],n)){c->report->reused++;return i;}
    if(c->nodes==MAX_NODES){error(c,"kernel SSA limit exceeded");return -1;}
    c->ir[c->nodes]=n;c->report->nodes++;return c->nodes++;
}
static int expr(Compiler *c,unsigned depth){
    if(depth>MAX_DEPTH){error(c,"expression nesting limit");return -1;}
    if(c->token==TOK_NAME){
        char *end;float f=strtof(c->value,&end);
        if(end!=c->value&&(*end=='f'||*end=='F')&&end[1]==0)end++;
        if(end!=c->value&&*end==0&&isfinite(f)){next(c);return intern(c,(Node){.op=CONSTANT,.value=f});}
        char s[MAX_NAME];if(!name(c,s))return -1;
        int p=find(c->scalars,c->ns,s);if(p>=0)return intern(c,(Node){.op=SCALAR,.array=p});
        p=find(c->arrays,c->na,s);if(p>=0)return intern(c,(Node){.op=LOAD,.array=p,.stride=1});
        error(c,"unknown value %s",s);return -1;
    }
    if(!expect(c,TOK_OPEN))return -1;next(c);
    if(!expect(c,TOK_NAME))return -1;char op[64];strcpy(op,c->value);next(c);
    Node n={0};
    if(!strcmp(op,"lane")||!strcmp(op,"coeff")){
        bool coeff=!strcmp(op,"coeff");char s[MAX_NAME];if(!name(c,s))return -1;
        n.op=LOAD;n.array=parameter(c,s);if(n.array<0){error(c,"unknown array %s",s);return -1;}
        if(!coeff&&!integer(c,&n.stride,0,128))return -1;
        if(!integer(c,&n.lane,0,127))return -1;
        if(n.stride&&n.lane>=n.stride){error(c,"lane outside record");return -1;}
        if(n.array==c->na&&(n.stride!=c->stride||n.lane>=c->stride)){error(c,"invalid output access");return -1;}
    }else{
        int argc=2;
        if(!strcmp(op,"+"))n.op=ADD;else if(!strcmp(op,"-"))n.op=SUB;
        else if(!strcmp(op,"*"))n.op=MUL;else if(!strcmp(op,"/"))n.op=DIV;
        else if(!strcmp(op,"sqrt")){n.op=SQRT;argc=1;}else if(!strcmp(op,"abs")){n.op=ABS;argc=1;}
        else if(!strcmp(op,"select-lt")){n.op=SELECT;argc=4;}
        else{error(c,"unknown operation %s",op);return -1;}
        int a[4]={0};
        for(int j=0;j<argc;j++){a[j]=expr(c,depth+1);if(a[j]<0)return -1;}
        n.a=a[0];n.b=a[1];n.c=a[2];n.d=a[3];
    }
    if(!expect(c,TOK_CLOSE))return -1;next(c);return intern(c,n);
}
static void emit(Compiler *c){
    FILE *f=c->out;
    fprintf(f,"void leaf_native_%s(size_t n,float * restrict out",c->name);
    for(int i=0;i<c->na;i++)fprintf(f,",const float * restrict a_%s",c->arrays[i]);
    for(int i=0;i<c->ns;i++)fprintf(f,",float s_%s",c->scalars[i]);
    fputs("){\n    for(size_t i=0;i<n;i++){\n",f);
    for(int i=0;i<c->nodes;i++){
        Node k=c->ir[i];fprintf(f,"        float v%d = ",i);
        switch(k.op){
        case CONSTANT:fprintf(f,"%af",(double)k.value);break;
        case SCALAR:fprintf(f,"s_%s",c->scalars[k.array]);break;
        case LOAD:{const char *s=k.array==c->na?"out":c->arrays[k.array];
            if(k.stride)fprintf(f,"%s%s[i*%d+%d]",k.array==c->na?"":"a_",s,k.stride,k.lane);else fprintf(f,"%s%s[%d]",k.array==c->na?"":"a_",s,k.lane);break;}
        case ADD:case SUB:case MUL:case DIV:fprintf(f,"v%d %c v%d",k.a,"+-*/"[k.op-ADD],k.b);break;
        case SQRT:fprintf(f,"sqrtf(v%d)",k.a);break;
        case ABS:fprintf(f,"fabsf(v%d)",k.a);break;
        case SELECT:fprintf(f,"v%d < v%d ? v%d : v%d",k.a,k.b,k.c,k.d);break;
        }
        fputs(";\n",f);
    }
    for(int i=0;i<c->no;i++)fprintf(f,"        out[i*%d+%d] = v%d;\n",c->stride,c->lanes[i],c->results[i]);
    fputs("    }\n}\n\n",f);
}

static void llvm_value(Compiler *c,int id){
    Node n=c->ir[id];
    if(n.op==CONSTANT){double d=n.value;uint64_t u;memcpy(&u,&d,8);fprintf(c->out,"0x%016" PRIX64,u);}
    else if(n.op==SCALAR)fprintf(c->out,"%%s_%s",c->scalars[n.array]);
    else fprintf(c->out,"%%v%d",id);
}
static void emit_llvm(Compiler *c){
    FILE *f=c->out;
    fprintf(f,"define void @leaf_native_%s(i64 %%n, ptr noalias %s%%out",c->name,c->inplace?"":"writeonly ");
    for(int i=0;i<c->na;i++)fprintf(f,", ptr readonly %%a_%s",c->arrays[i]);
    for(int i=0;i<c->ns;i++)fprintf(f,", float %%s_%s",c->scalars[i]);
    fputs(") nounwind {\nentry:\n  %empty = icmp eq i64 %n, 0\n  br i1 %empty, label %exit, label %loop\nloop:\n  %i = phi i64 [ 0, %entry ], [ %next, %loop ]\n",f);
    for(int i=0;i<c->nodes;i++){
        Node k=c->ir[i];
        if(k.op==CONSTANT||k.op==SCALAR)continue;
        if(k.op==LOAD){
            char array[64];if(k.array==c->na)strcpy(array,"%out");else snprintf(array,sizeof array,"%%a_%s",c->arrays[k.array]);
            if(k.stride){
                fprintf(f,"  %%ix%d = mul i64 %%i, %d\n  %%idx%d = add i64 %%ix%d, %d\n",i,k.stride,i,i,k.lane);
                fprintf(f,"  %%ptr%d = getelementptr inbounds float, ptr %s, i64 %%idx%d\n",i,array,i);
            }else fprintf(f,"  %%ptr%d = getelementptr inbounds float, ptr %s, i64 %d\n",i,array,k.lane);
            fprintf(f,"  %%v%d = load float, ptr %%ptr%d, align 4\n",i,i);continue;
        }
        if(k.op==SELECT){
            fprintf(f,"  %%cond%d = fcmp olt float ",i);llvm_value(c,k.a);fputs(", ",f);llvm_value(c,k.b);
            fprintf(f,"\n  %%v%d = select i1 %%cond%d, float ",i,i);llvm_value(c,k.c);fputs(", float ",f);llvm_value(c,k.d);
        }else if(k.op==SQRT||k.op==ABS){
            fprintf(f,"  %%v%d = call float @llvm.%s.f32(float ",i,k.op==SQRT?"sqrt":"fabs");
            llvm_value(c,k.a);fputc(')',f);
        }else{
            static const char *ops[]={"fadd","fsub","fmul","fdiv"};
            fprintf(f,"  %%v%d = %s float ",i,ops[k.op-ADD]);llvm_value(c,k.a);fputs(", ",f);llvm_value(c,k.b);
        }
        fputc('\n',f);
    }
    fprintf(f,"  %%base = mul i64 %%i, %d\n",c->stride);
    for(int i=0;i<c->no;i++){
        fprintf(f,"  %%dst%d = add i64 %%base, %d\n  %%store%d = getelementptr inbounds float, ptr %%out, i64 %%dst%d\n  store float ",i,c->lanes[i],i,i);
        llvm_value(c,c->results[i]);fprintf(f,", ptr %%store%d, align 4\n",i);
    }
    fputs("  %next = add i64 %i, 1\n  %done = icmp eq i64 %next, %n\n  br i1 %done, label %exit, label %loop\nexit:\n  ret void\n}\n\n",f);
}
static bool kernel(Compiler *c){
    c->na=c->ns=c->nodes=c->no=0;c->inplace=false;next(c);
    if(!expect(c,TOK_NAME))return false;
    if(!strcmp(c->value,"inplace"))c->inplace=true;
    else if(strcmp(c->value,"kernel")){error(c,"expected kernel or inplace");return false;}
    next(c);if(!name(c,c->name)||!params(c,c->arrays,&c->na)||!params(c,c->scalars,&c->ns)||
       !integer(c,&c->stride,1,128))return false;
    if(c->defined_count>=256){error(c,"too many kernels");return false;}
    for(unsigned j=0;j<c->defined_count;j++)if(!strcmp(c->defined[j],c->name)){error(c,"duplicate kernel");return false;}
    strcpy(c->defined[c->defined_count++],c->name);
    while(c->token==TOK_OPEN){
        next(c);if(!expect(c,TOK_NAME)||strcmp(c->value,"output")){error(c,"expected output");return false;}next(c);
        int lane;if(!integer(c,&lane,0,c->stride-1))return false;
        for(int i=0;i<c->no;i++)if(c->lanes[i]==lane){error(c,"duplicate output lane");return false;}
        if(c->no==MAX_OUTPUTS){error(c,"too many outputs");return false;}
        int result=expr(c,0);if(result<0||!expect(c,TOK_CLOSE))return false;next(c);
        c->lanes[c->no]=lane;c->results[c->no++]=result;
    }
    if(!c->no||!expect(c,TOK_CLOSE)){error(c,"no outputs or unclosed kernel");return false;}
    /* Source compilation is staged; only validated kernels are emitted. */
    if(c->llvm)emit_llvm(c);else emit(c);c->report->kernels++;c->report->outputs+=(unsigned)c->no;next(c);return true;
}
static bool compile(const char *source,FILE *out,LeafKernelReport *report,bool llvm){
    if(!source||!out||!report)return false;*report=(LeafKernelReport){0};
    Compiler *c=calloc(1,sizeof *c);if(!c)return false;
    c->source=source;c->out=out;c->report=report;c->line=1;c->llvm=llvm;
    if(llvm)fputs("; Generated by Leaf native f32 compiler. Exact operations.\ndeclare float @llvm.sqrt.f32(float)\ndeclare float @llvm.fabs.f32(float)\n\n",out);
    else fputs("/* Generated by Leaf's native f32 compiler. Do not edit. */\n#include <stddef.h>\n#include <math.h>\n\n",out);
    next(c);while(c->token!=TOK_EOF&&!c->failed){if(!expect(c,TOK_OPEN)||!kernel(c))break;}
    bool ok=!c->failed&&c->token==TOK_EOF&&report->kernels&&!ferror(out);
    if(!ok&&!report->error[0])error(c,"empty or incomplete module");free(c);return ok;
}

bool leaf_kernel_compile_c(const char *source,FILE *out,LeafKernelReport *report){return compile(source,out,report,false);}
bool leaf_kernel_compile_llvm(const char *source,FILE *out,LeafKernelReport *report){return compile(source,out,report,true);}
