#include "../Leaf/mobile_budget.h"
#include "renderer.h"
#include "../Leaf/mesh_pack.h"
#include "../Leaf/surface.h"
#include "../Leaf/shader.h"
#include "font-data.h"
#include "png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
/* GLES2-compatible API subset. Functions are obtained from the platform
   context, not linked into the simulation or asset generator. */
typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei;
typedef unsigned char GLboolean;
typedef float GLfloat;
typedef ptrdiff_t GLsizeiptr;
#define GL_FUNCTIONS(X)                                                                            \
    X(void, Uniform4fv, (GLint, GLsizei, const GLfloat *))                                         \
    X(GLuint, CreateShader, (GLenum))                                                              \
    X(void, ShaderSource, (GLuint, GLsizei, const char *const *, const GLint *))                   \
    X(void, CompileShader, (GLuint))                                                               \
    X(void, GetShaderiv, (GLuint, GLenum, GLint *))                                                \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, char *))                                \
    X(void, DeleteShader, (GLuint))                                                                \
    X(GLuint, CreateProgram, (void))                                                               \
    X(void, AttachShader, (GLuint, GLuint))                                                        \
    X(void, BindAttribLocation, (GLuint, GLuint, const char *))                                    \
    X(void, LinkProgram, (GLuint)) X(void, GetProgramiv, (GLuint, GLenum, GLint *)) X(             \
        void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, char *)) X(void, DeleteProgram,      \
                                                                         (GLuint))                 \
        X(void, UseProgram, (GLuint)) X(GLint, GetUniformLocation, (GLuint, const char *)) X(      \
            void, UniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *))                  \
            X(void, Uniform1i, (GLint, GLint)) X(void, Uniform1f, (GLint, GLfloat)) X(             \
                void, Uniform2f, (GLint, GLfloat, GLfloat)) X(void, Uniform3f,                     \
                                                              (GLint, GLfloat, GLfloat, GLfloat))  \
                X(void, GenBuffers, (GLsizei, GLuint *)) X(void, BindBuffer, (GLenum, GLuint))     \
                    X(void, BufferData, (GLenum, GLsizeiptr, const void *, GLenum)) X(             \
                        void,                                                                      \
                        DeleteBuffers,                                                             \
                        (GLsizei, const GLuint *)) X(void, EnableVertexAttribArray, (GLuint))      \
                        X(void, DisableVertexAttribArray, (GLuint)) X(                             \
                            void,                                                                  \
                            VertexAttribPointer,                                                   \
                            (GLuint, GLint, GLenum, GLboolean, GLsizei,                            \
                             const void *)) X(void, DrawArrays, (GLenum, GLint, GLsizei)) X(void, DrawElements, (GLenum, GLsizei, GLenum, const void *))          \
                            X(void, GenTextures,                                                   \
                              (GLsizei, GLuint *)) X(void, BindTexture, (GLenum, GLuint))          \
                                X(void, TexImage2D,                                                \
                                  (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum,  \
                                   const void *)) X(void, TexParameteri, (GLenum, GLenum, GLint)) X(void, GenerateMipmap, (GLenum))  \
                                    X(void, DeleteTextures, (GLsizei, const GLuint *)) X(          \
                                        void, ActiveTexture, (GLenum)) X(void, Enable, (GLenum))   \
                                        X(void, Disable,                                           \
                                          (GLenum)) X(void, BlendFunc, (GLenum, GLenum))           \
                                            X(void, DepthFunc, (GLenum))                \
                                            X(void, DepthMask,                                     \
                                              (GLboolean)) X(void, ClearColor,                     \
                                                             (GLfloat, GLfloat, GLfloat, GLfloat)) \
                                                X(void, Clear, (GLbitfield))                       \
                                                    X(void, Viewport,                              \
                                                      (GLint, GLint, GLsizei, GLsizei))            \
                                                        X(void, PixelStorei, (GLenum, GLint))      \
                                                            X(void, CullFace, (GLenum))            \
                                                                X(void, ReadPixels,                \
                                                                  (GLint, GLint, GLsizei, GLsizei, \
                                                                   GLenum, GLenum, void *))
#define GL_TARGET_FUNCTIONS(X)                                                                     \
    X(void, GenFramebuffers, (GLsizei, GLuint *))                                                  \
    X(void, DeleteFramebuffers, (GLsizei, const GLuint *))                                         \
    X(void, BindFramebuffer, (GLenum, GLuint))                                                     \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))                         \
    X(void, GenRenderbuffers, (GLsizei, GLuint *))                                                 \
    X(void, DeleteRenderbuffers, (GLsizei, const GLuint *))                                        \
    X(void, BindRenderbuffer, (GLenum, GLuint))                                                    \
    X(void, RenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei))                               \
    X(void, FramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint))                             \
    X(GLenum, CheckFramebufferStatus, (GLenum))
#define DECL(R, N, A) static R(*gl##N) A;
GL_FUNCTIONS(DECL)
GL_TARGET_FUNCTIONS(DECL)
#undef DECL
static const unsigned char *(*glGetString)(GLenum);
static bool supports_uint_indices,pack_static_enabled,instance_attributes,compact_supported;
static void (*glGetIntegerv)(GLenum,GLint*);
static void (*glInvalidateFramebuffer)(GLenum,GLsizei,const GLenum*);
static void (*glDiscardFramebufferEXT)(GLenum,GLsizei,const GLenum*);
static void (*glGenQueriesEXT)(GLsizei,GLuint*);
static void (*glDeleteQueriesEXT)(GLsizei,const GLuint*);
static void (*glBeginQueryEXT)(GLenum,GLuint);
static void (*glEndQueryEXT)(GLenum);
static void (*glGetQueryObjectuivEXT)(GLuint,GLenum,GLuint*);
static void (*glGetQueryObjectui64vEXT)(GLuint,GLenum,uint64_t*);

static void (*glVertexAttribDivisor)(GLuint,GLuint);
static void (*glDrawArraysInstanced)(GLenum,GLint,GLsizei,GLsizei);
static void (*glDrawElementsInstanced)(GLenum,GLsizei,GLenum,const void*,GLsizei);
enum {
    GL_VERTEX_SHADER = 0x8b31,
    GL_FRAGMENT_SHADER = 0x8b30,
    GL_COMPILE_STATUS = 0x8b81,
    GL_LINK_STATUS = 0x8b82,
    GL_ARRAY_BUFFER = 0x8892,
    GL_ELEMENT_ARRAY_BUFFER = 0x8893, GL_UNSIGNED_SHORT=0x1403, GL_UNSIGNED_INT=0x1405, GL_REPEAT=0x2901,
    GL_STATIC_DRAW = 0x88e4,
    GL_DYNAMIC_DRAW = 0x88e8,
    GL_STREAM_DRAW = 0x88e0,
    GL_FLOAT = 0x1406,
    GL_TRIANGLES = 4,
    GL_TEXTURE_2D = 0x0de1,
    GL_ALPHA = 0x1906,
    GL_RGBA = 0x1908,
    GL_UNSIGNED_BYTE = 0x1401,
    GL_TEXTURE_MIN_FILTER = 0x2801,
    GL_TEXTURE_MAG_FILTER = 0x2800,
    GL_LINEAR = 0x2601,
    GL_TEXTURE_WRAP_S = 0x2802,
    GL_TEXTURE_WRAP_T = 0x2803,
    GL_CLAMP_TO_EDGE = 0x812f,
    GL_TEXTURE0 = 0x84c0,
    GL_DEPTH_TEST = 0x0b71, GL_LESS=0x0201, GL_LEQUAL=0x0203, GL_LINEAR_MIPMAP_LINEAR=0x2703,
    GL_CULL_FACE = 0x0b44,
    GL_FRONT = 0x0404,
    GL_BACK = 0x0405,
    GL_BLEND = 0x0be2,
    GL_ONE = 1,
    GL_SRC_ALPHA = 0x0302,
    GL_ONE_MINUS_SRC_ALPHA = 0x0303, GL_ONE_MINUS_SRC_COLOR=0x0301,
    GL_COLOR_BUFFER_BIT = 0x4000,
    GL_DEPTH_BUFFER_BIT = 0x0100,
    GL_PACK_ALIGNMENT = 0x0d05,
    GL_FRAMEBUFFER = 0x8d40,
    GL_RENDERBUFFER = 0x8d41,
    GL_FRAMEBUFFER_COMPLETE = 0x8cd5,
    GL_COLOR_ATTACHMENT0 = 0x8ce0,
    GL_DEPTH_ATTACHMENT = 0x8d00,
    GL_DEPTH_COMPONENT16 = 0x81a5,
    GL_DEPTH_COMPONENT24 = 0x81a6,
    GL_TEXTURE1 = 0x84c1,
    GL_NEAREST = 0x2600
};
enum { SHADOW_SIZE=768, LOW_SHADOW_SIZE=512, LOW_SHADOW_TRIANGLE_BUDGET=180000, FRAME_COMMAND_LIMIT=16384, FRAME_VERTEX_LIMIT=786432 };
enum { DRAW_TERRAIN = 1, DRAW_WATER = 2, DRAW_EFFECT = 4, DRAW_ADDITIVE = 8, DRAW_ILLUSTRATED = 16, DRAW_CONTACT = 32, DRAW_CHARACTER = 64, DRAW_HERO = 128, DRAW_SHELL = 256, DRAW_SPELL_VOLUME = 512, DRAW_VORTEX = 1024, DRAW_FLAT_GLOW = 2048, DRAW_ATLAS_PARTICLE = 4096, DRAW_SHADOW_ONLY=8192 };
struct LeafDraw {
    GLuint vbo;
    int first, count;
    unsigned flags;
    GLuint ibo,index_type;
    bool packed_indices,compact;
    unsigned instance_first,instance_count;
    uint64_t static_revision;Vec3 minimum,maximum;
    GpuMaterial material;
    unsigned custom_pipeline;
};
struct LeafRigidInstance {Mat4 transform;Color tint;};
struct LeafRigidCache {
    const Mesh *source;
    char surface[24];
    uint8_t emission,retention;unsigned flags;
    GpuMesh gpu,lod;float lod_cell;
    LeafRigidInstance *pending,*pending_lod;size_t count,capacity,lod_count,lod_capacity;
};
_Static_assert(sizeof(LeafRigidInstance)==80,"Instance layout");
static uint8_t packed_byte(float x){return (uint8_t)lroundf(255*clampf(x,0,1));}
/* Soft ink contours and the warm/violet gouache palette of the R9 illustration pass.
   The outline hull uses only core GLES2: no derivatives, MRT, or depth sampling. */
static const char *scene_vs =
    "attribute vec3 a_pos;attribute vec3 a_normal;attribute vec4 a_color,a_surface,a_optics;attribute vec2 a_texuv;attribute vec4 a_tangent;attribute vec4 a_art;\n"
    "#ifdef LEAF_INSTANCES\n"
    "attribute vec4 a_inst0,a_inst1,a_inst2,a_inst3,a_inst_color;uniform float u_instanced;\n"
    "#endif\n"
    "uniform mat4 u_vp;uniform mat4 u_shadow_vp;varying mediump vec4 v_shadow;uniform vec2 "
    "u_viewport;uniform float u_outline;uniform vec3 u_eye;uniform float u_time,u_mapped;"
    "varying vec3 v_pos;varying vec3 v_n;varying vec4 v_c;varying mediump vec4 v_surface,v_optics;varying mediump vec2 v_uv;varying mediump vec4 v_tangent;"
    "void "
    "main(){vec3 world=a_pos;vec3 normal=a_normal;vec4 color=a_color;vec3 maplocal=a_pos;float mapturn=0.;\n"
    "#ifdef LEAF_INSTANCES\n"
    "if(u_instanced>.5){vec3 x=a_inst0.xyz,y=a_inst1.xyz,z=a_inst2.xyz;"
    "world=(mat4(a_inst0,a_inst1,a_inst2,a_inst3)*vec4(a_pos,1.)).xyz;"
    "normal=normalize(x*a_normal.x/max(dot(x,x),.00000001)+y*a_normal.y/max(dot(y,y),.00000001)+z*a_normal.z/max(dot(z,z),.00000001));color*=a_inst_color;maplocal=a_pos*vec3(length(x),length(y),length(z));mapturn=2.+atan(x.z,x.x)/6.2831853;}\n"
    "#endif\n"
    "vec3 pos=world;if(a_art.y>.001)pos+=a_art.y*leaf_vertex(world,normal,u_time,a_art.y);if(a_art.w>.001)pos+=a_art.y*vec3(.12*sin(u_time*1.6+world.z*.5+world.x*.3),0.,.08*cos(u_time*1.3+world.x*.4));v_uv=(u_mapped<.5)?maplocal.xy:a_texuv;v_tangent=(u_mapped<.5)?vec4(a_art.zw,maplocal.z,mapturn):a_tangent;v_pos=pos;v_n=normal;v_c=color;v_surface=a_surface;v_optics=a_optics;v_shadow=vec4((u_shadow_vp*vec4(pos,1.)).xyz*.5+.5,a_art.x);"
    "vec4 cp=u_vp*vec4(pos,1.);"
    "if(u_outline>.0){vec4 cn=u_vp*vec4(normal,0.);"
    "vec2 tangent=cn.xy-cp.xy*(cn.w/max(.2,cp.w));"
    "vec2 dir=tangent/max(.0001,length(tangent));"
    "float d=length(u_eye-world);"
    "float width=u_outline*(1.0-smoothstep(20.,96.,d));"
    "cp.xy+=dir*(width*2./u_viewport)*cp.w;cp.z+=.00042*cp.w;}"
    "gl_Position=cp;}";
