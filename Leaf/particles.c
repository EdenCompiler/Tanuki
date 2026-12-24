#include "particles.h"

static float fraction(float x) {
    return x - floorf(x);
}

static float particle_rand(float x) {
    return fraction(sinf(x * 127.1f) * 43758.5453f);
}

static Color gradient(Color a, Color b, float t) {
    return RGBA(lerpf(a.r,b.r,t),lerpf(a.g,b.g,t),lerpf(a.b,b.b,t),lerpf(a.a,b.a,t));
}

bool leaf_particle_sample(const LeafEmitter *e, float time, unsigned index, LeafParticleSample *out) {
    if (!e || !out || index >= e->count || e->size <= 0 || !isfinite(time))
        return false;
    float i = (float)index, seed=e->seed;
    float x=particle_rand(i+seed), y=particle_rand(i*1.7f+seed+3.1f);
    float z=particle_rand(i*2.3f+seed+7.7f), w=particle_rand(i*3.1f+seed+11.3f);
    float age=time-e->start, length=e->duration;
    float cycle=(e->kind==LEAF_SMOKE||e->kind==LEAF_PETAL)?fmaxf(e->gravity,1.6f):(e->kind==LEAF_RAIN||e->kind==LEAF_SNOW)?fmaxf(e->gravity,.5f):1.6f;
    float u=length>0?age/length:fraction(age/cycle+x);
    if (length>0 && (u<0 || u>=1)) return false;
    Vec3 p=e->origin, axis=V3(0,1,0);
    float alpha=1, scale=1, stretch=0, angle=0, a=x*LEAF_TAU;
    Color color=gradient(e->from,e->to,z);
    switch(e->kind) {
    case LEAF_FIREFLY:
        p=vadd(p,vmul(V3(sinf(time*(.2f+.3f*x)+6.28f*y),.4f*sinf(time*(.25f+.3f*y)+6.28f*z),cosf(time*(.22f+.3f*z)+6.28f*w)),e->radius*(.3f+.7f*w)));
        alpha=.15f+.85f*smoothstep(.2f,1,sinf(time*(1.2f+2*x)+6.28f*y));break;
    case LEAF_BLOOM:{float a=6.28f*x+age*.9f,r=e->radius*(.15f+.85f*y)*smoothstep(0,.3f,u);
        p=vadd(p,V3(cosf(a)*r,u*e->speed*(.4f+z)+.12f*sinf(age*3+6*w),sinf(a)*r));alpha=sinf(3.14159f*u);break;}
    case LEAF_CURSE:p=vadd(p,V3((y-.5f)*2*e->radius+.4f*sinf(age*.7f+6*w),u*e->speed,(z-.5f)*2*e->radius));alpha=.85f*sinf(3.14159f*u);scale=.7f+.6f*w;break;
    case LEAF_LEAF:p=vadd(p,V3((x-.5f)*2*e->radius+.6f*sinf(age*1.3f+9*z),-e->speed*(1-u),(y-.5f)*2*e->radius+.6f*cosf(age*1.1f+9*w)));alpha=sinf(3.14159f*u);break;
    case LEAF_RAIN:p=vadd(p,V3((x-.5f)*2*e->radius,e->speed*(1-u),(z-.5f)*2*e->radius));axis=vunit(V3(.12f,1,.04f));stretch=e->size*7;alpha=.5f*smoothstep(0,.05f,u)*(1-smoothstep(.95f,1,u));break;
    case LEAF_SNOW:p=vadd(p,V3((x-.5f)*2*e->radius+.8f*sinf(age*.7f+30*w),e->speed*(1-u),(z-.5f)*2*e->radius+.8f*cosf(age*.6f+20*w)));alpha=.9f*smoothstep(0,.05f,u)*(1-smoothstep(.95f,1,u));scale=.6f+.6f*w;break;
    case LEAF_SPARK: case LEAF_STREAK: {
        Vec3 direction=vunit(V3(2*x-1,2*(.25f+.9f*y),2*z-1));
        float t=u*fmaxf(length,1.6f);
        Vec3 vel=vadd(vmul(direction,e->speed),V3(0,e->gravity*t,0));
        p=vadd(p,vadd(vmul(direction,e->speed*t),V3(0,.5f*e->gravity*t*t,0)));
        alpha=1-u; scale=1-(e->kind==LEAF_STREAK?.4f:.5f)*u;
        if(e->kind==LEAF_STREAK) {
            axis=vunit(vel); stretch=e->size*(1.5f+.8f*vlen(vel));
            color=gradient(e->from,e->to,u);
        }
        break;
    }
    case LEAF_EMBER:
        p=vadd(p,V3((x-.5f)*2*e->radius*(.4f+u)+.35f*sinf(3*age+40*w),
                    e->speed*u*(.5f+y),
                    (z-.5f)*2*e->radius*(.4f+u)+.35f*cosf(2.6f*age+30*w)));
        alpha=smoothstep(0,.1f,u)*(1-u)*(.65f+.35f*sinf(age*30+50*x));
        scale=1-.6f*u; color=gradient(e->from,e->to,u);
        break;
    case LEAF_SMOKE:
        p=vadd(p,V3((x-.5f)*e->radius+.3f*u*sinf(.8f*age+20*w),
                    e->speed*u*(.4f+y),(z-.5f)*e->radius));
        alpha=smoothstep(0,.15f,u)*(1-u)*.7f;
        scale=.6f+2.2f*u; color=gradient(e->from,e->to,u);
        angle=a+age*.25f;
        break;
    case LEAF_PETAL:
        p=vadd(p,V3((x-.5f)*2*e->radius+.7f*sinf(1.4f*age+9*z),e->speed*(1-u),
                    (y-.5f)*2*e->radius+.7f*cosf(1.1f*age+9*w)));
        alpha=smoothstep(0,.1f,u)*(1-smoothstep(.9f,1,u));
        angle=age*(1.5f+x)+LEAF_TAU*w;
        break;
    case LEAF_STAR:
        p=vadd(p,V3((x-.5f)*2*e->radius,(y-.3f)*1.6f*e->radius,(z-.5f)*2*e->radius));
        alpha=powf(fmaxf(0,sinf(age*(1.5f+2*x)+LEAF_TAU*y)),2)*(length>0?sinf(LEAF_PI*u):1);
        scale=.6f+.8f*w;
        break;
    case LEAF_GLYPH:
        p=vadd(p,V3((x-.5f)*2*e->radius+.3f*sinf(.9f*age+20*w),
                    u*e->speed*(.5f+y),(z-.5f)*2*e->radius));
        alpha=.9f*sinf(LEAF_PI*u); scale=.7f+.5f*w;
        break;
    case LEAF_DROPLET: {
        float t=u*fmaxf(length,.5f), d=e->radius*z*.35f+e->speed*t;
        p=vadd(p,V3(cosf(a)*d,e->speed*t*(.45f+y)-.5f*fabsf(e->gravity)*t*t,sinf(a)*d));
        alpha=smoothstep(0,.08f,u)*(1-smoothstep(.68f,1,u));
        scale=.5f+.65f*w; color=gradient(e->from,e->to,.6f*u);
        break;
    }
    case LEAF_ICEFLAKE:
        a+=age*1.7f;
        p=vadd(p,V3(cosf(a)*e->radius*(.2f+u),e->speed*u*(.15f+y)-.5f*u*u,
                    sinf(a)*e->radius*(.2f+u)));
        alpha=smoothstep(0,.08f,u)*(1-u);angle=age*2.7f+LEAF_TAU*z;
        scale=.65f+.6f*w;color=gradient(e->from,e->to,.45f*u);
        break;
    case LEAF_FLAME:
        p=vadd(p,V3((x-.5f)*2*e->radius+.2f*sinf(age*8+LEAF_TAU*w)*u,
                    e->speed*u*(.5f+y),(z-.5f)*2*e->radius));
        alpha=smoothstep(0,.07f,u)*(1-u);scale=.6f+.5f*w;
        angle=.3f*sinf(age*5+LEAF_TAU*x);color=gradient(e->from,e->to,u);
        break;
    case LEAF_INK_FLECK: case LEAF_RUNE: {
        a+=age*(e->kind==LEAF_RUNE?1.7f:.2f);
        float d=e->radius*z*.45f+e->speed*u*(.35f+y);
        p=vadd(p,V3(cosf(a)*d,e->speed*u*(.25f+w)+e->gravity*u*u*.30f,sinf(a)*d));
        alpha=smoothstep(0,.08f,u)*(1-smoothstep(.65f,1,u));
        angle=LEAF_TAU*y+age*2;scale=(.4f+.6f*z)*(1-.45f*u);
        color=gradient(e->from,e->to,.5f*u);
        break;
    }
    }
    color.a=clampf(color.a*alpha,0,1);
    *out=(LeafParticleSample){p,axis,color,e->size*scale,stretch*scale,angle,(unsigned)(w*8)};
    return color.a>.006f;
}

