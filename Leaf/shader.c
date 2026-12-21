#include "shader.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    const char *source,*p;
    LeafShader *out;
    size_t used;
    unsigned depth,ops,names;
    char local[24][32];
} Parser;
static bool fail(Parser *p,const char *message) {
    if(!p->out->error[0]){
        p->out->line=1;p->out->column=1;
        for(const char *q=p->source;q<p->p;q++){if(*q=='\n'){p->out->line++;p->out->column=1;}else p->out->column++;}
        snprintf(p->out->error,sizeof p->out->error,"%s",message);
    }
    return false;
}
static void ws(Parser *p) {
    for(;;){while(isspace((unsigned char)*p->p))p->p++;
        if(p->p[0]=='/'&&p->p[1]=='/') {while(*p->p&&*p->p!='\n')p->p++;continue;}
        break;}
}
static bool emit(Parser *p,const char *s) {
    size_t n=strlen(s);
    if(n>=sizeof p->out->glsl-p->used)return fail(p,"Generated shader too large");
    memcpy(p->out->glsl+p->used,s,n+1);p->used+=n;return true;
}
static bool take(Parser *p,char c){ws(p);if(*p->p!=c)return false;p->p++;return true;}
static bool expect(Parser *p,char c){if(take(p,c))return true;char err[48];snprintf(err,sizeof err,"Expected '%c'",c);return fail(p,err);}
static bool word(Parser *p,char name[32]) {
    ws(p);const char *s=p->p;
    if(!isalpha((unsigned char)*s)&&*s!='_')return fail(p,"Expected a name");
    while(isalnum((unsigned char)*p->p)||*p->p=='_')p->p++;
    size_t n=(size_t)(p->p-s);if(n>=32)return fail(p,"Name too long");
    memcpy(name,s,n);name[n]=0;return true;
}
typedef struct {const char *name,*glsl;unsigned stages;} Binding;
#define EFFECT (1u<<LEAF_SHADER_EFFECT)
#define SURFACE (1u<<LEAF_SHADER_SURFACE)
#define VERTEX (1u<<LEAF_SHADER_VERTEX)
#define ALL (EFFECT|SURFACE|VERTEX)
static const Binding inputs[]={
    {"red","pigment.r",EFFECT|SURFACE},{"green","pigment.g",EFFECT|SURFACE},{"blue","pigment.b",EFFECT|SURFACE},
    {"opacity","base_alpha",EFFECT},{"time","clock",ALL},{"flow","flow",EFFECT|SURFACE},
    {"distance","leaf_range",EFFECT|SURFACE},{"haze","haze",EFFECT|SURFACE},
    {"x","point.x",ALL},{"y","point.y",ALL},{"z","point.z",ALL},
    {"nx","normal.x",SURFACE|VERTEX},{"ny","normal.y",SURFACE|VERTEX},{"nz","normal.z",SURFACE|VERTEX},
    {"roughness","material.r",SURFACE},{"metalness","material.g",SURFACE},{"emission","material.b",SURFACE},
    {"weight","weight",VERTEX}
};
typedef struct {const char *name;int argc;} Function;
static const Function functions[]={{"sin",1},{"cos",1},{"abs",1},{"exp",1},{"sqrt",1},
    {"floor",1},{"fract",1},{"min",2},{"max",2},{"pow",2},{"mod",2},{"clamp",3},
    {"mix",3},{"smoothstep",3}};