static const char *scene_fs =
    "#ifdef GL_ES\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;"
    "\n#else\nprecision mediump float;\n#endif\n#endif\n"
    "varying vec3 v_pos;varying vec3 v_n;varying vec4 v_c;varying mediump vec4 v_surface,v_optics;varying mediump vec2 v_uv;varying mediump vec4 v_tangent;"
    "uniform vec3 u_eye;uniform vec3 u_fog,u_sun;uniform float u_time;"
    "uniform float u_authored,u_linear_target,u_source_density,u_source_exposure;uniform vec3 u_sun_color,u_ambient_color;uniform vec4 u_fog_layer;"
    "uniform float u_native_grade;uniform float u_water;uniform float u_light;uniform float u_terrain;uniform float u_quality;"
    "uniform float u_haze;uniform float u_fx;uniform float u_outline;uniform vec4 u_season;"
    "uniform float u_saturation,u_moonlight,u_blight;uniform float u_mapped,u_map_repeat,u_normal_strength;uniform sampler2D u_albedo,u_normal_map,u_orm;"
    "uniform sampler2D u_reference_paint;uniform float u_reference_available;"
    "vec3 reference_paint_tex(float id,vec2 uv){float i=id-1.;vec2 origin=vec2(mod(i,3.)*260.+2.,floor(i/3.)*260.+2.);float size=256.;"
    "if(id>9.5){origin=vec2(782.,(id-10.)*132.+2.);size=128.;}"
    "return texture2D(u_reference_paint,(origin+fract(uv)*size)/1024.).rgb;}"
    "vec3 reference_paint(vec3 p,vec3 n,float id,float scale,float strength){vec3 w=pow(abs(normalize(n)),vec3(5.));w/=max(.0001,w.x+w.y+w.z);p*=scale;"
    "vec3 c=reference_paint_tex(id,p.zy)*w.x+reference_paint_tex(id,p.xz)*w.y+reference_paint_tex(id,p.xy)*w.z;return mix(vec3(1.),c,strength);}"
    "vec3 reference_recipe(float raw){"
    "if(abs(raw-24.)<.5)return vec3(1.,.35,.82);if(abs(raw-48.)<.5)return vec3(2.,.42,.92);"
    "if(abs(raw-72.)<.5)return vec3(3.,.37,.92);if(abs(raw-96.)<.5)return vec3(4.,.45,.92);"
    "if(abs(raw-120.)<.5)return vec3(5.,.44,.92);if(abs(raw-144.)<.5)return vec3(6.,.30,.92);"
    "if(abs(raw-168.)<.5)return vec3(7.,.70,.95);if(abs(raw-255.)<.5)return vec3(10.,2.,1.);"
    "if(abs(raw-8.)<.5)return vec3(3.,.40,.92);if(abs(raw-9.)<.5)return vec3(6.,.37,.92);"
    "if(abs(raw-10.)<.5)return vec3(5.,.62,.92);if(abs(raw-11.)<.5)return vec3(11.,.72,.75);"
    "if(abs(raw-12.)<.5)return vec3(8.,.30,.95);if(abs(raw-13.)<.5)return vec3(9.,.48,.95);"
    "if(abs(raw-14.)<.5)return vec3(4.,.48,.92);if(abs(raw-15.)<.5)return vec3(2.,.35,.92);"
    "if(abs(raw-16.)<.5)return vec3(8.,.28,.95);if(abs(raw-17.)<.5)return vec3(8.,.42,.95);"
    "if(abs(raw-18.)<.5)return vec3(8.,.22,.95);if(abs(raw-19.)<.5)return vec3(8.,.37,.95);return vec3(0.);}"
    "uniform int u_zone_count;uniform vec4 u_zones[16];"
    "uniform int u_count;uniform vec4 u_points[8];uniform vec4 u_pigments[8];"
    "vec3 locals(vec3 n,vec3 pigment,vec3 p){vec3 lit=vec3(0.);"
    "for(int i=0;i<8;i++){if(i>=u_count)break;vec3 d=u_points[i].xyz-p;"
    "float radius=u_points[i].w;float dist2=dot(d,d);if(dist2>=radius*radius)continue;"
    "float dist=sqrt(dist2);float att=1.-smoothstep(0.,radius,dist);"
    "float face=.35+.65*max(0.,dot(n,d/max(.001,dist)));"
    "lit+=pigment*u_pigments[i].rgb*.52*att*att*face;"
    "float core=u_pigments[i].w;if(core>.001){"
    "lit+=u_pigments[i].rgb*(1.-smoothstep(core*.48,core,dist))*.61;}}return lit;}"
    "vec3 palette(vec3 c){return mix(vec3(dot(c,vec3(.299,.587,.114))),c,u_saturation);}"
    "vec3 aces_source(vec3 x){x=max(vec3(0.),x);return pow(clamp(x*(2.51*x+.03)/(x*(2.43*x+.59)+.14),0.,1.),vec3(.4545));}"
    "vec4 scene_output(vec3 c,float a,float authored){"
    "c=palette(c);if(u_linear_target>.5){if(authored<.5)c=c*mix(vec3(.57),c,.43);return vec4(max(c,vec3(0.))*.5,a);}"
    "if(u_authored>.5&&authored>.5)c=aces_source(c*max(.01,u_source_exposure));return vec4(c,a);}"
    "vec3 source_illustration(vec3 pigment,float ndl,float sh){"
    "float wash=.33*smoothstep(-.18,.05,ndl)+.34*smoothstep(.30,.52,ndl);"
    "vec3 w=mix(vec3(.91,.92,1.05),vec3(1.12,1.,.81),clamp(u_sun_color.r,0.,1.));"
    "float k=clamp(.56+.26*length(u_sun_color),.66,1.03);"
    "return pigment*mix(vec3(.52,.46,.69),w,.30+wash*(.35+.65*sh))*k*(.57+.43*sh);}"

    "uniform sampler2D u_shadow;uniform float u_shadow_step;varying mediump vec4 v_shadow;"
    "float shade(vec2 offset,float depth){"
    "vec2 enc=texture2D(u_shadow,v_shadow.xy+offset*u_shadow_step).rg;"
    "return step(enc.x+enc.y/255.,depth);}"
    "float canopy(float ndl){"
    "if(u_shadow_step<=0.||min(v_shadow.x,v_shadow.y)<.005||"
    "max(v_shadow.x,v_shadow.y)>.995||v_shadow.z<0.||v_shadow.z>1.)return 0.;"
    "float z=v_shadow.z-(.0014+.0028*(1.-max(0.,ndl)));"
    "vec2 fraction=fract(v_shadow.xy/u_shadow_step-.5);vec2 base=-fraction;"
    "float a=shade(base,z),b=shade(base+vec2(1.,0.),z);"
    "float c=shade(base+vec2(0.,1.),z),d=shade(base+vec2(1.,1.),z);"
    "float p=mix(mix(a,b,fraction.x),mix(c,d,fraction.x),fraction.y);"
    "float edge=smoothstep(.0,.065,min(min(v_shadow.x,1.-v_shadow.x),"
    "min(v_shadow.y,1.-v_shadow.y)));return p*edge;}"
    "float hash(vec2 p){vec3 p3=fract(vec3(p.xyx)*.1031);p3+=dot(p3,p3.yzx+33.33);"
    "return fract((p3.x+p3.y)*p3.z);}"
    "float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);"
    "return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),"
    "mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}"
    /* The Lisp ground shader uses fine relief on every render tier. Analytic
       derivatives of the same cubic value noise avoid four extra evaluations. */
    "vec2 brush_gradient(vec2 p){vec2 i=floor(p),t=fract(p);"
    "vec2 f=t*t*(3.-2.*t),df=6.*t*(1.-t);"
    "float a=hash(i),b=hash(i+vec2(1.,0.)),c=hash(i+vec2(0.,1.)),e=hash(i+vec2(1.,1.));"
    "return .38*df*vec2(mix(b-a,e-c,f.y),mix(c-a,e-b,f.x));}"
    "float brush_fbm(vec2 p){float v=.5*noise(p)+.25*noise(p*2.03+17.1);"
    "if(u_quality<.5)return v*1.25;"
    "p=p*4.1209+51.813;return v+.125*noise(p)+.0625*noise(p*2.03+17.1);}"
    "float restored(vec2 p){"
    "if(u_zone_count<=0)return 0.;"
    "float brush=noise(p*.30);"
    "if(u_quality>.5)brush=.66*brush+.34*noise(p*.61+12.);"
    "float ragged=(brush-.5)*7.;float amount=0.;"
    "for(int i=0;i<16;i++){if(i>=u_zone_count)break;"
    "vec2 d=p-u_zones[i].xy;float radius=u_zones[i].z;"
    "if(abs(d.x)>radius+3.6||abs(d.y)>radius+3.6)continue;"
    "float edge=1.-smoothstep(radius-4.,radius+ragged,length(d));"
    "amount=max(amount,edge*smoothstep(0.,1.5,radius));"
    "if(amount>=.999)return 1.;}return clamp(amount,0.,1.);}"
    "vec3 ink_col(vec3 c,float recovery){"
    "float l=dot(c,vec3(.30,.59,.11));"
    "float inkValue=.075+.45*l;return mix(vec3(inkValue),c,recovery);}"
    "float fog_height(float height){return exp(-max(0.,height-3.)*.07);}"
    "float source_height(float y){return exp(-max(0.,u_fog_layer.y)*max(0.,y-u_fog_layer.x));}"
    "float source_fog(float d){float low=exp(-.05*max(0.,v_pos.y+2.));"
    "float avg=(source_height(u_eye.y)+4.*source_height((u_eye.y+v_pos.y)*.5)+source_height(v_pos.y))/6.;"
    "float den=mix(.35+.65*low,mix(avg,1.,clamp(u_fog_layer.z,0.,1.)),clamp(u_fog_layer.w,0.,1.));"
    "return 1.-exp(-d*max(0.,u_source_density)*den);}"
    #include "terrain-ink.glsl.h"
    "void main(){vec3 n=normalize(v_n);vec3 view=u_eye-v_pos;float d=length(view);"
    "float density=u_haze;"
    "if(u_quality>.5){float layer=(fog_height(u_eye.y)+4.*fog_height((u_eye.y+v_pos.y)*.5)"
    "+fog_height(v_pos.y))/6.;density*=.58+.68*layer;}"
    "float fog=u_authored>.5?source_fog(d):clamp(1.-exp(-d*.0088*density),0.,.94);"
    /* Dedicated additive ink/threads, like the original shell/glow passes.
       Do not desaturate magic with the surrounding unpainted terrain. */
    /* The source shell material has independent flow, melt and rim. UV
       and four normalized parameters ride in existing packed Vertex bytes. */
    /* Source spell-volume shader: dyed volume pigment, local UV bands,
       view-dependent rims and non-additive fire/water. Do not desaturate
       magical material by the surrounding unpainted world. */
    /* Source vortex-shader: a continuous periodic (angle, height) cloud.
       Two alpha-over shells retain fine advected noise and depth-tested
       silhouette rather than painting a handful of white rings. */
    /* Original particle shader: one textured punctuation cell or analytic
       four-point star per quad; additive, like Leaf Lisp, not lit smoke. */
    "if(u_fx>7.5){vec2 uv=v_optics.rg,p=2.*uv-1.;float a;vec3 col;"
    "if(v_surface.y>.5){float star=1.-smoothstep(0.,1.,sqrt(abs(p.x))+sqrt(abs(p.y)));"
    "a=clamp(1.4*star+exp(-7.*dot(p,p)),0.,1.);col=v_c.rgb*(.5+.82*a);}"
    "else{float cell=floor(v_surface.x*255.+.5);vec2 atlas=(vec2(mod(cell,16.),floor(cell/16.))+vec2(uv.x,1.-uv.y))/16.;"
    "a=texture2D(u_albedo,atlas).a;col=v_c.rgb*1.6;}"
    "if(u_linear_target>.5)col*=.5;gl_FragColor=vec4(col,v_c.a*a);return;}"
    /* Original glow-shader; additive light leaves painted stone intact. */
    "if(u_fx>6.5){float edge=pow(clamp(1.-abs(dot(n,normalize(view))),0.,1.),1.5);"
    "vec3 col=v_c.rgb*(4.*v_surface.x)*mix(1.,.45,edge)*exp(-.7*max(0.,u_source_density)*d);"
    "if(u_linear_target>.5)col*=.5;gl_FragColor=vec4(col,v_c.a);return;}"
    "if(u_fx>5.5){float h=v_optics.g,a=6.2831853*v_optics.r,age=8.*v_surface.y,strength=v_surface.x,seed=8.*v_surface.z,arcane=floor(3.*v_surface.w+.5);"
    "float turn=a-3.2*age+h*5.3+seed,vertical=h*11.-age*2.6;"
    "vec2 flow=3.8*vec2(cos(turn),sin(turn))+vec2(vertical,.7*vertical);"
    "float billow=brush_fbm(flow),grain=noise(flow*3.1+vec2(seed*5.,-1.8*age));"
    "float spiral=4.*a-24.*h+9.*age+3.*brush_fbm(flow*.65);"
    "float belt=smoothstep(-.28,.84,sin(spiral)),streak=smoothstep(.22,.94,sin(9.*a-47.*h+18.*age+5.*grain));"
    "float edges=smoothstep(0.,.075,h)*(1.-smoothstep(.82,1.,h));"
    "float side=pow(clamp(1.-abs(dot(n,normalize(view))),0.,1.),1.5);"
    "float density=smoothstep(.10,.78,.65*billow+.35*belt),band=streak*(.18+.35*density);"
    "vec3 cloud=v_c.rgb*(.51+.70*density+.22*grain);"
    "vec3 wind=arcane>2.5?vec3(.50,.83,.98):arcane>1.5?vec3(1.,.38,.055):mix(vec3(.90,.90,.84),vec3(.69,.46,.98),min(1.,arcane));"
    "vec3 col=mix(cloud,wind,clamp(band*(.50+.45*arcane),0.,1.));"
    "bool fire=arcane>1.5&&arcane<2.5;"
    "if(fire){float flame=smoothstep(.44,.87,.74*billow+.26*belt);col=mix(vec3(.26,.075,.035),vec3(.93,.22,.022),flame);col=mix(col,vec3(1.,.52,.055),.70*streak*flame);}"
    "col=mix(col,u_fog,fog*(fire?.36:1.));if(u_linear_target>.5)col*=.5;"
    "gl_FragColor=vec4(col,clamp(strength*edges*v_c.a*(.10+.45*density+.17*band+.16*side),0.,1.));return;}"
    "if(u_fx>4.5){vec2 uv=v_optics.rg;float family=floor(4.*v_surface.x+.5),phase=8.*v_surface.y,seed=16.*v_surface.z;"
    "float alpha=v_c.a,h=uv.y,rim=pow(clamp(1.-abs(dot(n,normalize(view))),0.,1.),2.);"
    "vec3 lamp=normalize(vec3(-.48,.82,.36));float light=clamp(.55+.45*dot(n,lamp),0.,1.);"
    "float billow=brush_fbm(uv*vec2(7.,4.)+vec2(seed,-1.9*phase)),pigment=smoothstep(.22,.73,billow);"
    "float bands=smoothstep(.55,.94,sin(25.1327*uv.x-18.*h+5.*phase+4.*billow));"
    "vec3 col=v_c.rgb*(.5+.5*light);"
    "if(family>2.5&&family<3.5){float heat=smoothstep(.15,.86,.74*pigment+.22*(1.-h)),core=smoothstep(.72,.97,v_c.g),edge=smoothstep(.15,.90,rim);"
    "col=mix(vec3(.65,.025,.008),vec3(.97,.26,.020),heat);col=mix(col,mix(vec3(.96,.32,.028),vec3(1.,.78,.16),heat),core);"
    "col=mix(col,vec3(.78,.085,.016),.32*edge*(1.-core));alpha*= (.49+.48*pigment)*(1.-.38*edge)*(1.-.68*smoothstep(.75,1.,h));}"
    "else if(family>.5&&family<1.5){float highlight=pow(max(0.,dot(n,normalize(normalize(view)+lamp))),16.);"
    "col=v_c.rgb*(.32+.56*light);col=mix(col,vec3(.56,.90,.99),clamp(.78*highlight+.16*pow(rim,3.2)+.07*bands,0.,1.));alpha*=.62+.19*rim+.19*highlight;}"
    "else if(family>1.5&&family<2.5){col=mix(v_c.rgb*(.4+.65*light),vec3(.83,.96,1.),.62*rim);}"
    "else if(family>3.5){col=mix(col,vec3(.95,.85,1.),.4+.5*bands);}"
    "else{col=mix(col,v_c.rgb*1.3,.65*pigment);alpha*=.22+.68*pigment+.1*rim;}"
    "col=mix(col,u_fog,fog*(family>2.5&&family<3.5?.34:1.));"
    "if(u_linear_target>.5)col*=.5;gl_FragColor=vec4(col,clamp(alpha,0.,1.));return;}"
    "if(u_fx>3.5){vec2 uv=v_optics.rg;float glow=4.*v_surface.x,melt=v_surface.y,seed=v_surface.z,rimAmount=v_surface.w;"
    "float rim=pow(clamp(1.-abs(dot(n,normalize(view))),0.,1.),2.5);"
    "float flow=brush_fbm(uv*vec2(9.,5.)+vec2(u_time*.6,-u_time*1.1)+seed*7.);"
    "float grain=brush_fbm(uv*vec2(8.,5.)+seed*13.);float cut=melt*1.15-.1;"
    "float alive=smoothstep(cut,cut+.1,grain);float front=(1.-smoothstep(cut+.02,cut+.16,grain))*smoothstep(0.,.02,melt);"
    "vec3 col=v_c.rgb*mix(1.,.2+1.8*rim,rimAmount)*(.76+.28*flow)+mix(v_c.rgb,vec3(1.,.94,.73),.2)*front*.58;"
    "col*=glow/(1.+.68*max(0.,glow-.6))*exp(-.7*max(0.,u_source_density)*d)*alive;"
    "if(u_linear_target>.5)col*=.5;gl_FragColor=vec4(col,v_c.a);return;}"
    "if(u_fx>2.5){gl_FragColor=scene_output(mix(v_c.rgb,u_fog,fog*.5),v_c.a*(1.-fog*.65),0.);return;}"
    "if(u_fx>1.5){float flow=noise(v_pos.xz*5.+vec2(u_time*.60,-u_time*1.1));"
    "vec4 fx=leaf_effect(v_c.rgb,v_c.a,u_time,flow,d,u_haze,v_pos);if(u_linear_target>.5)fx.rgb=fx.rgb*.5;gl_FragColor=fx;return;}"
    "float restoration=u_blight>.5?restored(v_pos.xz):1.;"
    "float recovery=max(v_shadow.w,smoothstep(.15,.65,restoration));"
    "if(u_outline>.0){"
    "if(v_c.a<.8||d>81.)discard;"
    "vec3 ink=mix(vec3(.17,.10,.27),v_c.rgb*.38,.22);"
    "if(u_blight>.5)ink=mix(ink_col(ink,recovery),ink,.46);"
    "if(u_authored>.5)ink=vec3(.045,.03,.08);gl_FragColor=scene_output(mix(ink,u_fog,fog*.95),1.,u_authored);return;}"
    /* The source hero and stone lantern paints are authored in the original
       illustrated lighting space. Avoid native extra rim, wash and gamma
       lifting; invert the C post-pass's mixed display-pigment decode only
       when that resolve actually runs. */
    "if(u_mapped<.5&&u_terrain<.5&&u_water<.5&&u_fx<.5&&v_tangent.x>181.5/255.&&v_tangent.x<190.5/255.){"
    "vec3 pigment=v_c.rgb;float retain=max(v_shadow.w,smoothstep(.20,.60,restoration));"
    "float lum=dot(pigment,vec3(.30,.59,.11));"
    "vec3 base=mix(vec3(.075+.43*lum),pigment,retain);"
    "float ndl=dot(n,normalize(u_sun)),sh=1.-canopy(ndl);"
    "float wash=.33*smoothstep(-.18,.05,ndl)+.34*smoothstep(.30,.52,ndl);"
    "vec3 warmth=mix(vec3(.91,.92,1.05),vec3(1.12,1.,.81),clamp(u_light*(1.-.45*u_moonlight),0.,1.));"
    "vec3 col=base*mix(vec3(.52,.46,.69),warmth,.30+wash*(.35+.65*sh))*clamp(.56+.47*u_light,.66,1.03)*(.57+.43*sh);"
    "if(u_authored>.5)col=source_illustration(base,ndl,sh);col+=locals(n,base,v_pos);"
    "if(u_authored<.5&&v_tangent.x<186./255.){float l=dot(col,vec3(.30,.59,.11));"
    "col=col*vec3(.96,1.01,1.14)+vec3(.021,.022,.030)*(1.-smoothstep(.12,.65,l));}"
    "col=mix(vec3(dot(col,vec3(.30,.59,.11))),col,recovery);"
    "col+=pigment*v_surface.b*1.5;"
    "if(u_authored<.5&&v_surface.b>.55)col=max(col,mix(pigment,vec3(1.,.94,.69),.64)*(1.1+.7*v_surface.b));"
    "col=mix(col,u_fog,fog);"
    "if(u_authored>.5){gl_FragColor=scene_output(col,v_c.a,1.);return;}"
    "if(u_native_grade>.5)col=(sqrt(vec3(.3249)+1.72*max(vec3(0.),col))-.57)/.86;"
    "else col=pow(clamp((col*(2.51*col+.03))/(col*(2.43*col+.59)+.14),0.,1.),vec3(.4545));"
    "gl_FragColor=vec4(palette(col),v_c.a);return;}"
    /* Canonical PC terrain stays in source linear-light space, without the
       legacy material pass applying a second desaturation or gamma lift. */
    "if(u_authored>.5&&u_terrain>.5&&v_surface.r>.99){gl_FragColor=scene_output(terrain_ink(v_pos,n,v_optics,d,fog),v_c.a,1.);return;}"
    "vec3 pigment=v_c.rgb;vec4 material=v_surface;float ao=1.;"
    "if(u_mapped>1.5){vec3 w=pow(abs(n),vec3(4.));w/=max(.0001,w.x+w.y+w.z);"
    "vec3 p=v_pos*u_map_repeat;vec3 maps=texture2D(u_orm,p.yz).rgb*w.x+"
    "texture2D(u_orm,p.xz).rgb*w.y+texture2D(u_orm,p.xy).rgb*w.z;"
    "pigment*=texture2D(u_albedo,p.yz).rgb*w.x+texture2D(u_albedo,p.xz).rgb*w.y+texture2D(u_albedo,p.xy).rgb*w.z;"
    "material.r=max(.02,maps.g);material.g=maps.b;ao=maps.r;"
    "if(u_quality>.5){vec3 mx=texture2D(u_normal_map,p.yz).rgb*2.-1.;"
    "vec3 my=texture2D(u_normal_map,p.xz).rgb*2.-1.;vec3 mz=texture2D(u_normal_map,p.xy).rgb*2.-1.;"
    "vec3 perturb=vec3(0.,mx.x,mx.y)*w.x+vec3(my.x,0.,my.y)*w.y+vec3(mz.x,mz.y,0.)*w.z;"
    "n=normalize(n+u_normal_strength*(perturb-n*dot(n,perturb)));}}"
    "else if(u_mapped>.5){vec2 uv=v_uv*u_map_repeat;vec3 maps=texture2D(u_orm,uv).rgb;"
    "pigment*=texture2D(u_albedo,uv).rgb;material.r=max(.02,maps.g);material.g=maps.b;ao=maps.r;"
    "if(u_quality>.5){vec3 t=normalize(v_tangent.xyz-n*dot(n,v_tangent.xyz));"
    "vec3 b=normalize(cross(n,t))*v_tangent.w;vec3 nm=texture2D(u_normal_map,uv).xyz*2.-1.;"
    "n=normalize(n*max(.1,nm.z)+u_normal_strength*(t*nm.x+b*nm.y));}}"
    "if(u_terrain<.5&&u_water<.5&&u_fx<.5)leaf_surface(pigment,material,u_time,noise(v_pos.xz*2.),d,u_haze,v_pos,n);"
    "if(u_terrain>.5&&material.r>.99&&d<68.){"
    "vec2 g=brush_gradient(v_pos.xz*4.);"
    "n=normalize(n+vec3(-g.x,0.,-g.y)*.42*(1.-smoothstep(18.,68.,d)));}"
    /* Bark and foliage masks are authored on vertices, allowing different
       plant pieces in a single static batch. Preserve shader-map semantics. */
    "if(u_mapped<.5&&u_water<.5&&u_terrain<.5&&u_fx<.5&&d<62.){"
    "float fade=1.-smoothstep(20.,62.,d);vec3 recipe=reference_recipe(v_tangent.x*255.);bool sourced=u_reference_available>.5&&u_authored>.5&&recipe.x>.5;"
    "if(sourced){vec3 p=v_pos,nn=n;if(v_tangent.w>1.){p=vec3(v_uv,v_tangent.z);float a=(v_tangent.w-2.)*6.2831853,cs=cos(a),sn=sin(a);nn=vec3(n.x*cs+n.z*sn,n.y,-n.x*sn+n.z*cs);}pigment*=reference_paint(p,nn,recipe.x,recipe.y,recipe.z*fade);}"
    "if(!sourced&&v_tangent.x>.75){vec2 q=vec2(v_pos.x*.71+v_pos.z*.94,v_pos.y);"
    "float warp=noise(q*vec2(2.,.55));"
    "float furrow=smoothstep(.15,.85,noise(vec2(q.x*13.+warp*1.5,q.y*.48)));"
    "pigment*=mix(vec3(1.),mix(vec3(.42,.34,.27),vec3(1.,.94,.86),furrow),v_tangent.x*fade*.74);}"
    /* Model-space seams were baked into the original Lisp texture DSL.
       Here the tagged native batch evaluates the equivalent projected brush
       patterns at fragment resolution, including on large flat wall panels. */
    "if(!sourced&&v_tangent.x>.05&&v_tangent.x<.70){"
    "float id=floor(v_tangent.x*255./24.+.5);"
    "vec2 q=abs(n.y)>.54?v_pos.xz:vec2(abs(n.x)>abs(n.z)?v_pos.z:v_pos.x,v_pos.y);"
    "float wash=brush_fbm(q*2.3),detail=noise(q*11.);"
    "float factor=.93+.12*wash+.055*(detail-.5);"
    "if(id>1.5&&id<3.5){vec2 k=q*(id<2.5?vec2(1.85,3.9):vec2(1.28,2.55));"
    "float row=floor(k.y);k.x+=mod(row,2.)*.5;k+=vec2((wash-.5)*.055,0.);"
    "vec2 cell=floor(k),f=fract(k);"
    "float seam=1.-smoothstep(.025,.065,min(min(f.x,1.-f.x),min(f.y,1.-f.y)));"
    "factor=(.84+.21*hash(cell)+.08*detail)*(1.-.37*seam);}"
    "else if(id>3.5&&id<4.5){vec2 p=q*vec2(3.2,.65);"
    "float seam=1.-smoothstep(.023,.073,min(fract(p.x),1.-fract(p.x)));"
    "factor=(.84+.20*noise(vec2(p.x*4.,p.y)))*(1.-.32*seam);}"
    "else if(id>4.5&&id<5.5){vec2 k=q*vec2(3.5,4.1);"
    "float row=floor(k.y);k.x+=mod(row,2.)*.5;vec2 cell=floor(k),f=fract(k);"
    "float arc=.11*(1.-pow(abs(f.x-.5)*2.,2.));"
    "float seam=max(1.-smoothstep(.015,.045,abs(f.y-arc)),1.-smoothstep(.016,.050,min(f.x,1.-f.x)));"
    "factor=(.85+.19*hash(cell)+.06*detail)*(1.-.38*seam);}"
    "else if(id>6.5){float earth=brush_fbm(q*11.9),grit=noise(q*21.7);"
    "factor=.79+.36*earth+.13*grit;}"
    "else if(id>5.5){float straw=noise(vec2(q.x*21.,q.y*.88));"
    "factor=.80+.32*straw+.13*wash;}"
    "pigment*=mix(1.,factor,fade);}"
    "if(v_tangent.y>.001){float mottles=noise((v_pos.xz+v_pos.y*vec2(.78,.42))*5.);"
    "pigment=mix(pigment,pigment*vec3(.62,.72,.60),smoothstep(.42,.83,mottles)*v_tangent.y*fade*.29);}}"
    "vec3 sun=normalize(u_sun);float ndl=dot(n,sun);"
    "if(u_authored>.5&&u_terrain>.5&&material.r<.01){"
    "float sh=1.-canopy(ndl),lit=ndl*sh;float diffuse=.55*smoothstep(0.,.07,lit)+.3*smoothstep(.55,.65,lit);"
    "vec3 base=pigment*(u_ambient_color+u_sun_color*diffuse);"
    "float rim=pow(1.-clamp(dot(n,view/max(.001,d)),0.,1.),3.)*(.25+.75*smoothstep(-.2,.3,ndl));"
    "base+=u_sun_color*rim*.28;gl_FragColor=scene_output(mix(base,u_fog,fog),v_c.a,1.);return;}"

    "if(u_authored>.5&&u_water<.5&&u_terrain<.5&&u_fx<.5&&u_mapped<.5&&material.g<.14){"
    "float retain=max(v_shadow.w,smoothstep(.20,.60,restoration));float lum=dot(pigment,vec3(.30,.59,.11));"
    "vec3 base=mix(vec3(.075+.43*lum),pigment,retain);float sh=1.-canopy(ndl);"
    "vec3 col=source_illustration(base,ndl,sh)+locals(n,base,v_pos);"
    "col=mix(vec3(dot(col,vec3(.30,.59,.11))),col,recovery)+pigment*material.b*1.5;"
    "gl_FragColor=scene_output(mix(col,u_fog,fog),v_c.a,1.);return;}"
    /* Source metal BRDF: pure metal has no diffuse lobe. Keep the
       source sun, GGX highlight and reflected sky in linear light. */
    "if(u_authored>.5&&u_water<.5&&u_terrain<.5&&u_fx<.5&&u_mapped<.5&&material.g>=.14){"
    "float metal=material.g,rough=material.r,sh=1.-canopy(ndl);"
    "vec3 v=normalize(view),h=normalize(sun+v);"
    "float nv=clamp(dot(n,v),0.,1.),nh=clamp(dot(n,h),0.,1.),vh=clamp(dot(v,h),0.,1.);"
    "float a=max(.045,rough*rough),q=nh*nh*(a*a-1.)+1.;"
    "float lit=ndl*sh,td=.55*smoothstep(0.,.07,lit)+.3*smoothstep(.55,.65,lit);"
    "float sd=.85*smoothstep(-.1,1.,ndl)*(.2+.8*sh);"
    "float diffuse=mix(td,sd,material.a);"
    "float dn=a*a*a*a/(q*q),ggx=a*a/(3.14159*q*q);"
    "float shape=mix(smoothstep(.30,.38,dn),min(ggx*.25,4.),material.a);"
    "vec3 spec=mix(vec3(1.),pigment,metal);"
    "vec3 col=pigment*(1.-metal)*(u_ambient_color*ao+u_sun_color*diffuse);"
    "col+=u_sun_color*spec*shape*v_optics.x*(.6+2.*pow(1.-vh,5.))*sh*clamp(ndl*4.,0.,1.);"
    "vec3 refl=reflect(-v,n);"
    "vec3 env=mix(u_ambient_color*1.4,u_fog*1.5,smoothstep(-.25,.1,refl.y));"
    "env+=u_sun_color*pow(max(dot(refl,sun),0.),mix(90.,14.,rough))*2.2;"
    "float envk=mix(v_optics.y,1.,metal)*(.3+.7*pow(1.-nv,4.))*(1.-.5*rough);"
    "col+=env*spec*envk*ao+pigment*u_ambient_color*metal*.45*ao;"
    "col+=locals(n,pigment,v_pos)*(.25+.75*(1.-metal));"
    "col=mix(vec3(dot(col,vec3(.30,.59,.11))),col,recovery)+pigment*material.b*1.5;"
    "gl_FragColor=scene_output(mix(col,u_fog,fog),v_c.a,1.);return;}"
    "float rim=pow(max(0.,1.-abs(dot(n,view/max(.0001,d)))),3.);"
    "float wash=.33*smoothstep(-.18,.05,ndl)+.34*smoothstep(.30,.52,ndl);"
    "float matte=smoothstep(.76,.99,material.r)*smoothstep(.01,.25,material.a)*(1.-u_terrain);"
    "if(material.r>0.&&u_terrain<.5)wash=mix(wash,.67*smoothstep(-.24,.88,ndl),max(material.a,matte*.85));"
    "float plantStyle=step(.01,v_tangent.y)+step(.76,v_tangent.x);"
    "float painted=clamp(step(.99,material.r)*u_terrain+plantStyle*(1.-u_terrain)*(1.-step(.5,u_mapped)),0.,1.);"
    "float shadow=(u_fx<.5&&u_water<.5)?canopy(ndl):0.;shadow*=1.-.74*matte*(1.-painted);"
    "float softness=.52+.29*u_light;"
    "vec3 key=mix(vec3(1.09,1.01,.91),vec3(.87,.90,1.08),u_moonlight);"
    "vec3 cool=mix(vec3(.67,.63,.76),vec3(.53,.56,.71),u_moonlight);"
    "if(u_quality>.5)cool=mix(cool,vec3(.52,.46,.69),.48);"
    "vec3 light=mix(cool,key,.30+wash*(1.-.65*shadow*softness));"
    /* The source illustration lighting for ground and leaf/bark materials,
       separate from glossy metal and other ordinary shader paths. */
    "float sourceWash=.33*smoothstep(-.18,.05,ndl)+.34*smoothstep(.30,.52,ndl);"
    "float sh=1.-shadow;"
    "vec3 sourceWarm=mix(vec3(.91,.92,1.05),vec3(1.12,1.,.81),clamp(u_light*(1.-.45*u_moonlight),0.,1.));"
    "vec3 sourceLight=mix(vec3(.52,.46,.69),sourceWarm,.30+sourceWash*(.35+.65*sh))*clamp(.56+.47*u_light,.66,1.03)*(.57+.43*sh);"
    "if(u_authored>.5)sourceLight=source_illustration(vec3(1.),ndl,sh);"
    "float grain=(hash(mod(gl_FragCoord.xy,vec2(256.)))-.5)*.012;"
    "vec2 paper=v_pos.xz+v_pos.y*vec2(.82,-.36);"
    "float brushed=1.+(.035*noise(paper*vec2(1.4,3.9))-.0175)*(1.-smoothstep(12.,48.,d));"
    "vec3 color=pigment*mix(light*brushed*(.70+.33*u_light),sourceLight,painted);"
    "float contour=smoothstep(.82,.995,rim)*(.11+.08*(1.-u_quality));"
    "color=mix(color,vec3(.22,.16,.23)+pigment*.15,contour*(1.-fog)*(1.-.6*matte));"
    "if(u_terrain>.5){float p0=noise(v_pos.xz*.18),p1=noise(v_pos.xz*1.65);"
    "float p2=d<65.?noise(v_pos.xz*8.):.5;"
    "float distanceFade=1.-smoothstep(12.,75.,d);"
    "vec3 brush=mix(vec3(.96,.97,.92),vec3(1.04,1.025,.995),smoothstep(.10,.91,p0));"
    "vec3 cover=pigment*brush*(.97+.067*p1)+vec3(.048,.042,.021)*(p2-.42)*distanceFade;"
    "float rock=smoothstep(.46,.85,1.-abs(n.y));"
    "cover=mix(cover,cover*.80+vec3(.12,.10,.105),rock*.78);"
    /* Original fragment-level painted terrain: blend independent biome and
       path/court data instead of painting a mesh in discrete triangles. */
    "if(material.r>.99){"
    "float u=v_optics.x,v=v_optics.y,wet=v*(1.-u),slope=1.-max(0.,n.y);"
    "float blotch=brush_fbm(v_pos.xz*.10);"
    "vec3 meadow=mix(vec3(.085,.20,.085),vec3(.38,.55,.16),blotch);"
    "vec3 sand=mix(vec3(.48,.24,.12),vec3(.80,.53,.26),blotch);"
    "vec3 marsh=mix(vec3(.055,.22,.18),vec3(.25,.46,.30),blotch);"
    "vec3 frost=mix(vec3(.39,.57,.67),vec3(.81,.89,.90),blotch);"
    "vec3 living=mix(mix(meadow,sand,u),mix(marsh,frost,u),v);"
    "living=mix(living,vec3(.45,.39,.37),.8*smoothstep(.30,.65,slope));"
    "living*=mix(1.,mix(.68,1.16,p1),.67);"
    "living*=mix(1.,mix(.83,1.12,p2),1.-smoothstep(22.,65.,d));"
    "living=mix(living,mix(vec3(.36,.22,.09),vec3(.74,.46,.13),blotch),u_season.z*.70*(1.-slope)*(1.-.65*wet));"
    "living=mix(living,living*vec3(1.22,1.10,.76),u_season.y*.52);"
    "float snow=mix(.18,1.,max(u*v,smoothstep(14.,55.,v_pos.y)))*smoothstep(.10,.72,blotch+.22)*(1.-.55*slope);"
    "living=mix(living,mix(vec3(.48,.59,.72),vec3(.89,.92,.94),blotch),u_season.w*snow);"
    "living=mix(living,mix(vec3(.81,.62,.39),vec3(.24,.32,.23),wet),.47*(1.-smoothstep(-1.35,0.,v_pos.y)));"
    "float wear=smoothstep(.30,.87,v_optics.z)*smoothstep(-1.45,-.65,v_pos.y);"
    "float court=smoothstep(.20,.80,v_optics.w);"
    "float grain=p1;"
    "vec3 clay=mix(vec3(.25,.20,.23),vec3(.59,.43,.30),.12+.55*restoration+.22*grain);"
    "vec3 gravel=mix(vec3(.28,.25,.28),vec3(.56,.52,.44),.23+.40*restoration+.25*grain);"
    "living=mix(living,clay,wear*(.21+.14*grain));"
    "living=mix(living,gravel,court*(.39+.18*grain));"
    "cover=mix(cover,living,.87);"
    "}"
    "color=cover*mix(light*(.74+.30*u_light),sourceLight,painted);"
    /* The original ground brush uses short jittered strokes rather than stripes. */
    "vec2 cell=floor(v_pos.xz*1.45),loc=fract(v_pos.xz*1.45);"
    "vec2 mark=loc-(.20+.60*vec2(hash(cell+4.3),hash(cell+9.1)));"
    "float dash=(1.-smoothstep(.015,.045,abs(mark.y+.46*mark.x)))"
    "*(1.-smoothstep(.10,.21,abs(mark.x)));"
    "float rmark=hash(cell);float pollen=step(.83,rmark)*(1.-smoothstep(.017,.058,length(mark)));"
    "color=mix(color,color*.56,dash*step(.24,rmark)*.19*distanceFade);"
    "color=mix(color,mix(vec3(.96,.64,.46),vec3(.95,.87,.58),step(.9,rmark)),pollen*.24*smoothstep(.38,.73,restoration)*distanceFade);"
    "color+=vec3(.018,.016,.011)*smoothstep(.57,.86,p1)*distanceFade;"
    "}"
    "color*=ao*(1.-.35*shadow*softness*(1.-painted));"
    "if(u_count>0&&u_water<.5&&u_fx<.5)color+=locals(n,pigment,v_pos);"
    "if(material.r>0.&&u_water<.5&&u_fx<.5&&u_terrain<.5){"
    "vec3 halfvec=normalize(sun+view/max(.001,d));"
    "float rough=material.r,metal=material.g;"
    "float sp=pow(max(0.,dot(n,halfvec)),mix(42.,3.,rough));"
    "float specular=sp*(1.-shadow)*smoothstep(-.1,.4,ndl)"
    "*(1.-rough*.86)*mix(.14,.52,metal)*v_optics.x;"
    "vec3 specCol=mix(vec3(1.),pigment,metal);"
    "color+=key*specCol*specular;"
    "if(u_quality>.5){"
    /* Original surface vocabulary, bounded for the native illustration palette. */
    "float nv=clamp(dot(n,view/max(.001,d)),0.,1.);"
    "vec3 reflected=reflect(-view/max(.001,d),n);"
    "vec3 sky=mix(u_fog*.36,mix(u_fog,vec3(.67,.76,.90),.55),smoothstep(-.25,.85,reflected.y));"
    "float fres=.3+.7*pow(1.-nv,4.);"
    "color+=sky*specCol*mix(v_optics.y,.75,metal)*fres*(1.-.5*rough)*.43;"
    "color+=mix(pigment,vec3(1.),.30)*key*v_optics.z*pow(1.-nv,2.2)*.24;"
    "color+=pigment*key*max(0.,-ndl)*v_optics.w*.38*(1.-.42*shadow);}"
    "color+=pigment*material.b*1.5;}"
    /* Animated wash and broken, staggered ink rings, not parallel stripes.
       The near field adds tiny noise derivatives for the reference's glints. */
    "if(u_water>.5){vec2 p=v_pos.xz;"
    "float detail=1.-smoothstep(24.,92.,d);"
    "float hydro=step(.01,v_optics.w);float depth=mix(.65,v_optics.x,hydro);"
    "vec2 dir=2.*v_optics.yz-1.;vec2 wind=mix(vec2(.85,.53),normalize(dir+vec2(.001,0.)),hydro);"
    "vec2 crosswind=vec2(-wind.y,wind.x);float current=hydro*max(0.,v_optics.w-.05);"

    "float a=dot(p,wind)*1.7-u_time*(1.24+current*2.4);"
    "float b=dot(p,wind*.55+crosswind*.83)*3.1-u_time*(.8+current*1.8);"
    "vec2 slope=(wind*.075*cos(a)+crosswind*.04*cos(b))*(.10+.90*detail);"
    "if(u_quality>.5){vec2 sampleP=p*1.6-wind*u_time*.03;"
    "float nn=noise(sampleP);slope+=detail*.60*vec2(noise(sampleP+vec2(.04,0.))-nn,"
    "noise(sampleP+vec2(0.,.04))-nn);}"
    "vec3 wn=normalize(vec3(-slope.x,1.,-slope.y));"
    "vec3 vv=view/max(.0001,d);"
    "float fres=.08+.85*pow(1.-max(0.,dot(wn,vv)),4.);"
    "vec3 refl=reflect(-vv,wn);"
    "vec3 zenith=mix(vec3(.083,.11,.21),vec3(.54,.69,.71),smoothstep(.25,.84,u_light)*(1.-u_moonlight));"
    "vec3 reflected=mix(u_fog,zenith,smoothstep(0.,.7,abs(refl.y)));"
    "float glint=pow(max(0.,dot(refl,sun)),135.);"
    "float washNoise=noise(p*.28+wind*u_time*.015);"
    "vec3 teal=mix(pigment,vec3(.43,.69,.65),mix(.63,.20,hydro))*mix(.43,1.10,u_light);"
    "teal=mix(teal,vec3(.57,.76,.73)*u_light,smoothstep(.35,.83,washNoise)*.34);"
    "vec2 xy=p*vec2(.67,1.03)+vec2(noise(p*.27),noise(p*.27+5.1))*.45, cell=floor(xy), q=fract(xy)-.5;"
    "vec2 jitter=(vec2(hash(cell+2.7),hash(cell+11.4))-.5)*.22;"
    "vec2 v=q-jitter;float radius=length(v*vec2(1.,mix(.65,1.22,hash(cell+3.1))));"
    "float tick=fract(u_time*.19+hash(cell));"
    "float ring=1.-smoothstep(.015,.037,abs(radius-(.08+.38*tick)));"
    "float broken=smoothstep(-.20,.35,v.x+v.y*1.25);"
    "ring*=broken*smoothstep(.02,.18,tick)*(1.-smoothstep(.72,1.,tick))*detail*smoothstep(.22,.64,hash(cell+13.1))*(1.-current*.65);"
    "float glimmer=noise(p*vec2(.18,1.8)+u_time*vec2(.015,.035));"
    "float inkStroke=smoothstep(.70,.89,glimmer)*detail;"
    "color=mix(teal,reflected,fres);"
    "float bank=hydro*(1.-smoothstep(.025,.14,depth))*smoothstep(.002,.025,depth);"
    "float froth=bank*smoothstep(.39,.76,noise(p*.9+wind*u_time*.08));"
    "float drift=noise(p*.42-wind*u_time*current*.13);float streak=smoothstep(.91,.99,abs(sin(dot(p,crosswind)*2.7+2.*drift+sin(dot(p,wind)*.7-u_time*current*3.))))*current*detail*smoothstep(.31,.69,drift);"
    "color+=vec3(.22,.30,.26)*(froth+streak*.4);"

    "color=mix(color,vec3(.58,.80,.77)*mix(.4,1.,u_light),inkStroke*.27);"
    "color+=ring*vec3(.17,.24,.21)*(.38+.62*u_light)+glint*vec3(.53,.46,.32)*u_light;"
    "}"
    "if(u_fx>.5){float ribbon=noise(paper*4.+vec2(u_time*.65,-u_time*.81));"
    "float energy=smoothstep(.30,.78,ribbon);"
    "color=mix(pigment*.90,min(vec3(1.),pigment*1.22+vec3(.17,.15,.13)),energy+rim*.12);"
    "if(dot(pigment,vec3(.3,.59,.11))<.17)color=pigment*.66;"
    "}"
    "if(u_fx<.5){if(v_shadow.w>.65)color=mix(color,sqrt(max(vec3(0.),color)),.26*smoothstep(.65,.85,v_shadow.w));float lum=dot(color,vec3(.30,.59,.11));"
    "color=mix(vec3(lum),color,.91);"
    "color=mix(max(vec3(0.),color),sqrt(max(vec3(0.),color)),.16);}"
    "if(u_blight>.5){"
    "vec3 blighted=ink_col(color,recovery);"
    "if(u_terrain>.5){float edge=smoothstep(.27,.49,restoration)*"
    "(1.-smoothstep(.49,.74,restoration));"
    "float lum=dot(color,vec3(.30,.59,.11));"
    "float ink=smoothstep(.48,.82,brush_fbm(v_pos.xz*.22));"
    "float ashValue=mix(.23+.50*lum,.17,.30*ink);"
    "vec3 ash=ashValue*vec3(.96,.95,1.05);"
    "if(material.r>.99)blighted=mix(ash,color,recovery);"
    "blighted+=vec3(.66,.42,.17)*edge*.40;"
    "if(material.r>.99){float road=smoothstep(.72,.86,v_optics.z+(noise(v_pos.xz*3.2)-.5)*.035)*smoothstep(-1.45,-.65,v_pos.y);"
    "float ochreGrain=noise(v_pos.xz*2.3);float grit=d<65.?noise(v_pos.xz*8.):.5;"
    "vec3 ochre=mix(vec3(.76,.54,.28),vec3(.84,.62,.32),ochreGrain)*mix(.98,1.02,grit);"
    "blighted=mix(blighted,ochre,road*smoothstep(.32,.80,recovery)*.72);}}"
    "else {float glow=material.b;blighted+=pigment*glow*.55;}"
    "color=blighted;}"
    "color=mix(max(vec3(0.),color+grain),u_fog,fog);"
    "if(u_blight>.5&&recovery<1.)color=mix(vec3(dot(color,vec3(.30,.59,.11))),color,"
    "u_terrain>.5?max(material.r>.99?.18:0.,max(recovery,smoothstep(.27,.48,restoration)*.65)):recovery);"
    "gl_FragColor=scene_output(color,v_c.a,0.);}";
