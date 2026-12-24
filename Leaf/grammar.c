#include "grammar.h"
#include "deform.h"
#include <string.h>
#include <stdlib.h>

static bool positive(float v) { return isfinite(v) && v > 0; }
static float random01(uint32_t *state) {
    *state = UINT32_C(1664525) * *state + UINT32_C(1013904223);
    return (float)(*state >> 8) / 16777216.f;
}

/* A step budget covers large empty expansions as well as token-heavy rules. */
static bool walk(const LeafGrammar *r, uint32_t *seed, LeafGrammarTokens *out,
                 unsigned depth, unsigned *budget) {
    if (!r || depth > 32 || !*budget) return false;
    --*budget;
    switch (r->kind) {
    case GRAMMAR_MODULE:
        if (!r->as.name || !*r->as.name || out->count == LEAF_GRAMMAR_LIMIT) return false;
        out->names[out->count++] = r->as.name;
        return true;
    case GRAMMAR_SEQ:
        if (r->as.seq.count > LEAF_GRAMMAR_LIMIT || (r->as.seq.count && !r->as.seq.items)) return false;
        for (size_t i=0;i<r->as.seq.count;i++)
            if (!walk(&r->as.seq.items[i],seed,out,depth+1,budget)) return false;
        return true;
    case GRAMMAR_PICK: {
        double total=0;
        size_t n=r->as.pick.count;
        const LeafGrammarChoice *c=r->as.pick.choices;
        if (!n || n>LEAF_GRAMMAR_LIMIT || !c) return false;
        for (size_t i=0;i<n;i++) {
            if (!positive(c[i].weight) || !c[i].rule) return false;
            total+=c[i].weight;
        }
        double roll=random01(seed)*total;
        for (size_t i=0;i<n;i++) {
            roll-=c[i].weight;
            if (roll<=0 || i==n-1) return walk(c[i].rule,seed,out,depth+1,budget);
        }
        return false;
    }
    case GRAMMAR_REPEAT: {
        unsigned lo=r->as.repeat.min,hi=r->as.repeat.max;
        if (lo>hi || hi>64 || !r->as.repeat.rule) return false;
        unsigned n=lo+(unsigned)(random01(seed)*(1+hi-lo));
        for (unsigned i=0;i<n;i++)
            if (!walk(r->as.repeat.rule,seed,out,depth+1,budget)) return false;
        return true;
    }
    case GRAMMAR_MAYBE:
        if (!isfinite(r->as.maybe.probability) || r->as.maybe.probability<0 ||
            r->as.maybe.probability>1 || !r->as.maybe.rule) return false;
        return random01(seed)>=r->as.maybe.probability ||
            walk(r->as.maybe.rule,seed,out,depth+1,budget);
    }
    return false;
}
bool grammar_expand(const LeafGrammar *rule, uint32_t *seed, LeafGrammarTokens *out) {
    if (!seed || !out) return false;
    LeafGrammarTokens tmp={0};
    uint32_t state=*seed;
    unsigned budget=65536;
    if (!walk(rule,&state,&tmp,0,&budget)) return false;
    *seed=state;
    *out=tmp;
    return true;
}

bool grammar_fit(const LeafGrammarTokens *tokens, const LeafGrammarModule *modules,
                 size_t count, float length, LeafGrammarLayout *out) {
    if (!tokens || !modules || !out || !positive(length) ||
        !tokens->count || tokens->count>LEAF_GRAMMAR_LIMIT || count>LEAF_GRAMMAR_LIMIT) return false;
    const LeafGrammarModule *spec[LEAF_GRAMMAR_LIMIT];
    double lo=0,hi=0,base=0;
    for (size_t i=0;i<tokens->count;i++) {
        spec[i]=NULL;
        if (!tokens->names[i]) return false;
        for (size_t j=0;j<count;j++)
            if (modules[j].name && !strcmp(tokens->names[i],modules[j].name)) {
                spec[i]=&modules[j]; break;
            }
        const LeafGrammarModule *m=spec[i];
        if (!m || !positive(m->min_width) || m->min_width<.001f ||
            !positive(m->width) || !positive(m->max_width) ||
            m->min_width>m->width || m->width>m->max_width) return false;
        lo+=m->min_width; hi+=m->max_width; base+=m->width;
    }
    if (length<lo-1e-5 || length>hi+1e-5) return false;
    LeafGrammarLayout tmp={0};
    double delta=(double)length-base, capacity=delta>0?hi-base:base-lo, cursor=0;
    for (size_t i=0;i<tokens->count;i++) {
        const LeafGrammarModule *m=spec[i];
        double k=delta>0?m->max_width-m->width:m->width-m->min_width;
        float w=(float)(m->width+(capacity>1e-8?delta*k/capacity:0));
        w=clampf(w,m->min_width,m->max_width);
        tmp.spans[i]=(LeafModuleSpan){tokens->names[i],(float)cursor,w};
        cursor+=w;
    }
    tmp.count=tokens->count;
    *out=tmp;
    return true;
}
bool grammar_layout(const LeafGrammar *rule, const LeafGrammarModule *modules,
                    size_t count, float length, uint32_t seed, unsigned attempts,
                    LeafGrammarLayout *out) {
    if (!attempts || attempts>64) return false;
    for(unsigned i=0;i<attempts;i++) {
        LeafGrammarTokens t;
        if (!grammar_expand(rule,&seed,&t)) return false;
        if (grammar_fit(&t,modules,count,length,out)) return true;
    }
    return false;
}