typedef struct { Vec3 center, right, up, normal; Color color; } ParticlePlane;
static Vertex stamp(ParticlePlane p,float x,float y,float a,float brightness) {
    Vec3 pos=vadd(p.center,vadd(vmul(p.right,x),vmul(p.up,y)));
    return (Vertex){pos,p.normal,RGBA(p.color.r*brightness,p.color.g*brightness,
                                      p.color.b*brightness,p.color.a*a)};
}

static void feather(Mesh *m,ParticlePlane plane,int points,float core,float ragged) {
    Vertex center=stamp(plane,0,0,1,1.2f);
    for(int i=0;i<points;++i) {
        float a=i*LEAF_TAU/points,b=(i+1)*LEAF_TAU/points;
        float ra=1+ragged*sinf(3*a+.7f),rb=1+ragged*sinf(3*b+.7f);
        Vertex x=stamp(plane,core*cosf(a),core*sinf(a),.61f,1);
        Vertex y=stamp(plane,core*cosf(b),core*sinf(b),.61f,1);
        Vertex u=stamp(plane,ra*cosf(a),ra*sinf(a),0,.7f);
        Vertex v=stamp(plane,rb*cosf(b),rb*sinf(b),0,.7f);
        mesh_triangle(m,center,x,y);mesh_triangle(m,x,u,y);mesh_triangle(m,y,u,v);
    }
}