static const char *shadow_vs="attribute vec3 a_pos,a_normal;attribute vec4 a_art;uniform mat4 u_vp;uniform float u_time;\n"
    "#ifdef LEAF_INSTANCES\n"
    "attribute vec4 a_inst0,a_inst1,a_inst2,a_inst3;uniform float u_instanced;\n"
    "#endif\n"
    "void main(){vec3 world=a_pos,normal=a_normal;\n"
    "#ifdef LEAF_INSTANCES\n"
    "if(u_instanced>.5){vec3 x=a_inst0.xyz,y=a_inst1.xyz,z=a_inst2.xyz;"
    "world=(mat4(a_inst0,a_inst1,a_inst2,a_inst3)*vec4(a_pos,1.)).xyz;"
    "normal=normalize(x*a_normal.x/max(dot(x,x),.00000001)+y*a_normal.y/max(dot(y,y),.00000001)+z*a_normal.z/max(dot(z,z),.00000001));}\n"
    "#endif\n"
    "vec3 pos=world;if(a_art.y>.001)pos+=a_art.y*leaf_vertex(world,normal,u_time,a_art.y);"
    "if(a_art.w>.001)pos+=a_art.y*vec3(.12*sin(u_time*1.6+world.z*.5+world.x*.3),0.,.08*cos(u_time*1.3+world.x*.4));gl_Position=u_vp*vec4(pos,1.);}";
static const char *shadow_fs =
    "#ifdef GL_ES\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n"
    "#else\nprecision mediump float;\n#endif\n#endif\n"
    "void main(){float d=gl_FragCoord.z*255.;gl_FragColor=vec4(floor(d)/255.,fract(d),0.,1.);}";
static const char *sky_far_vs="attribute vec2 a_pos;varying vec2 uv;void main(){uv=a_pos*.5+.5;gl_Position=vec4(a_pos,1.,1.);}";
static const char *sky_vs = "attribute vec2 a_pos;varying vec2 uv;void "
                            "main(){uv=a_pos*.5+.5;gl_Position=vec4(a_pos,0.,1.);}";
/* At quarter resolution the first pass extracts bright pigment while it
   spreads horizontally; the second blurs vertically with five taps. Linear
   sampling groups adjacent texels similarly to a nine-tap discrete kernel. */
static const char *bloom_fs =
    "#ifdef GL_ES\nprecision mediump float;\n#endif\n"
    "varying vec2 uv;uniform sampler2D u_source;uniform vec2 u_axis;uniform float u_extract,u_linear;"
    "vec3 sample_light(vec2 p){vec3 c=texture2D(u_source,p).rgb;"
    "if(u_extract>.5){vec3 linear=c*(1.+u_linear);float peak=max(linear.r,max(linear.g,linear.b));"
    "float l=dot(linear,vec3(.299,.587,.114));if(u_linear>.5)return c*smoothstep(.85,1.75,dot(linear,vec3(.2126,.7152,.0722)));"
    "return c*smoothstep(.73,.99,mix(l,peak,.67));}return c;}"
    "void main(){vec3 b=sample_light(uv)*.227027;"
    "b+=(sample_light(uv+u_axis*1.384615)+sample_light(uv-u_axis*1.384615))*.316216;"
    "b+=(sample_light(uv+u_axis*3.230769)+sample_light(uv-u_axis*3.230769))*.070270;"
    "gl_FragColor=vec4(b,1.);}";
/* Reuse the sky triangle. Grade the 3D scene before the UI so parchment,
   dialogue and HUD colors stay exact. No extra target on the low-end path. */
static const char *post_fs =
    "#ifdef GL_ES\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n#endif\n"
    "varying vec2 uv;uniform sampler2D u_color;uniform float u_light,u_saturation,u_moonlight,u_linear;"
    "uniform sampler2D u_bloom,u_bloom_far;uniform float u_bloom_strength,u_bloom_far_weight;"
    "uniform vec4 u_grade,u_shadow_paint,u_highlight_paint;uniform float u_grain;uniform vec3 u_photo_tint;uniform vec2 u_photo_effect;"
    "vec3 aces(vec3 x){return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);}"
    "uniform vec2 u_scene_texel;uniform float u_aa_strength,u_aa_only;"
    "float luma(vec3 c){return dot(c,vec3(.299,.587,.114));}"
    "uniform vec4 u_post_source_art,u_shock;uniform vec2 u_post_source_viewport,u_focus;"
    "float scene_luma(vec3 c){float l=max(0.,dot(c*2.,vec3(.2126,.7152,.0722)));return mix(luma(c),l/(1.+l),u_linear);}"
    "float post_hash(vec2 p){vec3 q=fract(p.xyx*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}"
    "float post_noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(post_hash(i),post_hash(i+vec2(1.,0.)),f.x),mix(post_hash(i+vec2(0.,1.)),post_hash(i+vec2(1.,1.)),f.x),f.y);}"
    "vec3 filtered_scene(vec2 p){vec3 center=texture2D(u_color,p).rgb;"
    "if(u_aa_strength<=0.)return center;"
    "float nw=scene_luma(texture2D(u_color,p+u_scene_texel*vec2(-1.,1.)).rgb);"
    "float ne=scene_luma(texture2D(u_color,p+u_scene_texel).rgb);"
    "float sw=scene_luma(texture2D(u_color,p-u_scene_texel).rgb);"
    "float se=scene_luma(texture2D(u_color,p+u_scene_texel*vec2(1.,-1.)).rgb);"
    "float c=scene_luma(center), hi=max(c,max(max(nw,ne),max(sw,se))),"
    "lo=min(c,min(min(nw,ne),min(sw,se)));"
    "if(hi-lo<max(mix(.04,.024,u_linear),mix(.13,.115,u_linear)*hi))return center;"
    "vec2 d=vec2(sw+se-nw-ne,nw+sw-ne-se);"
    "float reduce=max(mix(.009,.0078125,u_linear),(nw+ne+sw+se)*mix(.032,.03125,u_linear));"
    "d=clamp(d/(min(abs(d.x),abs(d.y))+reduce),vec2(-5.),vec2(5.))*u_scene_texel;"
    "vec3 a=.5*(texture2D(u_color,p+d/6.).rgb+texture2D(u_color,p-d/6.).rgb);"
    "vec3 b=.5*a+.25*(texture2D(u_color,p+d*.5).rgb+texture2D(u_color,p-d*.5).rgb);"
    "float lb=scene_luma(b);return mix(center,(lb<lo||lb>hi)?a:b,u_aa_strength);}"
    "vec2 source_warp(vec2 p){if(abs(u_shock.w)<.0001)return p;float aspect=u_post_source_viewport.x/u_post_source_viewport.y;"
    "vec2 d=(p-u_shock.xy)*vec2(aspect,1.);float dist=max(length(d),.0001);float k=(dist-u_shock.z)/.06;"
    "return p+d/dist*exp(-k*k)*u_shock.w*vec2(1./aspect,1.);}"
    "vec3 source_sample(vec2 p){if(u_photo_effect.x<.0001&&u_photo_effect.y<.0001)return filtered_scene(p);"
    "vec2 dir=p-u_focus;vec3 c=vec3(0.);for(int i=0;i<6;i++){vec2 q=p-dir*u_photo_effect.x*(float(i)/6.);"
    "c+=vec3(texture2D(u_color,q+dir*u_photo_effect.y).r,texture2D(u_color,q).g,texture2D(u_color,q-dir*u_photo_effect.y).b);}return c/6.;}"
    "void main(){vec2 p0=source_warp(uv);vec3 c=source_sample(p0);if(u_aa_only>.5){gl_FragColor=vec4(c,1.);return;}"
    "if(u_bloom_strength>.0){vec3 glow=texture2D(u_bloom,p0).rgb;if(u_bloom_far_weight>0.)glow+=texture2D(u_bloom_far,p0).rgb*u_bloom_far_weight;"
    "c+=mix(glow*(vec3(1.)-c*.60),glow,u_linear)*u_bloom_strength;}"
    "if(u_grade.x>0.){"
    /* The native paths mix display pigments and linear authored colours.
       A bounded decoding curve preserves that palette while restoring the
       original ACES display lift in the midtones. */
    "c=pow(aces(mix(c*mix(vec3(.57),c,.43),c*2.,u_linear)*u_grade.x),vec3(.4545));"
    "float l=mix(luma(c),dot(c,vec3(.2126,.7152,.0722)),u_linear);float chroma=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));"
    "float tint=mix(smoothstep(.003,.045,chroma)*u_saturation,1.,u_linear);"
    "c=mix(vec3(l),c,u_grade.z);c=mix(c,vec3(l)*vec3(.78,.9,1.25),u_post_source_art.x*.4*u_linear);"
    "c=clamp((c-.5)*mix(1.+.86*(u_grade.y-1.),u_grade.y,u_linear)+.5,0.,1.);"
    "c*=mix(vec3(1.),u_shadow_paint.rgb,clamp(u_shadow_paint.a,0.,1.)*tint*(1.-smoothstep(.12,.65,l)));"
    "c*=mix(vec3(1.),u_highlight_paint.rgb,clamp(u_highlight_paint.a,0.,1.)*tint*smoothstep(.35,.95,l));"
    "vec2 p=(uv-.5)*vec2(u_post_source_viewport.x/u_post_source_viewport.y,1.)*1.15;"
    "c=c*u_photo_tint+u_post_source_art.y*vec3(1.,.95,.85);c*=1.-u_grade.w*smoothstep(.35,1.15,length(p));"
    "vec2 frag=mod(gl_FragCoord.xy,vec2(128.));"
    "float tooth=fract(fract(dot(frag,vec2(.06711056,.00583715)))*52.9829);"
    "float paper=u_linear>.5?post_noise(uv*u_post_source_viewport*.45):tooth;float grain=u_linear>.5?post_hash(uv*u_post_source_viewport+u_post_source_art.z*61.):tooth;"
    "c*=.986+.014*paper;c+=(grain-.5)*mix(max(u_grain,.006),u_grain,u_linear);"
    "gl_FragColor=vec4(clamp(c,0.,1.),1.);return;}"
    "float l=dot(c,vec3(.299,.587,.114));"
    "vec3 shadowTint=vec3(.021,.012,.043)*(1.-l)*(1.-.58*u_light);"
    "vec3 warmTint=vec3(.037,.016,-.019)*l*l*u_light;"
    "c=mix(c,vec3(l),.045)+(shadowTint+warmTint)*u_saturation;"
    "vec3 wash=mix(vec3(l*.92),l*vec3(.78,.90,1.20),u_saturation);"
    "c=mix(c,wash,u_moonlight*.22*(1.-smoothstep(.48,.89,l)));"
    "vec2 p=(uv-.5)*2.;float vignette=smoothstep(.26,1.6,dot(p,p));"
    "gl_FragColor=vec4(clamp(c*(1.-.16*vignette),0.,1.),1.);}";
static const char *sky_fs =
    "#ifdef GL_ES\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n"
    "#else\nprecision mediump float;\n#endif\n#endif\n"
    "varying vec2 uv;uniform vec3 u_fog,u_origin,u_forward,u_right,u_up,u_sun;"
    "uniform float u_time,u_light,u_quality,u_saturation,u_moonlight,u_blight,u_cloud;"
    "uniform float u_authored,u_linear_target,u_source_exposure;uniform vec3 u_sun_color,u_horizon,u_zenith;uniform vec4 u_clouds;uniform vec2 u_celestial;"
    "float h(vec2 p){vec3 k=fract(vec3(p.xyx)*.1031);k+=dot(k,k.yzx+33.33);"
    "return fract((k.x+k.y)*k.z);}"
    "float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return "
    "mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+vec2(1,1)),f.x),f.y);}"
    "float fbm(vec2 p){float a=.5,s=0.;for(int k=0;k<4;k++){if(u_quality<.5&&k>=2)break;s+=a*n(p);p=p*2.03+17.1;a*=.5;}return u_quality<.5?s*1.25:s;}"
    "vec3 source_sky(vec3 dir){float y=dir.y;vec3 col=mix(mix(u_horizon,u_horizon*.35,clamp(-3.*y,0.,1.)),u_zenith,pow(clamp(y,0.,1.),.45));"
    "vec3 sun=normalize(u_sun);float angle=acos(clamp(dot(dir,sun),-1.,1.));"
    "float size=max(.001,u_celestial.x),halo=exp(-angle*angle/(size*size*70.));"
    "float wisps=smoothstep(.55,.85,fbm(dir.xz/(max(.045,abs(y+.45)))*1.4+u_time*.01));"
    "col=mix(col,(u_horizon+.08)*1.2,wisps*.38*(1.-clamp(y*1.4,0.,1.)))+u_sun_color*halo*.55;"
    "vec3 g=floor(dir*240.),f=fract(dir*240.);float star=h(g.xy+g.z*17.);"
    "float dotshape=1.-smoothstep(0.,.12+.2*fract(star*91.),length(f.xy-.5));"
    "col+=vec3(.9,.95,1.)*step(.9965,star)*dotshape*(.6+.4*sin(u_time*2.+star*100.))*u_celestial.y*smoothstep(0.,.3,y+.05)*1.6*(1.-clamp(halo*3.,0.,1.));"
    "vec3 tx=normalize(cross(abs(sun.y)>.95?vec3(0.,0.,1.):vec3(0.,1.,0.),sun));"
    "vec2 muv=vec2(dot(dir,tx),dot(dir,cross(sun,tx)))/size;"
    "float disc=1.-smoothstep(size*.97,size,angle);vec3 moon=mix(vec3(1.,.91,.73),vec3(.72,.69,.74),smoothstep(.38,.72,fbm(muv*2.4+7.)));"
    "col=mix(col,moon*1.65,disc);"
    "if(y>.02){vec2 p=(u_origin.xz+dir.xz*(max(20.,110.-u_origin.y)/max(.08,y))+vec2(.8,.35)*u_time*u_clouds.w)*max(.001,u_clouds.z);"
    "float cloud=fbm(p*vec2(.62,1.4)),edge=1.-.65*clamp(u_clouds.x,0.,1.);"
    "float cover=smoothstep(edge-.18,edge+.08,cloud)*smoothstep(.025,.19,y)*clamp(u_clouds.y,0.,1.);"
    "vec3 wash=mix(u_horizon*.65,(u_horizon+u_sun_color*.35)*1.05,.55*smoothstep(.12,.86,dot(dir,sun))+.35*cloud);col=mix(col,wash,cover);}return col;}"
    "void main(){vec2 xy=uv*2.-1.;vec3 dir=normalize(u_forward+xy.x*u_right+xy.y*u_up);"
    "if(u_authored>.5){vec3 sky=source_sky(dir);sky=mix(vec3(dot(sky,vec3(.299,.587,.114))),sky,u_saturation);"
    "if(u_linear_target>.5)sky*=.5;else{sky*=max(.01,u_source_exposure);sky=pow(clamp((sky*(2.51*sky+.03))/(sky*(2.43*sky+.59)+.14),0.,1.),vec3(.4545));}"
    "gl_FragColor=vec4(sky,1.);return;}"
    "float y=max(dir.y,0.);float day=smoothstep(.25,.84,u_light)*(1.-u_moonlight);"
    "vec3 zenith=mix(vec3(.085,.095,.22),vec3(.54,.62,.65),day);"
    "vec3 sky=mix(u_fog,zenith,smoothstep(0.,.70,y));"
    "vec3 sun=normalize(u_sun);float lune=max(0.,dot(dir,sun));"
    "float halo=pow(lune,42.), disk=smoothstep(.9982,.9990,lune);"
    "vec3 radiance=mix(vec3(.77,.82,.99),vec3(1.,.91,.63),day);"
    "vec3 lunarRight=normalize(cross(vec3(0.,1.,0.),sun));"
    "vec2 lunar=vec2(dot(dir,lunarRight),dot(dir,cross(sun,lunarRight)))*56.;"
    "float pits=1.-.22*smoothstep(.39,.72,n(lunar+5.)*.65+n(lunar*3.+1.)*.35)*(1.-day);"
    "sky=mix(sky+radiance*halo*.19,radiance*pits,disk);"
    "if(u_quality>.5&&day<.9&&y>.035){"
    "vec2 star=dir.xz/(y+.7)*190.;vec2 cell=floor(star);float r=h(cell);"
    "vec2 offset=vec2(h(cell+1.7),h(cell+3.1))*.54+.23;"
    "float glint=(1.-smoothstep(.06,.22,length(fract(star)-offset)))*step(.982,r);"
    "sky+=vec3(.80,.88,1.)*glint*(1.-day)*smoothstep(.03,.22,y)*(1.-halo);}"
    /* Brush-wash sky wisps, as in the Lisp moonlit sky. The second layer
       is a finite-height cloud deck in actual world coordinates. */
    "if(u_quality>.5&&y>.015){vec2 w=dir.xz/(y+.45)*vec2(1.4,2.6)+vec2(u_time*.01);"
    "float wisps=n(w)*.55+n(w*2.1+7.)*.28+n(w*4.3+1.)*.17;"
    "float wh=smoothstep(.49,.79,wisps)*(1.-clamp(y*1.4,0.,1.));"
    "sky=mix(sky,(u_fog+.08)*1.20,wh*.45);}"
    "if(y>.015){vec2 p=(u_origin.xz+dir.xz*(max(22.,110.-u_origin.y)/max(.055,y))"
    "+vec2(.52,-.23)*u_time)*.021*vec2(.62,1.4);"
    "float f=u_quality>.5?n(p)*.58+n(p*2.07+7.1)*.28+n(p*4.1+3.)*.14:"
    "n(p)*.77+n(p*2.07+7.1)*.23;"
    "float edge=mix(.72,.38,u_cloud);"
    "float cloud=smoothstep(edge-.18,edge+.08,f)*smoothstep(.025,.19,y);"
    "vec3 wash=mix(u_fog*.65,(u_fog+radiance*.35)*1.05,clamp(.55*lune+.35*f,0.,1.));"
    "sky=mix(sky,wash,cloud*mix(.42,.90,u_cloud));}"
    "sky=mix(vec3(dot(sky,vec3(.299,.587,.114)))*mix(vec3(1.),vec3(.99,.89,1.10),u_blight),sky,u_saturation*mix(1.,.18,u_blight));"
    "gl_FragColor=vec4(sky,1.);}";
static const char *ui_vs = "attribute vec2 a_pos;attribute vec2 a_uv;attribute vec4 "
                           "a_color;uniform vec2 u_size;varying vec2 v_uv;varying vec4 v_c;void "
                           "main(){v_uv=a_uv;v_c=a_color;gl_Position=vec4(a_pos.x/"
                           "u_size.x*2.0-1.0,1.0-a_pos.y/u_size.y*2.0,0.0,1.0);}";
static const char *ui_fs = "#ifdef GL_ES\nprecision highp float;\n#endif\nvarying vec2 "
                           "v_uv;varying vec4 v_c;uniform sampler2D u_font;void main(){float "
                           "a=texture2D(u_font,v_uv).a;gl_FragColor=vec4(v_c.rgb,v_c.a*a);}";