static Mat4 translation(float x,float y,float z) {
    Mat4 m=mat_identity(); m.m[12]=x;m.m[13]=y;m.m[14]=z;return m;
}
static Mat4 rotation_y(float a) {
    Mat4 m=mat_identity();m.m[0]=m.m[10]=cosf(a);m.m[2]=-sinf(a);m.m[8]=sinf(a);return m;
}
static bool scope_valid(const LeafArchScope *s) {
    if (!s || !positive(s->width) || !positive(s->height) || !positive(s->depth)) return false;
    for (size_t i=0;i<16;i++) if (!isfinite(s->root.m[i])) return false;
    return true;
}
bool scope_face(const LeafArchScope *s, LeafScopeFace side, LeafArchScope *out) {
    if(!scope_valid(s)||!out)return false;
    float x=0,z=0,a=0,w=s->width;
    switch(side) {
        case SCOPE_FRONT:z=s->depth*.5f;break;
        case SCOPE_BACK:z=-s->depth*.5f;a=LEAF_PI;break;
        case SCOPE_LEFT:x=-s->width*.5f;a=-LEAF_PI*.5f;w=s->depth;break;
        case SCOPE_RIGHT:x=s->width*.5f;a=LEAF_PI*.5f;w=s->depth;break;
        default:return false;
    }
    *out=(LeafArchScope){mat_mul(mat_mul(s->root,translation(x,0,z)),rotation_y(a)),w,s->height,.1f};
    return true;
}
bool scope_split(const LeafArchScope *s, LeafScopeAxis axis, const float *weights,
                 size_t count, LeafArchScope *out) {
    if(!scope_valid(s)||!weights||!out||!count||count>LEAF_GRAMMAR_LIMIT||
       axis<SCOPE_X||axis>SCOPE_Z)return false;
    LeafArchScope parent=*s;
    double total=0,length=axis==SCOPE_X?s->width:axis==SCOPE_Y?s->height:s->depth;
    for(size_t i=0;i<count;i++){if(!positive(weights[i]))return false;total+=weights[i];}
    double cursor=axis==SCOPE_Y?0:-length*.5;
    /* Reject unrepresentably small pieces before writing any children. */
    for(size_t i=0;i<count;i++) if(!positive((float)(length*weights[i]/total)))return false;
    for(size_t i=0;i<count;i++){
        float span=(float)(length*weights[i]/total),c=(float)(cursor+.5*span);
        float x=axis==SCOPE_X?c:0,y=axis==SCOPE_Y?(float)cursor:0,z=axis==SCOPE_Z?c:0;
        LeafArchScope child=parent;
        child.root=mat_mul(parent.root,translation(x,y,z));
        if(axis==SCOPE_X)child.width=span;
        if(axis==SCOPE_Y)child.height=span;
        if(axis==SCOPE_Z)child.depth=span;
        out[i]=child;cursor+=span;
    }
    return true;
}
bool opening_outline(LeafContour *out, LeafOpening o) {
    if(!out||!positive(o.width)||!positive(o.height)||!isfinite(o.cx)||!isfinite(o.cy))return false;
    unsigned n=o.segments?o.segments:24;
    LeafContour c={0};
    bool ok=false;
    switch(o.kind) {
        case OPENING_RECT:ok=contour_rect(&c,o.width,o.height);break;
        case OPENING_ARCH:ok=contour_arch(&c,o.width,o.height,n);break;
        case OPENING_ROUND:ok=contour_ellipse(&c,o.width*.5f,o.height*.5f,n);break;
        default:break;
    }
    if(ok)ok=contour_transform(out,&c,1,1,0,o.cx,o.cy);
    contour_free(&c);return ok;
}
bool geo_wall_panel(Mesh *out,float w,float h,float thickness,const LeafOpening *openings,
                    size_t count,Color color) {
    if(!out||!positive(thickness)||count>64||(count&&!openings))return false;
    LeafContour outer={0},holes[64]={0};
    bool ok=contour_rect(&outer,w,h);
    for(size_t i=0;ok&&i<count;i++)ok=opening_outline(&holes[i],openings[i]);
    if(ok)ok=foundry_extrude(out,&outer,holes,count,thickness,true,color);
    contour_free(&outer);
    for(size_t i=0;i<count;i++)contour_free(&holes[i]);
    return ok;
}
bool geo_opening_frame(Mesh *out,LeafOpening o,float border,float thickness,Color color) {
    if(!positive(border)||!positive(thickness))return false;
    LeafContour hole={0},outer={0};
    bool ok=opening_outline(&hole,o);
    o.width+=2*border;o.height+=2*border;
    if(ok)ok=opening_outline(&outer,o);
    if(ok)ok=foundry_extrude(out,&outer,&hole,1,thickness,true,color);
    contour_free(&outer);contour_free(&hole);return ok;
}
bool geo_opening_insert(Mesh *out,LeafOpening o,float thickness,Color color) {
    LeafContour c={0};
    bool ok=positive(thickness)&&opening_outline(&c,o);
    if(ok)ok=foundry_extrude(out,&c,NULL,0,thickness,true,color);
    contour_free(&c);return ok;
}