static void brush_segment(Mesh *m,ParticlePlane p,float x,float y,float u,float v,float width) {
    float len=hypotf(u-x,v-y);
    if(len<.001f)return;
    float dx=(v-y)*width/len,dy=(x-u)*width/len;
    Vertex a=stamp(p,x,y,.61f,1),b=stamp(p,u,v,.61f,1);
    Vertex c=stamp(p,x+dx,y+dy,0,1),d=stamp(p,u+dx,v+dy,0,1);
    Vertex e=stamp(p,x-dx,y-dy,0,1),f=stamp(p,u-dx,v-dy,0,1);
    mesh_triangle(m,a,c,b);mesh_triangle(m,b,c,d);
    mesh_triangle(m,a,b,e);mesh_triangle(m,b,f,e);
}

static void glyph_stamp(Mesh *m,ParticlePlane p,unsigned glyph) {
    if(glyph<2||glyph==7) {
        float sign=glyph==1?-1:1;
        for(int i=0;i<7;++i) {
            float a=-1.18f+2.36f*i/7,b=-1.18f+2.36f*(i+1)/7;
            brush_segment(m,p,sign*(.63f*cosf(a)-.28f),.94f*sinf(a),
                              sign*(.63f*cosf(b)-.28f),.94f*sinf(b),.16f);
        }
    } else if(glyph==2||glyph==3) {
        brush_segment(m,p,-.49f,.24f,.49f,.24f,.14f);
        brush_segment(m,p,-.49f,-.24f,.49f,-.24f,.14f);
    } else if(glyph==4||glyph==5) {
        float x=glyph==4?.37f:-.37f;
        brush_segment(m,p,x,-.72f,x,.72f,.14f);
        brush_segment(m,p,-x,.72f,x,.72f,.14f);
        brush_segment(m,p,-x,-.72f,x,-.72f,.14f);
    } else {
        brush_segment(m,p,-.38f,-.66f,.38f,.66f,.15f);
        brush_segment(m,p,-.38f,.66f,.38f,-.66f,.15f);
    }
}