static GLuint shader(GLenum kind, const char *src) {
    GLuint s = glCreateShader(kind);
    const char *parts[] = {"#ifndef GL_ES\n#define mediump\n#endif\n", src};
    glShaderSource(s, 2, parts, NULL);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        fprintf(stderr, "Shader: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
static GLuint program(const char *vs, const char *fs, bool ui) {
    GLuint a = shader(GL_VERTEX_SHADER, vs), b = shader(GL_FRAGMENT_SHADER, fs);
    if (!a || !b)
        return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, a);
    glAttachShader(p, b);
    glBindAttribLocation(p, 0, "a_pos");
    glBindAttribLocation(p, 1, ui ? "a_uv" : "a_normal");
    glBindAttribLocation(p, 2, "a_color");
    glBindAttribLocation(p, 3, "a_surface");
    glBindAttribLocation(p, 4, "a_optics");
    glBindAttribLocation(p, 5, "a_texuv");
    glBindAttribLocation(p, 6, "a_tangent");
    glBindAttribLocation(p,7,"a_art");
    if(instance_attributes){glBindAttribLocation(p,8,"a_inst0");glBindAttribLocation(p,9,"a_inst1");glBindAttribLocation(p,10,"a_inst2");glBindAttribLocation(p,11,"a_inst3");glBindAttribLocation(p,12,"a_inst_color");}
    glLinkProgram(p);
    glDeleteShader(a);
    glDeleteShader(b);
    GLint ok;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(p, sizeof log, NULL, log);
        fprintf(stderr, "Program: %s\n", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}
static void target_free(GLuint *fbo, GLuint *texture, GLuint *depth) {
    if (*fbo)
        glDeleteFramebuffers(1, fbo);
    if (depth && *depth)
        glDeleteRenderbuffers(1, depth);
    if (*texture)
        glDeleteTextures(1, texture);
    *fbo = *texture = 0;
    if (depth)
        *depth = 0;
}
static bool target_init_format(GLuint *fbo, GLuint *texture, GLuint *depth, int width, int height,
                        GLint filter,bool hdr) {
    glGenTextures(1, texture);
    glBindTexture(GL_TEXTURE_2D, *texture);
    glTexImage2D(GL_TEXTURE_2D, 0, hdr?0x881A:GL_RGBA, width, height, 0, GL_RGBA, hdr?0x140B:GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    GLenum format = filter == GL_LINEAR ? GL_DEPTH_COMPONENT24 : GL_DEPTH_COMPONENT16;
    if (depth) {
        glGenRenderbuffers(1, depth);
        glBindRenderbuffer(GL_RENDERBUFFER, *depth);
        glRenderbufferStorage(GL_RENDERBUFFER, format, width, height);
    }
    glGenFramebuffers(1, fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, *fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *texture, 0);
    if (depth)
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, *depth);
    bool ready = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (!ready && depth && format == GL_DEPTH_COMPONENT24) {
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, width, height);
        ready = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    if (!ready)
        target_free(fbo, texture, depth);
    return ready;
}
static bool target_init(GLuint *fbo, GLuint *texture, GLuint *depth, int width, int height, GLint filter){return target_init_format(fbo,texture,depth,width,height,filter,false);}
static void shadow_free(Renderer *r) {
    target_free(&r->shadow_fbo, &r->shadow_texture, &r->shadow_depth);
    if (r->shadow_program)
        glDeleteProgram(r->shadow_program);
    r->shadow_program=0;r->shadow_resolution=0;
}
static char *shader_insert(const char *base,const char *marker,const char *a,const char *b){
    const char *at=strstr(base,marker);if(!at)return NULL;
    size_t prefix=(size_t)(at-base),size=strlen(base)+strlen(a)+strlen(b)+1;
    char *out=malloc(size);if(!out)return NULL;
    memcpy(out,base,prefix);strcpy(out+prefix,a);strcat(out,b);strcat(out,at);return out;
}
static char *replace_shader_range(const char *source,const char *begin,const char *end,const char *replacement){
    const char *a=strstr(source,begin),*b=a?strstr(a,end):NULL;if(!b)return NULL;
    size_t prefix=(size_t)(a-source);char *out=malloc(prefix+strlen(replacement)+strlen(b)+1);
    if(!out)return NULL;memcpy(out,source,prefix);strcpy(out+prefix,replacement);strcat(out,b);return out;
}
static const char *mobile_filter=
    "vec3 filtered_scene(vec2 p){vec3 c=texture2D(u_color,p).rgb;"
    "if(u_aa_strength<=0.)return c;"
    "vec3 a=texture2D(u_color,p+vec2(u_scene_texel.x,0.)).rgb,b=texture2D(u_color,p-vec2(u_scene_texel.x,0.)).rgb;"
    "vec3 d=texture2D(u_color,p+vec2(0.,u_scene_texel.y)).rgb,e=texture2D(u_color,p-vec2(0.,u_scene_texel.y)).rgb;"
    "float l=luma(c),lx=abs(luma(a)-l)+abs(luma(b)-l),ly=abs(luma(d)-l)+abs(luma(e)-l);"
    "float contrast=max(lx,ly);if(contrast<max(.035,.10*l))return c;"
    "vec3 neighbors=lx>ly?.5*(a+b):.5*(d+e);"
    "return mix(c,neighbors,min(.30,u_aa_strength*.35)*smoothstep(.035,.24,contrast));}";
static void discard_transient_depth(Renderer *r){
    if(!r->mobile_direct)return;
    GLenum attachment=GL_DEPTH_ATTACHMENT;
    if(glInvalidateFramebuffer){glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&attachment);r->transient_discards++;}
    else if(glDiscardFramebufferEXT){glDiscardFramebufferEXT(GL_FRAMEBUFFER,1,&attachment);r->transient_discards++;}
}
static void shadow_init(Renderer *r,GlProc proc,const char *vertex) {
#define LOAD_OPTIONAL(R, N, A)                                                                     \
    do {                                                                                           \
        void *fn = proc("gl" #N);                                                                  \
        if (!fn)                                                                                   \
            return;                                                                                \
        memcpy(&gl##N, &fn, sizeof fn);                                                            \
    } while (0);
    GL_TARGET_FUNCTIONS(LOAD_OPTIONAL)
#undef LOAD_OPTIONAL
    char *vs=shader_insert(shadow_vs,"void main",vertex,"");
    if(!vs)return;
    if(r->instancing_supported){
        const char *header="#define LEAF_INSTANCES 1\n";
        char *variant=malloc(strlen(header)+strlen(vs)+1);
        if(variant){strcpy(variant,header);strcat(variant,vs);r->shadow_program=program(variant,shadow_fs,false);free(variant);}
    }
    if(!r->shadow_program)r->shadow_program=program(vs,shadow_fs,false);
    free(vs);
    if (!r->shadow_program)
        return;
    r->shadow_vp_location = glGetUniformLocation(r->shadow_program, "u_vp");
    r->shadow_time=glGetUniformLocation(r->shadow_program,"u_time");
    r->shadow_instanced=glGetUniformLocation(r->shadow_program,"u_instanced");
    if(!target_init(&r->shadow_fbo,&r->shadow_texture,&r->shadow_depth,SHADOW_SIZE,SHADOW_SIZE,GL_NEAREST))
        shadow_free(r);
    else r->shadow_resolution=SHADOW_SIZE;
    r->mobile_resolve_program=program(sky_vs,"precision mediump float;varying vec2 uv;uniform sampler2D u_color;void main(){gl_FragColor=texture2D(u_color,uv);}",true);
    if(r->mobile_resolve_program)r->mobile_color=glGetUniformLocation(r->mobile_resolve_program,"u_color");
    char *post=r->authored_mobile&&!getenv("LEAF_FULL_POST_FILTER")?replace_shader_range(post_fs,"vec3 filtered_scene","vec2 source_warp",mobile_filter):NULL;
    r->post_program=program(sky_vs,post?post:post_fs,true);free(post);
    if(!r->post_program)r->post_program=program(sky_vs,post_fs,true);
    if (r->post_program) {
        r->post_color = glGetUniformLocation(r->post_program, "u_color");
        r->post_linear=glGetUniformLocation(r->post_program,"u_linear");
        r->post_light = glGetUniformLocation(r->post_program, "u_light");
        r->post_moonlight=glGetUniformLocation(r->post_program,"u_moonlight");
        r->post_source_art=glGetUniformLocation(r->post_program,"u_post_source_art");r->post_source_viewport=glGetUniformLocation(r->post_program,"u_post_source_viewport");
        r->post_focus=glGetUniformLocation(r->post_program,"u_focus");r->post_shock=glGetUniformLocation(r->post_program,"u_shock");
        r->post_bloom_far=glGetUniformLocation(r->post_program,"u_bloom_far");r->post_bloom_far_weight=glGetUniformLocation(r->post_program,"u_bloom_far_weight");
        r->post_grade=glGetUniformLocation(r->post_program,"u_grade");
        r->post_photo_tint=glGetUniformLocation(r->post_program,"u_photo_tint");
        r->post_photo_effect=glGetUniformLocation(r->post_program,"u_photo_effect");
        r->post_ink_shadow=glGetUniformLocation(r->post_program,"u_shadow_paint");
        r->post_ink_highlight=glGetUniformLocation(r->post_program,"u_highlight_paint");
        r->post_grain=glGetUniformLocation(r->post_program,"u_grain");
        r->post_saturation = glGetUniformLocation(r->post_program, "u_saturation");
        r->post_bloom = glGetUniformLocation(r->post_program, "u_bloom");
        r->post_bloom_strength = glGetUniformLocation(r->post_program, "u_bloom_strength");
        r->post_scene_texel = glGetUniformLocation(r->post_program, "u_scene_texel");
        r->post_aa_strength = glGetUniformLocation(r->post_program, "u_aa_strength");
        r->post_aa_only = glGetUniformLocation(r->post_program,"u_aa_only");
        r->bloom_program = program(sky_vs, bloom_fs, true);
        if (r->bloom_program) {
            r->bloom_source = glGetUniformLocation(r->bloom_program, "u_source");
            r->bloom_axis = glGetUniformLocation(r->bloom_program, "u_axis");
            r->bloom_extract = glGetUniformLocation(r->bloom_program, "u_extract");
            r->bloom_linear=glGetUniformLocation(r->bloom_program,"u_linear");
        }
    }
}
static void scene_locations_read(GLuint program,int locations[48]){
    locations[0]=glGetUniformLocation(program,"u_vp");
    locations[1]=glGetUniformLocation(program,"u_instanced");
    locations[2]=glGetUniformLocation(program,"u_mapped");
    locations[3]=glGetUniformLocation(program,"u_albedo");
    locations[4]=glGetUniformLocation(program,"u_normal_map");
    locations[5]=glGetUniformLocation(program,"u_orm");
    locations[6]=glGetUniformLocation(program,"u_map_repeat");
    locations[7]=glGetUniformLocation(program,"u_normal_strength");
    locations[8]=glGetUniformLocation(program,"u_shadow");
    locations[9]=glGetUniformLocation(program,"u_shadow_vp");
    locations[10]=glGetUniformLocation(program,"u_shadow_step");
    locations[11]=glGetUniformLocation(program,"u_saturation");
    locations[12]=glGetUniformLocation(program,"u_eye");
    locations[13]=glGetUniformLocation(program,"u_sun");
    locations[14]=glGetUniformLocation(program,"u_authored");
    locations[15]=glGetUniformLocation(program,"u_linear_target");
    locations[16]=glGetUniformLocation(program,"u_sun_color");
    locations[17]=glGetUniformLocation(program,"u_ambient_color");
    locations[18]=glGetUniformLocation(program,"u_fog_layer");
    locations[19]=glGetUniformLocation(program,"u_source_density");
    locations[20]=glGetUniformLocation(program,"u_source_exposure");
    locations[21]=glGetUniformLocation(program,"u_count");
    locations[22]=glGetUniformLocation(program,"u_zone_count");
    locations[23]=glGetUniformLocation(program,"u_zones[0]");
    locations[24]=glGetUniformLocation(program,"u_blight");
    locations[25]=glGetUniformLocation(program,"u_points[0]");
    locations[26]=glGetUniformLocation(program,"u_pigments[0]");
    locations[27]=glGetUniformLocation(program,"u_moonlight");
    locations[28]=glGetUniformLocation(program,"u_viewport");
    locations[29]=glGetUniformLocation(program,"u_outline");
    locations[30]=glGetUniformLocation(program,"u_fog");
    locations[31]=glGetUniformLocation(program,"u_time");
    locations[32]=glGetUniformLocation(program,"u_water");
    locations[33]=glGetUniformLocation(program,"u_light");
    locations[34]=glGetUniformLocation(program,"u_native_grade");
    locations[35]=glGetUniformLocation(program,"u_terrain");
    locations[36]=glGetUniformLocation(program,"u_season");
    locations[37]=glGetUniformLocation(program,"u_quality");
    locations[38]=glGetUniformLocation(program,"u_haze");
    locations[39]=glGetUniformLocation(program,"u_fx");
    locations[40]=glGetUniformLocation(program,"u_reference_paint");
    locations[41]=glGetUniformLocation(program,"u_reference_available");
}
static void scene_locations_select(Renderer *r,const int locations[48]){
    r->scene_mvp=locations[0];
    r->scene_instanced=locations[1];
    r->scene_mapped=locations[2];
    r->scene_albedo=locations[3];
    r->scene_normal_map=locations[4];
    r->scene_orm=locations[5];
    r->scene_map_repeat=locations[6];
    r->scene_normal_strength=locations[7];
    r->scene_shadow=locations[8];
    r->scene_shadow_vp=locations[9];
    r->scene_shadow_step=locations[10];
    r->scene_saturation=locations[11];
    r->scene_eye=locations[12];
    r->scene_sun=locations[13];
    r->scene_authored=locations[14];
    r->scene_linear=locations[15];
    r->scene_sun_color=locations[16];
    r->scene_ambient_color=locations[17];
    r->scene_fog_layer=locations[18];
    r->scene_source_density=locations[19];
    r->scene_source_exposure=locations[20];
    r->scene_lights=locations[21];
    r->scene_zones=locations[22];
    r->scene_zone_patches=locations[23];
    r->scene_blighter=locations[24];
    r->scene_light_pos=locations[25];
    r->scene_light_pigment=locations[26];
    r->scene_moonlight=locations[27];
    r->scene_viewport=locations[28];
    r->scene_outline=locations[29];
    r->scene_fog=locations[30];
    r->scene_time=locations[31];
    r->scene_water=locations[32];
    r->scene_light=locations[33];
    r->scene_native_grade=locations[34];
    r->scene_terrain=locations[35];
    r->scene_season=locations[36];
    r->scene_quality=locations[37];
    r->scene_haze=locations[38];
    r->scene_fx=locations[39];
    r->scene_reference_paint=locations[40];r->scene_reference_available=locations[41];
}
static char *replace_shader_text(char *source,const char *from,const char *to){
    const char *at=strstr(source,from);if(!at)return source;
    char *out=malloc(strlen(source)+strlen(to)+1);if(!out)return source;
    size_t prefix=(size_t)(at-source);memcpy(out,source,prefix);strcpy(out+prefix,to);strcat(out,at+strlen(from));free(source);return out;
}
static float lattice_hash(float x,float z){
    float a=x*.1031f-floorf(x*.1031f),b=z*.1031f-floorf(z*.1031f),c=a;
    float dot=a*(b+33.33f)+b*(c+33.33f)+c*(a+33.33f);
    a+=dot;b+=dot;c+=dot;float h=(a+b)*c;return h-floorf(h);
}
static GLuint terrain_lattice_create(void){
    enum {N=512};uint8_t *values=malloc(N*N),*corners=malloc(N*N*4);
    if(!values||!corners){free(values);free(corners);return 0;}
    for(int z=0;z<N;z++)for(int x=0;x<N;x++)values[z*N+x]=packed_byte(lattice_hash((float)(x-N/2),(float)(z-N/2)));
    for(int z=0;z<N;z++)for(int x=0;x<N;x++){
        int x1=(x+1)&(N-1),z1=(z+1)&(N-1);size_t i=(size_t)(z*N+x)*4;
        corners[i]=values[z*N+x];corners[i+1]=values[z*N+x1];corners[i+2]=values[z1*N+x];corners[i+3]=values[z1*N+x1];
    }
    GLuint tex=0;glGenTextures(1,&tex);
    if(tex){glBindTexture(GL_TEXTURE_2D,tex);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,N,N,0,GL_RGBA,GL_UNSIGNED_BYTE,corners);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    }free(values);free(corners);return tex;
}
static float paint_noise(const float *grid,float x,float y,float *dx,float *dy){
    enum{N=64};float fx=floorf(x),fy=floorf(y),u=x-fx,v=y-fy;int i=(int)fx&(N-1),j=(int)fy&(N-1);
    int ii=(i+1)&(N-1),jj=(j+1)&(N-1);
    float a=grid[j*N+i],b=grid[j*N+ii],c=grid[jj*N+i],d=grid[jj*N+ii];
    float sx=u*u*(3-2*u),sy=v*v*(3-2*v);
    if(dx)*dx=.38f*6*u*(1-u)*lerpf(b-a,d-c,sy);
    if(dy)*dy=.38f*6*v*(1-v)*lerpf(c-a,d-b,sx);
    return lerpf(lerpf(a,b,sx),lerpf(c,d,sx),sy);
}
static GLuint mobile_paint_create(void){
    enum{N=512,L=64};float grid[L*L];
    uint8_t *texels=malloc((size_t)N*N*4);if(!texels)return 0;
    for(int y=0;y<L;y++)for(int x=0;x<L;x++)grid[y*L+x]=lattice_hash(x<32?x:x-64,y<32?y:y-64);
    for(int y=0;y<N;y++)for(int x=0;x<N;x++){
        float u=(x+.5f)*L/N-32.f,v=(y+.5f)*L/N-32.f,dx,dy;
        float n=paint_noise(grid,u,v,&dx,&dy),f=.625f*n+.3125f*paint_noise(grid,u*2+17.1f,v*2+17.1f,NULL,NULL);
        size_t i=((size_t)y*N+x)*4;texels[i]=packed_byte(f);texels[i+1]=packed_byte(n);texels[i+2]=packed_byte(.5f+.5f*dx);texels[i+3]=packed_byte(.5f+.5f*dy);
    }
    GLuint tex=0;glGenTextures(1,&tex);
    if(tex){glBindTexture(GL_TEXTURE_2D,tex);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,N,N,0,GL_RGBA,GL_UNSIGNED_BYTE,texels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,0x2701 /* GL_LINEAR_MIPMAP_NEAREST */);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);glGenerateMipmap(GL_TEXTURE_2D);}
    free(texels);return tex;
}
static const char *lattice_functions=
    "uniform sampler2D u_noise_lattice;"
    "vec4 noise_corners(vec2 p){return texture2D(u_noise_lattice,(floor(p)+vec2(256.5))/512.);}"
    "float noise(vec2 p){vec4 a=noise_corners(p);vec2 f=fract(p);f=f*f*(3.-2.*f);return mix(mix(a.r,a.g,f.x),mix(a.b,a.a,f.x),f.y);}"
    "vec2 brush_gradient(vec2 p){vec4 a=noise_corners(p);vec2 t=fract(p),f=t*t*(3.-2.*t),df=6.*t*(1.-t);return .38*df*vec2(mix(a.g-a.r,a.a-a.b,f.y),mix(a.b-a.r,a.a-a.g,f.x));}";
static const char *display_declaration=
    "uniform float u_fused_display,u_display_additive;uniform vec4 u_display_grade,u_display_shade,u_display_light;"
    "uniform vec2 u_display_size,u_display_art;uniform vec3 u_display_tint;vec4 leaf_display_pixel;"
    "vec3 leaf_display_curve(vec3 color){vec3 x=max(vec3(0.),color*2.*u_display_grade.x);"
    "vec3 c=pow(clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.),vec3(.4545));"
    "float l=dot(c,vec3(.2126,.7152,.0722));c=mix(vec3(l),c,u_display_grade.z);c=mix(c,vec3(l)*vec3(.78,.9,1.25),u_display_art.x*.4);"
    "c=clamp((c-.5)*u_display_grade.y+.5,0.,1.);"
    "c*=mix(vec3(1.),u_display_shade.rgb,u_display_shade.a*(1.-smoothstep(.12,.65,l)));"
    "c*=mix(vec3(1.),u_display_light.rgb,u_display_light.a*smoothstep(.35,.95,l));"
    "vec2 p=(gl_FragCoord.xy/u_display_size-.5)*vec2(u_display_size.x/u_display_size.y,1.)*1.15;"
    "c=c*u_display_tint+u_display_art.y*vec3(1.,.95,.85);c*=1.-u_display_grade.w*smoothstep(.35,1.15,length(p));return clamp(c,0.,1.);}";
static char *fused_shader(const char *source){
    const char *main=strstr(source,"void main()");if(!main)return NULL;
    const char *from="gl_FragColor",*to="leaf_display_pixel";
    const char *tail="void main(){leaf_display_main();vec4 p=leaf_display_pixel;"
                        "if(u_fused_display>.5){if(u_display_additive>.5)p.rgb=(1.-exp(-max(vec3(0.),p.rgb)*2.35))*p.a;else p.rgb=leaf_display_curve(p.rgb);}gl_FragColor=p;}";
    size_t count=0;for(const char *p=main;(p=strstr(p,from));p+=strlen(from))count++;
    size_t prefix=(size_t)(main-source);
    size_t capacity=strlen(source)+strlen(display_declaration)+strlen(tail)+64+count*(strlen(to)-strlen(from));
    char *out=malloc(capacity);if(!out)return NULL;
    memcpy(out,source,prefix);char *w=out+prefix;
    strcpy(w,display_declaration);w+=strlen(w);strcpy(w,"void leaf_display_main()");w+=strlen(w);
    const char *p=main+strlen("void main()"),*at;
    while((at=strstr(p,from))){size_t n=(size_t)(at-p);memcpy(w,p,n);w+=n;memcpy(w,to,strlen(to));w+=strlen(to);p=at+strlen(from);}
    strcpy(w,p);w+=strlen(w);strcpy(w,tail);return out;
}
static void display_locs(GLuint program,int locations[8]){
    const char *names[]={"u_fused_display","u_display_grade","u_display_shade","u_display_light","u_display_size","u_display_tint","u_display_additive","u_display_art"};
    for(unsigned i=0;i<8;i++)locations[i]=glGetUniformLocation(program,names[i]);
}
static void display_uniforms(Renderer *r,const int loc[8]){
    if(loc[0]<0)return;
    glUniform1f(loc[0],r->display_fused?1.f:0.f);glUniform1f(loc[6],0);
    if(!r->display_fused)return;
    LeafColorGrade g=r->grade;
    float grade[]={g.exposure,g.contrast,g.saturation,g.vignette};
    float shadow[]={g.shadow_tint.r,g.shadow_tint.g,g.shadow_tint.b,g.shadow_tint.a};
    float light[]={g.highlight_tint.r,g.highlight_tint.g,g.highlight_tint.b,g.highlight_tint.a};
    glUniform4fv(loc[1],1,grade);glUniform4fv(loc[2],1,shadow);glUniform4fv(loc[3],1,light);
    glUniform2f(loc[4],(float)(r->mobile_scaled?r->mobile_width:r->width),(float)(r->mobile_scaled?r->mobile_height:r->height));
    Color tint=r->photo_tint.a?r->photo_tint:RGB(1,1,1);glUniform3f(loc[5],tint.r,tint.g,tint.b);
    glUniform2f(loc[7],r->moon_time,r->source_flash);
}
static GLuint terrain_specialization(const char *vs,const char *fs,bool baked){
    char *f=malloc(strlen(fs)+1),*v=malloc(strlen(vs)+1);
    if(!f||!v){free(f);free(v);return 0;}strcpy(f,fs);strcpy(v,vs);
    /* The exact same authored terrain shader, without any effect, outline,
       triplanar, water or legacy material branch. No discard in this program. */
    f=replace_shader_text(f,"uniform float u_terrain;","const float u_terrain=1.;");
    f=replace_shader_text(f,"uniform float u_water;","const float u_water=0.;");
    f=replace_shader_text(f,"uniform float u_fx;","const float u_fx=0.;");
    f=replace_shader_text(f,"uniform float u_outline;","const float u_outline=0.;");
    f=replace_shader_text(f,"uniform float u_mapped,u_map_repeat,u_normal_strength;","const float u_mapped=0.;uniform float u_map_repeat,u_normal_strength;");
    v=replace_shader_text(v,"uniform float u_outline;","const float u_outline=0.;");
    v=replace_shader_text(v,"uniform float u_time,u_mapped;","uniform float u_time;const float u_mapped=0.;");
    if(baked){char *b=replace_shader_range(f,"float noise(vec2 p)","float brush_fbm(vec2 p)",lattice_functions);
        if(b){free(f);f=b;}}
    GLuint result=program(v,f,false);free(v);free(f);return result;
}
/* Branch-free solid and outline programs: keep the exact canonical
   lighting/art. The solid path contains no discard, enabling tile early-Z. */
static GLuint object_specialization(const char *vs,const char *fs,bool outline,bool instancing){
    char *f=malloc(strlen(fs)+1),*v=malloc(strlen(vs)+64);
    if(!f||!v){free(f);free(v);return 0;}strcpy(f,fs);
    if(instancing)strcpy(v,"#define LEAF_INSTANCES 1\n");else v[0]=0;strcat(v,vs);
    f=replace_shader_text(f,"uniform float u_terrain;","const float u_terrain=0.;");
    f=replace_shader_text(f,"uniform float u_water;","const float u_water=0.;");
    f=replace_shader_text(f,"uniform float u_fx;","const float u_fx=0.;");
    f=replace_shader_text(f,"uniform float u_outline;",outline?"const float u_outline=1.;":"const float u_outline=0.;");
    f=replace_shader_text(f,"uniform float u_mapped,u_map_repeat,u_normal_strength;","const float u_mapped=0.;uniform float u_map_repeat,u_normal_strength;");
    v=replace_shader_text(v,"uniform float u_time,u_mapped;","uniform float u_time;const float u_mapped=0.;");
    if(!outline)v=replace_shader_text(v,"uniform float u_outline;","const float u_outline=0.;");
    GLuint result=program(v,f,false);free(v);free(f);return result;
}
/* Exact canonical art equations with bounded paint texture filtering and
   lower-precision color/normal interpolation on mobile. World coordinates,
   noise lookup addressing, shadow depth and camera math remain highp.
   These variants are used only in the low-cost fused source render path. */
static const char *smooth_lattice_functions=
    "uniform sampler2D u_mobile_paint;"
    "mediump float noise(highp vec2 p){return texture2D(u_mobile_paint,p*(1./64.)+.5).g;}"
    "mediump vec2 brush_gradient(highp vec2 p){return (texture2D(u_mobile_paint,p*(1./64.)+.5).ba-.5)*2.;}"
    "mediump float brush_fbm(highp vec2 p){return texture2D(u_mobile_paint,p*(1./64.)+.5).r;}";
static const char *economy_shadow=
    "float canopy(float ndl){"
    "if(u_shadow_step<=0.||min(v_shadow.x,v_shadow.y)<.005||max(v_shadow.x,v_shadow.y)>.995||v_shadow.z<0.||v_shadow.z>1.)return 0.;"
    "highp float z=v_shadow.z-(.0014+.0028*(1.-max(0.,ndl)));"
    "highp vec2 frac=fract(v_shadow.xy/u_shadow_step-.5),base=-frac;"
    "mediump float a=shade(base,z),b=shade(base+vec2(1.,1.),z);"
    "mediump float w=(frac.x+frac.y)*.5;"
    "mediump float edge=smoothstep(0.,.065,min(min(v_shadow.x,1.-v_shadow.x),min(v_shadow.y,1.-v_shadow.y)));"
    "return mix(a,b,w)*edge;}";
