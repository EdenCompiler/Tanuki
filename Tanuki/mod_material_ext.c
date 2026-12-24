#include "mod_material_ext.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool take(ModExtParser *p,const char *s){if(*p->quoted||strcmp(p->token,s))return false;p->next(p->state);return true;}
static bool fail(ModExtParser *p,const char *s){return p->fail(p->state,s);}
static bool want(ModExtParser *p,const char *s){return take(p,s)||fail(p,s);}
static bool name(ModExtParser *p,char *dst,size_t n){
    if(*p->quoted||!p->token[0]||strlen(p->token)>=n)return fail(p,"Invalid material ID");
    for(const char *s=p->token;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='-'&&*s!='_')return fail(p,"Invalid material ID");
    strcpy(dst,p->token);p->next(p->state);return true;
}
static bool number(ModExtParser *p,float lo,float hi,float *out){
    char *end;float f=strtof(p->token,&end);
    if(*p->quoted||end==p->token||*end||!isfinite(f)||f<lo||f>hi)return fail(p,"Invalid material number");
    *out=f;p->next(p->state);return true;
}
static bool uintval(ModExtParser *p,unsigned lo,unsigned hi,unsigned *out){
    float f;if(!number(p,(float)lo,(float)hi,&f)||f!=floorf(f))return fail(p,"Expected material integer");
    *out=(unsigned)f;return true;
}
static bool color(ModExtParser *p,Color *c){
    c->a=1;return want(p,"(")&&number(p,0,1,&c->r)&&want(p,",")&&number(p,0,1,&c->g)&&want(p,",")&&number(p,0,1,&c->b)&&want(p,")");
}
static bool shader(ModExtParser *p,char *dst,LeafShaderStage stage){
    if(!*p->quoted||strlen(p->token)>=MOD_MATERIAL_SHADER_SOURCE)return fail(p,"Expected quoted Leaf shader DSL");
    LeafShader checked;if(!leaf_shader_compile(p->token,&checked))return fail(p,checked.error);
    if(checked.stage!=stage)return fail(p,"Wrong shader stage");
    strcpy(dst,p->token);p->next(p->state);return true;
}
static int lookup(const ModMaterial *m,const char *id){
    for(int i=0;i<m->count;i++)if(!strcmp(m->fields[i].id,id))return i;
    return -1;
}
static bool node_ref(const ModMaterial *m,ModExtParser *p,int *index){
    if(*p->quoted||(*index=lookup(m,p->token))<0)return fail(p,"Texture field must be declared first");
    p->next(p->state);return true;
}
static bool node_op(ModExtParser *p,TextureOp *out){
    const char *names[]={"constant","noise","fbm","cells","saw","stripes","wave","checker","gradient","bricks","add","mul","min","max","mix","invert","contrast","smooth","remap","ridged","shift","tile","warp","antialias"};
    for(unsigned i=0;i<sizeof names/sizeof *names;i++)if(take(p,names[i])){*out=(TextureOp)i;return true;}
    return fail(p,"Unknown texture field operation");
}
static int arity(TextureOp op){
    if(op>=TEX_INVERT&&op<=TEX_TILE)return 1;
    if(op>=TEX_ADD&&op<=TEX_MAX)return 2;
    if(op==TEX_MIX)return 3;
    if(op==TEX_WARP)return 2;
    if(op==TEX_ANTIALIAS)return 1;
    return 0;
}
static unsigned field_cost(const ModMaterial *m,unsigned i){
    const ModMaterialField *f=&m->fields[i];int n=arity(f->op);
    unsigned cost=1;
    if(n>0)cost+=field_cost(m,(unsigned)f->a);
    if(n>1)cost+=field_cost(m,(unsigned)f->b)*(f->op==TEX_WARP?2u:1u);
    if(n>2)cost+=field_cost(m,(unsigned)f->c);
    if(f->op==TEX_ANTIALIAS)cost*=f->period*f->period;
    return cost;
}
static bool field(ModMaterial *m,ModExtParser *p){
    if(m->count>=MOD_MATERIAL_FIELDS)return fail(p,"Material texture field limit");
    ModMaterialField d={.a=-1,.b=-1,.c=-1,.x=4,.y=4,.softness=.5f,.variation=.1f,.period=4,.octaves=4,.seed=1};
    if(!name(p,d.id,sizeof d.id)||lookup(m,d.id)>=0||!want(p,"{"))return fail(p,"Duplicate texture field");
    bool have=false;
    while(!take(p,"}")){
        if(take(p,"op")){if(!want(p,"=")||!node_op(p,&d.op))return false;have=true;}
        else if(take(p,"a")){if(!want(p,"=")||!node_ref(m,p,&d.a))return false;}
        else if(take(p,"b")){if(!want(p,"=")||!node_ref(m,p,&d.b))return false;}
        else if(take(p,"c")){if(!want(p,"=")||!node_ref(m,p,&d.c))return false;}
        else if(take(p,"x")){if(!want(p,"=")||!number(p,-64,64,&d.x))return false;}
        else if(take(p,"y")){if(!want(p,"=")||!number(p,-64,64,&d.y))return false;}
        else if(take(p,"softness")){if(!want(p,"=")||!number(p,0,1,&d.softness))return false;}
        else if(take(p,"variation")){if(!want(p,"=")||!number(p,0,1,&d.variation))return false;}
        else if(take(p,"period")){if(!want(p,"=")||!uintval(p,1,64,&d.period))return false;}
        else if(take(p,"octaves")){if(!want(p,"=")||!uintval(p,1,8,&d.octaves))return false;}
        else if(take(p,"seed")){if(!want(p,"=")||!uintval(p,0,16777215,&d.seed))return false;}
        else return fail(p,"Unknown texture field property");
        if(!want(p,";"))return false;
    }
    int n=arity(d.op);
    if(!have||(n>0&&d.a<0)||(n>1&&d.b<0)||(n>2&&d.c<0))return fail(p,"Texture field missing operands");
    if(d.op==TEX_ANTIALIAS&&(d.period>4||d.x<=0))return fail(p,"Antialias needs positive texel size and at most 4 samples per axis");
    m->fields[m->count]=d;
    if(field_cost(m,(unsigned)m->count)>64)return fail(p,"Texture expression budget exceeded");
    m->count++;return true;
}
static bool pattern(ModExtParser *p,LeafPattern *out){
    const char *names[]={"none","noise","stripes","spots","scales","wood","weave","bricks","marble","fur","checker","grain","hatch","inlay"};
    for(unsigned i=0;i<sizeof names/sizeof *names;i++)if(take(p,names[i])){*out=(LeafPattern)i;return true;}
    return fail(p,"Unknown material pattern");
}
bool mod_material_parse(ModMaterialRegistry *r,const char *owner,int owner_index,ModExtParser *p){
    if(!r||r->count>=MOD_MATERIAL_MAX||owner_index<0||owner_index>=32)return fail(p,"Material count limit");
    ModMaterial d={0};d.owner=owner_index;d.surface=*leaf_surface_preset("matte");d.surface.name=NULL;
    d.alpha=d.weight=d.repeat=d.occlusion=1;d.normal_strength=.3f;d.size=64;
    d.pigment=d.height=d.roughness_field=d.metalness_field=d.occlusion_field=-1;
    char id[48];if(!name(p,id,sizeof id)||strlen(owner)+strlen(id)+2>sizeof d.id||!want(p,"{"))return fail(p,"Invalid qualified material");
    strcpy(d.id,owner);strcat(d.id,".");strcat(d.id,id);
    for(int i=0;i<r->count;i++)if(!strcmp(d.id,r->items[i].id))return fail(p,"Duplicate material");
    while(!take(p,"}")){
#define FLOAT(KEY,FIELD,MIN,MAX) if(take(p,KEY)){if(!want(p,"=")||!number(p,MIN,MAX,&d.FIELD))return false;}
        if(take(p,"field")){if(!field(&d,p))return false;continue;}
        else if(take(p,"ramp")){
            if(d.stop_count>=MOD_MATERIAL_STOPS)return fail(p,"Material ramp limit");
            TextureStop *s=&d.stops[d.stop_count];
            if(!want(p,"(")||!number(p,0,1,&s->value)||!want(p,",")||!color(p,&s->color)||!want(p,")"))return false;
            if(d.stop_count&&s->value<=d.stops[d.stop_count-1].value)return fail(p,"Ramp stops must ascend");d.stop_count++;
        }
        else if(take(p,"pattern")){if(!want(p,"=")||!pattern(p,&d.surface.pattern))return false;}
        else if(take(p,"pattern-color")){if(!want(p,"=")||!color(p,&d.surface.pattern_color))return false;}
        else FLOAT("roughness",surface.roughness,0,1)
        else FLOAT("metalness",surface.metalness,0,1)
        else FLOAT("emission",surface.emission,0,1)
        else FLOAT("smooth",surface.smooth,0,1)
        else FLOAT("specular",surface.specular,0,1)
        else FLOAT("reflection",surface.reflection,0,1)
        else FLOAT("fuzz",surface.fuzz,0,1)
        else FLOAT("translucency",surface.translucency,0,1)
        else FLOAT("pattern-scale",surface.scale,.01f,64)
        else FLOAT("pattern-amount",surface.amount,0,1)
        else FLOAT("alpha",alpha,0,1)
        else FLOAT("vertex-weight",weight,0,1)
        else FLOAT("repeat",repeat,.01f,64)
        else FLOAT("normal-strength",normal_strength,0,2)
        else FLOAT("occlusion",occlusion,0,1)
        else if(take(p,"texture-size")){if(!want(p,"=")||!uintval(p,16,256,&d.size)||(d.size&(d.size-1)))return fail(p,"Texture size must be 16,32,64,128 or 256");}
        else if(take(p,"pigment")){if(!want(p,"=")||!node_ref(&d,p,&d.pigment))return false;}
        else if(take(p,"height")){if(!want(p,"=")||!node_ref(&d,p,&d.height))return false;}
        else if(take(p,"roughness-field")){if(!want(p,"=")||!node_ref(&d,p,&d.roughness_field))return false;}
        else if(take(p,"metalness-field")){if(!want(p,"=")||!node_ref(&d,p,&d.metalness_field))return false;}
        else if(take(p,"occlusion-field")){if(!want(p,"=")||!node_ref(&d,p,&d.occlusion_field))return false;}
        else if(take(p,"effect-shader")){if(!want(p,"=")||!shader(p,d.effect,LEAF_SHADER_EFFECT))return false;}
        else if(take(p,"surface-shader")){if(!want(p,"=")||!shader(p,d.shader,LEAF_SHADER_SURFACE))return false;}
        else if(take(p,"vertex-shader")){if(!want(p,"=")||!shader(p,d.vertex,LEAF_SHADER_VERTEX))return false;}
        else if(take(p,"blend")){
            if(!want(p,"="))return false;
            if(take(p,"opaque"))d.blend=MOD_MATERIAL_OPAQUE;
            else if(take(p,"alpha"))d.blend=MOD_MATERIAL_ALPHA;
            else if(take(p,"glow"))d.blend=MOD_MATERIAL_GLOW;
            else return fail(p,"Unknown material blend");
        }else return fail(p,"Unknown material property");
#undef FLOAT
        if(!want(p,";"))return false;
    }
    if(d.effect[0]&&d.blend==MOD_MATERIAL_OPAQUE)return fail(p,"Effect shaders need alpha or glow blend");
    if((d.blend!=MOD_MATERIAL_OPAQUE)&&(d.pigment>=0||d.height>=0||d.occlusion_field>=0||d.roughness_field>=0||d.metalness_field>=0||d.shader[0]))return fail(p,"Texture maps and surface shaders need opaque blend");
    r->items[r->count++]=d;return true;
}
const ModMaterial *mod_material_find(const ModMaterialRegistry *r,uint32_t active,const char *id){
    if(!r||!id)return NULL;
    for(int i=0;i<r->count;i++)if((active&(UINT32_C(1)<<r->items[i].owner))&&!strcmp(id,r->items[i].id))return &r->items[i];
    return NULL;
}
static void fields(const ModMaterial *m,TextureField values[MOD_MATERIAL_FIELDS]){
    for(int i=0;i<m->count;i++){
        const ModMaterialField *d=&m->fields[i];TextureField *f=&values[i];
        *f=(TextureField){.op=d->op,.a=d->a>=0?values+d->a:NULL,.b=d->b>=0?values+d->b:NULL,.c=d->c>=0?values+d->c:NULL,
            .x=d->x,.y=d->y,.softness=d->softness,.variation=d->variation,.period=d->period,.octaves=d->octaves,.seed=d->seed};
    }
}
bool mod_material_bake(const ModMaterial *m,LeafMaterialMaps *out){
    if(!m||!out||!m->count||(m->pigment<0&&m->height<0&&m->occlusion_field<0&&m->roughness_field<0&&m->metalness_field<0))return false;
    TextureField f[MOD_MATERIAL_FIELDS];fields(m,f);
    TextureField one={.op=TEX_CONSTANT,.x=1},zero={.op=TEX_CONSTANT,.x=0},ao={.op=TEX_CONSTANT,.x=m->occlusion},
        rough={.op=TEX_CONSTANT,.x=m->surface.roughness},metal={.op=TEX_CONSTANT,.x=m->surface.metalness};
    const TextureStop defaults[]={{0,{0.25f,.25f,.25f,1}},{1,{1,1,1,1}}};
    const TextureStop white[]={{0,{1,1,1,1}},{1,{1,1,1,1}}};
    LeafMaterialRecipe r={.pigment=m->pigment>=0?f+m->pigment:&one,.height=m->height>=0?f+m->height:&zero,
        .occlusion=m->occlusion_field>=0?f+m->occlusion_field:&ao,.roughness=m->roughness_field>=0?f+m->roughness_field:&rough,
        .metalness=m->metalness_field>=0?f+m->metalness_field:&metal,.ramp=m->pigment<0?white:m->stop_count?m->stops:defaults,
        .ramp_count=m->pigment>=0&&m->stop_count?(size_t)m->stop_count:2,.normal_strength=1};
    return leaf_material_bake(out,&r,m->size,m->size);
}
static float tri_sample(const TextureField *p,Vec3 pos,float x,float y,float z,float sum){
    return (leaf_texture_field(p,pos.y,pos.z)*x+leaf_texture_field(p,pos.x,pos.z)*y+
            leaf_texture_field(p,pos.x,pos.y)*z)/sum;
}
void mod_material_paint(const ModMaterial *m,Mesh *mesh,size_t first,bool fallback){
    if(!m||!mesh||first>=mesh->count)return;
    mesh_surface_range(mesh,first,&m->surface,true);
    if(m->vertex[0])mesh_vertex_weight(mesh,first,m->weight);
    TextureField f[MOD_MATERIAL_FIELDS];fields(m,f);
    const TextureStop defaults[]={{0,{.25f,.25f,.25f,1}},{1,{1,1,1,1}}};
    for(size_t i=first;i<mesh->count;i++){
        Vertex *v=&mesh->v[i];v->color.a*=m->alpha;
        if(!fallback)continue;
        Vec3 pos=vmul(v->position,m->repeat),n=v->normal;
        /* GPU repeat sampling wraps every texture layer to a unit tile. */
        pos=V3(pos.x-floorf(pos.x),pos.y-floorf(pos.y),pos.z-floorf(pos.z));
        float x=powf(fabsf(n.x),4),y=powf(fabsf(n.y),4),z=powf(fabsf(n.z),4),sum=fmaxf(.0001f,x+y+z);
        if(m->pigment>=0){
            const TextureField *p=f+m->pigment;
            const TextureStop *r=m->stop_count?m->stops:defaults;size_t count=m->stop_count?(size_t)m->stop_count:2;
            Color a=leaf_texture_ramp(r,count,leaf_texture_field(p,pos.y,pos.z)),b=leaf_texture_ramp(r,count,leaf_texture_field(p,pos.x,pos.z)),c=leaf_texture_ramp(r,count,leaf_texture_field(p,pos.x,pos.y));
            v->color.r*= (a.r*x+b.r*y+c.r*z)/sum;v->color.g*=(a.g*x+b.g*y+c.g*z)/sum;v->color.b*=(a.b*x+b.b*y+c.b*z)/sum;
        }
        if(m->roughness_field>=0)v->surface[0]=(uint8_t)lroundf(255*clampf(tri_sample(f+m->roughness_field,pos,x,y,z,sum),0,1));
        if(m->metalness_field>=0)v->surface[1]=(uint8_t)lroundf(255*clampf(tri_sample(f+m->metalness_field,pos,x,y,z,sum),0,1));
        float ao=m->occlusion_field>=0?clampf(tri_sample(f+m->occlusion_field,pos,x,y,z,sum),0,1):m->occlusion;
        if(ao<1){v->color.r*=ao;v->color.g*=ao;v->color.b*=ao;}
    }
}
uint64_t mod_material_key(const ModMaterial *m){
    /* Zero-initialized storage; no owning pointers. The struct name pointer
       is deliberately NULL so keys survive registry copies and restarts. */
    uint64_t h=UINT64_C(1469598103934665603);
    const unsigned char *p=(const unsigned char *)m;
    for(size_t i=0;i<sizeof *m;i++)h=(h^p[i])*UINT64_C(1099511628211);
    return h?h:1;
}
bool mod_material_validate_rigs(const ModMaterialRegistry *r,const ModContentExt *e,int owner,char error[160]){
    for(int i=0;i<e->rig_count;i++){
        const ModExtRig *rig=&e->rigs[i];if(rig->owner!=owner)continue;
        for(int k=0;k<rig->count;k++){
            const char *id=rig->parts[k].material;
            if(id[0]&&!mod_material_find(r,UINT32_C(1)<<owner,id)){
                snprintf(error,160,"Unknown rig material %.100s",id);return false;
            }
        }
    }
    return true;
}