static bool reserved(const char *s){
    if(!strcmp(s,"rgb")||!strcmp(s,"alpha")||!strcmp(s,"let")||!strcmp(s,"effect")||!strcmp(s,"surface")||!strcmp(s,"vertex")||!strcmp(s,"offset"))return true;
    for(unsigned i=0;i<sizeof inputs/sizeof *inputs;i++)if(!strcmp(s,inputs[i].name))return true;
    for(unsigned i=0;i<sizeof functions/sizeof *functions;i++)if(!strcmp(s,functions[i].name))return true;
    return false;
}
static bool expression(Parser *p);
static bool primary(Parser *p){
    ws(p);
    if(++p->ops>256)return fail(p,"Expression budget exceeded");
    if(take(p,'(')){if(++p->depth>20)return fail(p,"Expression nested too deeply");
        bool ok=emit(p,"(")&&expression(p)&&expect(p,')')&&emit(p,")");p->depth--;return ok;}
    if(isdigit((unsigned char)*p->p)||*p->p=='.'){
        char *end;double value=strtod(p->p,&end);
        if(end==p->p||!isfinite(value)||fabs(value)>1000000)return fail(p,"Invalid numeric literal");
        /* Restrict literal syntax to decimal; strtod also accepts hex. */
        for(const char *q=p->p;q<end;q++)if(!isdigit((unsigned char)*q)&&!strchr(".eE+-",*q))return fail(p,"Only decimal literals are allowed");
        p->p=end;char num[48];snprintf(num,sizeof num,"%.9g",value);
        if(!strchr(num,'.')&&!strchr(num,'e'))strcat(num,".0");
        return emit(p,num);
    }
    char name[32];if(!word(p,name))return false;
    if(take(p,'(')){
        const Function *f=NULL;
        for(unsigned i=0;i<sizeof functions/sizeof *functions;i++)if(!strcmp(name,functions[i].name))f=functions+i;
        if(!f)return fail(p,"Unknown function");
        if(++p->depth>20)return fail(p,"Expression nested too deeply");
        if(!emit(p,f->name)||!emit(p,"("))return false;
        for(int i=0;i<f->argc;i++){
            if(i&&(!expect(p,',')||!emit(p,",")))return false;
            if(!expression(p))return false;
        }
        p->depth--;return expect(p,')')&&emit(p,")");
    }
    for(unsigned i=0;i<sizeof inputs/sizeof *inputs;i++)if(!strcmp(name,inputs[i].name)){if(!(inputs[i].stages&(1u<<p->out->stage)))return fail(p,"Input is not available in this shader stage");return emit(p,inputs[i].glsl);}
    for(unsigned i=0;i<p->names;i++)if(!strcmp(name,p->local[i]))return emit(p,"lc_")&&emit(p,name);
    return fail(p,"Unknown input or local");
}
static bool unary(Parser *p){
    if(take(p,'-')){if(++p->depth>20)return fail(p,"Expression nested too deeply");bool ok=emit(p,"(-")&&unary(p)&&emit(p,")");p->depth--;return ok;}
    return primary(p);
}
static bool product(Parser *p){
    if(!unary(p))return false;
    for(;;){ws(p);char op=*p->p;if(op!='*'&&op!='/')return true;p->p++;
        char token[]={op,0};if(!emit(p,token)||!unary(p))return false;}
}
static bool expression(Parser *p){
    if(!product(p))return false;
    for(;;){ws(p);char op=*p->p;if(op!='+'&&op!='-')return true;p->p++;
        char token[]={op,0};if(!emit(p,token)||!product(p))return false;}
}
/* Stage-specific typed output slots. A declaration is assigned at most once;
   input properties remain the original values throughout a shader. */