static GLuint mobile_economy_specialization(const char *vs,const char *fs,bool terrain,bool instancing){
    char *f=malloc(strlen(fs)+1),*v=malloc(strlen(vs)+64);
    if(!f||!v){free(f);free(v);return 0;}strcpy(f,fs);
    if(instancing&&!terrain)strcpy(v,"#define LEAF_INSTANCES 1\n");else v[0]=0;strcat(v,vs);
#define REPL(F,A,B) F=replace_shader_text(F,A,B)
    REPL(f,"uniform float u_terrain;",terrain?"const float u_terrain=1.;":"const float u_terrain=0.;");
    REPL(f,"uniform float u_water;","const float u_water=0.;");
    REPL(f,"uniform float u_fx;","const float u_fx=0.;");
    REPL(f,"uniform float u_quality;","const float u_quality=0.;");
    REPL(f,"uniform float u_outline;","const float u_outline=0.;");
    REPL(f,"uniform float u_native_grade;","const float u_native_grade=0.;");
    REPL(f,"uniform float u_linear_target,u_source_density,u_source_exposure;","const float u_linear_target=1.;uniform float u_source_density,u_source_exposure;");
    REPL(f,"uniform float u_mapped,u_map_repeat,u_normal_strength;","const float u_mapped=0.;uniform float u_map_repeat,u_normal_strength;");
    REPL(v,"uniform float u_outline;","const float u_outline=0.;");
    REPL(v,"uniform float u_time,u_mapped;","uniform float u_time;const float u_mapped=0.;");
    REPL(v,"varying vec3 v_n;varying vec4 v_c;","varying mediump vec3 v_n;varying mediump vec4 v_c;");
    REPL(f,"varying vec3 v_n;varying vec4 v_c;","varying mediump vec3 v_n;varying mediump vec4 v_c;");
    REPL(f,"vec3 n=normalize(v_n);","mediump vec3 n=normalize(v_n);");
    REPL(f,"vec3 pigment=v_c.rgb;","mediump vec3 pigment=v_c.rgb;");
    REPL(f,"vec4 material=v_surface;","mediump vec4 material=v_surface;");
    REPL(f,"vec3 source_illustration(vec3 pigment,float ndl,float sh)","mediump vec3 source_illustration(mediump vec3 pigment,mediump float ndl,mediump float sh)");
    REPL(f,"vec3 leaf_display_curve(vec3 color){vec3 x=max(vec3(0.),color*2.*u_display_grade.x);","mediump vec3 leaf_display_curve(mediump vec3 color){mediump vec3 x=clamp(color*2.*u_display_grade.x,vec3(0.),vec3(64.));");
    REPL(f,"vec3 c=pow(clamp((x*(2.51*x+.03))","mediump vec3 c=pow(clamp((x*(2.51*x+.03))");
    REPL(f,"vec3 col=source_illustration","mediump vec3 col=source_illustration");
    REPL(f,"vec3 col=base*mix","mediump vec3 col=base*mix");
    REPL(f,"vec3 terrain_ink(vec3 p,vec3 n,vec4 masks,float dist,float fog)","mediump vec3 terrain_ink(highp vec3 p,mediump vec3 n,mediump vec4 masks,highp float dist,mediump float fog)");
    REPL(f,"vec3 living=mix","mediump vec3 living=mix");
    REPL(f,"vec3 meadow=mix","mediump vec3 meadow=mix");
    REPL(f,"vec3 sand=mix","mediump vec3 sand=mix");
    REPL(f,"vec3 marsh=mix","mediump vec3 marsh=mix");
    REPL(f,"vec3 frost=mix","mediump vec3 frost=mix");
    REPL(f,"vec3 pigment=living;","mediump vec3 pigment=living;");
    REPL(f,"for(int i=0;i<8;i++){if(i>=u_count)break;","for(int i=0;i<2;i++){if(i>=u_count)break;");
    /* Avoid evaluating the expensive restoration brush in regions that
       are outside every restoration zone. Exact values within the zone. */
    REPL(f,"float brush=noise(p*.30);if(u_quality>.5)brush=.66*brush+.34*noise(p*.61+12.);float ragged=(brush-.5)*7.;float amount=0.;","float ragged=0.;bool loaded=false;float amount=0.;");
    REPL(f,"float edge=1.-smoothstep(radius-4.,radius+ragged,length(d));","if(!loaded){ragged=(noise(p*.30)-.5)*7.;loaded=true;}float edge=1.-smoothstep(radius-4.,radius+ragged,length(d));");
    /* Avoid evaluating the exact midpoint exponential if it is above the
       fog layer at both ends: geometric mean equals midpoint density. */
    REPL(f,"float avg=(source_height(u_eye.y)+4.*source_height((u_eye.y+v_pos.y)*.5)+source_height(v_pos.y))/6.;","float eye=source_height(u_eye.y),ground=source_height(v_pos.y);float mid=min(u_eye.y,v_pos.y)>=u_fog_layer.x?sqrt(eye*ground):source_height((u_eye.y+v_pos.y)*.5);float avg=(eye+4.*mid+ground)/6.;");
#undef REPL
    char *q=replace_shader_range(f,"float canopy(float ndl)","float hash(vec2 p)",economy_shadow);
    if(q){free(f);f=q;}
    q=replace_shader_range(f,"float noise(vec2 p)","float restored(vec2 p)",smooth_lattice_functions);
    if(q){free(f);f=q;}
    GLuint result=program(v,f,false);free(v);free(f);return result;
}
bool renderer_reference_paint_load(Renderer*r,LeafPaintLoader loader,void *context){
    if(!r||!loader||getenv("LEAF_DISABLE_REFERENCE_ASSETS"))return false;
    const size_t bytes=(size_t)LEAF_PAINT_ATLAS_SIZE*LEAF_PAINT_ATLAS_SIZE*4;
    uint8_t *rgba=malloc(bytes);if(!rgba)return false;
    if(!leaf_reference_paint_atlas(rgba,bytes,loader,context)){free(rgba);return false;}
    GLuint tex=0;glGenTextures(1,&tex);
    if(!tex){free(rgba);return false;}
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,LEAF_PAINT_ATLAS_SIZE,LEAF_PAINT_ATLAS_SIZE,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    free(rgba);if(r->reference_paint_texture)glDeleteTextures(1,&r->reference_paint_texture);r->reference_paint_texture=tex;
    return true;
}
bool renderer_init(Renderer *r,GlProc proc) {
    return renderer_init_effect(r,proc,leaf_default_effect_source(),NULL);
}
bool renderer_init_effect(Renderer *r,GlProc proc,const char *source,LeafShader *diagnostic) {
    return renderer_init_pipeline(r,proc,(LeafShaderSources){.effect=source},diagnostic);
}
bool renderer_init_pipeline(Renderer *r,GlProc proc,LeafShaderSources sources,LeafShader *diagnostic) {
    return renderer_init_pipeline_profile(r,proc,sources,diagnostic,false);
}
static void gpu_timers_init(Renderer *r,GlProc proc,const char *extensions){
    if(!extensions||!strstr(extensions,"GL_EXT_disjoint_timer_query"))return;
#define TIMER_LOAD(F) do{void *p=proc(#F);memcpy(&F,&p,sizeof p);if(!F)return;}while(0)
    TIMER_LOAD(glGenQueriesEXT);TIMER_LOAD(glDeleteQueriesEXT);TIMER_LOAD(glBeginQueryEXT);TIMER_LOAD(glEndQueryEXT);
    TIMER_LOAD(glGetQueryObjectuivEXT);TIMER_LOAD(glGetQueryObjectui64vEXT);
#undef TIMER_LOAD
    glGenQueriesEXT(16,&r->timer_queries[0][0]);r->gpu_timing=r->timer_queries[0][0]!=0;
}
enum{GPU_SHADOW,GPU_SOLID,GPU_FX,GPU_UI};
void renderer_gpu_profile_begin(Renderer *r){
    if(!r->gpu_timing)return;
    GLint disjoint=0;glGetIntegerv(0x8fbb,&disjoint);++r->timer_frame;if(disjoint)for(unsigned n=0;n<4;n++)r->timer_invalid[n]=true;
    for(unsigned i=0;i<4;i++)if(r->timer_pending[i]){
        bool ready=true;for(unsigned j=0;j<4;j++)if(r->timer_pending[i]&(1u<<j)){
            GLuint available=0;glGetQueryObjectuivEXT(r->timer_queries[i][j],0x8867,&available);if(!available)ready=false;
        }
        if(!ready)continue;
        float phase[4]={0};bool valid=!disjoint&&!r->timer_invalid[i];float sum=0;
        for(unsigned j=0;j<4;j++)if(r->timer_pending[i]&(1u<<j)){
            uint64_t duration=0;glGetQueryObjectui64vEXT(r->timer_queries[i][j],0x8866,&duration);
            if(duration>=UINT64_C(10000000000))valid=false;else phase[j]=(float)(duration/1e6);sum+=phase[j];
        }
        if(valid&&r->timer_serial[i]>r->gpu_serial){memcpy(r->gpu_phase_ms,phase,sizeof phase);r->gpu_time_ms=sum;r->gpu_serial=r->timer_serial[i];r->gpu_variant=r->timer_variant[i];}
        r->timer_pending[i]=0;
    }
    
    r->timer_sample=false;r->timer_used=0;
    /* Sample every fourth frame, never block waiting on the GPU. */
    if(r->timer_frame%4!=1)return;
    for(unsigned n=0;n<4;n++){unsigned i=(r->timer_lane+n+1)%4;if(!r->timer_pending[i]){
        r->timer_lane=i;r->timer_serial[i]=r->timer_frame;r->timer_invalid[i]=false;r->timer_sample=true;break;}}
}
static void gpu_phase_begin(Renderer *r,unsigned phase){
    if(!r->timer_sample||r->timer_active||(r->timer_used&(1u<<phase)))return;
    glBeginQueryEXT(0x88bf,r->timer_queries[r->timer_lane][phase]);r->timer_active=true;r->timer_phase=phase;r->timer_used|=(uint8_t)(1u<<phase);
}
static void gpu_phase_end(Renderer *r){
    if(r->timer_active){glEndQueryEXT(0x88bf);r->timer_active=false;}
}
void renderer_gpu_profile_end(Renderer *r){
    gpu_phase_end(r);if(r->timer_sample){r->timer_pending[r->timer_lane]=r->timer_used;r->timer_variant[r->timer_lane]=(uint8_t)r->mobile_fast_active;}
    r->timer_sample=false;
}