void leaf_particle_paint(Mesh *m,LeafParticlePass *pass,LeafParticleKind kind,const LeafParticleSample *s) {
    if (!pass->remaining || m->failed || s->color.a<=.006f || s->size<=0)
        return;
    --pass->remaining;
    Vec3 normal=vunit(vcross(pass->right,pass->up)),r=pass->right,u=pass->up;
    if(s->stretch>0) {
        Vec3 across=vcross(s->axis,normal);
        if(vlen(across)>.01f) r=vunit(across);
        u=vunit(vcross(normal,r));
        if (vdot(u,s->axis)<0) u=vmul(u,-1);
    }
    float cs=cosf(s->angle),sn=sinf(s->angle);
    ParticlePlane p={s->position,vmul(vadd(vmul(r,cs),vmul(u,sn)),s->size),
        vmul(vadd(vmul(u,cs),vmul(r,-sn)),s->stretch>0?s->stretch:s->size),normal,s->color};
    switch(kind) {
    case LEAF_CURSE:glyph_stamp(m,p,0);break;
    case LEAF_GLYPH:glyph_stamp(m,p,s->glyph);break;
    case LEAF_STAR:
        brush_segment(m,p,-1,0,1,0,.23f);
        brush_segment(m,p,0,-1,0,1,.23f);
        feather(m,p,4,.17f,0);break;
    case LEAF_ICEFLAKE:
        for(int i=0;i<3;++i) {
            float a=i*LEAF_PI/3;
            brush_segment(m,p,-cosf(a),-sinf(a),cosf(a),sinf(a),.15f);
        }
        break;
    case LEAF_RAIN:
    case LEAF_STREAK:
        p.right=vmul(p.right,.35f);
        feather(m,p,4,.32f,0);break;
    case LEAF_DROPLET:
        p.right=vmul(p.right,.61f);
        p.up=vmul(p.up,1.3f);
        feather(m,p,6,.62f,.12f);break;
    case LEAF_FLAME:
        p.right=vmul(p.right,.58f);p.up=vmul(p.up,1.36f);
        feather(m,p,6,.35f,.15f);break;
    case LEAF_BLOOM: case LEAF_LEAF: case LEAF_PETAL: 
        p.up=vmul(p.up,.55f);
        feather(m,p,6,.46f,.07f);break;
    case LEAF_SMOKE:
        feather(m,p,pass->low?6:10,.36f,.14f);break;
    case LEAF_INK_FLECK:
        feather(m,p,6,.62f,.23f);break;
    case LEAF_RUNE:
        p.up=vmul(p.up,1.43f);
        feather(m,p,4,.60f,0);break;
    default:feather(m,p,pass->low?5:7,.34f,0);break;
    }
}

void leaf_emitter_paint(Mesh *m,LeafParticlePass *pass,const LeafEmitter *e,float time) {
    unsigned count=e->count>1024?1024:e->count;
    unsigned budget=pass->remaining,step=pass->low?2:1;
    /* Weather has hundreds of source indices. Sample uniformly across its
       emitter instead of truncating its stable spatial distribution. */
    if(count>128&&budget&&count>budget*step)step=(count+budget-1)/budget;
    for(unsigned i=0;i<count&&pass->remaining;i+=step) {
        LeafParticleSample sample;
        if(leaf_particle_sample(e,time,i,&sample))leaf_particle_paint(m,pass,e->kind,&sample);
    }
}

void leaf_particle_atlas(Mesh *m,LeafParticlePass *pass,LeafParticleKind kind,const LeafParticleSample *s){
    static const uint8_t cells[]={8,9,59,61,91,93,10,6};
    if(!m||!pass||!s||!pass->remaining||m->failed||s->size<=0||s->color.a<=.006f||
       (kind!=LEAF_GLYPH&&kind!=LEAF_STAR))return;
    --pass->remaining;
    Vec3 r=vmul(pass->right,s->size),u=vmul(pass->up,s->size),n=vunit(vcross(r,u));
    Vertex q[4];
    for(unsigned i=0;i<4;i++){
        float x=i&1?1:-1,y=i&2?1:-1;
        q[i]=(Vertex){.position=vadd(s->position,vadd(vmul(r,x),vmul(u,y))),
            .normal=n,.color=s->color,.surface={cells[s->glyph%8],kind==LEAF_STAR?255:0,0,0},
            .optics={i&1?255:0,i&2?255:0,0,0}};
    }
    mesh_triangle(m,q[0],q[1],q[2]);mesh_triangle(m,q[2],q[1],q[3]);
}