static void face(Mesh *m, const Vec3 *p,size_t n,Vec3 inside,Color color) {
    Vec3 normal=vcross(vsub(p[1],p[0]),vsub(p[2],p[0]));
    bool reverse=vdot(normal,vsub(p[0],inside))<0;
    for(size_t i=1;i+1<n;i++)mesh_flat(m,p[0],p[reverse?i+1:i],p[reverse?i:i+1],color);
}
bool geo_hip_roof(Mesh *out,float w,float d,float h,float ridge,Color color) {
    if(!out||!positive(w)||!positive(d)||!positive(h)||!isfinite(ridge)||ridge<0||ridge>1)return false;
    float x=w*.5f,z=d*.5f;
    Vec3 a=V3(-x,0,-z),b=V3(x,0,-z),c=V3(x,0,z),e=V3(-x,0,z),
         r=V3(0,h,-z*ridge),s=V3(0,h,z*ridge),inside=V3(0,h*.18f,0);
    Mesh m={0};
    face(&m,(Vec3[]){a,b,c,e},4,inside,color);
    face(&m,(Vec3[]){a,b,r},3,inside,color);
    face(&m,(Vec3[]){c,e,s},3,inside,color);
    if(ridge==0){
        face(&m,(Vec3[]){b,c,r},3,inside,color);face(&m,(Vec3[]){e,a,r},3,inside,color);
    }else{
        face(&m,(Vec3[]){b,c,s,r},4,inside,color);face(&m,(Vec3[]){e,a,r,s},4,inside,color);
    }
    if(m.failed){mesh_free(&m);return false;}
    mesh_free(out);*out=m;return true;
}
bool geo_staircase(Mesh *out,float w,float rise,float run,unsigned steps,Color color) {
    if(!out||!positive(w)||!positive(rise)||!positive(run)||!steps||steps>64)return false;
    LeafPoint2 p[131];size_t n=0;
    p[n++]=(LeafPoint2){-run*.5f,0};p[n++]=(LeafPoint2){run*.5f,0};
    p[n++]=(LeafPoint2){run*.5f,rise};
    for(unsigned i=steps;i>0;i--) {
        float x=run*((float)(i-1)/steps-.5f);
        p[n++]=(LeafPoint2){x,rise*(float)i/steps};
        if(i>1)p[n++]=(LeafPoint2){x,rise*(float)(i-1)/steps};
    }
    LeafContour contour={0};Mesh m={0};
    bool ok=contour_set(&contour,p,n)&&foundry_extrude(&m,&contour,NULL,0,w,true,color);
    if(ok)ok=mesh_transform(out,&m,rotation_y(-LEAF_PI*.5f));
    contour_free(&contour);mesh_free(&m);return ok;
}