bool renderer_init_pipeline_profile(Renderer *r,GlProc proc,LeafShaderSources sources,LeafShader *diagnostic,bool authored_mobile) {
    LeafShader local,*compiled=diagnostic?diagnostic:&local;
    LeafShader effect,surface,vertex;
    if(!leaf_shader_compile(sources.effect?sources.effect:leaf_default_effect_source(),&effect)||effect.stage!=LEAF_SHADER_EFFECT){
        *compiled=effect;if(!compiled->error[0])snprintf(compiled->error,sizeof compiled->error,"Expected effect stage");return false;}
    if(!leaf_shader_compile(sources.surface?sources.surface:"surface { rgb=vec3(red,green,blue); }",&surface)||surface.stage!=LEAF_SHADER_SURFACE){
        *compiled=surface;if(!compiled->error[0])snprintf(compiled->error,sizeof compiled->error,"Expected surface stage");return false;}
    if(!leaf_shader_compile(sources.vertex?sources.vertex:"vertex { offset=vec3(0,0,0); }",&vertex)||vertex.stage!=LEAF_SHADER_VERTEX){
        *compiled=vertex;if(!compiled->error[0])snprintf(compiled->error,sizeof compiled->error,"Expected vertex stage");return false;}
    *compiled=effect;
    memset(r, 0, sizeof *r);r->authored_mobile=authored_mobile;r->thermal_status=-1;r->thermal_headroom=-1;
#define LOAD(R, N, A)                                                                              \
    do {                                                                                           \
        void *p = proc("gl" #N);                                                                   \
        if (!p) {                                                                                  \
            fprintf(stderr, "Missing GLES function gl%s\n", #N);                                   \
            return false;                                                                          \
        }                                                                                          \
        memcpy(&gl##N, &p, sizeof p);                                                              \
    } while (0);
    GL_FUNCTIONS(LOAD)
#undef LOAD
    void *get_string=proc("glGetString");memcpy(&glGetString,&get_string,sizeof get_string);
    const char *ver=glGetString?(const char*)glGetString(0x1F02):NULL;
    const char *gpu=glGetString?(const char*)glGetString(0x1F01):NULL;snprintf(r->gpu_name,sizeof r->gpu_name,"%.47s",gpu?gpu:"Unknown GPU");
    const char *ext=glGetString?(const char*)glGetString(0x1F03):NULL;
    supports_uint_indices=(ver&&(strstr(ver,"OpenGL ES 3")||!strstr(ver,"OpenGL ES")))||(ext&&strstr(ext,"GL_OES_element_index_uint"));
    pack_static_enabled=false;
    void *fn=proc("glGetIntegerv");memcpy(&glGetIntegerv,&fn,sizeof fn);
    GLint attrs=0;if(glGetIntegerv)glGetIntegerv(0x8869,&attrs);
    bool core=ver&&(strstr(ver,"OpenGL ES 3")||!strstr(ver,"OpenGL ES"));
    compact_supported=core&&!getenv("LEAF_FULL_VERTEX");
    glInvalidateFramebuffer=NULL;glDiscardFramebufferEXT=NULL;
    if(core){void *discard=proc("glInvalidateFramebuffer");memcpy(&glInvalidateFramebuffer,&discard,sizeof discard);}
    if(ext&&strstr(ext,"GL_EXT_discard_framebuffer")){void *discard=proc("glDiscardFramebufferEXT");memcpy(&glDiscardFramebufferEXT,&discard,sizeof discard);}
    r->authored_mobile=authored_mobile;
    if(authored_mobile&&glGetIntegerv)gpu_timers_init(r,proc,ext);
    bool angle=ext&&strstr(ext,"GL_ANGLE_instanced_arrays"),extended=ext&&strstr(ext,"GL_EXT_instanced_arrays");
    const char *suffix=core?"":angle?"ANGLE":extended?"EXT":NULL;
    glVertexAttribDivisor=NULL;glDrawArraysInstanced=NULL;glDrawElementsInstanced=NULL;
    if(suffix&&attrs>=13){
        char symbol[64];snprintf(symbol,sizeof symbol,"glVertexAttribDivisor%s",suffix);fn=proc(symbol);memcpy(&glVertexAttribDivisor,&fn,sizeof fn);
        snprintf(symbol,sizeof symbol,"glDrawArraysInstanced%s",suffix);fn=proc(symbol);memcpy(&glDrawArraysInstanced,&fn,sizeof fn);
        snprintf(symbol,sizeof symbol,"glDrawElementsInstanced%s",suffix);fn=proc(symbol);memcpy(&glDrawElementsInstanced,&fn,sizeof fn);
    }
    instance_attributes=glVertexAttribDivisor&&glDrawArraysInstanced&&glDrawElementsInstanced;
    r->instancing_supported=instance_attributes;

    char *fragment=shader_insert(scene_fs,"float fog_height",effect.glsl,surface.glsl);
    char *vert=shader_insert(scene_vs,"void main",vertex.glsl,"");
    /* The original vertex source uses a separated "void " / "main()" literal,
       adjacent C strings join before marker lookup. */
    if(!fragment||!vert){free(fragment);free(vert);return false;}
    if(authored_mobile){
        const char *decl="uniform float u_authored,u_linear_target";
        char *at=strstr(fragment,decl);
        if(at){
            const char *replacement="const float u_authored=1.;uniform float u_linear_target";
            size_t prefix=(size_t)(at-fragment);
            char *specialized=malloc(strlen(fragment)+strlen(replacement)+1);
            if(specialized){memcpy(specialized,fragment,prefix);strcpy(specialized+prefix,replacement);strcat(specialized,at+strlen(decl));free(fragment);fragment=specialized;}
        }
    }
    char *original_fragment=NULL;
    if(authored_mobile&&!getenv("LEAF_FULL_COMPOSITE")){
        char *fused=fused_shader(fragment);if(fused){original_fragment=fragment;fragment=fused;}
    }
    if(instance_attributes){
        const char *define="#define LEAF_INSTANCES 1\n";
        char *variant=malloc(strlen(define)+strlen(vert)+1);
        if(variant){strcpy(variant,define);strcat(variant,vert);r->scene_program=program(variant,fragment,false);free(variant);}
        if(!r->scene_program){instance_attributes=false;r->instancing_supported=false;}
    }
    if(!r->scene_program)r->scene_program=program(vert,fragment,false);
    if(!r->scene_program&&original_fragment){
        free(fragment);fragment=original_fragment;original_fragment=NULL;
        r->scene_program=program(vert,fragment,false);
    }
    free(original_fragment);
    if(authored_mobile&&r->scene_program&&!getenv("LEAF_UNIFIED_SHADER")){
        if(!getenv("LEAF_PROCEDURAL_NOISE"))r->terrain_lattice=terrain_lattice_create();
        r->terrain_program=terrain_specialization(vert,fragment,r->terrain_lattice!=0);
        if(!r->terrain_program)r->terrain_program=terrain_specialization(vert,fragment,false);
        if(r->terrain_program)r->terrain_lattice_location=glGetUniformLocation(r->terrain_program,"u_noise_lattice");
    }
    if(authored_mobile&&r->scene_program&&!getenv("LEAF_UNIFIED_SHADER")){
        r->opaque_program=object_specialization(vert,fragment,false,r->instancing_supported);
        r->outline_program=object_specialization(vert,fragment,true,r->instancing_supported);
        if(r->opaque_program){scene_locations_read(r->opaque_program,r->opaque_locs);display_locs(r->opaque_program,r->opaque_display);}
        if(r->outline_program){scene_locations_read(r->outline_program,r->outline_locs);display_locs(r->outline_program,r->outline_display);}
    }
    if(authored_mobile&&r->scene_program&&!getenv("LEAF_CANONICAL_FORWARD")&&(strstr(r->gpu_name,"Mali")||getenv("LEAF_ECO_SHADER"))){
        r->mobile_paint_texture=mobile_paint_create();
        if(r->mobile_paint_texture){
            r->mobile_forward_program=mobile_economy_specialization(vert,fragment,false,r->instancing_supported);
            r->mobile_terrain_program=mobile_economy_specialization(vert,fragment,true,false);
        }
        if(r->mobile_forward_program){scene_locations_read(r->mobile_forward_program,r->mobile_forward_locs);
            display_locs(r->mobile_forward_program,r->mobile_display_locs);r->mobile_paint_location=glGetUniformLocation(r->mobile_forward_program,"u_mobile_paint");}
        if(r->mobile_terrain_program){scene_locations_read(r->mobile_terrain_program,r->mobile_terrain_locs);
            display_locs(r->mobile_terrain_program,r->mobile_terrain_display);r->mobile_terrain_paint=glGetUniformLocation(r->mobile_terrain_program,"u_mobile_paint");}
    }
    free(fragment);free(vert);
    r->ui_program = program(ui_vs, ui_fs, true);
    char *sky=authored_mobile&&!getenv("LEAF_FULL_COMPOSITE")?fused_shader(sky_fs):NULL;
    r->sky_program=program(sky_far_vs,sky?sky:sky_fs,true);free(sky);
    if(!r->sky_program)r->sky_program=program(sky_far_vs,sky_fs,true);
    if (!r->scene_program || !r->ui_program || !r->sky_program){
        snprintf(compiled->error,sizeof compiled->error,"GPU shader compile or link failed");
        return false;
    }
    scene_locations_read(r->scene_program,r->scene_general_locations);
    if(r->terrain_program)scene_locations_read(r->terrain_program,r->scene_terrain_locations);
    scene_locations_select(r,r->scene_general_locations);
    display_locs(r->scene_program,r->fused_scene_locs);
    display_locs(r->sky_program,r->fused_sky_locs);
    if(r->terrain_program)display_locs(r->terrain_program,r->fused_terrain_locs);
    r->display_ready=r->fused_scene_locs[0]>=0&&r->fused_sky_locs[0]>=0&&(!r->terrain_program||r->fused_terrain_locs[0]>=0);
#define LOCATION(F, P, N) r->F = glGetUniformLocation(r->P, N)
    
    
    
    
    
    
    
    
    
    
    
    
    LOCATION(sky_saturation, sky_program, "u_saturation");
    
    
    
    
    
    LOCATION(sky_authored,sky_program,"u_authored");LOCATION(sky_linear,sky_program,"u_linear_target");
    LOCATION(sky_sun_color,sky_program,"u_sun_color");LOCATION(sky_horizon,sky_program,"u_horizon");LOCATION(sky_zenith,sky_program,"u_zenith");
    LOCATION(sky_clouds,sky_program,"u_clouds");LOCATION(sky_celestial,sky_program,"u_celestial");LOCATION(sky_source_exposure,sky_program,"u_source_exposure");
    LOCATION(sky_sun,sky_program,"u_sun");
    
    
    
    
    LOCATION(sky_blighter, sky_program, "u_blight");
    
    
    
    LOCATION(sky_moonlight, sky_program, "u_moonlight");
    
    
    
    
    
    
    
    
    
    
    
    
    LOCATION(sky_fog, sky_program, "u_fog");
    LOCATION(sky_time, sky_program, "u_time");
    LOCATION(sky_origin, sky_program, "u_origin");
    LOCATION(sky_forward, sky_program, "u_forward");
    LOCATION(sky_right, sky_program, "u_right");
    LOCATION(sky_up, sky_program, "u_up");
    LOCATION(sky_light, sky_program, "u_light");
    LOCATION(sky_quality, sky_program, "u_quality");
    LOCATION(sky_cloud, sky_program, "u_cloud");
    LOCATION(ui_size, ui_program, "u_size");
    LOCATION(ui_font, ui_program, "u_font");
#undef LOCATION
    glGenBuffers(1, &r->scene_vbo);
    glGenBuffers(3,r->stream_vbos);
    if(r->instancing_supported)glGenBuffers(3,r->instance_vbos);
    glGenBuffers(1, &r->ui_vbo);
    glGenBuffers(1, &r->screen_vbo);
    static const float sky_tri[] = {-1, -1, 3, -1, -1, 3};
    glBindBuffer(GL_ARRAY_BUFFER, r->screen_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof sky_tri, sky_tri, GL_STATIC_DRAW);
    shadow_init(r,proc,vertex.glsl);
    uint8_t *atlas = malloc(1024 * 1024);
    if (!atlas)
        return false;
    size_t pos = 0;
    for (size_t i = 0; i < sizeof leaf_font_rle / sizeof *leaf_font_rle; i += 2) {
        size_t n = leaf_font_rle[i];
        if (pos + n > 1024 * 1024) {
            free(atlas);
            return false;
        }
        memset(atlas + pos, leaf_font_rle[i + 1], n);
        pos += n;
    }
    for (int cell = 0; cell < 256; cell++) {
        int left = 64, right = -1;
        int x0 = (cell % 16) * 64, y0 = (cell / 16) * 64;
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++)
                if (atlas[(y0 + y) * 1024 + x0 + x] > 48) {
                    if (x < left)
                        left = x;
                    if (x > right)
                        right = x;
                }
        r->glyph_left[cell] = right < 0 ? 0 : left;
        r->glyph_width[cell] = right < 0 ? 16 : right - left + 1;
    }
    r->fog_density = r->saturation = 1;
    r->light_limit=LEAF_RENDER_LIGHTS;
    r->bloom_strength = .38f;
    r->photo_focus[0]=r->photo_focus[1]=.5f;
    r->aa_strength = .60f;
    glGenTextures(1, &r->font_texture);
    glBindTexture(GL_TEXTURE_2D, r->font_texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, 1024, 1024, 0, GL_ALPHA, GL_UNSIGNED_BYTE, atlas);
    free(atlas);
    /* Average atlas coverage at small window sizes, matching Leaf Lisp. */
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 0x2703);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}
unsigned renderer_custom_pipeline(Renderer *r,uint64_t key,LeafShaderSources sources,LeafShader *diagnostic){
    if(!r||!key)return 0;
    for(unsigned i=0;i<LEAF_CUSTOM_PIPELINES;i++)if(r->custom_pipelines[i].key==key)
        return r->custom_pipelines[i].program?i+1:0;
    unsigned slot=0;while(slot<LEAF_CUSTOM_PIPELINES&&r->custom_pipelines[slot].key)slot++;
    if(slot==LEAF_CUSTOM_PIPELINES)return 0;
    LeafCustomPipeline *p=&r->custom_pipelines[slot];p->key=key;
    LeafShader effect,surface,vertex;
    if(!leaf_shader_compile(sources.effect?sources.effect:leaf_default_effect_source(),&effect)||effect.stage!=LEAF_SHADER_EFFECT){
        if(diagnostic)*diagnostic=effect;return 0;
    }
    if(!leaf_shader_compile(sources.surface?sources.surface:"surface { rgb=vec3(red,green,blue); }",&surface)||surface.stage!=LEAF_SHADER_SURFACE){
        if(diagnostic)*diagnostic=surface;return 0;
    }
    if(!leaf_shader_compile(sources.vertex?sources.vertex:"vertex { offset=vec3(0,0,0); }",&vertex)||vertex.stage!=LEAF_SHADER_VERTEX){
        if(diagnostic)*diagnostic=vertex;return 0;
    }
    char *fragment=shader_insert(scene_fs,"float fog_height",effect.glsl,surface.glsl);
    char *vert=shader_insert(scene_vs,"void main",vertex.glsl,"");
    if(!fragment||!vert){free(fragment);free(vert);return 0;}
    /* Match the active mobile display path, otherwise output uses the same
       linear post-processing contract as other normal scene geometry. */
    if(r->display_ready){
        char *fused=fused_shader(fragment);
        if(!fused){free(fragment);free(vert);return 0;}
        free(fragment);fragment=fused;
    }
    p->program=program(vert,fragment,false);free(vert);free(fragment);
    if(!p->program)return 0;
    scene_locations_read(p->program,p->locs);display_locs(p->program,p->display);
    if(sources.vertex){
        char *shadow=shader_insert(shadow_vs,"void main",vertex.glsl,"");
        if(shadow){p->shadow=program(shadow,shadow_fs,false);free(shadow);}
        if(!p->shadow){glDeleteProgram(p->program);p->program=0;return 0;}
        p->shadow_vp=glGetUniformLocation(p->shadow,"u_vp");p->shadow_time=glGetUniformLocation(p->shadow,"u_time");
    }
    if(diagnostic)*diagnostic=surface;
    return slot+1;
}
const GpuMaterial *renderer_custom_texture_find(const Renderer *r,uint64_t key){
    if(!r||!key)return NULL;
    for(unsigned i=0;i<LEAF_CUSTOM_TEXTURES;i++)if(r->custom_textures[i].key==key)return &r->custom_textures[i].material;
    return NULL;
}
const GpuMaterial *renderer_custom_texture_upload(Renderer *r,uint64_t key,const uint8_t *a,const uint8_t *n,const uint8_t *o,unsigned width,unsigned height,float repeat,float strength){
    if(!r||!key||!width||!height||width>256||height>256)return NULL;
    const GpuMaterial *existing=renderer_custom_texture_find(r,key);if(existing)return existing;
    for(unsigned i=0;i<LEAF_CUSTOM_TEXTURES;i++)if(!r->custom_textures[i].key){
        LeafCustomTexture *t=&r->custom_textures[i];
        if(!gpu_material_upload(&t->material,a,n,o,width,height,repeat,strength))return NULL;
        t->key=key;t->material.triplanar=true;return &t->material;
    }
    return NULL;
}
static const LeafCustomPipeline *custom_program(const Renderer *r,GLuint id){
    for(unsigned i=0;i<LEAF_CUSTOM_PIPELINES;i++)if(id&&r->custom_pipelines[i].program==id)return &r->custom_pipelines[i];
    return NULL;
}
void renderer_destroy(Renderer *r) {
    for(unsigned i=0;i<LEAF_CUSTOM_PIPELINES;i++){
        if(r->custom_pipelines[i].program)glDeleteProgram(r->custom_pipelines[i].program);
        if(r->custom_pipelines[i].shadow)glDeleteProgram(r->custom_pipelines[i].shadow);
    }
    for(unsigned i=0;i<LEAF_CUSTOM_TEXTURES;i++)if(r->custom_textures[i].key)gpu_material_free(&r->custom_textures[i].material);
    if(r->gpu_timing&&glDeleteQueriesEXT)glDeleteQueriesEXT(16,&r->timer_queries[0][0]);
    glDeleteBuffers(1, &r->scene_vbo);
    glDeleteBuffers(3,r->stream_vbos);
    if(r->instance_vbos[0])glDeleteBuffers(3,r->instance_vbos);
    for(size_t i=0;i<r->rigid_count;i++){gpu_mesh_free(&r->rigid_cache[i].gpu);gpu_mesh_free(&r->rigid_cache[i].lod);free(r->rigid_cache[i].pending);free(r->rigid_cache[i].pending_lod);}
    free(r->rigid_cache);free(r->instances);free(r->compact_stream);
    glDeleteBuffers(1, &r->ui_vbo);
    glDeleteTextures(1, &r->font_texture);
    if(r->reference_paint_texture)glDeleteTextures(1,&r->reference_paint_texture);
    if(r->opaque_program)glDeleteProgram(r->opaque_program);if(r->outline_program)glDeleteProgram(r->outline_program);glDeleteProgram(r->scene_program);if(r->terrain_program)glDeleteProgram(r->terrain_program);if(r->terrain_lattice)glDeleteTextures(1,&r->terrain_lattice);if(r->mobile_forward_program)glDeleteProgram(r->mobile_forward_program);if(r->mobile_terrain_program)glDeleteProgram(r->mobile_terrain_program);if(r->mobile_paint_texture)glDeleteTextures(1,&r->mobile_paint_texture);
    glDeleteProgram(r->ui_program);
    glDeleteProgram(r->sky_program);
    glDeleteBuffers(1, &r->screen_vbo);
    shadow_free(r);
    target_free(&r->mobile_fbo,&r->mobile_texture,&r->mobile_depth);
    if(r->mobile_resolve_program)glDeleteProgram(r->mobile_resolve_program);
    target_free(&r->post_fbo, &r->post_texture, &r->post_depth);
    if (r->post_program)
        glDeleteProgram(r->post_program);
    if (r->bloom_program)
        glDeleteProgram(r->bloom_program);
    for (int i = 0; i < 4; i++)
        target_free(&r->bloom_fbo[i], &r->bloom_texture[i], NULL);
    free(r->commands);
    free(r->stream);
    free(r->ui);
    free(r->ui_uploaded);
    for(unsigned i=0;i<32;i++){if(r->ui_cache[i].vbo)glDeleteBuffers(1,&r->ui_cache[i].vbo);free(r->ui_cache[i].copy);}
    memset(r, 0, sizeof *r);
}
void renderer_clear_pigment(Renderer *r,bool blighted,Vec3 interest) {
    r->blighted=blighted;
    r->zone_count=0;
    r->pigment_interest=interest;
}
bool renderer_add_pigment(Renderer *r,float x,float z,float radius) {
    if(!r->blighted || !isfinite(x) || !isfinite(z) || !isfinite(radius) || radius<=0)
        return false;
    float gap=hypotf(x-r->pigment_interest.x,z-r->pigment_interest.z)-radius;
    if(!isfinite(gap)) return false;
    int at=0;
    while(at<r->zone_count && gap>=r->pigment_zones[at][3]) at++;
    if(at>=LEAF_PIGMENT_ZONES) return false;
    if(r->zone_count<LEAF_PIGMENT_ZONES) r->zone_count++;
    for(int i=r->zone_count-1;i>at;i--)
        memcpy(r->pigment_zones[i],r->pigment_zones[i-1],sizeof r->pigment_zones[i]);
    r->pigment_zones[at][0]=x;
    r->pigment_zones[at][1]=z;
    r->pigment_zones[at][2]=radius;
    r->pigment_zones[at][3]=gap;
    return true;
}
void renderer_clear_lights(Renderer *r, Vec3 interest, int graphics_profile) {
    r->light_interest=interest;
    r->light_count=0;
    r->light_limit=graphics_profile<=0?2:graphics_profile==1?4:LEAF_RENDER_LIGHTS;
}
bool renderer_add_light(Renderer *r,Vec3 position,float radius,Color pigment) {
    Vec3 from=vsub(position,r->light_interest);
    float d2=vdot(from,from);
    if (!isfinite(d2) || !isfinite(radius) || radius<=0 ||
        !isfinite(pigment.r) || !isfinite(pigment.g) || !isfinite(pigment.b) || !isfinite(pigment.a))
        return false;
    int at=0;
    while(at<r->light_count && d2>=r->point_lights[at].distance2) at++;
    if(at>=r->light_limit) return false;
    if(r->light_count<r->light_limit) r->light_count++;
    for(int i=r->light_count-1;i>at;i--) r->point_lights[i]=r->point_lights[i-1];
    r->point_lights[at]=(LeafPointLight){
        {position.x,position.y,position.z,clampf(radius,.10f,80.f)},
        {clampf(pigment.r,0,5.f),clampf(pigment.g,0,5.f),clampf(pigment.b,0,5.f),
         clampf(pigment.a,0,radius)},d2};
    return true;
}
static void scene_begin(Renderer *r, bool shadows);
static bool post_prepare(Renderer *r);
static void post_resolve(Renderer *r);
static bool shadow_profile(Renderer *r,int resolution) {
    if(!r->shadow_program||!r->shadow_fbo)return false;
    if(r->shadow_resolution==resolution)return true;
    GLuint fbo=0,texture=0,depth=0;
    if(!target_init(&fbo,&texture,&depth,resolution,resolution,GL_NEAREST))return false;
    target_free(&r->shadow_fbo,&r->shadow_texture,&r->shadow_depth);
    r->shadow_fbo=fbo;r->shadow_texture=texture;r->shadow_depth=depth;r->shadow_resolution=resolution;r->shadow_cache_valid=false;
    return true;
}
void renderer_set_atmosphere(Renderer *r,const LeafAtmosphere *a){
    r->source_atmosphere=a!=NULL;
    if(a){r->atmosphere=*a;r->sun_direction=a->sun_dir;}
}
void renderer_mobile_direct(Renderer *r,bool enabled){
    if(!r)return;r->mobile_direct=enabled;r->index_static=enabled;
    pack_static_enabled=enabled;
}
void renderer_begin(Renderer *r, int w, int h, Vec3 eye, Vec3 focus, Color fog, float time,
                    float light) {
    r->width = w;
    r->height = h;r->mobile_scaled=false;
    r->eye = eye;
    r->fog = r->source_atmosphere?r->atmosphere.fog:fog;
    r->linear_scene_active=false;
    r->time = time;
    r->light = light;
    r->draws=0;r->triangles=0;r->shadow_draws=0;r->shadow_triangles=0;
    r->scene_upload_bytes=0;r->scene_uploads=0;r->static_vertex_count=0;r->static_unique_count=0;
    pack_static_enabled=r->index_static;
    if(r->mobile_direct&&r->stream_vbos[0])r->stream_lane=(r->stream_lane+1)%3;
    float fov = r->fov > 0 && isfinite(r->fov) ? clampf(r->fov, .22f, 2.8f) : 57 * LEAF_PI / 180;
    float aspect = (float)(w > 0 ? w : 1) / (float)(h > 0 ? h : 1);
    r->forward = vunit(vsub(focus, eye));
    if (fabsf(r->forward.y) > .9999f)
        r->forward = vunit(vadd(r->forward, V3(0, 0, .015f)));
    r->right = vunit(vcross(r->forward, V3(0, 1, 0)));
    r->up = vcross(r->right, r->forward);
    r->ray_half_height = tanf(fov * .5f);
    r->ray_half_width = r->ray_half_height * aspect;
    r->vp =
        mat_mul(mat_perspective(fov, aspect, .12f, 800), mat_look_at(eye, vadd(eye, r->forward)));
    r->command_count = r->stream_count = 0;r->instance_count=0;r->rigid_instances=0;r->rigid_vertices=0;
    for(size_t i=0;i<r->rigid_count;i++)r->rigid_cache[i].count=r->rigid_cache[i].lod_count=0;
    r->lod_triangles_saved=0;r->scenery_triangles=r->scenery_culled=0;r->scenery_budget=leaf_mobile_scenery_budget(r->mobile_graphics_profile==0,r->mobile_pressure);
    r->frame_active = true;
    bool economical_shadow=r->low_end&&r->low_shadow&&light>.25f&&shadow_profile(r,r->mobile_direct?256:LOW_SHADOW_SIZE);
    if(!r->low_end)shadow_profile(r,SHADOW_SIZE);
    r->immediate=!r->mobile_direct&&((r->low_end&&!economical_shadow)||(!r->shadow_fbo&&!r->post_program));
    r->low_aa_active=false;
    if (r->immediate) {
        /* Keep immediate-mode geometry and a single native-size color/depth
           target; smooth only the scene, not the UI. */
        if(r->low_end&&r->low_aa&&r->aa_strength>0)r->low_aa_active=post_prepare(r);
        r->linear_scene_active=r->source_atmosphere&&r->low_aa_active&&r->low_illustration_grade&&r->grade.exposure>0;
        scene_begin(r, false);
        return;
    }
    /* Snap a player-centred light-space box, not a camera-oriented frustum.
       Rotating the view no longer moves the shadow texels across the ground. */
    const Vec3 sun = vlen(r->sun_direction)>.001f?r->sun_direction:V3(-.53f,.75f,.39f);
    Mat4 light_view = mat_look_at(sun, V3(0, 0, 0));
    Vec3 mid = V3(eye.x * .25f + focus.x * .75f, focus.y, eye.z * .25f + focus.z * .75f);
    const float half_span=r->shadow_extent>0?clampf(r->shadow_extent,4.f,64.f):r->low_end?(r->mobile_direct?24.f:24.f):37.f;
    const float half_depth = half_span<16.f?32.f:102.f;
    const float pixel=2.f*half_span/fmaxf(1,r->shadow_resolution);
    float x = mid.x * light_view.m[0] + mid.y * light_view.m[4] + mid.z * light_view.m[8];
    float y = mid.x * light_view.m[1] + mid.y * light_view.m[5] + mid.z * light_view.m[9];
    float z = mid.x * light_view.m[2] + mid.y * light_view.m[6] + mid.z * light_view.m[10];
    light_view.m[12] = -roundf(x / pixel) * pixel;
    light_view.m[13] = -roundf(y / pixel) * pixel;
    light_view.m[14] = -z;
    Mat4 light_proj = mat_identity();
    light_proj.m[0] = light_proj.m[5] = 1.f / half_span;
    light_proj.m[10] = -1.f / half_depth;
    r->shadow_vp = mat_mul(light_proj, light_view);
}
static void scene_bind_common(Renderer *r,GLuint program_id,bool shadows){
    int w=r->mobile_scaled?r->mobile_width:r->width,h=r->mobile_scaled?r->mobile_height:r->height;
    Vec3 eye=r->eye,sun=vlen(r->sun_direction)>.001f?r->sun_direction:V3(-.53f,.75f,.39f);
    Color fog=r->fog;float time=r->time,light=r->light;LeafAtmosphere a=r->atmosphere;
    glUseProgram(program_id);
    const LeafCustomPipeline *custom=custom_program(r,program_id);
    scene_locations_select(r,custom?custom->locs:program_id==r->mobile_terrain_program?r->mobile_terrain_locs:program_id==r->mobile_forward_program?r->mobile_forward_locs:program_id==r->terrain_program?r->scene_terrain_locations:program_id==r->opaque_program?r->opaque_locs:program_id==r->outline_program?r->outline_locs:r->scene_general_locations);
    r->scene_active_program=program_id;
    display_uniforms(r,custom?custom->display:program_id==r->mobile_terrain_program?r->mobile_terrain_display:program_id==r->mobile_forward_program?r->mobile_display_locs:program_id==r->terrain_program?r->fused_terrain_locs:program_id==r->opaque_program?r->opaque_display:program_id==r->outline_program?r->outline_display:r->fused_scene_locs);
    if(program_id==r->mobile_forward_program||program_id==r->mobile_terrain_program){glUniform1i(program_id==r->mobile_terrain_program?r->mobile_terrain_paint:r->mobile_paint_location,5);glActiveTexture(GL_TEXTURE0+5);glBindTexture(GL_TEXTURE_2D,r->mobile_paint_texture);glActiveTexture(GL_TEXTURE0);}
    if(program_id==r->terrain_program&&r->terrain_lattice&&r->terrain_lattice_location>=0){
        glUniform1i(r->terrain_lattice_location,5);glActiveTexture(GL_TEXTURE0+5);glBindTexture(GL_TEXTURE_2D,r->terrain_lattice);glActiveTexture(GL_TEXTURE0);
    }
    glUniform1i(r->scene_reference_paint,6);glUniform1f(r->scene_reference_available,r->reference_paint_texture?1.f:0.f);
    if(r->reference_paint_texture){glActiveTexture(GL_TEXTURE0+6);glBindTexture(GL_TEXTURE_2D,r->reference_paint_texture);glActiveTexture(GL_TEXTURE0);}
    glUniformMatrix4fv(r->scene_mvp, 1, 0, r->vp.m);
    glUniformMatrix4fv(r->scene_shadow_vp, 1, 0, r->shadow_vp.m);
    glUniform1f(r->scene_shadow_step, shadows?1.f/fmaxf(1,r->shadow_resolution):0.f);
    glUniform1i(r->scene_shadow, 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadows ? r->shadow_texture : r->font_texture);
    glActiveTexture(GL_TEXTURE0);
    glUniform3f(r->scene_eye, eye.x, eye.y, eye.z);
    glUniform3f(r->scene_sun,sun.x,sun.y,sun.z);
    glUniform1f(r->scene_authored,r->source_atmosphere?1:0);
    glUniform1f(r->scene_linear,r->linear_scene_active?1:0);
    glUniform1f(r->scene_source_density,a.density);
    glUniform1f(r->scene_source_exposure,r->grade.exposure>0?r->grade.exposure:1);
    glUniform3f(r->scene_sun_color,a.sun.r,a.sun.g,a.sun.b);glUniform3f(r->scene_ambient_color,a.ambient.r,a.ambient.g,a.ambient.b);glUniform4fv(r->scene_fog_layer,1,a.fog_layer);
    glUniform2f(r->scene_viewport, (float)w, (float)h);
    glUniform1f(r->scene_outline, 0);
    if(r->scene_instanced>=0)glUniform1f(r->scene_instanced,0);
    glUniform3f(r->scene_fog, fog.r, fog.g, fog.b);
    glUniform1f(r->scene_time, time);
    glUniform1f(r->scene_light, light);
    glUniform1f(r->scene_native_grade,r->grade.exposure>0&&(r->low_aa_active?r->low_illustration_grade:(!r->immediate&&!r->mobile_direct&&r->post_program))?1.f:0.f);
    glUniform1f(r->scene_moonlight,clampf(r->moonlight,0,1));
    glUniform1f(r->scene_blighter,r->blighted?1.f:0.f);
    glUniform1i(r->scene_zones,r->zone_count);
    if(r->zone_count) glUniform4fv(r->scene_zone_patches,r->zone_count,&r->pigment_zones[0][0]);
    int lights=r->low_end && r->light_count>2?2:r->light_count;
    glUniform1i(r->scene_lights,lights);
    if (lights) {
        float positions[LEAF_RENDER_LIGHTS][4], pigments[LEAF_RENDER_LIGHTS][4];
        for(int i=0;i<lights;i++) {
            memcpy(positions[i],r->point_lights[i].position_radius,sizeof positions[i]);
            memcpy(pigments[i],r->point_lights[i].pigment_core,sizeof pigments[i]);
        }
        glUniform4fv(r->scene_light_pos,lights,&positions[0][0]);
        glUniform4fv(r->scene_light_pigment,lights,&pigments[0][0]);
    }
    glUniform1f(r->scene_saturation, clampf(r->saturation, 0.f, 1.f));
    glUniform1f(r->scene_quality, r->low_end ? 0 : 1);
    glUniform1f(r->scene_haze, fmaxf(.05f, r->fog_density));
}
static void draw_scene_sky(Renderer *r,bool depth){
    Vec3 eye=r->eye;Color fog=r->fog;float time=r->time,light=r->light;
    if(depth){glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);}else glDisable(GL_DEPTH_TEST);
    glDepthMask(0);
    glUseProgram(r->sky_program);
    display_uniforms(r,r->fused_sky_locs);
    glUniform3f(r->sky_fog, fog.r, fog.g, fog.b);
    Vec3 sun=vlen(r->sun_direction)>.001f?r->sun_direction:V3(-.53f,.75f,.39f);
    glUniform3f(r->sky_sun,sun.x,sun.y,sun.z);
    LeafAtmosphere a=r->atmosphere;
    glUniform1f(r->sky_authored,r->source_atmosphere?1:0);
    glUniform1f(r->sky_linear,r->linear_scene_active?1:0);
    glUniform1f(r->sky_source_exposure,r->grade.exposure>0?r->grade.exposure:1);
    glUniform3f(r->sky_sun_color,a.sun.r,a.sun.g,a.sun.b);
    glUniform3f(r->sky_horizon,a.horizon.r,a.horizon.g,a.horizon.b);
    glUniform3f(r->sky_zenith,a.zenith.r,a.zenith.g,a.zenith.b);
    glUniform4fv(r->sky_clouds,1,a.clouds);glUniform2f(r->sky_celestial,a.moon_size,a.stars);
    glUniform1f(r->sky_time, time);
    glUniform1f(r->sky_light, light);
    glUniform1f(r->sky_moonlight,clampf(r->moonlight,0,1));
    glUniform1f(r->sky_blighter,r->blighted?1.f:0.f);
    glUniform1f(r->sky_saturation, clampf(r->saturation, 0.f, 1.f));
    glUniform3f(r->sky_origin, eye.x, eye.y, eye.z);
    glUniform3f(r->sky_forward, r->forward.x, r->forward.y, r->forward.z);
    Vec3 right = vmul(r->right, r->ray_half_width), up = vmul(r->up, r->ray_half_height);
    glUniform3f(r->sky_right, right.x, right.y, right.z);
    glUniform3f(r->sky_up, up.x, up.y, up.z);
    glUniform1f(r->sky_quality, r->low_end ? 0 : 1);
    glUniform1f(r->sky_cloud,clampf(r->cloud_amount,0,1));
    glBindBuffer(GL_ARRAY_BUFFER, r->screen_vbo);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(3);
    glDisableVertexAttribArray(4);
    glDisableVertexAttribArray(5);
    glDisableVertexAttribArray(6);
    glDisableVertexAttribArray(7);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);
    glDepthMask(1);
}
static void scene_begin(Renderer *r, bool shadows) {
    int w = r->mobile_scaled?r->mobile_width:r->width, h = r->mobile_scaled?r->mobile_height:r->height;
    Color fog = r->fog;
    glViewport(0, 0, w, h);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDepthMask(1);
    glClearColor(fog.r, fog.g, fog.b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    r->mobile_sky_deferred=r->mobile_direct&&!r->immediate&&!getenv("LEAF_EARLY_SKY");
    if(!r->mobile_sky_deferred)draw_scene_sky(r,false);
    r->scene_shadow_active=shadows;
    scene_bind_common(r,r->scene_program,shadows);
}
/* Mobile vertex ABI: exact positions and packed art/material, SNORM8
   normals, binary16 HDR color. 36 instead of 52 bytes; GLES3 core layout. */
typedef struct {Vec3 position;int8_t normal[4];uint16_t color[4];uint8_t surface[4],optics[4],art[4];} CompactVertex;
_Static_assert(sizeof(CompactVertex)==36,"Compact vertex layout");
static uint16_t color_half(float f){
    uint32_t u;memcpy(&u,&f,4);
    uint32_t sign=(u>>16)&0x8000u,ex=(u>>23)&255u,m=u&0x7fffffu;
    if(ex>=143)return (uint16_t)(sign|0x7bffu);
    if(ex<113){if(ex<103)return (uint16_t)sign;
        m|=0x800000u;unsigned shift=126-ex;return (uint16_t)(sign|((m+(1u<<(shift-1)))>>shift));}
    return (uint16_t)(sign+((ex-112u)<<10)+((m+0x1000u)>>13));
}
static void compact_vertices(CompactVertex *out,const Vertex *v,size_t count){
    for(size_t i=0;i<count;i++){
        CompactVertex *d=out+i;const Vertex *s=v+i;d->position=s->position;
        d->normal[0]=(int8_t)(clampf(s->normal.x,-1,1)*127.f);
        d->normal[1]=(int8_t)(clampf(s->normal.y,-1,1)*127.f);
        d->normal[2]=(int8_t)(clampf(s->normal.z,-1,1)*127.f);d->normal[3]=0;
        d->color[0]=color_half(s->color.r);d->color[1]=color_half(s->color.g);d->color[2]=color_half(s->color.b);d->color[3]=color_half(s->color.a);
        memcpy(d->surface,s->surface,4);memcpy(d->optics,s->optics,4);memcpy(d->art,s->art,4);
    }
}
static void gpu_upload_vertices(const Vertex *v,size_t n,bool *compact){
    CompactVertex *buffer=*compact?malloc(n*sizeof *buffer):NULL;
    if(buffer){compact_vertices(buffer,v,n);glBufferData(GL_ARRAY_BUFFER,n*sizeof *buffer,buffer,GL_STATIC_DRAW);free(buffer);}
    else{*compact=false;glBufferData(GL_ARRAY_BUFFER,n*sizeof(Vertex),v,GL_STATIC_DRAW);}
}
static void vertex_attributes(LeafDraw cmd,bool shadow){
    bool mapped=cmd.ibo&&!cmd.packed_indices;
    int stride=mapped?sizeof(LeafIndexedVertex):cmd.compact?sizeof(CompactVertex):sizeof(Vertex);
    glVertexAttribPointer(0,3,GL_FLOAT,0,stride,(void*)offsetof(Vertex,position));
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,cmd.compact?0x1400:GL_FLOAT,cmd.compact,stride,(void*)(cmd.compact?offsetof(CompactVertex,normal):offsetof(Vertex,normal)));
    glEnableVertexAttribArray(7);glVertexAttribPointer(7,4,GL_UNSIGNED_BYTE,1,stride,(void*)(cmd.compact?offsetof(CompactVertex,art):offsetof(Vertex,art)));
    if(!shadow){
        glEnableVertexAttribArray(2);glVertexAttribPointer(2,4,cmd.compact?0x140B:GL_FLOAT,0,stride,(void*)(cmd.compact?offsetof(CompactVertex,color):offsetof(Vertex,color)));
        glEnableVertexAttribArray(3);glVertexAttribPointer(3,4,GL_UNSIGNED_BYTE,1,stride,(void*)(cmd.compact?offsetof(CompactVertex,surface):offsetof(Vertex,surface)));
        glEnableVertexAttribArray(4);glVertexAttribPointer(4,4,GL_UNSIGNED_BYTE,1,stride,(void*)(cmd.compact?offsetof(CompactVertex,optics):offsetof(Vertex,optics)));
    }
}
static uint64_t gpu_mesh_revision;
bool gpu_mesh_upload(GpuMesh *m,const Mesh *src){
    if(!m||!src||src->failed||src->count>2147483647u)return false;
    if(!m->id)glGenBuffers(1,&m->id);
    if(!m->id)return false;
    glBindBuffer(GL_ARRAY_BUFFER,m->id);
    LeafPackedMesh p={0};
    m->compact=pack_static_enabled&&compact_supported;
    bool indexed=pack_static_enabled&&src->count>=96&&leaf_mesh_pack(src,&p)&&
        p.vertex_count*sizeof(Vertex)+p.index_count*(p.vertex_count<=65536?2:4)<src->count*sizeof(Vertex)&&
        (p.vertex_count<=65536||supports_uint_indices);
    if(indexed){
        if(!m->index)glGenBuffers(1,&m->index);
        if(!m->index)indexed=false;
    }
    if(indexed){
        gpu_upload_vertices(p.vertices,p.vertex_count,&m->compact);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m->index);
        if(p.vertex_count<=65536){
            uint16_t *shorts=malloc(p.index_count*2);
            if(shorts){for(size_t i=0;i<p.index_count;i++)shorts[i]=(uint16_t)p.indices[i];
                glBufferData(GL_ELEMENT_ARRAY_BUFFER,p.index_count*2,shorts,GL_STATIC_DRAW);free(shorts);m->index_type=GL_UNSIGNED_SHORT;}
            else if(supports_uint_indices){glBufferData(GL_ELEMENT_ARRAY_BUFFER,p.index_count*4,p.indices,GL_STATIC_DRAW);m->index_type=GL_UNSIGNED_INT;}
            else indexed=false;
        }else{glBufferData(GL_ELEMENT_ARRAY_BUFFER,p.index_count*4,p.indices,GL_STATIC_DRAW);m->index_type=GL_UNSIGNED_INT;}
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);
    }
    if(!indexed){
        if(m->index)glDeleteBuffers(1,&m->index);m->index=m->index_type=0;
        glBindBuffer(GL_ARRAY_BUFFER,m->id);
        gpu_upload_vertices(src->v,src->count,&m->compact);
    }
    m->count=(int)src->count;m->unique_count=indexed?p.vertex_count:src->count;
    m->revision=++gpu_mesh_revision;
    if(src->count){
        m->minimum=m->maximum=src->v[0].position;
        for(size_t i=1;i<src->count;i++){
            Vec3 p=src->v[i].position;
            m->minimum=V3(fminf(m->minimum.x,p.x),fminf(m->minimum.y,p.y),fminf(m->minimum.z,p.z));
            m->maximum=V3(fmaxf(m->maximum.x,p.x),fmaxf(m->maximum.y,p.y),fmaxf(m->maximum.z,p.z));
        }
    }
    m->upload_bytes=m->unique_count*(m->compact?sizeof(CompactVertex):sizeof(Vertex))+(indexed?src->count*(m->index_type==GL_UNSIGNED_SHORT?2:4):0);
    leaf_mesh_pack_free(&p);return true;
}
void gpu_mesh_free(GpuMesh *m){
    if(m->id)glDeleteBuffers(1,&m->id);if(m->index)glDeleteBuffers(1,&m->index);*m=(GpuMesh){0};
}
void gpu_cluster_free(GpuCluster *c){
    if(!c)return;
    for(size_t i=0;i<c->count;i++){gpu_mesh_free(c->tiles+i);if(c->lod_tiles)gpu_mesh_free(c->lod_tiles+i);}
    free(c->lod_tiles);free(c->tiles);*c=(GpuCluster){0};
}
bool gpu_cluster_upload(GpuCluster *cluster,const Mesh *src,float cell_size){
    if(!cluster||!src||src->failed||src->count%3||cell_size<1.f)return false;
    if(!src->count){gpu_cluster_free(cluster);return true;}
    enum{SLOTS=512,MAX_TILES=192};
    struct Cell {int x,z;size_t count,start,write;unsigned tile;bool used;} cells[SLOTS]={0};
    unsigned slots[MAX_TILES];size_t count=0,n=src->count/3;
    uint16_t *ids=malloc(n*sizeof *ids);
    Vertex *ordered=malloc(src->count*sizeof *ordered);
    if(!ids||!ordered){free(ids);free(ordered);return false;}
    bool ok=true;
    for(size_t i=0;i<n;i++){
        const Vertex *v=src->v+3*i;
        float cx=(v[0].position.x+v[1].position.x+v[2].position.x)/3.f;
        float cz=(v[0].position.z+v[1].position.z+v[2].position.z)/3.f;
        if(!isfinite(cx)||!isfinite(cz)){ok=false;break;}
        int x=(int)floorf(cx/cell_size),z=(int)floorf(cz/cell_size);
        unsigned k=((uint32_t)x*UINT32_C(0x9e3779b1)^(uint32_t)z*UINT32_C(0x85ebca6b))&(SLOTS-1);
        while(cells[k].used&&(cells[k].x!=x||cells[k].z!=z))k=(k+1)&(SLOTS-1);
        if(!cells[k].used){
            if(count==MAX_TILES){ok=false;break;}
            cells[k].used=true;cells[k].x=x;cells[k].z=z;cells[k].tile=(unsigned)count;slots[count++]=k;
        }
        ids[i]=(uint16_t)k;cells[k].count+=3;
    }
    GpuCluster out={0};
    if(ok){
        size_t offset=0;for(size_t i=0;i<count;i++){struct Cell *c=cells+slots[i];c->start=c->write=offset;offset+=c->count;}
        for(size_t i=0;i<n;i++){struct Cell *c=cells+ids[i];memcpy(ordered+c->write,src->v+3*i,3*sizeof(Vertex));c->write+=3;}
        out.tiles=calloc(count,sizeof *out.tiles);out.count=count;if(!out.tiles)ok=false;
        if(ok&&pack_static_enabled){out.lod_tiles=calloc(count,sizeof *out.lod_tiles);out.lod_cell=.12f;}
        if(ok)for(size_t i=0;i<count;i++){
            struct Cell *c=cells+slots[i];Mesh view={.v=ordered+c->start,.count=c->count,.capacity=c->count};
            if(!gpu_mesh_upload(out.tiles+i,&view)){ok=false;break;}
            if(out.lod_tiles&&view.count>=1800){Mesh reduced={0};
                if(leaf_mesh_cluster(&view,out.lod_cell,&reduced)&&reduced.count<view.count*4/5)
                    gpu_mesh_upload(out.lod_tiles+i,&reduced);
                mesh_free(&reduced);
            }
        }
    }
    free(ids);free(ordered);
    if(!ok){if(out.tiles)gpu_cluster_free(&out);return false;}
    gpu_cluster_free(cluster);*cluster=out;return true;
}
void gpu_indexed_free(GpuIndexedMesh *m) {
    if(m->vertex)glDeleteBuffers(1,&m->vertex);
    if(m->index)glDeleteBuffers(1,&m->index);
    *m=(GpuIndexedMesh){0};
}
bool gpu_indexed_upload(GpuIndexedMesh *out,const LeafIndexedMesh *src){
    if(!out||!src||src->vertex_count>65536||src->index_count>2147483647u||
        !indexed_valid(src))return false;
    uint16_t *indices=malloc(src->index_count*sizeof *indices);
    if(!indices)return false;
    for(size_t i=0;i<src->index_count;i++)indices[i]=(uint16_t)src->indices[i];
    GpuIndexedMesh m={0};glGenBuffers(1,&m.vertex);glGenBuffers(1,&m.index);
    if(!m.vertex||!m.index){free(indices);gpu_indexed_free(&m);return false;}
    glBindBuffer(GL_ARRAY_BUFFER,m.vertex);
    glBufferData(GL_ARRAY_BUFFER,src->vertex_count*sizeof *src->vertices,src->vertices,GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.index);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,src->index_count*sizeof *indices,indices,GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);free(indices);
    m.count=(int)src->index_count;gpu_indexed_free(out);*out=m;return true;
}
void gpu_material_free(GpuMaterial *m){
    if(!m)return;
    glDeleteTextures(3,m->maps);*m=(GpuMaterial){0};
}
bool gpu_material_upload(GpuMaterial *out,const uint8_t *albedo,const uint8_t *normal,
                        const uint8_t *orm,unsigned w,unsigned h,float repeat,float strength){
    if(!out||!albedo||!normal||!orm||!w||!h||w>4096||h>4096||(w&(w-1))||(h&(h-1))||
       !isfinite(repeat)||repeat<=0||!isfinite(strength)||strength<0)return false;
    GpuMaterial m={.repeat=repeat,.normal_strength=strength};
    const uint8_t *data[]={albedo,normal,orm};
    glGenTextures(3,m.maps);glActiveTexture(GL_TEXTURE0);
    for(int i=0;i<3;i++){
        if(!m.maps[i]){gpu_material_free(&m);return false;}
        glBindTexture(GL_TEXTURE_2D,m.maps[i]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,data[i]);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,0x2703);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    }
    gpu_material_free(out);*out=m;return true;
}
static void draw_geometry(LeafDraw cmd){
    if(cmd.ibo){
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,cmd.ibo);
        if(cmd.instance_count)glDrawElementsInstanced(GL_TRIANGLES,cmd.count,cmd.index_type?cmd.index_type:GL_UNSIGNED_SHORT,0,(GLsizei)cmd.instance_count);
        else glDrawElements(GL_TRIANGLES,cmd.count,cmd.index_type?cmd.index_type:GL_UNSIGNED_SHORT,0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);
    }else if(cmd.instance_count)glDrawArraysInstanced(GL_TRIANGLES,cmd.first,cmd.count,(GLsizei)cmd.instance_count);
    else glDrawArrays(GL_TRIANGLES,cmd.first,cmd.count);
}
static void scene_draw_mode(Renderer *r, LeafDraw cmd,int mode) {
    const GLuint vbo = cmd.vbo;
    const int n = cmd.count;
    const bool water = cmd.flags & DRAW_WATER, terrain = cmd.flags & DRAW_TERRAIN;
    const bool blend = water || (cmd.flags & DRAW_EFFECT);
    if (!n||(cmd.flags&DRAW_SHADOW_ONLY))
        return;
    bool mapped=cmd.material.maps[0]&&(cmd.material.triplanar||(cmd.ibo&&!cmd.packed_indices));
    bool ink=!terrain&&!water&&!blend&&(!r->low_end||(cmd.flags&DRAW_ILLUSTRATED));
    if(mode==2&&!ink)return;
    const LeafCustomPipeline *custom=cmd.custom_pipeline&&cmd.custom_pipeline<=LEAF_CUSTOM_PIPELINES?&r->custom_pipelines[cmd.custom_pipeline-1]:NULL;
    if(custom&&!custom->program)custom=NULL;
    GLuint selected=custom?custom->program:mode==2&&!mapped&&r->outline_program?r->outline_program:
        r->mobile_fast_active&&mode==1&&!blend&&!mapped?(terrain?r->mobile_terrain_program:r->mobile_forward_program):
        mode==1&&!mapped&&!terrain&&r->opaque_program?r->opaque_program:
        terrain&&r->terrain_program?r->terrain_program:r->scene_program;
    if(r->scene_active_program!=selected)scene_bind_common(r,selected,r->scene_shadow_active);
    bool screen_glow=r->display_fused&&(cmd.flags&DRAW_ADDITIVE);
    if(r->display_ready)glUniform1f(custom?custom->display[6]:selected==r->mobile_terrain_program?r->mobile_terrain_display[6]:selected==r->mobile_forward_program?r->mobile_display_locs[6]:selected==r->terrain_program?r->fused_terrain_locs[6]:selected==r->opaque_program?r->opaque_display[6]:selected==r->outline_program?r->outline_display[6]:r->fused_scene_locs[6],screen_glow?1:0);
    glUniform1f(r->scene_water, water ? 1 : 0);
    glUniform1f(r->scene_terrain, terrain ? 1 : 0);
    glUniform4fv(r->scene_season,1,r->season_weights);
    glUniform1f(r->scene_fx,cmd.flags&DRAW_ATLAS_PARTICLE?8:cmd.flags&DRAW_FLAT_GLOW?7:cmd.flags&DRAW_VORTEX?6:cmd.flags&DRAW_SPELL_VOLUME?5:cmd.flags&DRAW_SHELL?4:cmd.flags&DRAW_CONTACT?3:cmd.flags&DRAW_ADDITIVE?2:blend&&!water?1:0);
    if (blend) {
        glEnable(GL_BLEND);
        if(screen_glow)glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_COLOR);
        else glBlendFunc(GL_SRC_ALPHA,cmd.flags&DRAW_ADDITIVE?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(0);
    } else {
        glDisable(GL_BLEND);
        glDepthMask(1);
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glUniform1f(r->scene_mapped,mapped?(cmd.material.triplanar?2:1):0);
    glUniform1i(r->scene_albedo,2);glUniform1i(r->scene_normal_map,3);glUniform1i(r->scene_orm,4);
    if(cmd.flags&DRAW_ATLAS_PARTICLE){
        glActiveTexture(GL_TEXTURE0+2);glBindTexture(GL_TEXTURE_2D,r->font_texture);glActiveTexture(GL_TEXTURE0);
    }
    if(mapped){
        glUniform1f(r->scene_map_repeat,cmd.material.repeat);
        glUniform1f(r->scene_normal_strength,cmd.material.normal_strength);
        for(int i=0;i<3;i++){
            glActiveTexture(GL_TEXTURE0+2+i);glBindTexture(GL_TEXTURE_2D,cmd.material.maps[i]);
        }
        glActiveTexture(GL_TEXTURE0);
    }
    GLsizei stride=cmd.ibo&&!cmd.packed_indices?sizeof(LeafIndexedVertex):sizeof(Vertex);
    if(cmd.ibo&&!cmd.packed_indices){
        glEnableVertexAttribArray(5);glEnableVertexAttribArray(6);
        glVertexAttribPointer(5,2,GL_FLOAT,0,stride,(void*)offsetof(LeafIndexedVertex,uv));
        glVertexAttribPointer(6,4,GL_FLOAT,0,stride,(void*)offsetof(LeafIndexedVertex,tangent));
    }else{glDisableVertexAttribArray(5);glDisableVertexAttribArray(6);}
    glEnableVertexAttribArray(0);vertex_attributes(cmd,false);
    if(cmd.instance_count){
        glUniform1f(r->scene_instanced,1);
        glBindBuffer(GL_ARRAY_BUFFER,r->instance_vbos[r->stream_lane]);
        size_t offset=(size_t)cmd.instance_first*sizeof(LeafRigidInstance);
        for(unsigned k=0;k<5;k++){glEnableVertexAttribArray(8+k);glVertexAttribDivisor(8+k,1);
            glVertexAttribPointer(8+k,4,GL_FLOAT,0,sizeof(LeafRigidInstance),(void*)(offset+16*k));}
    }else if(r->scene_instanced>=0)glUniform1f(r->scene_instanced,0);

    /* Front-face culling leaves only the inflated silhouette beyond the
       real object. Terrain, decal/water and transparent VFX skip this pass. */
    if (mode!=1&&ink) {
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
        float ink_width=cmd.flags&DRAW_HERO?2.4f:cmd.flags&DRAW_CHARACTER?2.1f:1.65f;
        /* Scale line width with the actual raster, not the native HUD.
           Preserve the same apparent thickness after the scene is upscaled. */
        float raster_height=(float)(r->mobile_scaled?r->mobile_height:r->height);
        float ratio=raster_height/(float)r->height;
        glUniform1f(r->scene_outline,clampf(r->height/540.f,.75f,2.0f)*ink_width*ratio);
        draw_geometry(cmd);
        glUniform1f(r->scene_outline, 0);
        glCullFace(GL_BACK);
        glDisable(GL_CULL_FACE);
        r->draws++;
        r->triangles += (n/3)*(cmd.instance_count?cmd.instance_count:1);
    }
    if(mode!=2){draw_geometry(cmd);r->draws++;r->triangles+=(n/3)*(cmd.instance_count?cmd.instance_count:1);}
    if(cmd.instance_count){for(unsigned k=0;k<5;k++){glVertexAttribDivisor(8+k,0);glDisableVertexAttribArray(8+k);}glUniform1f(r->scene_instanced,0);}
    glDepthMask(1);
}
static void scene_draw(Renderer *r,LeafDraw cmd){scene_draw_mode(r,cmd,0);}
static void *frame_grow(void *ptr, size_t *cap, size_t used, size_t elem, size_t limit) {
    if (used > limit)
        return NULL;
    if (used <= *cap)
        return ptr;
    size_t next = *cap ? *cap : 64;
    while (next < used)
        next *= 2;
    if (next > limit) next = limit;
    void *out = realloc(ptr, next * elem);
    if (out)
        *cap = next;
    return out;
}
static void scene_flush(Renderer *r, bool quality);
static void fallback_immediate(Renderer *r) {
    if (!r->immediate) {
        scene_flush(r, false);
        r->immediate = true;
    }
}
static void queue_command(Renderer *r, LeafDraw cmd) {
    if (!r->frame_active || cmd.count <= 0) return;
    if (r->immediate) {
        scene_draw(r, cmd);
        return;
    }
    LeafDraw *commands = frame_grow(r->commands, &r->command_capacity, r->command_count + 1,
                                    sizeof *commands, FRAME_COMMAND_LIMIT);
    if (!commands) {
        fallback_immediate(r);
        scene_draw(r, cmd);
        return;
    }
    r->commands = commands;
    commands[r->command_count++] = cmd;
}
static bool rigid_submit(Renderer *r,const Mesh *source,Transform transform,Color tint,const char *surface,float emission,float retention,unsigned flags){
    if(!r||!r->mobile_direct||!r->instancing_supported||!r->instance_vbos[0]||r->immediate||
       !source||!source->count||(surface&&strlen(surface)>=24))return false;
    const char *key=surface?surface:"";
    uint8_t e=packed_byte(emission),k=packed_byte(retention);
    LeafRigidCache *cache=NULL;
    for(size_t i=0;i<r->rigid_count;i++){
        LeafRigidCache *c=&r->rigid_cache[i];
        if(c->source==source&&c->emission==e&&c->retention==k&&c->flags==flags&&!strcmp(c->surface,key)){cache=c;break;}
    }
    if(!cache){
        if(r->rigid_count>=512)return false;
        LeafRigidCache *p=frame_grow(r->rigid_cache,&r->rigid_capacity,r->rigid_count+1,sizeof *p,512);
        if(!p)return false;r->rigid_cache=p;cache=p+r->rigid_count;*cache=(LeafRigidCache){0};
        Mesh local={0};
        if(!mesh_append_vertices(&local,source->v,source->count))return false;
        if(surface){
            const LeafSurface *preset=leaf_surface_preset(surface);
            if(!preset){mesh_free(&local);return false;}
            LeafSurface material=*preset;material.emission=e/255.f;
            mesh_surface_range(&local,0,&material,false);mesh_retain_color(&local,0,k/255.f);
        }else if(flags&DRAW_HERO)for(size_t i=0;i<local.count;i++)
            if(local.v[i].art[2]!=188&&local.v[i].art[2]!=184)local.v[i].art[0]=230;
        bool ok=gpu_mesh_upload(&cache->gpu,&local);
        if(ok&&local.count>=1200){
            Vec3 size=vsub(cache->gpu.maximum,cache->gpu.minimum);
            cache->lod_cell=.065f*fmaxf(size.x,fmaxf(size.y,size.z));
            Mesh reduced={0};
            if(cache->lod_cell>0&&leaf_mesh_cluster(&local,cache->lod_cell,&reduced)&&reduced.count<local.count*4/5)
                gpu_mesh_upload(&cache->lod,&reduced);
            mesh_free(&reduced);
        }
        mesh_free(&local);if(!ok)return false;
        cache->source=source;cache->emission=e;cache->retention=k;cache->flags=flags;strcpy(cache->surface,key);r->rigid_count++;
    }
    /* Project the conservative cell-diagonal displacement into the raster.
       Do not simplify close-ups or high/ultra profiles. */
    float scale=fmaxf(fabsf(transform.scale.x),fmaxf(fabsf(transform.scale.y),fabsf(transform.scale.z)));
    Vec3 half=vmul(vsub(cache->gpu.maximum,cache->gpu.minimum),.5f);
    Vec3 local_center=vmul(vadd(cache->gpu.maximum,cache->gpu.minimum),.5f);
    float depth=vdot(vsub(transform.translation,r->eye),r->forward)-scale*(vlen(half)+vlen(local_center));
    float error=1.732051f*cache->lod_cell*scale*r->height/(2.f*fmaxf(.01f,r->ray_half_height)*fmaxf(.1f,depth));
    if(cache->lod.id&&r->mobile_graphics_profile<=1&&!getenv("LEAF_NO_LOD")&&error<=4.5f+(float)r->mobile_pressure*.65f){
        LeafRigidInstance *p=frame_grow(cache->pending_lod,&cache->lod_capacity,cache->lod_count+1,sizeof *p,8192);
        if(p){cache->pending_lod=p;p[cache->lod_count++]=(LeafRigidInstance){transform_matrix(transform),tint};
            r->lod_triangles_saved+=(cache->gpu.count-cache->lod.count)/3;return true;}
    }
    LeafRigidInstance *p=frame_grow(cache->pending,&cache->capacity,cache->count+1,sizeof *p,8192);
    if(!p)return false;cache->pending=p;
    p[cache->count++]=(LeafRigidInstance){transform_matrix(transform),tint};
    return true;
}
bool renderer_rigid_submit(Renderer *r,const Mesh *source,Transform t,Color tint,const char *surface,float emission,float retention){
    return rigid_submit(r,source,t,tint,surface,emission,retention,DRAW_ILLUSTRATED);
}
bool renderer_rigid_prepainted(Renderer *r,const Mesh *source,Transform t,Color tint,unsigned style){
    unsigned flags=style==0?0:style==1?DRAW_ILLUSTRATED:style==2?DRAW_ILLUSTRATED|DRAW_CHARACTER:DRAW_ILLUSTRATED|DRAW_CHARACTER|DRAW_HERO;
    return rigid_submit(r,source,t,tint,NULL,0,0,flags);
}
void renderer_rigid_commit(Renderer *r){
    if(!r||!r->mobile_direct||!r->instancing_supported)return;
    for(size_t i=0;i<r->rigid_count;i++){
        LeafRigidCache *c=&r->rigid_cache[i];
        for(int lod=0;lod<2;lod++){
            size_t n=lod?c->lod_count:c->count;if(!n)continue;
            GpuMesh *gpu=lod?&c->lod:&c->gpu;
            LeafRigidInstance *p=frame_grow(r->instances,&r->instance_capacity,r->instance_count+n,sizeof *p,65536);
            if(!p)continue;r->instances=p;
            memcpy(p+r->instance_count,lod?c->pending_lod:c->pending,n*sizeof *p);
            queue_command(r,(LeafDraw){.vbo=gpu->id,.count=gpu->count,.flags=c->flags,
               .ibo=gpu->index,.index_type=gpu->index_type,.packed_indices=gpu->index!=0,.compact=gpu->compact,
               .instance_first=(unsigned)r->instance_count,.instance_count=(unsigned)n});
            r->instance_count+=n;r->rigid_instances+=n;r->rigid_vertices+=n*(size_t)gpu->count;
        }
        c->count=c->lod_count=0;
    }
}
void renderer_indexed(Renderer *r,const GpuIndexedMesh *m,const GpuMaterial *mat){
    if(m&&m->vertex&&m->index){
        LeafDraw cmd={.vbo=m->vertex,.count=m->count,.ibo=m->index};
        if(mat)cmd.material=*mat;
        queue_command(r,cmd);
    }
}
static void queue_material_stream(Renderer *r, const Mesh *m, unsigned flags,unsigned custom_pipeline,const GpuMaterial *material) {
    if (!r->frame_active || m->failed || !m->count || m->count > 2147483647u)
        return;
    if(getenv("LEAF_TRACE_RENDER"))fprintf(stderr,"stream %u %zu\n",flags,m->count);
    if (!r->immediate) {
        Vertex *v = NULL;
        if (r->command_count < FRAME_COMMAND_LIMIT &&
            m->count <= FRAME_VERTEX_LIMIT - r->stream_count)
            v = frame_grow(r->stream, &r->stream_capacity, r->stream_count + m->count, sizeof *v,
                           FRAME_VERTEX_LIMIT);
        if (v) {
            /* Add the command first: if its allocation fails, flush the
               prior submissions, then use the original mesh directly. */
            LeafDraw *commands = frame_grow(r->commands, &r->command_capacity, r->command_count + 1,
                                            sizeof *commands, FRAME_COMMAND_LIMIT);
            r->stream = v;
            if (commands) {
                r->commands = commands;
                memcpy(v + r->stream_count, m->v, m->count * sizeof *v);
                LeafDraw cmd={.vbo=r->mobile_direct&&r->stream_vbos[0]?r->stream_vbos[r->stream_lane]:r->scene_vbo,.first=(int)r->stream_count,.count=(int)m->count,.flags=flags,.custom_pipeline=custom_pipeline};
                if(material)cmd.material=*material;queue_command(r,cmd);
                r->stream_count += m->count;
                return;
            }
        }
        fallback_immediate(r);
    }
    glBindBuffer(GL_ARRAY_BUFFER, r->scene_vbo);
    glBufferData(GL_ARRAY_BUFFER,m->count*sizeof(Vertex),m->v,GL_STREAM_DRAW);
    r->scene_upload_bytes+=m->count*sizeof(Vertex);r->scene_uploads++;
    LeafDraw cmd={.vbo=r->scene_vbo,.count=(int)m->count,.flags=flags,.custom_pipeline=custom_pipeline};
    if(material)cmd.material=*material;queue_command(r,cmd);
}
static void queue_stream(Renderer *r,const Mesh *m,unsigned flags){queue_material_stream(r,m,flags,0,NULL);}
void renderer_custom_mesh(Renderer *r,const Mesh *m,unsigned pipeline,const GpuMaterial *material,LeafCustomBlend blend){
    if(!r||!m)return;
    unsigned flags=blend==LEAF_CUSTOM_GLOW?DRAW_EFFECT|DRAW_ADDITIVE:blend==LEAF_CUSTOM_ALPHA?DRAW_EFFECT:0;
    queue_material_stream(r,m,flags,pipeline,material);
}
static bool gpu_bounds_visible(const Renderer *r,const GpuMesh *m){
    Vec3 center=vmul(vadd(m->minimum,m->maximum),.5f),half=vmul(vsub(m->maximum,m->minimum),.5f);
    /* Padding covers authored vegetation displacement/water motion. */
    half=vadd(half,V3(1,1,1));Vec3 relative=vsub(center,r->eye);
    Vec3 planes[]={r->forward,vadd(vmul(r->forward,r->ray_half_width),r->right),
      vsub(vmul(r->forward,r->ray_half_width),r->right),
      vadd(vmul(r->forward,r->ray_half_height),r->up),
      vsub(vmul(r->forward,r->ray_half_height),r->up)};
    for(unsigned i=0;i<5;i++){
        Vec3 n=planes[i];float extent=fabsf(n.x)*half.x+fabsf(n.y)*half.y+fabsf(n.z)*half.z;
        if(vdot(n,relative)+extent<-.12f)return false;
    }
    return true;
}
static void queue_static(Renderer *r,const GpuMesh *m,unsigned flags){
    if(!m||m->count<=0)return;
    /* Terrain/water behind the frustum cannot cast a near object shadow. */
    if(r->mobile_direct&&(flags&(DRAW_TERRAIN|DRAW_WATER))&&!gpu_bounds_visible(r,m))return;
    r->static_vertex_count+=(size_t)m->count;r->static_unique_count+=m->unique_count?m->unique_count:(size_t)m->count;
    queue_command(r,(LeafDraw){.vbo=m->id,.count=m->count,.flags=flags,.ibo=m->index,.index_type=m->index_type,.packed_indices=m->index!=0,.compact=m->compact,.static_revision=m->revision,.minimum=m->minimum,.maximum=m->maximum});
}
void renderer_cluster(Renderer *r,const GpuCluster *cluster,bool ink){
    if(!r||!cluster)return;
    /* Each tile owns an exact AABB. Frustum-culled tiles remain eligible
       for the sunlight map, so objects outside the camera still cast shadows. */
    for(size_t i=0;i<cluster->count;i++){
        const GpuMesh *m=cluster->tiles+i;if(!m->count)continue;
        unsigned flags=ink?DRAW_ILLUSTRATED:0;
        if(!gpu_bounds_visible(r,m)){
            flags|=DRAW_SHADOW_ONLY;
            if(!r->shadow_fbo)continue;
        }else{
            if(cluster->lod_tiles&&cluster->lod_tiles[i].id&&r->mobile_direct&&r->mobile_graphics_profile<=1&&!getenv("LEAF_NO_LOD")){
                Vec3 center=vmul(vadd(m->minimum,m->maximum),.5f),half=vmul(vsub(m->maximum,m->minimum),.5f);
                float depth=vdot(vsub(center,r->eye),r->forward)-fabsf(r->forward.x)*half.x-fabsf(r->forward.y)*half.y-fabsf(r->forward.z)*half.z;
                float px=1.732051f*cluster->lod_cell*r->height/(2.f*fmaxf(.01f,r->ray_half_height)*fmaxf(.1f,depth));
                if(px<=3.f){r->lod_triangles_saved+=(m->count-cluster->lod_tiles[i].count)/3;m=cluster->lod_tiles+i;}
            }
            r->static_vertex_count+=(size_t)m->count;r->static_unique_count+=m->unique_count;
        }
        queue_command(r,(LeafDraw){.vbo=m->id,.count=m->count,.flags=flags,.ibo=m->index,.index_type=m->index_type,.packed_indices=m->index!=0,.compact=m->compact,.static_revision=m->revision,.minimum=m->minimum,.maximum=m->maximum});
    }
}
void renderer_scenery_chunk(Renderer *r,const GpuMesh *m,const GpuMesh *coarse,bool important){
    if(!r||!m||!m->count||!gpu_bounds_visible(r,m))return;
    unsigned tris=(unsigned)m->count/3;
    if(r->mobile_direct&&r->low_end&&r->scenery_triangles+tris>r->scenery_budget){
        if(coarse&&coarse->id&&coarse->count<m->count){r->lod_triangles_saved+=(m->count-coarse->count)/3;m=coarse;tris=(unsigned)m->count/3;}
        if(!important&&r->scenery_triangles+tris>r->scenery_budget){r->scenery_culled++;r->lod_triangles_saved+=tris;return;}
    }
    r->scenery_triangles+=tris;queue_static(r,m,0);
}
void renderer_draw(Renderer *r,const GpuMesh *m,bool water){queue_static(r,m,water?DRAW_WATER:0);}
void renderer_inked_mesh(Renderer *r,const GpuMesh *m){queue_static(r,m,m->count<=330000?DRAW_ILLUSTRATED:0);}
void renderer_terrain(Renderer *r,const GpuMesh *m){queue_static(r,m,DRAW_TERRAIN);}
void renderer_dynamic(Renderer *r, const Mesh *m, bool water) {
    queue_stream(r, m, water ? DRAW_WATER : 0);
}
void renderer_illustrated(Renderer *r,const Mesh *m){queue_stream(r,m,DRAW_ILLUSTRATED);}
void renderer_character_ink(Renderer *r,const Mesh *m,bool hero){
    queue_stream(r,m,DRAW_ILLUSTRATED|DRAW_CHARACTER|(hero?DRAW_HERO:0));
}
void renderer_effects(Renderer *r, const Mesh *m) {
    queue_stream(r, m, DRAW_EFFECT);
}
void renderer_ground_shadow_static(Renderer *r,const GpuMesh *m){queue_static(r,m,DRAW_EFFECT|DRAW_CONTACT);}
void renderer_ground_shadow(Renderer *r,const Mesh *m) {
    queue_stream(r,m,DRAW_EFFECT|DRAW_CONTACT);
}
void renderer_magic_glow(Renderer *r,const Mesh *m) {
    queue_stream(r,m,DRAW_EFFECT|DRAW_ADDITIVE);
}
void renderer_shell(Renderer *r,const Mesh *m){queue_stream(r,m,DRAW_EFFECT|DRAW_ADDITIVE|DRAW_SHELL);}
void renderer_spell_volume(Renderer *r,const Mesh *m){queue_stream(r,m,DRAW_EFFECT|DRAW_SPELL_VOLUME);}
void renderer_vortex(Renderer *r,const Mesh *m){queue_stream(r,m,DRAW_EFFECT|DRAW_VORTEX);}
void renderer_flat_glow(Renderer *r,const Mesh *m){queue_stream(r,m,DRAW_EFFECT|DRAW_ADDITIVE|DRAW_FLAT_GLOW);}
void renderer_atlas_particles(Renderer *r,const Mesh *m){queue_stream(r,m,DRAW_EFFECT|DRAW_ADDITIVE|DRAW_ATLAS_PARTICLE);}
static bool mobile_shadow_caster(const LeafDraw *cmd){
    return cmd->static_revision&&!(cmd->flags&(DRAW_WATER|DRAW_EFFECT|DRAW_TERRAIN));
}
static bool shadow_box_visible(const Renderer *r,const LeafDraw *c){
    Vec3 mid=vmul(vadd(c->minimum,c->maximum),.5f),half=vadd(vmul(vsub(c->maximum,c->minimum),.5f),V3(1,1,1));
    const float *m=r->shadow_vp.m;
    for(unsigned i=0;i<3;i++){
        float p=m[i]*mid.x+m[4+i]*mid.y+m[8+i]*mid.z+m[12+i];
        float e=fabsf(m[i])*half.x+fabsf(m[4+i])*half.y+fabsf(m[8+i])*half.z;
        if(p-e>1.f||p+e< -1.f)return false;
    }
    return true;
}
static bool shadow_need_update(Renderer *r){
    if(!r->mobile_direct||!r->low_end){r->shadow_cache_valid=false;return true;}
    uint64_t sig=UINT64_C(1469598103934665603);
    for(size_t i=0;i<r->command_count;i++){LeafDraw *c=&r->commands[i];if(mobile_shadow_caster(c)){
        sig=(sig^c->static_revision)*UINT64_C(1099511628211);sig=(sig^(c->flags&~DRAW_SHADOW_ONLY))*UINT64_C(1099511628211);
    }}
    bool same=r->shadow_cache_valid&&r->shadow_signature==sig&&r->shadow_cache_age<(r->mobile_pressure?120:60);
    /* Reuse the actual prior light-space matrix with its texture; update
       when a two-texel shift or significant light rotation is visible. */
    if(same)for(unsigned i=0;i<16;i++){
        float tolerance=(i==12||i==13)?16.f/r->shadow_resolution:.006f;
        if(fabsf(r->shadow_vp.m[i]-r->cached_shadow_vp.m[i])>tolerance){same=false;break;}
    }
    if(same){r->shadow_vp=r->cached_shadow_vp;r->shadow_cache_age++;r->shadow_reuses++;return false;}
    r->cached_shadow_vp=r->shadow_vp;r->shadow_signature=sig;r->shadow_cache_age=0;r->shadow_cache_valid=true;return true;
}
static void draw_shadow_pass(Renderer *r) {
    glBindFramebuffer(GL_FRAMEBUFFER, r->shadow_fbo);
    glViewport(0,0,r->shadow_resolution,r->shadow_resolution);
    glDepthMask(1);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(r->shadow_program);
    glUniformMatrix4fv(r->shadow_vp_location, 1, 0, r->shadow_vp.m);
    glUniform1f(r->shadow_time,r->time);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(3);
    glDisableVertexAttribArray(4);
    glDisableVertexAttribArray(5);
    glDisableVertexAttribArray(6);
    glDisableVertexAttribArray(7);
    int budget=r->low_end?(r->mobile_direct?(r->mobile_pressure>=1?30000:50000):LOW_SHADOW_TRIANGLE_BUDGET):2147483647;
    GLuint shadow_active=r->shadow_program;
    int passes=r->low_end?4:1;
    for(int pass=0;pass<passes;pass++)for(size_t i=0;i<r->command_count;i++){
        LeafDraw cmd=r->commands[i];
        if(cmd.flags&(DRAW_WATER|DRAW_EFFECT))continue;
        if(r->mobile_direct&&r->low_end&&(!mobile_shadow_caster(&cmd)||!shadow_box_visible(r,&cmd)))continue;
        int tier=cmd.flags&DRAW_CHARACTER?0:cmd.flags&DRAW_ILLUSTRATED?1:cmd.flags&DRAW_TERRAIN?3:2;
        if(r->low_end&&tier!=pass)continue;
        int triangles=(cmd.count/3)*(cmd.instance_count?cmd.instance_count:1);
        if(cmd.instance_count&&r->shadow_instanced<0)continue;
        if(triangles>budget)continue;
        const LeafCustomPipeline *custom=cmd.custom_pipeline&&cmd.custom_pipeline<=LEAF_CUSTOM_PIPELINES?&r->custom_pipelines[cmd.custom_pipeline-1]:NULL;
        GLuint selected=custom&&custom->shadow?custom->shadow:r->shadow_program;
        if(shadow_active!=selected){
            glUseProgram(selected);shadow_active=selected;
            glUniformMatrix4fv(selected==r->shadow_program?r->shadow_vp_location:custom->shadow_vp,1,0,r->shadow_vp.m);
            glUniform1f(selected==r->shadow_program?r->shadow_time:custom->shadow_time,r->time);
        }
        budget-=triangles;
        glBindBuffer(GL_ARRAY_BUFFER,cmd.vbo);
        vertex_attributes(cmd,true);
        if(selected==r->shadow_program&&r->shadow_instanced>=0)glUniform1f(r->shadow_instanced,cmd.instance_count?1:0);
        if(cmd.instance_count){
            glBindBuffer(GL_ARRAY_BUFFER,r->instance_vbos[r->stream_lane]);
            size_t offset=(size_t)cmd.instance_first*sizeof(LeafRigidInstance);
            for(unsigned k=0;k<4;k++){glEnableVertexAttribArray(8+k);glVertexAttribDivisor(8+k,1);glVertexAttribPointer(8+k,4,GL_FLOAT,0,sizeof(LeafRigidInstance),(void*)(offset+16*k));}
        }
        draw_geometry(cmd);
        if(cmd.instance_count)for(unsigned k=0;k<4;k++){glVertexAttribDivisor(8+k,0);glDisableVertexAttribArray(8+k);}
        r->draws++;r->triangles+=triangles;r->shadow_draws++;r->shadow_triangles+=triangles;
    }
    discard_transient_depth(r);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
static bool post_prepare(Renderer *r) {
    if (!r->post_program)
        return false;
    unsigned tier=r->mobile_direct?r->mobile_resolution_tier:0;
    if(tier>2)tier=2;
    int width=(r->width*(8-(int)tier)+7)/8,height=(r->height*(8-(int)tier)+7)/8;
    if (width != r->post_width || height != r->post_height) {
        /* Keep memory predictable: very large resolutions use the direct path.
           Incomplete targets also fall back without failing renderer startup. */
        r->post_width = width;
        r->post_height = height;
        target_free(&r->post_fbo, &r->post_texture, &r->post_depth);
        for (int i = 0; i < 4; i++)
            target_free(&r->bloom_fbo[i], &r->bloom_texture[i], NULL);
        r->post_hdr=false;
        if (r->width > 0 && r->height > 0 && r->width <= (r->low_end?2560:3840) && r->height <= (r->low_end?1600:2160)){
            /* GLES3/desktop renderable half float preserves authored emissive values.
               Low-end and mobile paths retain bounded RGBA8 bandwidth. */
            const char *version=(const char*)glGetString(0x1F02);
            const bool modern=version&&(strstr(version,"OpenGL ES 3")||!strncmp(version,"3.",2)||!strncmp(version,"4.",2));
            if(modern&&!r->low_end&&!r->mobile_direct&&r->source_atmosphere)
                r->post_hdr=target_init_format(&r->post_fbo,&r->post_texture,&r->post_depth,width,height,GL_LINEAR,true);
            if(!r->post_hdr)target_init(&r->post_fbo,&r->post_texture,&r->post_depth,width,height,GL_LINEAR);
        }
    }
    if (!r->post_fbo)
        return false;
    glBindFramebuffer(GL_FRAMEBUFFER, r->post_fbo);
    return true;
}
static void screen_triangle(Renderer *r) {
    glBindBuffer(GL_ARRAY_BUFFER, r->screen_vbo);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(3);
    glDisableVertexAttribArray(4);
    glDisableVertexAttribArray(5);
    glDisableVertexAttribArray(6);
    glDisableVertexAttribArray(7);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    r->draws++;
}
static void bloom_draw(Renderer*r,int dest,GLuint source,int w,int h,float extract,float dx,float dy){
    glViewport(0,0,w,h);glBindFramebuffer(GL_FRAMEBUFFER,r->bloom_fbo[dest]);glBindTexture(GL_TEXTURE_2D,source);
    glUniform1f(r->bloom_extract,extract);glUniform2f(r->bloom_axis,dx,dy);screen_triangle(r);
}
static bool bloom_pass(Renderer *r) {
    if(r->bloom_strength<=0.f||!r->bloom_program)return false;
    bool exact=r->linear_scene_active&&!r->mobile_direct&&!r->low_end;
    if(exact!=r->bloom_source_exact){
        for(int i=0;i<4;i++)target_free(&r->bloom_fbo[i],&r->bloom_texture[i],NULL);
        r->bloom_source_exact=exact;
    }
    int w=exact?r->post_width/2:(r->post_width+3)/4,h=exact?r->post_height/2:(r->post_height+3)/4;
    int fw=r->post_width/4,fh=r->post_height/4;
    if(w<1)w=1;if(h<1)h=1;if(fw<1)fw=1;if(fh<1)fh=1;
    for(int i=0;i<(exact?4:2);i++)if(!r->bloom_fbo[i]){
        int tw=i<2?w:fw,th=i<2?h:fh;
        bool ok=r->post_hdr&&target_init_format(&r->bloom_fbo[i],&r->bloom_texture[i],NULL,tw,th,GL_LINEAR,true);
        if(!ok)ok=target_init(&r->bloom_fbo[i],&r->bloom_texture[i],NULL,tw,th,GL_LINEAR);
        if(!ok){for(int j=0;j<4;j++)target_free(&r->bloom_fbo[j],&r->bloom_texture[j],NULL);glDeleteProgram(r->bloom_program);r->bloom_program=0;return false;}
    }
    glUseProgram(r->bloom_program);glUniform1i(r->bloom_source,0);glUniform1f(r->bloom_linear,r->linear_scene_active?1:0);glActiveTexture(GL_TEXTURE0);
    if(exact){
        /* Original bright extraction, separable near blur and separable far blur. */
        bloom_draw(r,0,r->post_texture,w,h,1,0,0);
        bloom_draw(r,1,r->bloom_texture[0],w,h,0,1.f/w,0);
        bloom_draw(r,0,r->bloom_texture[1],w,h,0,0,1.f/h);
        bloom_draw(r,2,r->bloom_texture[0],fw,fh,0,0,0);
        for(int pass=0;pass<2;pass++){
            bloom_draw(r,3,r->bloom_texture[2],fw,fh,0,1.5f/fw,0);
            bloom_draw(r,2,r->bloom_texture[3],fw,fh,0,0,1.5f/fh);
        }
    }else{
        bloom_draw(r,0,r->post_texture,w,h,1,1.f/w,0);
        bloom_draw(r,1,r->bloom_texture[0],w,h,0,0,1.f/h);
    }
    return true;
}
static void post_resolve(Renderer *r) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDepthMask(0);
    bool glow = (!r->low_aa_active||r->mobile_direct) && bloom_pass(r);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, r->width, r->height);
    glUseProgram(r->post_program);
    glUniform1i(r->post_color, 0);
    glUniform1f(r->post_linear,r->linear_scene_active?1:0);
    glUniform1i(r->post_bloom, 1);glUniform1i(r->post_bloom_far,2);
    glUniform1f(r->post_bloom_far_weight,glow&&r->bloom_source_exact?1.3f:0.f);
    glUniform1f(r->post_bloom_strength, glow ? clampf(r->bloom_strength, 0, 1.1f) : 0.f);
    glUniform2f(r->post_scene_texel, 1.f / r->post_width, 1.f / r->post_height);
    glUniform1f(r->post_aa_strength, clampf(r->aa_strength, 0, 1));
    glUniform1f(r->post_aa_only,r->low_aa_active&&!r->low_illustration_grade?1.f:0.f);
    glUniform1f(r->post_light, r->light);
    glUniform1f(r->post_moonlight,clampf(r->moonlight,0,1));
    GLfloat art[]={r->moon_time,r->source_flash,r->time,0};glUniform4fv(r->post_source_art,1,art);glUniform2f(r->post_source_viewport,(float)r->width,(float)r->height);
    const LeafColorGrade *g=&r->grade;
    const GLfloat grade[]={clampf(g->exposure,0,3.f),clampf(g->contrast,0,2.f),
                            clampf(g->saturation,0,2.f),clampf(g->vignette,0,1.f)};
    const GLfloat shadow[]={g->shadow_tint.r,g->shadow_tint.g,g->shadow_tint.b,
                             clampf(g->shadow_tint.a,0,1.f)};
    const GLfloat highlight[]={g->highlight_tint.r,g->highlight_tint.g,g->highlight_tint.b,
                                clampf(g->highlight_tint.a,0,1.f)};
    glUniform4fv(r->post_grade,1,grade);
    Color pt=r->photo_tint.a?r->photo_tint:RGB(1,1,1);
    glUniform3f(r->post_photo_tint,pt.r,pt.g,pt.b);
    glUniform2f(r->post_photo_effect,r->photo_radial,r->photo_aberration);
    glUniform2f(r->post_focus,r->photo_focus[0],r->photo_focus[1]);glUniform4fv(r->post_shock,1,r->photo_shock);
    glUniform4fv(r->post_ink_shadow,1,shadow);
    glUniform4fv(r->post_ink_highlight,1,highlight);
    glUniform1f(r->post_grain,clampf(g->grain,0,.08f));
    glUniform1f(r->post_saturation, clampf(r->saturation, 0.f, 1.f));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, glow ? r->bloom_texture[r->bloom_source_exact?0:1] : r->post_texture);
    glActiveTexture(GL_TEXTURE0+2);glBindTexture(GL_TEXTURE_2D,glow&&r->bloom_source_exact?r->bloom_texture[2]:r->post_texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->post_texture);
    screen_triangle(r);
    glDepthMask(1);
}
static bool mobile_target(Renderer *r){
    if(!r->mobile_direct||!r->mobile_resolution_tier||!r->mobile_resolve_program)return false;
    unsigned tier=r->mobile_resolution_tier>2?2:r->mobile_resolution_tier;
    int w=(r->width*(8-(int)tier)+7)/8,h=(r->height*(8-(int)tier)+7)/8;
    if(w!=r->mobile_width||h!=r->mobile_height){
        target_free(&r->mobile_fbo,&r->mobile_texture,&r->mobile_depth);
        r->mobile_width=w;r->mobile_height=h;
        target_init(&r->mobile_fbo,&r->mobile_texture,&r->mobile_depth,w,h,GL_LINEAR);
    }
    if(!r->mobile_fbo)return false;
    glBindFramebuffer(GL_FRAMEBUFFER,r->mobile_fbo);return true;
}
static void mobile_resolve(Renderer *r){
    glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,r->width,r->height);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDepthMask(0);
    glUseProgram(r->mobile_resolve_program);glUniform1i(r->mobile_color,0);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,r->mobile_texture);
    screen_triangle(r);glDepthMask(1);
}
static void scene_flush(Renderer *r, bool quality) {
    if(r->instance_count){glBindBuffer(GL_ARRAY_BUFFER,r->instance_vbos[r->stream_lane]);glBufferData(GL_ARRAY_BUFFER,r->instance_count*sizeof(LeafRigidInstance),r->instances,GL_STREAM_DRAW);r->scene_upload_bytes+=r->instance_count*sizeof(LeafRigidInstance);r->scene_uploads++;}
    if (r->stream_count) {
        glBindBuffer(GL_ARRAY_BUFFER,r->mobile_direct&&r->stream_vbos[0]?r->stream_vbos[r->stream_lane]:r->scene_vbo);
        bool use_compact=r->mobile_direct&&compact_supported;
        if(use_compact){
            void *buf=frame_grow(r->compact_stream,&r->compact_capacity,r->stream_count,sizeof(CompactVertex),FRAME_VERTEX_LIMIT);
            if(buf){r->compact_stream=buf;compact_vertices(buf,r->stream,r->stream_count);
                glBufferData(GL_ARRAY_BUFFER,r->stream_count*sizeof(CompactVertex),buf,GL_STREAM_DRAW);
                GLuint stream_id=r->stream_vbos[0]?r->stream_vbos[r->stream_lane]:r->scene_vbo;
                for(size_t i=0;i<r->command_count;i++)if(r->commands[i].vbo==stream_id)r->commands[i].compact=true;
            }else use_compact=false;
        }
        if(!use_compact)glBufferData(GL_ARRAY_BUFFER,r->stream_count*sizeof(Vertex),r->stream,GL_STREAM_DRAW);
        r->scene_upload_bytes+=r->stream_count*(use_compact?sizeof(CompactVertex):sizeof(Vertex));r->scene_uploads++;
    }
    bool shadows = quality && r->shadow_fbo && r->light > .25f && (!r->low_end||r->low_shadow);
    if (shadows&&shadow_need_update(r)){gpu_phase_begin(r,GPU_SHADOW);draw_shadow_pass(r);gpu_phase_end(r);}
    r->display_fused=quality&&r->mobile_direct&&r->mobile_graphics_profile<=1&&r->display_allowed&&r->display_ready&&r->source_atmosphere;
    
    bool graded=quality&&!r->display_fused&&(!r->low_end||r->low_aa||r->low_illustration_grade)&&post_prepare(r);
    r->low_aa_active=graded&&r->low_end;
    r->linear_scene_active=r->source_atmosphere&&(graded||r->display_fused)&&r->grade.exposure>0&&(!r->low_end||r->low_illustration_grade);
    r->mobile_fast_active=r->display_fused&&r->linear_scene_active&&r->low_end&&r->mobile_forward_program&&r->mobile_terrain_program&&(r->mobile_shader_mode||getenv("LEAF_ECO_SHADER"));
    if(graded&&r->mobile_direct){
        r->mobile_width=r->post_width;r->mobile_height=r->post_height;
        r->mobile_scaled=r->post_width!=r->width||r->post_height!=r->height;
    }else r->mobile_scaled=quality&&mobile_target(r);
    gpu_phase_begin(r,GPU_SOLID);scene_begin(r,shadows);
    /* Render depth-writing objects before translucent water and spell effects. */
    if(r->mobile_direct){
        for(unsigned phase=0;phase<3;phase++)for(size_t i=0;i<r->command_count;i++){
            LeafDraw cmd=r->commands[i];if(cmd.flags&(DRAW_WATER|DRAW_EFFECT))continue;
            unsigned group=cmd.flags&DRAW_TERRAIN?2:cmd.flags&(DRAW_ILLUSTRATED|DRAW_CHARACTER)?0:1;
            if(group==phase)scene_draw_mode(r,cmd,getenv("LEAF_LEGACY_INK")?0:1);
        }
        if(!getenv("LEAF_LEGACY_INK"))for(size_t i=0;i<r->command_count;i++)scene_draw_mode(r,r->commands[i],2);
        if(r->mobile_sky_deferred){draw_scene_sky(r,true);r->scene_active_program=0;}
        gpu_phase_end(r);gpu_phase_begin(r,GPU_FX);
        for(size_t i=0;i<r->command_count;i++)if(r->commands[i].flags&(DRAW_WATER|DRAW_EFFECT))scene_draw(r,r->commands[i]);
    }else for(int blend=0;blend<2;blend++)for(size_t i=0;i<r->command_count;i++)
        if(!!(r->commands[i].flags&(DRAW_WATER|DRAW_EFFECT))==blend)scene_draw(r,r->commands[i]);
    if(graded||r->mobile_scaled)discard_transient_depth(r);
    if(graded)post_resolve(r);
    if(r->mobile_scaled&&!graded)mobile_resolve(r);
    gpu_phase_end(r);
    r->low_aa_active=false;r->linear_scene_active=false;r->display_fused=false;
}
void renderer_ui_begin(Renderer *r) {
    r->ui_count = 0; r->ui_failed=false;r->ui_run_count=0;r->ui_run_start=0;
    if (!r->frame_active)
        return;
    r->frame_active = false;
    if (!r->immediate)
        scene_flush(r,true);
    else if(r->low_aa_active){post_resolve(r);r->low_aa_active=false;r->linear_scene_active=false;}
}
void renderer_ui_checkpoint(Renderer *r,unsigned key){
    if(!r||!r->mobile_direct||key>=32||r->ui_run_count>=31||r->ui_count<=r->ui_run_start)return;
    for(unsigned i=0;i<r->ui_run_count;i++)if(r->ui_runs[i].key==key)return;
    r->ui_runs[r->ui_run_count++]=(LeafUiRun){key,r->ui_run_start,r->ui_count-r->ui_run_start};
    r->ui_run_start=r->ui_count;
}
/* Allocate a full primitive atomically; failed grows cannot leave a partial triangle. */
bool renderer_ui_append(Renderer *r,const UiVertex *vertices,size_t count){
    if(!r||(!vertices&&count)||count>300000||r->ui_count>300000-count){if(r)r->ui_failed=true;return false;}
    size_t need=r->ui_count+count;
    if(need>r->ui_cap){
        size_t cap=r->ui_cap?r->ui_cap:8192;
        while(cap<need&&cap<300000){cap*=2;if(cap>300000)cap=300000;}
        UiVertex *p=realloc(r->ui,cap*sizeof *p);
        if(!p){r->ui_failed=true;return false;}r->ui=p;r->ui_cap=cap;
    }
    if(count)memcpy(r->ui+r->ui_count,vertices,count*sizeof *vertices);
    r->ui_count=need;return true;
}
static void ui_tri(Renderer *r,UiVertex a,UiVertex b,UiVertex c){
    const UiVertex vertices[]={a,b,c};renderer_ui_append(r,vertices,3);
}
static void ui_quad(Renderer *r, float x, float y, float w, float h, float u, float v, float u2,
                    float v2, Color c) {
    UiVertex a = {x, y, u, v, c}, b = {x + w, y, u2, v, c}, d = {x, y + h, u, v2, c},
             e = {x + w, y + h, u2, v2, c};
    const UiVertex quad[]={a,b,d,b,e,d};
    renderer_ui_append(r,quad,6);
}
static const float solid_u = 992.0f / 1024, solid_v = 352.0f / 1024;
void ui_rect(Renderer *r, float x, float y, float w, float h, Color c) {
    ui_quad(r, x, y, w, h, solid_u, solid_v, solid_u, solid_v, c);
}
void ui_gradient(Renderer *r, float x, float y, float w, float h, Color a, Color b, Color c,
                 Color d) {
    UiVertex v0 = {x, y, solid_u, solid_v, a}, v1 = {x + w, y, solid_u, solid_v, b},
             v2 = {x, y + h, solid_u, solid_v, c}, v3 = {x + w, y + h, solid_u, solid_v, d};
    ui_tri(r, v0, v1, v2);
    ui_tri(r, v1, v3, v2);
}
void ui_round(Renderer *r, float x, float y, float w, float h, float q, Color c) {
    q = fminf(q, fminf(w, h) * .5f);
    UiVertex center = {x + w * .5f, y + h * .5f, solid_u, solid_v, c};
    UiVertex last = {0}, first = {0};
    for (int j = 0; j < 4; j++) {
        float cx = x + (j == 0 || j == 1 ? w - q : q), cy = y + (j == 1 || j == 2 ? h - q : q);
        for (int i = 0; i <= 6; i++) {
            float a = -LEAF_PI * .5f + j * LEAF_PI * .5f + i * LEAF_PI / 12;
            UiVertex p = {cx + q * cosf(a), cy + q * sinf(a), solid_u, solid_v, c};
            if (!j && !i)
                first = p;
            else
                ui_tri(r, center, last, p);
            last = p;
        }
    }
    ui_tri(r, center, last, first);
}
void ui_solid_triangle(Renderer *r, float x1, float y1, float x2, float y2, float x3, float y3,
                       Color c) {
    ui_tri(r, (UiVertex){x1, y1, solid_u, solid_v, c}, (UiVertex){x2, y2, solid_u, solid_v, c},
           (UiVertex){x3, y3, solid_u, solid_v, c});
}
void ui_stroke(Renderer *r, float x1, float y1, float x2, float y2, float w, Color c) {
    float len = hypotf(x2 - x1, y2 - y1);
    if (len < .0001f)
        return;
    float dx = -(y2 - y1) * w * .5f / len, dy = (x2 - x1) * w * .5f / len;
    ui_solid_triangle(r, x1 + dx, y1 + dy, x1 - dx, y1 - dy, x2 + dx, y2 + dy, c);
    ui_solid_triangle(r, x1 - dx, y1 - dy, x2 - dx, y2 - dy, x2 + dx, y2 + dy, c);
}
static unsigned codepoint(const unsigned char **s) {
    unsigned c = *(*s)++;
    if (c < 128)
        return c;
    if ((c & 224) == 192 && **s) {
        unsigned b = *(*s)++;
        return ((c & 31) << 6) | (b & 63);
    }
    if ((c & 240) == 224 && (*s)[0] && (*s)[1]) {
        unsigned b = *(*s)++, d = *(*s)++;
        return ((c & 15) << 12) | ((b & 63) << 6) | (d & 63);
    }
    return '?';
}
static float text_run(Renderer *r, float x, float y, float size, const char *text, Color c,
                      bool mono, bool draw, bool handwriting, bool storybook) {
    float start = x;
    bool display = handwriting || (!storybook && !mono && size >= 26);
    static const uint16_t extra[] = {0xc1, 0xc0, 0xc2, 0xc3, 0xc9, 0xca,   0xcd,   0xd3,
                                     0xd4, 0xd5, 0xda, 0xdc, 0xc7, 0xe1,   0xe0,   0xe2,
                                     0xe3, 0xe9, 0xea, 0xed, 0xf3, 0xf4,   0xf5,   0xfa,
                                     0xfc, 0xe7, 0xba, 0xaa, 0xb0, 0x2019, 0x201c, 0x201d};
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        unsigned ch = codepoint(&p);
        if (ch == '\n') {
            y += size * 1.15f;
            x = start;
            continue;
        }
        int index = ch >= 32 && ch <= 126 ? (int)ch - 32 : 31, row = display ? 6 : 0;
        for (unsigned j = 0; j < sizeof extra / sizeof *extra; j++)
            if (ch == extra[j]) {
                index = j;
                row = display ? 14 : 12;
                break;
            }
        int cell = (row + index / 16) * 16 + index % 16;
        float advance = (mono || storybook) ? size * .75f
                        : ch == ' ' ? size * .30f
                                    : size * (r->glyph_width[cell] + 5) / 64.f;
        if (ch != ' ' && draw) {
            float u = (index % 16) / 16.f, v = (row + index / 16) / 16.f;
            float left = (mono || storybook) ? -.125f : -r->glyph_left[cell] / 64.f;
            ui_quad(r, x + size * left, y, size, size, u, v, u + 1.f / 16, v + 1.f / 16, c);
        }
        x += advance;
    }
    return x - start;
}
void ui_text(Renderer *r, float x, float y, float size, const char *text, Color c) {
    text_run(r, x, y, size, text, c, false, true, false, false);
}
void ui_text_handwriting(Renderer *r, float x, float y, float size, const char *text, Color c) {
    text_run(r, x, y, size, text, c, false, true, true, false);
}
float ui_handwriting_width(Renderer *r, float size, const char *text) {
    return text_run(r, 0, 0, size, text, (Color){0}, false, false, true, false);
}
void ui_text_mono(Renderer *r, float x, float y, float size, const char *text, Color c) {
    text_run(r, x, y, size, text, c, true, true, false, false);
}
float ui_text_width(Renderer *r, float size, const char *text) {
    return text_run(r, 0, 0, size, text, (Color){0}, false, false, false, false);
}
void ui_text_storybook(Renderer *r, float x, float y, float size, const char *text, Color c, bool display) {
    text_run(r, x, y, size, text, c, false, true, display, true);
}
static void ui_attributes(void){
    glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);glEnableVertexAttribArray(2);
    glVertexAttribPointer(0,2,GL_FLOAT,0,sizeof(UiVertex),(void*)offsetof(UiVertex,x));
    glVertexAttribPointer(1,2,GL_FLOAT,0,sizeof(UiVertex),(void*)offsetof(UiVertex,u));
    glVertexAttribPointer(2,4,GL_FLOAT,0,sizeof(UiVertex),(void*)offsetof(UiVertex,color));
    glDisableVertexAttribArray(3);glDisableVertexAttribArray(4);glDisableVertexAttribArray(5);
    glDisableVertexAttribArray(6);glDisableVertexAttribArray(7);
}
static void ui_draw_retained(Renderer *r){
    renderer_ui_checkpoint(r,31);
    for(unsigned n=0;n<r->ui_run_count;n++){
        LeafUiRun run=r->ui_runs[n];LeafUiCache *c=&r->ui_cache[run.key];
        if(!run.count)continue;const UiVertex *vertices=r->ui+run.first;size_t bytes=run.count*sizeof(UiVertex);
        bool same=c->valid&&c->count==run.count&&!memcmp(c->copy,vertices,bytes);
        if(!c->vbo)glGenBuffers(1,&c->vbo);
        GLuint vbo=c->vbo?c->vbo:r->ui_vbo;
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        if(!same||!c->vbo){
            glBufferData(GL_ARRAY_BUFFER,bytes,vertices,GL_STREAM_DRAW);r->ui_upload_bytes+=bytes;r->ui_uploads++;
            if(run.count>c->capacity){UiVertex *p=realloc(c->copy,bytes);if(p){c->copy=p;c->capacity=run.count;}}
            c->valid=c->capacity>=run.count&&c->vbo;
            if(c->valid){memcpy(c->copy,vertices,bytes);c->count=run.count;}
        }else r->ui_reuses++;
        ui_attributes();glDrawArrays(GL_TRIANGLES,0,(int)run.count);
    }
    /* Overflow of checkpoints never suppresses the trailing UI. */
    if(r->ui_count>r->ui_run_start){
        glBindBuffer(GL_ARRAY_BUFFER,r->ui_vbo);
        size_t count=r->ui_count-r->ui_run_start,bytes=count*sizeof(UiVertex);
        glBufferData(GL_ARRAY_BUFFER,bytes,r->ui+r->ui_run_start,GL_STREAM_DRAW);r->ui_upload_bytes+=bytes;r->ui_uploads++;
        r->ui_upload_valid=false;ui_attributes();glDrawArrays(GL_TRIANGLES,0,(int)count);
    }
}
void renderer_ui_end(Renderer *r) {
    gpu_phase_begin(r,GPU_UI);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(r->ui_program);
    glUniform2f(r->ui_size, r->width, r->height);
    glUniform1i(r->ui_font, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,r->font_texture);
    if(r->mobile_direct){r->ui_upload_bytes=0;if(!r->ui_failed)ui_draw_retained(r);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);gpu_phase_end(r);return;}
    glBindBuffer(GL_ARRAY_BUFFER, r->ui_vbo);
    /* R38: keep identical ordered HUD data resident, orphan changed storage.
       No GPU readback and no glBufferSubData overwrite of in-flight storage. */
    size_t bytes=r->ui_count*sizeof(UiVertex);r->ui_upload_bytes=0;
    if(r->ui_count&&!r->ui_failed){
        bool same=r->ui_upload_valid&&r->ui_uploaded_count==r->ui_count&&
                  !memcmp(r->ui_uploaded,r->ui,bytes);
        if(!same){
            glBufferData(GL_ARRAY_BUFFER,bytes,r->ui,GL_STREAM_DRAW);
            r->ui_upload_bytes=bytes;r->ui_uploads++;
            if(r->ui_cap>r->ui_uploaded_cap){
                UiVertex *p=realloc(r->ui_uploaded,r->ui_cap*sizeof *p);
                if(p){r->ui_uploaded=p;r->ui_uploaded_cap=r->ui_cap;}
            }
            r->ui_upload_valid=r->ui_uploaded_cap>=r->ui_count;
            if(r->ui_upload_valid){memcpy(r->ui_uploaded,r->ui,bytes);r->ui_uploaded_count=r->ui_count;}
        }else r->ui_reuses++;
    }
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, sizeof(UiVertex), (void *)offsetof(UiVertex, x));
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, sizeof(UiVertex), (void *)offsetof(UiVertex, u));
    glVertexAttribPointer(2, 4, GL_FLOAT, 0, sizeof(UiVertex), (void *)offsetof(UiVertex, color));
    glDisableVertexAttribArray(3);
    glDisableVertexAttribArray(4);
    glDisableVertexAttribArray(5);
    glDisableVertexAttribArray(6);
    glDisableVertexAttribArray(7);
    if(!r->ui_failed&&r->ui_count)glDrawArrays(GL_TRIANGLES,0,(int)r->ui_count);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);gpu_phase_end(r);
}
bool renderer_capture(Renderer *r, const char *filename) {
    size_t size = (size_t)r->width * r->height * 4;
    uint8_t *p = malloc(size);
    if (!p)
        return false;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, r->width, r->height, GL_RGBA, GL_UNSIGNED_BYTE, p);
    size_t len = strlen(filename);
    if (len > 4 && !strcmp(filename + len - 4, ".png")) {
        bool ok = leaf_png_write(filename, p, r->width, r->height);
        free(p);
        return ok;
    }
    FILE *f = fopen(filename, "wb");
    if (!f) {
        free(p);
        return false;
    }
    fprintf(f, "P6\n%d %d\n255\n", r->width, r->height);
    for (int y = r->height - 1; y >= 0; y--)
        for (int x = 0; x < r->width; x++)
            fwrite(p + 4 * ((size_t)y * r->width + x), 1, 3, f);
    bool ok = fclose(f) == 0;
    free(p);
    return ok;
}