enum { OUT_RGB=1, OUT_ALPHA=2, OUT_ROUGH=4, OUT_METAL=8, OUT_EMISSION=16, OUT_OFFSET=32 };
static bool vector3(Parser *p,const char *lhs){
    char name[32];
    if(!expect(p,'=')||!word(p,name)||strcmp(name,"vec3"))return fail(p,"Expected vec3(r,g,b)");
    if(!expect(p,'(')||!emit(p,lhs)||!emit(p,"=vec3("))return false;
    for(int k=0;k<3;k++){if(k&&(!expect(p,',')||!emit(p,",")))return false;if(!expression(p))return false;}
    return expect(p,')')&&emit(p,")");
}
bool leaf_shader_compile(const char *source,LeafShader *out){
    if(!out)return false;memset(out,0,sizeof *out);
    if(!source||strlen(source)>=LEAF_SHADER_SOURCE_MAX){snprintf(out->error,sizeof out->error,"Source missing or too long");return false;}
    Parser p={.source=source,.p=source,.out=out};char name[32];unsigned outputs=0,allowed;
    if(!word(&p,name))return false;
    const char *header;
    if(!strcmp(name,"effect")){
        out->stage=LEAF_SHADER_EFFECT;allowed=OUT_RGB|OUT_ALPHA;
        header="vec4 leaf_effect(vec3 pigment,float base_alpha,float clock,float flow,float leaf_range,float haze,vec3 point){\nvec3 result=pigment;float coverage=base_alpha;\n";
    }else if(!strcmp(name,"surface")){
        out->stage=LEAF_SHADER_SURFACE;allowed=OUT_RGB|OUT_ROUGH|OUT_METAL|OUT_EMISSION;
        header="void leaf_surface(inout vec3 pigment,inout vec4 material,float clock,float flow,float leaf_range,float haze,vec3 point,vec3 normal){\nvec3 result=pigment;vec3 optics=material.rgb;\n";
    }else if(!strcmp(name,"vertex")){
        out->stage=LEAF_SHADER_VERTEX;allowed=OUT_OFFSET;
        header="vec3 leaf_vertex(vec3 point,vec3 normal,float clock,float weight){\nvec3 offset=vec3(0.);\n";
    }else return fail(&p,"Expected effect, surface or vertex { ... }");
    if(!expect(&p,'{')||!emit(&p,header))return false;
    while(!take(&p,'}')){
        if(!word(&p,name))return false;
        if(!strcmp(name,"let")){
            if(p.names==24)return fail(&p,"Too many locals");
            if(!word(&p,name)||reserved(name))return fail(&p,"Invalid local name");
            for(unsigned i=0;i<p.names;i++)if(!strcmp(name,p.local[i]))return fail(&p,"Duplicate local");
            if(!expect(&p,'=')||!emit(&p,"float lc_")||!emit(&p,name)||!emit(&p,"=")||!expression(&p))return false;
            strcpy(p.local[p.names++],name);
        }else{
            unsigned slot=0;const char *lhs=NULL;
            if(!strcmp(name,"rgb")){slot=OUT_RGB;lhs="result";}
            else if(!strcmp(name,"alpha")){slot=OUT_ALPHA;lhs="coverage";}
            else if(!strcmp(name,"roughness")){slot=OUT_ROUGH;lhs="optics.r";}
            else if(!strcmp(name,"metalness")){slot=OUT_METAL;lhs="optics.g";}
            else if(!strcmp(name,"emission")){slot=OUT_EMISSION;lhs="optics.b";}
            else if(!strcmp(name,"offset")){slot=OUT_OFFSET;lhs="offset";}
            if(!slot||!(allowed&slot))return fail(&p,"Output is not valid for this shader stage");
            if(outputs&slot)return fail(&p,"Duplicate output");
            outputs|=slot;
            if(slot==OUT_RGB||slot==OUT_OFFSET){if(!vector3(&p,lhs))return false;}
            else if(!expect(&p,'=')||!emit(&p,lhs)||!emit(&p,"=")||!expression(&p))return false;
        }
        if(!expect(&p,';')||!emit(&p,";\n"))return false;
    }
    ws(&p);if(*p.p)return fail(&p,"Unexpected trailing text");
    if(out->stage==LEAF_SHADER_EFFECT){
        if(!(outputs&OUT_RGB))return fail(&p,"Effect needs an rgb output");
        return emit(&p,"if(!all(greaterThanEqual(result,vec3(-100000.)))||!all(lessThanEqual(result,vec3(100000.))))result=pigment;\nif(!(coverage>=0.||coverage<0.))coverage=base_alpha;\nreturn vec4(clamp(result,vec3(0.),vec3(4.)),clamp(coverage,0.,1.));}\n");
    }
    if(out->stage==LEAF_SHADER_SURFACE){
        if(!outputs)return fail(&p,"Surface needs at least one output");
        return emit(&p,"if(all(greaterThanEqual(result,vec3(-100000.)))&&all(lessThanEqual(result,vec3(100000.))))pigment=clamp(result,vec3(0.),vec3(4.));\nif(all(greaterThanEqual(optics,vec3(-100000.)))&&all(lessThanEqual(optics,vec3(100000.))))material.rgb=clamp(optics,vec3(0.),vec3(1.));}\n");
    }
    if(!(outputs&OUT_OFFSET))return fail(&p,"Vertex needs an offset output");
    return emit(&p,"if(!all(greaterThanEqual(offset,vec3(-100000.)))||!all(lessThanEqual(offset,vec3(100000.))))return vec3(0.);\nreturn clamp(offset,vec3(-.35),vec3(.35));}\n");
}
const char *leaf_default_effect_source(void){
    return "effect { let energy = (0.56+0.22*flow)*exp(-distance*0.007*haze); "
           "rgb = vec3(red*energy,green*energy,blue*energy); alpha = opacity; }";
}
