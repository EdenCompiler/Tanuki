#include "model_architecture.h"
#include "reference_scenery.h"
#include "elemental.h"
#include "../Leaf/fxgeo.h"
#include "matter_props.h"
#include "room_doors.h"
#include "../Leaf/motion.h"
#include "../Leaf/volume_fx.h"
#include "../Leaf/precision.h"
#include "sculpts.h"
#include "quad_anatomy.h"
#include "woodland.h"
#include "scenery_layout.h"
#include "land_use.h"
#include "water_magic.h"
#include "../Leaf/shapes.h"
#include "../Leaf/surface.h"
#include <ctype.h>
#include "models.h"
#include "mandala.h"
#include "room_plan.h"
#include "room_contents.h"
#include "climate.h"
#include "community.h"
#include "hero_models.h"
#include "ecology.h"
#include <string.h>
#include "../Leaf/architecture.h"
#include "../Leaf/organic.h"
#include "../Leaf/geometry.h"
#include "../Leaf/profile.h"
#include "../Leaf/deform.h"
#include "../Leaf/animation.h"
#include "../Leaf/particles.h"
#include <stdlib.h>
static const Color ink = {.16f, .13f, .12f, 1}, cream = {.94f, .85f, .64f, 1},
                   wood = {.37f, .25f, .16f, 1}, gold = {.89f, .61f, .22f, 1};
static void sphere(Mesh *m, ModelRoot r, Vec3 p, Vec3 size, Color c, int d) {
    model_ellipsoid(m, r, p, size, d, c);
}
static void joint(Mesh *m, ModelRoot r, Vec3 a, Vec3 b, float ra, float rb, Color c) {
    model_bone(m, r, a, b, ra, rb, c);
    sphere(m, r, b, V3(rb, rb, rb), c, 10);
}
static Color hide(Species s) {
    switch (s) {
    case SERPENT:
        return RGB(.30f, .55f, .35f);
    case FOX:
        return RGB(.74f, .36f, .19f);
    case HUMAN:
        return RGB(.69f, .46f, .32f);
    case DEER:
        return RGB(.57f, .35f, .21f);
    case WOLF:
        return RGB(.34f, .38f, .42f);
    case CRANE:
        return RGB(.88f, .88f, .76f);
    case OTTER:
        return RGB(.47f, .28f, .17f);
    case GUARDIAN:
        return RGB(.31f, .40f, .46f);
    case WISP:
        return RGB(.49f, .30f, .60f);
    default:
        return RGB(.54f, .34f, .20f);
    }
}
typedef struct {
    Vec3 skull, muzzle, nose;
    float muzzle_y, muzzle_z, nose_y, nose_z, blend;
} FaceSpec;
static const FaceSpec resident_faces[] = {
    {{.35f, .30f, .31f}, {.23f, .14f, .26f}, {.13f, .095f, .11f}, -.065f, .22f, -.08f, .40f, .085f},
    {{.35f, .29f, .34f}, {.22f, .145f, .28f}, {.14f, .095f, .10f}, -.07f, .28f, -.09f, .48f, .075f},
    {{.215f, .30f, .27f}, {.155f, .13f, .28f}, {.10f, .09f, .14f}, -.11f, .24f, -.15f, .43f, .060f},
    {{.35f, .31f, .29f}, {.25f, .16f, .20f}, {0, 0, 0}, -.085f, .19f, 0, 0, .075f}};
static float resident_face_sdf(Vec3 p, void *user) {
    const FaceSpec *f = user;
    float d =
        sdf_smooth_union(sdf_ellipsoid(p, V3(0, 0, 0), f->skull),
                         sdf_ellipsoid(p, V3(0, f->muzzle_y, f->muzzle_z), f->muzzle), f->blend);
    if (f->nose.x > 0)
        d = sdf_smooth_union(d, sdf_ellipsoid(p, V3(0, f->nose_y, f->nose_z), f->nose), f->blend);
    return d;
}
static Color resident_face_paint(Vec3 p, Vec3 n, float u, float v, void *user) {
    (void)n;
    (void)u;
    (void)v;
    (void)user;
    const float cheek = smoothstep(.09f,.33f,p.z)*(1-smoothstep(-.03f,.14f,p.y));
    return RGB(cheek, 0, 0);
}
static bool resident_face_detail(Mesh *m, int i, ModelRoot r, Color fur, int detail) {
    static Mesh face_cache[3][4];
    static bool attempted[3][4];
    FaceSpec spec = resident_faces[i];
    Mesh *src = &face_cache[detail][i];
    if (!attempted[detail][i]) {
        attempted[detail][i] = true;
        if (!mesh_isosurface(src, resident_face_sdf, resident_face_paint, &spec,
                             (Bounds){V3(-.58f,-.45f,-.48f),V3(.58f,.51f,.72f)}, (int[]){12,20,32}[detail]))
            mesh_free(src);
    }
    if (!src->count)
        return false;
    for (size_t k = 0; k < src->count; k += 3) {
        Vertex v[3] = {src->v[k], src->v[k + 1], src->v[k + 2]};
        for (int j = 0; j < 3; ++j) {
            v[j].color = color_mix(fur, RGB(.98f,.90f,.70f), v[j].color.r);
            v[j].position = model_point(r, v[j].position);
            v[j].normal = rotate_y(v[j].normal, r.yaw);
        }
        mesh_triangle(m, v[0], v[1], v[2]);
    }
    return true;
}
bool model_fox_head(Mesh *m,ModelRoot r,Color fur,bool lite){return resident_face_detail(m,0,r,fur,lite?0:1);}
static bool resident_face(Mesh *m,int i,ModelRoot r,Color fur) {
    return resident_face_detail(m,i,r,fur,2);
}
static float resident_face_depth(int i, float x, float y) {
    if (i < 0)
        return .302f;
    FaceSpec spec = resident_faces[i];
    float lo = .08f, hi = .68f;
    for (int j = 0; j < 9; ++j) {
        float z = (lo + hi) * .5f;
        if (resident_face_sdf(V3(x, y, z), &spec) < 0)
            lo = z;
        else
            hi = z;
    }
    return hi;
}
static void wild_ear(Mesh *,ModelRoot,Vec3,Vec3,float,float,Color,Color);
static void head(Mesh *m, Species s, ModelRoot r, Vec3 p, float size, Color c, bool angry) {
    ModelRoot h = {model_point(r, p), r.yaw, r.scale * size};
    Color dark = shade(c, .41f), light = s == SERPENT ? RGB(.63f, .77f, .46f) : cream;
    float tall = s == HUMAN ? .5f : .40f;
    int face = s == FOX ? 0 : s == WOLF ? 1 : s == DEER ? 2 : s == OTTER ? 3 : -1;
    bool sculpted = face >= 0 && resident_face(m, face, h, c);
    if (!sculpted)
        sphere(m, h, V3(0, 0, 0), V3(.40f, tall, .34f), c, 20);
    if (s == HUMAN) {
        sphere(m, h, V3(0, .23f, -.03f), V3(.42f, .27f, .35f), ink, 20);
        sphere(m, h, V3(0, -.06f, .32f), V3(.09f, .10f, .09f), shade(c, .94f), 14);
        for (int i = -1; i <= 1; i += 2)
            sphere(m, h, V3(i * .38f, -.01f, 0), V3(.075f, .13f, .07f), c, 12);
    } else if (s == SERPENT) {
        sphere(m, h, V3(0, -.10f, .22f), V3(.35f, .19f, .34f), light, 18);
        sphere(m, h, V3(0, -.08f, .43f), V3(.29f, .11f, .20f), c, 16);
        for (int i = -1; i <= 1; i += 2) {
            sphere(m, h, V3(i * .15f, -.05f, .58f), V3(.025f, .023f, .025f), ink, 8);
            sphere(m, h, V3(i * .33f, .10f, .05f), V3(.14f, .11f, .17f), shade(c, 1.1f), 12);
        }
    } else if (s == CRANE) {
        mesh_tube(m, model_point(h, V3(0, -.04f, .23f)), model_point(h, V3(0, -.08f, .85f)),
                  .11f * h.scale, .009f * h.scale, 12, gold);
        sphere(m, h, V3(0, .31f, 0), V3(.17f, .09f, .15f), RGB(.73f, .16f, .13f), 14);
    } else {
        for (int i = -1; i <= 1; i += 2) {
            if (s == FOX || s == WOLF || s == DEER) {
                wild_ear(m,h,V3(i*.26f,.22f,-.05f),V3(i*.35f,.72f,-.05f),
                         .15f,.065f,c,light);
            } else {
                sphere(m, h, V3(i * .30f, .31f, -.025f), V3(.16f, .18f, .11f), c, 14);
                sphere(m, h, V3(i * .30f, .34f, .065f), V3(.095f, .12f, .03f), dark, 12);
            }
        }
        float muzzle_z = s == FOX || s == WOLF ? .31f : .23f;
        float muzzle_depth = s == FOX || s == WOLF ? .29f : .24f;
        if (!sculpted)
            sphere(m, h, V3(0, -.17f, muzzle_z), V3(s == FOX ? .23f : .28f, .21f, muzzle_depth),
                   light, 18);
        if (s == TANUKI)
            for (int i = -1; i <= 1; i += 2)
                sphere(m, h, V3(i * .19f, .045f, .259f), V3(.17f, .14f, .105f), dark, 18);
        float nose_y = face == 2 ? -.14f : -.09f;
        float nose_z =
            sculpted ? resident_face_depth(face, 0, nose_y) : muzzle_z + muzzle_depth * .88f;
        sphere(m, h, V3(0, nose_y, nose_z), V3(.068f, .048f, .045f), ink, 12);
        if (s == DEER)
            for (int i = -1; i <= 1; i += 2) {
                Vec3 a = model_point(h, V3(i * .21f, .36f, -.05f)),
                     b = model_point(h, V3(i * .32f, .82f, -.1f));
                mesh_tube(m, a, b, .035f * h.scale, .018f * h.scale, 8, wood);
                mesh_tube(m, model_point(h, V3(i * .28f, .62f, -.08f)),
                          model_point(h, V3(i * .51f, .74f, .01f)), .025f * h.scale,
                          .009f * h.scale, 8, wood);
            }
    }
    for (int i = -1; i <= 1; i += 2) {
        float ex = face == 2 ? .142f : .175f, ey = angry ? .065f : .06f;
        float ez = s == SERPENT ? .31f : sculpted ? resident_face_depth(face, ex, ey) : .302f;
        Vec3 p0 = V3(i * ex, ey, ez);
        sphere(m, h, p0, V3(.071f, .087f, .035f), cream, 14);
        sphere(m, h, vadd(p0, V3(0, 0, .030f)), V3(s == SERPENT ? .029f : .045f, .060f, .021f), ink,
               14);
        sphere(m, h, vadd(p0, V3(-.014f, .027f, .045f)), V3(.016f, .018f, .006f), RGB(1, 1, .94f),
               10);
    }
}
static void limbs(Mesh *m, ModelRoot root, Species s, float time, float gait, float cast,
                  Color fur) {
    Color cloth = s == SERPENT ? RGB(.27f, .36f, .46f) : RGB(.20f, .42f, .49f);
    float cycle = time * 7.5f, move = clampf(gait, 0, 1), bob = .035f * sinf(cycle * 2) * move;
    Vec3 hip = V3(0, .64f + bob, 0), shoulder = V3(0, 1.15f + bob, 0);
    sphere(m, root, V3(0, .93f + bob, 0), V3(.34f, .47f, .26f), cloth, 22);
    sphere(m, root, V3(0, .94f + bob, .16f), V3(.23f, .31f, .14f), shade(cloth, 1.18f), 18);
    if (s != SERPENT) {
        for (int i = -1; i <= 1; i += 2) {
            Gait motion = gait_sample(time, move, i > 0 ? 0 : LEAF_PI);
            float step = motion.swing, lift = motion.lift;
            Vec3 start = vadd(hip, V3(i * .18f, -.06f, 0)),
                 foot = V3(i * .20f, .11f + lift, step + .075f),
                 knee = leaf_ik(start, foot, .29f, .29f, V3(0, 0, 1));
            joint(m, root, start, knee, .125f, .10f, fur);
            joint(m, root, knee, foot, .10f, .075f, shade(fur, .67f));
            sphere(m, root, vadd(foot, V3(0, -.025f, .075f)), V3(.12f, .085f, .19f),
                   shade(fur, .59f), 16);
        }
    } else {
        Vec3 points[24];
        float radius[24];
        for (int k = 0; k < 24; k++) {
            float t = k / 23.0f;
            Vec3 p = V3(sinf(t * 7 - time * 5) * (.20f + .34f * t) * t, .51f * expf(-t * 9) + .16f,
                        -t * 2.3f);
            points[k] = model_point(root, p);
            radius[k] = root.scale * lerpf(.28f, .035f, t);
        }
        mesh_sweep(m, points, radius, 24, 14, fur);
        for (int k = 1; k < 19; k += 2) {
            Vec3 a = points[k];
            sphere(m, (ModelRoot){a, root.yaw, root.scale}, V3(0, .06f, 0),
                   V3(radius[k] * .87f / root.scale, .04f, radius[k] * .62f / root.scale),
                   shade(fur, .82f), 10);
        }
    }
    for (int i = -1; i <= 1; i += 2) {
        float a = cycle + (i < 0 ? 0 : LEAF_PI);
        Vec3 start = vadd(shoulder, V3(i * .31f, 0, 0)),
             hand = V3(i * (.37f + .15f * cast), .69f + .24f * cast,
                       sinf(a) * .15f * move + .43f * cast),
             elbow = leaf_ik(start, hand, .24f, .25f, V3(i * .9f, 0, -.15f));
        joint(m, root, start, elbow, .12f, .092f, cloth);
        joint(m, root, elbow, hand, .092f, .085f, fur);
        sphere(m, root, hand, V3(.105f, .12f, .105f), shade(fur, .71f), 16);
        for (int k = 0; k < 3; k++)
            sphere(m, root, vadd(hand, V3((k - 1) * .048f, -.045f, .067f)), V3(.028f, .046f, .04f),
                   shade(fur, .67f), 8);
    }
    head(m, s, root, V3(0, 1.49f + bob, 0), s == HUMAN ? .87f : 1, fur, false);
    /* A saffron travelling scarf, belt, small brass clasp and satchel. */
    Color scarf = RGB(.71f, .25f, .16f);
    sphere(m, root, V3(0, 1.235f + bob, .015f), V3(.31f, .115f, .255f), scarf, 20);
    Vec3 ribbon[6];
    float rr[6];
    for (int k = 0; k < 6; k++) {
        ribbon[k] = model_point(root, V3(.12f + .025f * k, 1.2f - .075f * k,
                                         -.20f - .095f * k + .03f * sinf(time * 5 - k)));
        rr[k] = root.scale * (.064f - .004f * k);
    }
    mesh_sweep(m, ribbon, rr, 6, 8, scarf);
    sphere(m, root, V3(.27f, .83f, -.08f), V3(.15f, .19f, .12f), wood, 14);
    mesh_box(m, model_point(root, V3(0, .77f, .22f)), vmul(V3(.095f, .047f, .045f), root.scale),
             root.yaw, gold);
    if (s == TANUKI || s == FOX || s == OTTER) {
        Vec3 tail[18];
        float radius[18];
        for (int k = 0; k < 18; k++) {
            float t = k / 17.f;
            tail[k] =
                model_point(root, V3(.15f * sinf(time * 4 + t * 3) * t,
                                     .63f + .38f * sinf(t * LEAF_PI * .85f), -.16f - t * 1.05f));
            radius[k] = root.scale * (.12f + .15f * sinf(LEAF_PI * t)) * (1 - .91f * t * t * t);
        }
        mesh_sweep(m, tail, radius, 18, 14, fur);
        for (int k = 4; k + 2 < 18; k += 4) {
            Vec3 points[4];
            float rad[4];
            for (int j = 0; j < 4; j++) {
                points[j] = tail[k - 1 + j];
                rad[j] = radius[k - 1 + j] * 1.008f;
            }
            mesh_sweep(m, points, rad, 4, 14, shade(fur, .64f));
        }
    }
}
static Color quad_tail_paint(Vec3 p, Vec3 n, float u, float v, void *user) {
    (void)p;
    (void)n;
    (void)u;
    const Color *pair = user;
    return color_mix(pair[0], pair[1], clampf((v - .59f) * 8, 0, 1));
}
/* Native counterpart of the Lisp :muscle profile. The two segments share
   one continuous ring at the joint, so the elbow/knee cannot detach. */
static Color wild_solid(Vec3 p,Vec3 n,float u,float v,void *data) {
    (void)p;(void)n;(void)u;(void)v;
    return *(Color *)data;
}
static void wild_profile(Mesh *m, ModelRoot r, const Vec3 *local,const Vec3 *radii,
                         int count,int sides,Color color) {
    Vec3 points[20], widths[20];
    for (int k=0;k<count;k++) {
        points[k]=model_point(r,local[k]);
        widths[k]=vmul(radii[k],r.scale);
    }
    mesh_sweep_painted(m,points,widths,count,sides,wild_solid,&color);
}
static void wild_limb(Mesh *m,ModelRoot r, Vec3 a, Vec3 b, Vec3 c,
                      float wide,float knee,float cuff,Color color,int detail) {
    const int count=detail==0?5:detail==1?7:9;
    Vec3 path[count], widths[count];
    for(int j=0;j<count;j++) {
        float t=j/(float)(count-1), u=t<.5f?2*t:2*t-1;
        path[j]=t<.5f?vadd(a,vmul(vsub(b,a),u)):vadd(b,vmul(vsub(c,b),u));
        float w=t<.5f?lerpf(wide,knee,u)+wide*.20f*sinf(LEAF_PI*u)
                     :lerpf(knee,cuff,u)+knee*.13f*sinf(LEAF_PI*u);
        widths[j]=V3(w,w*.90f,0);
    }
    wild_profile(m,r,path,widths,count,detail==0?8:detail==1?10:12,color);
}
/* Soft, flattened ear with its inner pigmentation baked into the skin.
   No second intersecting cone, no hard polygon lip. */
static void wild_ear_detail(Mesh *m,ModelRoot h,Vec3 base,Vec3 tip,float width,float depth,Color fur,Color inner,int detail) {
    static Mesh ears[3];Mesh *ear=&ears[detail];
    if(!ear->count){
        LeafIndexedMesh pillow={0};
        static const LeafPoint2 outline[]={{-.24f,0},{.24f,0},{.95f,.28f},{.72f,.64f},
                                         {0,1},{-.72f,.64f},{-.95f,.28f}};
        if(indexed_pillow(&pillow,outline,7,(LeafPoint2){0,.4f},1,detail==0?10:detail==1?14:18,detail==0?3:detail==1?5:8))
            indexed_to_mesh(ear,&pillow);
        indexed_free(&pillow);
    }
    Vec3 up=vunit(vsub(tip,base)),front=vunit(vsub(V3(0,0,1),vmul(up,up.z))),side=vunit(vcross(up,front));
    float length=vlen(vsub(tip,base));
    if(!ear->count){mesh_tube(m,model_point(h,base),model_point(h,tip),width*h.scale,.01f*h.scale,12,fur);return;}
    for(size_t i=0;i<ear->count;i+=3){
        Vertex tri[3];
        for(int j=0;j<3;j++){
            Vertex v=ear->v[i+j];Vec3 p=v.position,n=v.normal;
            float margin=smoothstep(.18f,.86f,p.z)*smoothstep(.06f,.26f,p.y)*(1-smoothstep(.8f,1,p.y));
            v.color=color_mix(fur,inner,margin);
            Vec3 d=vadd(vmul(side,p.x*width),vadd(vmul(up,p.y*length),vmul(front,p.z*depth)));
            v.position=model_point(h,vadd(base,d));
            v.normal=vunit(rotate_y(vadd(vmul(side,n.x/width),vadd(vmul(up,n.y/length),vmul(front,n.z/depth))),h.yaw));
            tri[j]=v;
        }
        mesh_triangle(m,tri[0],tri[1],tri[2]);
    }
}
static void wild_ear(Mesh *m,ModelRoot h,Vec3 base,Vec3 tip,float width,float depth,Color fur,Color inner){
    wild_ear_detail(m,h,base,tip,width,depth,fur,inner,2);
}
static void wild_antler(Mesh *m,ModelRoot h,int side) {
    Color bone=RGB(.69f,.56f,.40f);
    Vec3 p[6],w[6];
    for(int j=0;j<6;j++) {
        float t=j*.2f;
        p[j]=V3(side*(.10f+.11f*t+.12f*t*t),.15f+.45f*t,-.025f-.11f*t);
        float radius=lerpf(.033f,.004f,t);
        w[j]=V3(radius,radius,0);
    }
    wild_profile(m,h,p,w,6,9,bone);
    for(int k=1;k<=3;k+=2) {
        Vec3 a=p[k],b=vadd(a,V3(side*(k==1?-.045f:.085f),.10f,.045f)),
             tip=vadd(b,V3(side*(k==1?-.025f:.05f),.11f,.055f));
        Vec3 q[]={a,b,tip}, widths[]={V3(.024f,.024f,0),V3(.013f,.013f,0),V3(.003f,.003f,0)};
        wild_profile(m,h,q,widths,3,9,bone);
    }
}
static void wild_head(Mesh *m,ModelRoot r,Species s,Vec3 center,Color fur,Color belly,int detail,bool wild,float time) {
    ModelRoot h={model_point(r,center),r.yaw,r.scale*.83f};
    int face=s==FOX?0:s==WOLF?1:s==DEER?2:3;
    bool deer=s==DEER,otter=s==OTTER;
    Color head_fur=wild?(s==FOX?RGB(.94f,.57f,.27f):s==WOLF?RGB(.48f,.49f,.52f):RGB(.68f,.47f,.29f)):fur;
    if (!resident_face_detail(m,face,h,head_fur,detail)) sphere(m,h,V3(0,0,0),resident_faces[face].skull,fur,18);
    float nose_y=deer?-.14f:-.09f;
    float nose_z=resident_face_depth(face,0,nose_y);
    sphere(m,h,V3(0,nose_y,nose_z),V3(.064f,.044f,.033f),ink,detail?14:10);
    for(int side=-1;side<=1;side+=2) {
        if (otter || s==TANUKI) {
            sphere(m,h,V3(side*.25f,.22f,-.025f),V3(.085f,.10f,.055f),fur,14);
            sphere(m,h,V3(side*.25f,.23f,.017f),V3(.050f,.057f,.017f),belly,12);
        } else {
            Vec3 base=V3(side*(deer?.13f:.19f),.16f,-.035f);
            Vec3 tip=V3(side*(deer?.34f:.30f),deer?.47f:.51f,-.035f);
            wild_ear_detail(m,h,base,tip,deer?.121f:.105f,.044f,fur,belly,detail);
        }
        /* The eyes sit on the side-facing skull, not on floating white balls. */
        float x=deer?.153f:.19f, y=.055f,z=resident_face_depth(face,x,y);
        float blink=1-.88f*powf(fmaxf(0,cosf(time*1.65f)),96);
        ModelRoot eye={model_point(h,V3(side*x,y,z)),h.yaw+side*.60f,h.scale};
        sphere(m,eye,V3(0,0,0),V3(.044f,.060f*blink,.027f),RGB(.14f,.081f,.039f),16);
        sphere(m,eye,V3(0,0,.021f),V3(.028f,.043f*blink,.011f),ink,12);
        if(blink>.4f)sphere(m,eye,V3(-.013f,.019f,.031f),V3(.010f,.012f,.005f),cream,10);
        if(deer) wild_antler(m,h,side);
    }
}
static void quadruped(Mesh *m, ModelRoot r, Species s, float time, float gait, float cycle, Color c,const ResidentPose *pose,int detail,const Terrain *terrain) {
    const QuadRig q = quad_rig(s);
    const float moving = clampf(gait, 0, 1);
    const float bob = moving * .035f * fabsf(sinf(cycle * LEAF_TAU)) + (pose?.012f*sinf(time*2.5f):0);
    float y=q.spine+bob;
    const Mesh *torso=quad_torso_mesh(s,detail);
    if(torso) mesh_append_pose(m,torso,(Transform){model_point(r,V3(0,y,0)),V3(r.scale,r.scale,r.scale),quat_axis(V3(0,1,0),r.yaw)},c);
    Color belly=s==WOLF?RGB(.64f,.65f,.62f):RGB(.92f,.79f,.58f);
    Vec3 head_center=V3(0,y+q.head_y,q.head_z);
    float neckw=s==DEER?.145f:s==OTTER?.18f:.20f;
    Vec3 neckpoints[5]={V3(0,y-.08f,q.front-.18f),
                       V3(0,y+.06f,q.front-.035f),
                       V3(0,y+q.head_y*.41f,q.head_z-.10f),
                       V3(0,y+q.head_y*.79f,q.head_z-.09f),head_center};
    Vec3 neckwidths[5]={V3(neckw*1.68f,neckw*1.55f,0),
                       V3(neckw*1.36f,neckw*1.38f,0),V3(neckw,neckw*1.12f,0),
                       V3(neckw*.86f,neckw,0),V3(neckw*.62f,neckw*.73f,0)};
    wild_profile(m,r,neckpoints,neckwidths,5,detail==0?8:detail==1?12:16,c);
    size_t head_start=m->count;
    wild_head(m,r,s,head_center,c,belly,detail,!pose,time);
    {
        Vec3 pivot=model_point(r,head_center);
        float angle=pose?pose->head_pitch:.09f*sinf(time*1.7f),cs=cosf(angle),sn=sinf(angle);
        float ys=sinf(r.yaw),yc=cosf(r.yaw);
        for(size_t k=head_start;k<m->count;k++) {
            Vertex *v=&m->v[k];Vec3 q=rotate_y_sc(vsub(v->position,pivot),-ys,yc);
            v->position=vadd(pivot,rotate_y_sc(V3(q.x,q.y*cs-q.z*sn,q.y*sn+q.z*cs),ys,yc));
            q=rotate_y_sc(v->normal,-ys,yc);
            v->normal=rotate_y_sc(V3(q.x,q.y*cs-q.z*sn,q.y*sn+q.z*cs),ys,yc);
        }
    }
    for (int i = 0; i < 4; ++i) {
        bool is_front=i<2;
        Vec3 joint0;
        LeafTwoBone solution=quad_leg(q,i,bob,cycle,moving,r,terrain,&joint0);
        Vec3 knee=solution.knee,foot=solution.ankle;
        /* Haunch and shoulder anchored well inside the sculpted torso. */
        float wide=q.radius*(is_front?1.05f:1.30f);
        wild_limb(m,r,joint0,knee,foot,wide,q.radius*.67f,q.radius*.53f,c,detail);
        const float pw = s == DEER ? .063f : .105f;
        Color toe=s==DEER?RGB(.25f,.17f,.12f):shade(c,.67f);
        if(s==DEER) {
            /* Two rounded hoof toes, rather than a single ball. */
            for(int j=-1;j<=1;j+=2)
                sphere(m,r,vadd(foot,V3(j*.028f,-.04f,.042f)),V3(.036f,.064f,.085f),toe,detail==0?8:12);
        } else {
            sphere(m,r,vadd(foot,V3(0,-.038f,.047f)),V3(pw,.067f,.12f),toe,detail==0?8:detail==1?10:14);
            for(int j=-1;j<=1;j+=2)
                sphere(m,r,vadd(foot,V3(j*.042f,-.045f,.12f)),V3(.043f,.036f,.05f),toe,detail==0?6:10);
        }
    }
    Vec3 tail[12], widths[12];
    float length = s == OTTER ? .89f : s == FOX ? .82f : s == DEER ? .25f : .64f;
    for (int i = 0; i < 12; ++i) {
        float t = i / 11.f;
        tail[i] =
            model_point(r, V3(leaf_secondary_wave(time,pose?fabsf(pose->tail)*.7f+.08f:.23f,4.2f,-t*1.3f)*t,
                              y - .04f + sinf(t * LEAF_PI * .70f) * (s == OTTER ? .085f : .27f),
                              q.back - .10f - t * length));
        float thick = s == FOX ? .118f + .095f * sinf(LEAF_PI * t) : s == OTTER ? .109f : .086f;
        widths[i] = vmul(
            V3(lerpf(thick, .014f, t * t * t), lerpf(thick * .95f, .012f, t * t * t), 0), r.scale);
    }
    Color pair[] = {c, (s == FOX || s == DEER) ? RGB(.96f, .85f, .69f) : c};
    mesh_sweep_painted(m, tail, widths, 12, detail==0?8:detail==1?10:12, quad_tail_paint, pair);
}
/* The source-faithful wildlife sculpts now share the Leaf catalogue and
   cached detail levels, instead of an unrelated 15-cell one-off approximation. */
static WildPartSink wild_sink;
static void *wild_sink_user;
static Mesh bird_ground[2][2];
static Mesh source_wild_heads[3][3];
void model_wildlife_part_sink(WildPartSink sink,void *user){wild_sink=sink;wild_sink_user=user;}
void model_wildlife_cache_destroy(void){for(int i=0;i<2;i++)for(int j=0;j<2;j++)mesh_free(&bird_ground[i][j]);for(int i=0;i<3;i++)for(int j=0;j<3;j++)mesh_free(&source_wild_heads[i][j]);}
static bool wildlife_instance(Mesh *m,const Mesh *asset,Transform t,Color tint){
    if(!asset)return false;
    if(wild_sink&&wild_sink(wild_sink_user,asset,t,tint))return true;
    mesh_append_pose(m,asset,t,tint);return !m->failed;
}
static void wildlife_body(Mesh *m,ModelRoot r,int kind,bool lite){
    GameSculpt id=kind==0?SC_HARE_BODY:kind==1?SC_SONGBIRD_BODY:SC_HAWK_BODY;
    if(!wildlife_instance(m,game_sculpt_mesh(id,lite),(Transform){r.origin,V3(r.scale,r.scale,r.scale),quat_axis(V3(0,1,0),r.yaw)},RGB(1,1,1)))
        sphere(m,r,V3(0,0,0),V3(.20f,.20f,.28f),RGB(.62f,.52f,.46f),12);
}
static void organic_part(Mesh *m,const Mesh *asset,ModelRoot root,Vec3 position,Vec3 scale,
                         float pitch,float roll,Color tint){
    if(!asset)return;
    Quat q=quat_compose(quat_axis(V3(0,1,0),root.yaw),
        quat_compose(quat_axis(V3(0,0,1),roll),quat_axis(V3(1,0,0),pitch)));
    wildlife_instance(m,asset,(Transform){model_point(root,position),vmul(scale,root.scale),q},tint);
}
static void wildlife_hare(Mesh *m, ModelRoot r, float time, float gait,bool lite) {
    Color fur = RGB(.78f, .67f, .52f);
    float hop = gait * .20f * fabsf(sinf(7 * time));
    ModelRoot body = {model_point(r, V3(0, .30f + hop, 0)), r.yaw, r.scale};
    wildlife_body(m, body, 0,lite);
    for (int i = -1; i <= 1; i += 2) {
        const Mesh *ear=game_sculpt_mesh(SC_HARE_EAR,lite);
        if(ear)organic_part(m,ear,body,V3(i*.108f,.37f,.27f),V3(1,1,1),
                              -.13f+.13f*sinf(time*7),-i*.14f,RGB(1,1,1));
        else wild_ear(m,body,V3(i*.108f,.35f,.27f),V3(i*.176f,.82f,.215f),
                      .074f,.035f,fur,RGB(.91f,.57f,.58f));
        sphere(m, body, V3(i * .136f, .293f, .431f), V3(.028f, .041f, .021f), ink, 12);
        sphere(m, body, V3(i * .124f, .311f, .454f), V3(.008f, .010f, .005f), cream, 8);
    }
    sphere(m, body, V3(0, .207f, .536f), V3(.029f, .019f, .011f), RGB(.19f, .08f, .09f), 10);
    for (int i = 0; i < 4; ++i) {
        int side = (i & 1) ? -1 : 1;
        bool front = i < 2;
        Vec3 hip = V3(side * (front ? .12f : .15f), .32f + hop, front ? .20f : -.17f);
        float reach = gait * .12f * sinf(time * 14 + (front ? 0 : LEAF_PI));
        Vec3 paw =
            V3(side * (front ? .115f : .175f), .07f + .64f * hop, (front ? .30f : -.05f) + reach);
        Vec3 knee = leaf_ik(hip, paw, front ? .18f : .22f, front ? .19f : .22f,
                            V3(0, -.16f, front ? -.33f : .53f));
        wild_limb(m,r,hip,knee,paw,front?.075f:.138f,.055f,.04f,fur,lite?0:2);
        Vec3 p=vadd(paw,V3(0,-.02f,.043f));
        if(lite){ /* Tiny paws are below a few screen pixels; retain the
                    detailed silhouette without streaming 20,000 extra tris. */
            sphere(m,r,p,V3(.065f,.062f,front?.09f:.13f),fur,10);
            for(int toe=-1;toe<=1;toe++)
                sphere(m,r,vadd(p,V3(toe*.026f,-.014f,front?.054f:.080f)),
                       V3(.022f,.026f,.035f),shade(fur,.94f),8);
        }else game_sculpt_part(m,SC_PAW,true,r,p,V3(.065f,.062f,front?.09f:.13f),fur);
    }
}

/* Rounded feather blade: a swept spindle gives the organic wing individual
   tips without paper-thin intersecting triangles or hard cone facets. */
static void wild_feather(Mesh *m,ModelRoot r,Vec3 a,Vec3 b,float width,Color color) {
    Vec3 p[8], radii[8];
    for(int j=0;j<8;j++) {
        float t=j/7.f, w=powf(sinf(LEAF_PI*clampf(t,.012f,.988f)),.67f);
        p[j]=vadd(a,vmul(vsub(b,a),t));
        p[j].y+=.018f*sinf(LEAF_PI*t);
        radii[j]=V3(.002f+width*w,.002f+width*.22f*w,0);
    }
    wild_profile(m,r,p,radii,8,10,color);
}
static void wildlife_bird_raw(Mesh *m, ModelRoot r, float time, float gait, bool hawk,bool lite) {
    bool fly = gait > .12f;
    ModelRoot body = {model_point(r, V3(0,
                                        fly    ? .18f
                                        : hawk ? .32f
                                               : .25f,
                                        0)),
                      r.yaw, r.scale * (hawk ? 1.30f : 1)};
    Color feather = hawk ? RGB(.62f, .42f, .24f) : RGB(.39f, .55f, .64f);
    Color bill = hawk ? RGB(.83f, .57f, .20f) : RGB(.93f, .60f, .20f);
    Color claw = hawk ? RGB(.76f, .54f, .21f) : RGB(.51f, .29f, .15f);
    wildlife_body(m, body, hawk ? 2 : 1,lite);
    for (int i = -1; i <= 1; i += 2) {
        float y = hawk ? .195f : .123f, z = hawk ? .451f : .408f;
        sphere(m, body, V3(i * .106f, y, z), V3(.030f, .034f, .022f), hawk ? gold : ink, 10);
        sphere(m, body, V3(i * .123f, y, z + .016f), V3(.016f, .019f, .013f), ink, 8);
        sphere(m, body, V3(i * .103f, y + .012f, z + .023f), V3(.006f, .007f, .004f), cream, 7);
        float flap = (hawk ? .69f : .85f) * sinf(time * (hawk ? 8 : 11));
        if (!fly) {
            sphere(m,body,V3(i*.15f,.017f,-.075f),V3(.095f,.11f,.25f),feather,16);
            for(int k=0;k<4;k++) {
                float f=k/3.f;
                wild_feather(m,body,V3(i*(.184f+.026f*f),.025f-.025f*f,.06f-.03f*f),
                    V3(i*(.19f+.016f*f),-.02f-.027f*f,-.26f-.08f*f),
                    .045f,shade(feather,.82f+.04f*k));
            }
            continue;
        }
        /* A single feathered wing skin with a baked two-bone tip bend.
           Root flap and tip phase are independent, as in the Lisp rig. */
        float phase=sinf(time*(hawk?8.f:11.f)-(hawk?.55f:.65f));
        const Mesh *wing=game_bird_wing(i<0,lite,phase);
        if(wing)organic_part(m,wing,body,V3(i*(hawk?.17f:.14f),.01f,-.025f),
                         hawk?V3(1.47f,1.10f,1.29f):V3(1,1,1),0,i*flap,
                         hawk?feather:RGB(1,1,1));

    }
    model_bone(m, body, V3(0, hawk ? .13f : .07f, hawk ? .47f : .44f),
               V3(0, hawk ? .058f : .055f, .60f), hawk ? .061f : .048f, .008f, bill);
    if (hawk)
        model_bone(m, body, V3(0, .059f, .58f), V3(0, .006f, .587f), .026f, .004f, bill);
    for (int i = -2; i <= 2; ++i) {
        Vec3 p = V3(i * .04f, -.024f, -.26f);
        wild_feather(m, body, p, V3(i*.084f,.012f,-.56f),.048f,shade(feather,.87f+.035f*(i+2)));
    }
    for (int i = -1; i <= 1; i += 2) {
        float x = i * (hawk ? .102f : .075f);
        Vec3 a = V3(x, -.12f, -.040f), b = V3(x, -(hawk ? .285f : .212f), fly ? -.13f : -.038f);
        model_bone(m, body, a, b, .018f, .014f, claw);
        for (int j = -1; j <= 1; ++j) {
            Vec3 c = vadd(b, V3(j * .018f, -.015f, .061f));
            model_bone(m, body, b, c, .010f, .006f, claw);
            if (hawk)
                model_bone(m, body, c, vadd(c, V3(0, -.016f, .012f)), .008f, .003f, ink);
        }
    }
}

static void wildlife_bird(Mesh *m,ModelRoot r,float time,float gait,bool hawk,bool lite){
    if(wild_sink&&gait<=.12f){
        /* A perched bird has no time-dependent parts: immutable full model,
           including feather blades, tail, eyes, bill and feet. */
        Mesh *cached=&bird_ground[hawk?1:0][lite?1:0];
        if(!cached->count){
            WildPartSink sink=wild_sink;wild_sink=NULL;
            wildlife_bird_raw(cached,(ModelRoot){V3(0,0,0),0,1},0,0,hawk,lite);
            wild_sink=sink;
        }
        if(!cached->failed&&cached->count&&wild_sink(wild_sink_user,cached,(Transform){r.origin,V3(r.scale,r.scale,r.scale),quat_axis(V3(0,1,0),r.yaw)},RGB(1,1,1)))return;
    }
    wildlife_bird_raw(m,r,time,gait,hawk,lite);
}
void model_character(Mesh *m, Species s, ModelRoot r, float time, float gait, float casting,
                     bool hostile, bool upright) {
    if (s == HARE) {
        wildlife_hare(m, r, time, gait,false);
        return;
    }
    if (s == HAWK || s == SONGBIRD) {
        wildlife_bird(m, r, time, gait, s == HAWK,false);
        return;
    }
    Color c = hide(s);
    if (s == WISP) {
        Vec3 p = V3(0, 1 + .15f * sinf(time * 4), 0);
        sphere(m, r, p, V3(.44f, .52f, .40f), c, 20);
        for (int k = 0; k < 7; k++) {
            float a = k * LEAF_TAU / 7 + time;
            Vec3 q = vadd(p, V3(cosf(a) * .62f, .12f * sinf(a * 2), sinf(a) * .62f));
            sphere(m, r, q, V3(.105f, .105f, .105f), RGB(.89f, .5f, .79f), 10);
        }
        for (int i = -1; i <= 1; i += 2)
            sphere(m, r, vadd(p, V3(i * .16f, .06f, .36f)), V3(.08f, .10f, .05f), cream, 12);
        return;
    }
    if (s == GUARDIAN) {
        ModelRoot big = r;
        big.scale *= 2.4f;
        limbs(m, big, TANUKI, time, gait, casting, RGB(.27f, .35f, .42f));
        for (int i = -1; i <= 1; i += 2) {
            sphere(m, big, V3(i * .36f, 1.17f, 0), V3(.23f, .18f, .28f), gold, 16);
            sphere(m, big, V3(i * .18f, 1.55f, .31f), V3(.09f, .08f, .07f), RGB(1, .66f, .16f), 14);
        }
        mesh_ring(m, vadd(r.origin, V3(0, .04f, 0)), 2.1f, .08f, 48, RGB(.76f, .41f, .17f));
        return;
    }
    if (s == CRANE) {
        sphere(m, r, V3(0, .85f, 0), V3(.23f, .31f, .43f), c, 18);
        joint(m, r, V3(0, 1.0f, .19f), V3(0, 1.48f, .36f), .10f, .075f, c);
        head(m, s, r, V3(0, 1.59f, .39f), .47f, c, false);
        for (int i = -1; i <= 1; i += 2) {
            float a = sinf(time * 6 + i) * .1f * gait;
            Vec3 foot = V3(i * .13f, .04f, a);
            joint(m, r, V3(i * .13f, .63f, 0), foot, .03f, .035f, wood);
            sphere(m, r, V3(i * .22f, .84f, -.08f), V3(.13f, .21f, .45f), shade(c, .83f), 16);
        }
        return;
    }
    if ((s == DEER || s == WOLF || s == OTTER || s == FOX) && !upright) {
        quadruped(m,r,s,time,gait,time*1.65f,c,NULL,2,NULL);
        return;
    }
    limbs(m, r, s, time, gait, casting, c);
    (void)hostile;
}
#include "source_wildlife.inc"
#include "resident_rigs.inc"

static float flora_roll(uint32_t seed, unsigned channel) {
    return leaf_unit(leaf_hash(seed + 139u * channel));
}

/* Native versions of sculpts.lisp's trunk, pine tier, crown and three boulders.
   Canonical SDF meshes are sampled once at two resolutions. Instance colors
   and inverse-transpose normals retain the sculpt's continuous surface. */
typedef enum { SCULPT_CROWN, SCULPT_ROCK_A, SCULPT_ROCK_B, SCULPT_ROCK_C } FloraSculpt;
enum { SCULPT_SIDES=20, SCULPT_RINGS=12 };
typedef struct { Vec3 p, n; } FloraPoint;
static struct {
    FloraPoint v[(SCULPT_SIDES+1)*(SCULPT_RINGS+1)];
    bool ready;
} flora_cache[4][2];

static Color flora_tint(Color c, float range, uint32_t seed) {
    return shade(c,1.f+range*(2.f*flora_roll(seed,6)-1.f));
}
static float flora_smooth_union(float a,float b,float k) {
    float h=fmaxf(k-fabsf(a-b),0.f)/k;
    return fminf(a,b)-k*h*h*.25f;
}
static float flora_shape(FloraSculpt kind,Vec3 p) {
    if (kind==SCULPT_CROWN) {
        static const struct { Vec3 c; float r; } lobe[]={
            {{.45f,.12f,.15f},.45f},{{-.42f,.18f,-.12f},.48f},
            {{.08f,.42f,-.38f},.42f},{{-.10f,.38f,.40f},.40f},{{.15f,-.22f,.42f},.36f}
        };
        float d=vlen(p)-.62f;
        for (unsigned i=0;i<sizeof lobe/sizeof *lobe;i++)
            d=flora_smooth_union(d,vlen(vsub(p,lobe[i].c))-lobe[i].r,.25f);
        return d-.026f*leaf_fbm(p.x*1.8f+p.y*.62f,p.z*1.8f-p.y*.8f,2);
    }
    static const Vec3 bounds[]={{.62f,.46f,.55f},{.78f,.34f,.60f},{.50f,.60f,.50f}};
    const Vec3 b=bounds[kind-SCULPT_ROCK_A];
    Vec3 q=V3(fabsf(p.x)-b.x,fabsf(p.y)-b.y,fabsf(p.z)-b.z);
    float core=vlen(V3(fmaxf(q.x,0),fmaxf(q.y,0),fmaxf(q.z,0)))+
               fminf(0,fmaxf(q.x,fmaxf(q.y,q.z)))-.34f;
    return core-.055f*leaf_fbm(p.x*1.8f+p.y+kind*3.1f,p.z*1.8f-p.y*.73f,2);
}
static const FloraPoint *flora_sculpt_points(FloraSculpt kind,bool close) {
    const int sides=close?SCULPT_SIDES:12,rings=close?SCULPT_RINGS:8;
    FloraPoint *out=flora_cache[kind][close].v;
    if (flora_cache[kind][close].ready) return out;
    for (int i=0;i<=rings;i++) {
        float phi=i*LEAF_PI/rings;
        for (int j=0;j<=sides;j++) {
            float yaw=j*LEAF_TAU/sides;
            Vec3 axis=V3(sinf(phi)*cosf(yaw),-cosf(phi),sinf(phi)*sinf(yaw));
            float lo=0,hi=1.85f;
            for (int iter=0;iter<13;iter++) {
                float mid=(lo+hi)*.5f;
                if (flora_shape(kind,vmul(axis,mid))<0) lo=mid;
                else hi=mid;
            }
            Vec3 p=vmul(axis,(lo+hi)*.5f);
            const Vec3 x=V3(.006f,0,0),y=V3(0,.006f,0),z=V3(0,0,.006f);
            Vec3 n=vunit(V3(flora_shape(kind,vadd(p,x))-flora_shape(kind,vsub(p,x)),
                              flora_shape(kind,vadd(p,y))-flora_shape(kind,vsub(p,y)),
                              flora_shape(kind,vadd(p,z))-flora_shape(kind,vsub(p,z))));
            out[i*(sides+1)+j]=(FloraPoint){p,n};
        }
    }
    flora_cache[kind][close].ready=true;
    return out;
}
static Vertex flora_sculpt_vertex(FloraPoint v,FloraSculpt kind,ModelRoot r,Vec3 center,
                                 Vec3 scale,Color c,bool moss) {
    if (kind==SCULPT_CROWN) {
        float gradient=smoothstep(-.7f,.9f,v.p.y);
        /* Reproduce the source crown's occlusion paint in its sculpt
           creases; subtle occlusion stays tied to the local lobes. */
        float cavity=smoothstep(.35f,.96f,vdot(v.n,vunit(v.p)));
        float wash=.94f+.12f*leaf_noise(v.p.x*5+v.p.y*2,v.p.z*5-v.p.y);
        float occlusion=lerpf(.78f,1,cavity)*wash;
        c=RGB(c.r*lerpf(.50f,1,gradient)*occlusion,c.g*lerpf(.58f,1,gradient)*occlusion,
              c.b*lerpf(.52f,1,gradient)*occlusion);
    } else {
        float wash=.895f+.105f*leaf_noise(v.p.x*2.0f+2.3f,v.p.z*2.0f-v.p.y);
        float slope=v.n.x*.2f+v.n.y+v.n.z*.1f;
        /* Original painted stone's grain and moss follow the sculpt, not
           a hard cap at a fixed world height. */
        float grain=leaf_fbm(v.p.x*4.4f+v.p.y*1.7f,v.p.z*4.6f-v.p.y*1.2f,3);
        float coat=moss ? smoothstep(.34f,.86f,slope+.25f*grain) : 0;
        float layers=.91f+.09f*cosf(10.f*(v.p.y+.15f*v.p.x)+2.7f*grain);
        c=RGB(lerpf(c.r*wash*layers,c.r*.48f,coat),lerpf(c.g*wash*layers,c.g*.77f,coat),
              lerpf(c.b*wash*layers,c.b*.44f,coat));
    }
    Vec3 local=vadd(center,V3(v.p.x*scale.x,v.p.y*scale.y,v.p.z*scale.z));
    Vec3 n=vunit(rotate_y(V3(v.n.x/scale.x,v.n.y/scale.y,v.n.z/scale.z),r.yaw));
    return (Vertex){model_point(r,local),n,c};
}
static void flora_sculpt(Mesh *m,ModelRoot r,FloraSculpt kind,Vec3 center,Vec3 scale,Color c,
                        int detail,bool moss) {
    bool close=detail>10;
    int sides=close?SCULPT_SIDES:12,rings=close?SCULPT_RINGS:8;
    const FloraPoint *v=flora_sculpt_points(kind,close);
    for(int i=0;i<rings;i++)
        for(int j=0;j<sides;j++) {
            int a=i*(sides+1)+j,b=a+sides+1;
            Vertex p=flora_sculpt_vertex(v[a],kind,r,center,scale,c,moss),
                   q=flora_sculpt_vertex(v[b],kind,r,center,scale,c,moss),
                   s=flora_sculpt_vertex(v[a+1],kind,r,center,scale,c,moss),
                   t=flora_sculpt_vertex(v[b+1],kind,r,center,scale,c,moss);
            if (i) mesh_triangle(m,p,q,s);
            if (i<rings-1) mesh_triangle(m,s,q,t);
        }
}
typedef struct {float rad,y;} FloraProfile;
static Vec3 flora_axis(Vec3 p,float yaw,float pitch,float roll) {
    float c=cosf(pitch),s=sinf(pitch); p=V3(p.x,p.y*c-p.z*s,p.y*s+p.z*c);
    c=cosf(roll);s=sinf(roll); p=V3(p.x*c-p.y*s,p.x*s+p.y*c,p.z);
    return rotate_y(p,yaw);
}
static void flora_lathe(Mesh *m,ModelRoot r,Vec3 at,Vec3 scale,float pitch,float roll,
                       const FloraProfile *profile,int n,int sides,Color tint,bool needles) {
    Vertex prev[25],next[25];
    for (int i=0;i<n;i++) {
        FloraProfile a=profile[i];
        FloraProfile lower=profile[i?i-1:i],upper=profile[i+1<n?i+1:i];
        float dr=upper.rad-lower.rad,dy=upper.y-lower.y;
        float f=clampf(a.y,0,1);
        Color c=needles ? RGB(tint.r*lerpf(.58f,1,f),tint.g*lerpf(.66f,1,f),
                              tint.b*lerpf(.62f,1,f)) : tint;
        for (int j=0;j<=sides;j++) {
            float angle=j*LEAF_TAU/sides, cs=cosf(angle),sn=sinf(angle);
            float radius=a.rad;
            if(needles){
                float hem=1-smoothstep(.10f,.52f,a.y);
                radius*=1+.025f*sinf(angle*7+i*.31f+r.yaw)+.018f*cosf(angle*11-i*.19f)+
                    hem*.034f*sinf(angle*13+r.yaw);
            }
            Vec3 p=V3(radius*cs*scale.x,a.y*scale.y,radius*sn*scale.z);
            Vec3 norm=V3(dy*cs/scale.x,-dr/scale.y,dy*sn/scale.z);
            next[j]=(Vertex){model_point(r,vadd(at,flora_axis(p,0,pitch,roll))),
                             vunit(flora_axis(norm,r.yaw,pitch,roll)),c};
            if (i && j) {
                if (profile[i-1].rad>0) mesh_triangle(m,prev[j-1],next[j-1],prev[j]);
                if (a.rad>0) mesh_triangle(m,prev[j],next[j-1],next[j]);
            }
        }
        memcpy(prev,next,(size_t)(sides+1)*sizeof *prev);
    }
}
static void flora_dome(Mesh *m,ModelRoot r,Vec3 center,Vec3 scale,Color color,int detail) {
    FloraProfile shape[11]={{0,0},{1,0},{1,0}};
    for (int i=1;i<=8;i++) {
        float a=i*LEAF_PI/16;
        shape[i+2]=(FloraProfile){i<8?cosf(a):0,sinf(a)};
    }
    flora_lathe(m,r,center,scale,0,0,shape,11,detail>10?14:9,color,false);
}
static const FloraProfile trunk_profile[]={{0,0},{1.45f,0},{1.15f,.10f},{.93f,.35f},
                                           {.86f,.70f},{.8f,1},{0,1}};
static void flora_trunk(Mesh *m,ModelRoot r,Vec3 scale,float y,Color bark,int detail) {
    size_t first=m->count;
    flora_lathe(m,r,V3(0,y,0),scale,0,0,trunk_profile,
                sizeof trunk_profile/sizeof *trunk_profile,detail>10?20:12,bark,false);
    mesh_plant_pigment(m,first,1,0);
}
static void conifer(Mesh *m,ModelRoot r,uint32_t seed,int detail,bool snow) {
    static const FloraProfile tier[]={{0,.12f},{.70f,.04f},{1,0},{.78f,.20f},
                                      {.47f,.49f},{.16f,.83f},{0,1}};
    /* Source pine-tier profile-curve resamples smooth spans but retains
       the sharp hem. The distant tier keeps the original cheap silhouette. */
    static const FloraProfile curved[]={{0,.12f},{.36f,.072f},{.70f,.04f},{1,0},
        {.89f,.078f},{.78f,.20f},{.63f,.33f},{.47f,.49f},{.30f,.66f},{.16f,.83f},{.068f,.93f},{0,1}};
    const int tiers=snow?4:3;
    Color bark=flora_tint(RGB(.50f,.32f,.23f),.1f,seed);
    flora_trunk(m,r,V3(.30f,2.6f,.30f),-.2f,bark,detail);
    Color leaf=snow?RGB(.82f,.90f,.94f):RGB(.23f,.50f,.34f);
    for (int i=0;i<tiers;i++) {
        float width=2.f*(1.f-.27f*i);
        size_t crown=m->count;
        float bend=.07f*(flora_roll(seed,23+i)-.5f),pitch=.055f*(flora_roll(seed,35+i)-.5f);
        const FloraProfile *profile=detail>10?curved:tier;
        int rings=detail>10?(int)(sizeof curved/sizeof *curved):(int)(sizeof tier/sizeof *tier);
        flora_lathe(m,r,V3(bend,1.4f+1.25f*i,0),V3(width,2.3f,width),pitch,0,profile,
                    rings,detail>10?20:12,flora_tint(leaf,.22f,seed+i),true);
        if(!snow)mesh_surface_range(m,crown,leaf_surface_preset("leaf"),false);
        mesh_plant_pigment(m,crown,0,snow?.15f:1.f);
        mesh_vertex_weight(m,crown,.25f+.10f*i);
    }
}
/* A rooted, crooked sapling growing toward the light. Its continuous
   taper and buttress rings avoid disconnected cylinders. */
static void painted_trunk(Mesh *m,ModelRoot r,Vec3 end,float radius,
                          Color bark,uint32_t seed,int detail) {
    const int rings=detail>10?12:6,sides=detail>10?20:10;
    size_t first=m->count;
    Vertex previous[21],next[21];
    float phase=LEAF_TAU*flora_roll(seed,35);
    for(int i=0;i<=rings;i++) {
        float t=i/(float)rings;
        Vec3 center=V3(end.x*t*t,end.y*t-.18f,end.z*t*t);
        float rad=radius*(1-.48f*t+.52f*expf(-t*13.f));
        for(int j=0;j<=sides;j++) {
            float a=LEAF_TAU*j/sides;
            float rr=rad*(1+.08f*sinf(3*a+phase)*(1-t));
            Vec3 n=vunit(V3(cosf(a),.075f,sinf(a)));
            float bark_stroke=leaf_noise(cosf(a)*5.5f+t*.9f,sinf(a)*5.5f+t*2.8f);
            float side=.87f+.10f*sinf(a+phase)+.045f*sinf(3*a+phase)+.12f*(bark_stroke-.5f);
            next[j]=(Vertex){model_point(r,vadd(center,V3(rr*cosf(a),0,rr*sinf(a)))),
                             rotate_y(n,r.yaw),shade(bark,side)};
            if(i&&j) {
                mesh_triangle(m,previous[j-1],next[j-1],previous[j]);
                mesh_triangle(m,previous[j],next[j-1],next[j]);
            }
        }
        memcpy(previous,next,(size_t)(sides+1)*sizeof *next);
    }
    mesh_plant_pigment(m,first,1,0);
}
static void quote_tree(Mesh *m,ModelRoot r,uint32_t seed,int detail) {
    /* Pendant quote marks, each a continuous teardrop with a bent tip.
       Every tree shares the visual grammar but not the silhouette. */
    FloraProfile drop[16];
    for(int i=0;i<=6;i++) {
        float a=(-.5f+.5f*i/6)*LEAF_PI;
        drop[i]=(FloraProfile){i?cosf(a):0.f,sinf(a)};
    }
    for(int i=1;i<=9;i++) {
        float y=i/4.5f;
        drop[6+i]=(FloraProfile){i<9?powf(cosf(LEAF_PI*.25f*y),1.3f):0.f,y};
    }
    Vec3 end=V3(.48f*(2*flora_roll(seed,14)-1),3.34f+.30f*flora_roll(seed,15),
                .40f*(2*flora_roll(seed,16)-1));
    Color bark=flora_tint(RGB(.82f,.75f,.63f),.10f,seed);
    painted_trunk(m,r,end,.27f,bark,seed,detail);
    for(int side=-1;side<=1;side+=2) {
        uint32_t h=leaf_hash(seed+55u+(unsigned)(side+1));
        float spread=.96f+.12f*flora_roll(h,4);
        float height=4.08f+.26f*flora_roll(h,9);
        Vec3 at=vadd(V3(end.x*.65f,end.y*.88f,end.z),V3(side*spread,.25f,0));
        model_bone(m,r,vmul(end,.72f),at,.11f,.045f,bark);
        Color gold=flora_tint(RGB(.76f,.68f,.29f),.25f,h);
        if(flora_roll(seed,38)>.73f) gold=flora_tint(RGB(.79f,.63f,.35f),.10f,h);
        size_t crown=m->count;
        flora_lathe(m,r,V3(end.x*.65f+side*spread,height,end.z),
                    V3(.72f+.13f*flora_roll(h,17),.91f+.14f*flora_roll(h,18),
                       .62f+.13f*flora_roll(h,19)),LEAF_PI+(flora_roll(h,21)-.5f)*.26f,
                    side*(-.24f-.26f*flora_roll(h,22)),drop,16,detail>10?14:9,gold,false);
        LeafSurface luminous=*leaf_surface_preset("leaf");
        luminous.emission=.08f;
        mesh_surface_range(m,crown,&luminous,false);
        mesh_plant_pigment(m,crown,0,.36f);
        mesh_vertex_weight(m,crown,.40f);
    }
}
static void flora_boulder(Mesh *m,ModelRoot r,uint32_t seed,Biome biome,int detail) {
    FloraSculpt kind=(FloraSculpt)(SCULPT_ROCK_A+(int)(3*flora_roll(seed,11)));
    const bool south=biome==STEPPE || biome==SABLE, frost=biome==SNOW || biome==CROWN;
    if(south) flora_sculpt(m,r,kind,V3(0,.80f,0),V3(.90f,1.50f,.85f),
                           flora_tint(RGB(.95f,.70f,.50f),.12f,seed),detail,false);
    else if(frost) flora_sculpt(m,r,kind,V3(0,.50f,0),V3(1.10f,.95f,.95f),
                                flora_tint(RGB(.80f,.90f,1.f),.10f,seed),detail,false);
    else flora_sculpt(m,r,kind,V3(0,.50f,0),V3(1.15f,.95f,1.0f),
                      flora_tint(RGB(.74f,.72f,.80f),.12f,seed),detail,true);
}

static void quartz_spires(Mesh *m, ModelRoot r, uint32_t seed, Color tint) {
    size_t first=m->count;
    for (int i = -1; i <= 1; ++i) {
        const float h = i ? 1.5f + .45f * flora_roll(seed, i + 1) : 3.2f;
        const float x = i * .53f, radius = i ? .27f : .58f;
        model_bone(m, r, V3(x, -.15f, 0), V3(x + i * .27f, h * .72f, .08f), radius * .65f, radius,
                   shade(tint, .87f + .16f * flora_roll(seed, i + 4)));
        mesh_tube(m, model_point(r, V3(x + i * .27f, h * .72f, .08f)),
                  model_point(r, V3(x + i * .42f, h, .11f)), radius * r.scale, .003f, 5, tint);
    }
    LeafSurface crystal=*leaf_surface_preset("jade");
    crystal.roughness=.44f;crystal.reflection=.3f;
    mesh_surface_range(m,first,&crystal,false);
}

static void fen_reeds(Mesh *m, ModelRoot r, uint32_t seed) {
    for (int i = 0; i < 4; ++i) {
        float a = i * LEAF_PI * .5f, x = .32f * cosf(a), z = .32f * sinf(a);
        float h = 1.2f + 1.25f * flora_roll(seed, i + 5);
        Vec3 foot = V3(x, 0, z), top = V3(x * 1.52f, h, z * 1.55f);
        model_bone(m, r, foot, top, .045f, .02f, RGB(.52f, .62f, .30f));
        if (i % 2 == 0)
            model_bone(m, r, vadd(top, V3(0, -.40f, 0)), vadd(top, V3(0, -.08f, 0)), .062f, .064f,
                       RGB(.42f, .27f, .18f));
        Vec3 a0 = model_point(r, V3(x - .045f, .26f, z)),
             a1 = model_point(r, V3(x + .045f, .26f, z));
        mesh_flat(m, a0, a1, model_point(r, V3(x + .35f, h * .72f, z + .19f)),
                  RGB(.39f, .59f, .29f));
    }
}

void model_tree(Mesh *m, ModelRoot r, Biome b, uint32_t seed, int d) {
    if (b == SNOW || b == CROWN || (b == CRAGS && seed % 3 == 0) ||
        (b == MEADOW && seed % 4 == 0)) {
        conifer(m, r, seed, d, b == SNOW || b == CROWN);
        return;
    }
    if (b == SABLE || b == STEPPE) {
        const Color cactus = shade(RGB(.30f, .55f, .32f), .88f + .28f * flora_roll(seed, 4));
        joint(m, r, V3(0, -.13f, 0), V3(0, 2.6f, 0), .29f, .23f, cactus);
        for (int i = -1; i <= 1; i += 2) {
            const float h = 1.22f + i * .22f;
            joint(m, r, V3(0, h, 0), V3(i * .60f, h + .10f, 0), .15f, .16f, cactus);
            joint(m, r, V3(i * .60f, h + .10f, 0), V3(i * .66f, h + .99f + i * .11f, 0), .16f, .12f,
                  cactus);
        }
        return;
    }
    if (b == CRAGS) {
        quartz_spires(m, r, seed, RGB(.62f, .86f, .96f));
        return;
    }
    if (b == FEN && seed % 4 < 2) {
        fen_reeds(m,r,seed);
        return;
    }
    if (b == JADE) {
        quote_tree(m,r,seed,d);
        return;
    }
    if (b == FEN) {
        flora_trunk(m,r,V3(.38f,2.6f,.38f),-.3f,flora_tint(RGB(.50f,.40f,.32f),.1f,seed),d);
        size_t crown=m->count;
        flora_dome(m,r,V3(0,1.5f,0),V3(3.3f,1.6f,3.3f),
               flora_tint(RGB(.16f,.38f,.32f),.15f,seed),d);
        flora_dome(m,r,V3(0,2.3f,0),V3(2.6f,1.5f,2.6f),
               flora_tint(RGB(.38f,.60f,.42f),.20f,seed),d);
        mesh_plant_pigment(m,crown,0,1);
        mesh_vertex_weight(m,crown,.28f);
        return;
    }
    /* One joined painted mass, not several intersecting ellipsoids. */
    Vec3 end=V3(.60f*(flora_roll(seed,14)-.5f),2.78f,.55f*(flora_roll(seed,16)-.5f));
    painted_trunk(m,r,end,.28f,flora_tint(RGB(.50f,.36f,.24f),.12f,seed),seed,d);
    Color leaves=flora_tint(RGB(.46f,.68f,.31f),.25f,seed);
    if(flora_roll(seed,29)<.3f) leaves=flora_tint(RGB(.37f,.54f,.35f),.10f,seed);
    size_t crown=m->count;
    flora_sculpt(m,r,SCULPT_CROWN,V3(end.x,3.52f,end.z),
                 V3(2.03f+.24f*flora_roll(seed,31),1.60f+.15f*flora_roll(seed,32),
                    1.8f+.48f*flora_roll(seed,33)),leaves,d,false);
    mesh_surface_range(m,crown,leaf_surface_preset("leaf"),false);
    mesh_plant_pigment(m,crown,0,1);
    mesh_vertex_weight(m,crown,.44f);
}

static void building_box(Mesh *m, ModelRoot r, float x, float y, float z, float sx, float sy,
                         float sz, Color c) {
    /* Trim and broad wall panels get a small continuous edge; the original
       footprint is unchanged and the seam reads as hand-carved timber. */
    float bevel=fminf(.075f,fminf(sx,fminf(sy,sz))*.20f);
    if(bevel>.015f)
        mesh_beveled_box(m,model_point(r,V3(x,y,z)),V3(sx,sy,sz),bevel,r.yaw,c);
    else mesh_box(m,model_point(r,V3(x,y,z)),V3(sx,sy,sz),r.yaw,c);
}
/* The original architect-window rule uses round/arched paper in orchard
   hamlets, broad marsh glazing, and iron-framed rectangles in human towns.
   Frame dimensions are local to the existing room wall; no collision change. */
static void culture_stack(Mesh *m,ModelRoot r,float x,float z,float base,float height,Color brick,bool metal) {
    size_t first=m->count;
    building_box(m,r,x,base+height*.5f,z,.24f,height*.5f,.27f,brick);
    building_box(m,r,x,base+height-.06f,z,.34f,.08f,.37f,shade(brick,1.15f));
    building_box(m,r,x,base+height+.015f,z,.18f,.015f,.20f,RGB(.20f,.18f,.19f));
    for(int k=1;k<4;k++) {
        float y=base+height*k*.23f;
        building_box(m,r,x,y,z,.245f,.018f,.275f,shade(brick,.74f));
    }
    mesh_surface_range(m,first,leaf_surface_preset(metal?"iron":"stone"),false);
}
static void culture_medallion(Mesh *m,ModelRoot r,Vec3 p,float radius,Color c,bool flower) {
    size_t first=m->count;
    model_ellipsoid(m,r,p,V3(radius,radius,.055f),18,shade(c,.70f));
    if(flower) {
        for(int i=0;i<6;i++) {
            float a=LEAF_TAU*i/6;
            model_ellipsoid(m,r,vadd(p,V3(radius*.43f*cosf(a),radius*.43f*sinf(a),.06f)),
                           V3(radius*.26f,radius*.26f,.041f),10,c);
        }
        model_ellipsoid(m,r,vadd(p,V3(0,0,.09f)),V3(radius*.19f,radius*.19f,.035f),10,RGB(.98f,.75f,.35f));
    }
    mesh_surface_range(m,first,leaf_surface_preset("gold"),false);
}
static void cottage_lamp(Mesh *m, ModelRoot r, float x, float y, float z) {
    model_bone(m,r,V3(x,y+.33f,z-.30f),V3(x,y+.33f,z),.047f,.046f,wood);
    model_bone(m,r,V3(x,y+.20f,z),V3(x,y+.33f,z),.028f,.026f,wood);
    ModelRoot cage={model_point(r,V3(x,y,z)),r.yaw,r.scale};
    Color paper=RGB(.96f,.78f,.43f),carved=RGB(.43f,.29f,.22f);
    size_t first=m->count;
    sphere(m,cage,V3(0,0,0),V3(.135f,.18f,.135f),paper,16);
    LeafSurface rice=*leaf_surface_preset("paper");rice.emission=.38f;
    mesh_surface_range(m,first,&rice,false);
    /* Real cut-through star and diamond apertures, copied six times from
       the original game sculpt catalogue. */
    first=m->count;
    if(!game_sculpt_part(m,SC_LANTERN_CAGE,true,cage,V3(0,0,0),V3(.44f,.44f,.44f),carved)){
        for(int i=0;i<6;i++){
            float a=i*LEAF_TAU/6;
            ModelRoot panel={model_point(cage,rotate_y(V3(0,0,.166f),a)),cage.yaw+a,r.scale};
            building_box(m,panel,-.096f,0,0,.014f,.161f,.012f,carved);
            building_box(m,panel,.096f,0,0,.014f,.161f,.012f,carved);
        }
    }
    for(int j=-1;j<=1;j+=2)
        model_bone(m,cage,V3(0,j*.16f,0),V3(0,j*.215f,0),.194f,.145f,carved);
    LeafSurface timber=*leaf_surface_preset("wood");timber.amount=.12f;
    mesh_surface_range(m,first,&timber,true);
}
static void wall_emblem(Mesh *m, ModelRoot r, Vec3 c, float radius, int teeth, Color color) {
    if(teeth>=10&&precision_gear_part(m,r,vadd(c,V3(0,0,.075f)),radius*1.22f,0,0,0,true,color))return;
    float z = c.z + .075f;
    for (int k = 0; k < teeth; ++k) {
        float a = k * LEAF_TAU / teeth, b = (k + 1) * LEAF_TAU / teeth;
        model_bone(m, r, V3(c.x + radius * cosf(a), c.y + radius * sinf(a), z),
                   V3(c.x + radius * cosf(b), c.y + radius * sinf(b), z), .051f, .051f, color);
        if (teeth > 6)
            model_bone(m, r, V3(c.x + radius * cosf(a), c.y + radius * sinf(a), z),
                       V3(c.x + radius * 1.23f * cosf(a), c.y + radius * 1.23f * sinf(a), z), .055f,
                       .057f, color);
    }
}
static void facade_culture(Mesh *m, const Building *b, ModelRoot r, float w, float l, float h,
                           float rise, float top, float d, unsigned var, Color wall, Color roof) {
    Color glaze = RGB(.80f, .61f, .30f), dark = shade(wall, .66f);
    bool hall = b->role == HALL, workshop = b->role == WORKSHOP;
    /* Room shell emits real facades on all polygon/rectangular edges;
       former duplicate windows on imaginary box walls floated around round cottages. */
    switch (b->town) {
    case 0: /* Petalbrook's paper-lantern cages and capped roof finial. */
        cottage_lamp(m, r, -w * .75f, 1.63f, l + .49f);
        cottage_lamp(m, r, w * .75f, 1.63f, l + .49f);
        if(hall)game_sculpt_part(m,SC_MOON_RELIEF,true,r,V3(0,h-.40f,l+.24f),V3(.58f,.58f,.58f),RGB(1,1,1));
        else culture_medallion(m,r,V3(0,h-.40f,l+.18f),.32f,glaze,true);
        if (hall || workshop || var == 2) {
            if(!game_sculpt_part(m,SC_FINIAL,true,r,V3(0,top+rise-.13f,0),V3(.65f,1.12f,.65f),RGB(1,1,1)))
                model_bone(m,r,V3(0,top+rise-.13f,0),V3(0,top+rise+.54f,0),.12f,.026f,glaze);
            size_t orb=m->count;
            sphere(m,r,V3(0,top+rise+.20f,0),V3(.17f,.20f,.17f),RGB(.52f,.83f,.78f),12);
            LeafSurface jade=*leaf_surface_preset("jade");jade.emission=.32f;
            mesh_surface_range(m,orb,&jade,false);
        }
        break;
    case 1: /* Sunreed's brick plaque, rail ironwork, and tall stacks. */
        building_box(m, r, 0, h - .53f, l + .27f, .74f, .195f, .12f, RGB(.59f, .35f, .25f));
        wall_emblem(m, r, V3(w * .60f, h - .52f, l + .28f), .34f, 10, RGB(.50f, .52f, .47f));
        culture_stack(m,r,w*.62f,-d*.42f,top,.95f+rise+var*.21f,dark,false);
        if(hall||workshop||b->role==STOREHOUSE)
            culture_stack(m,r,-w*.60f,-d*.44f,top,1.45f+rise,dark,false);
        break;
    case 2: /* Whitepine's swept snow gable and diagonal weather bracing. */
        culture_stack(m,r,w*.48f,-d*.50f,top,1.15f+rise,dark,false);
        for (int i = -1; i <= 1; i += 2) {
            model_bone(m, r, V3(i * w * .94f, .64f, l + .23f), V3(i * w * .53f, h * .90f, l + .23f),
                       .073f, .088f, wood);
            building_box(m, r, i * w * .72f, h - .16f, l + .27f, w * .25f, .08f, .10f,
                         RGB(.84f, .83f, .74f));
        }
        break;
    case 3: /* Lotus Landing's marsh deck, rail and painted plank strip. */
        if(hall||b->role==SHOP)game_sculpt_part(m,SC_LOTUS,true,r,V3(0,h-.40f,l+.24f),V3(.36f,.36f,.36f),RGB(1,1,1));
        building_box(m, r, 0, .09f, l + .41f, w + .16f, .14f, .49f, shade(wood, .90f));
        for (int i = -1; i <= 1; i += 2) {
            building_box(m, r, i * w * .77f, .43f, l + .69f, w * .21f, .055f, .055f, wood);
            model_bone(m, r, V3(i * w * .91f, -.28f, l + .73f), V3(i * w * .91f, .60f, l + .73f),
                       .105f, .090f, wood);
            wall_emblem(m, r, V3(i * w * .65f, 1.04f, l + .20f), .23f, 5, glaze);
        }
        break;
    case 4: /* Goldgrain combines granary gambrels and mill blades. */
        if (hall || workshop || b->role == STOREHOUSE) {
            float cy = top + .55f * rise;
            culture_stack(m,r,-w*.58f,-d*.40f,top,.65f+rise,dark,false);
            model_bone(m, r, V3(0, cy, l + .17f), V3(0, cy, l + .50f), .29f, .26f, glaze);
            for (int i = 0; i < 4; ++i) {
                float a = .38f + i * LEAF_PI * .50f;
                /* Flat timber mill sails: broad panel and real diagonal spar. */
                Vec3 p=V3(.24f*sinf(a),cy+.24f*cosf(a),d+.42f);
                Vec3 q=V3(1.12f*sinf(a),cy+1.12f*cosf(a),d+.42f);
                Vec3 off=V3(.15f*cosf(a),-.15f*sinf(a),0);
                mesh_flat(m,model_point(r,vsub(p,off)),model_point(r,vsub(q,off)),model_point(r,vadd(q,off)),shade(roof,1.24f));
                mesh_flat(m,model_point(r,vsub(p,off)),model_point(r,vadd(q,off)),model_point(r,vadd(p,off)),shade(roof,1.24f));
                model_bone(m,r,p,q,.042f,.035f,wood);
            }
        } else {
            building_box(m, r, 0, h - .47f, l + .27f, .57f, .11f, .093f, glaze);
        }
        break;
    case 5: /* Ironvale's forged slate and mineral signs. */
        culture_stack(m,r,-w*.54f,-d*.42f,top,1.9f+rise,RGB(.32f,.34f,.39f),true);
        if(hall||workshop)culture_stack(m,r,w*.46f,-d*.40f,top,1.4f+rise,RGB(.32f,.34f,.39f),true);
        wall_emblem(m, r, V3(w * .72f, h - .55f, l + .32f), .28f, 6, glaze);
        mesh_tube(m, model_point(r, V3(w * .74f, 1.18f, l + .51f)),
                  model_point(r, V3(w * .71f, 1.72f, l + .47f)), .21f, .014f, 6,
                  RGB(.31f, .77f, .82f));
        break;
    }
    if (b->role == HOME) {
        const float x = (b->seed & 1u) ? -w * .71f : w * .71f;
        building_box(m, r, x, .30f, l + .39f, .66f, .20f, .19f, wood);
        for (int i = 0; i < (int)var + 2; ++i) {
            float dx = -.48f + i * .24f;
            model_bone(m, r, V3(x + dx, .48f, l + .39f), V3(x + dx + .06f, .71f, l + .38f), .035f,
                       .014f, RGB(.40f, .60f, .28f));
            sphere(m, r, V3(x + dx + .06f, .72f, l + .39f), V3(.075f, .051f, .072f),
                   b->town == 0 ? RGB(.83f, .53f, .58f) : glaze, 7);
        }
    }
}
/* Native geometry for the reference room-layout/furniture-parts contract.
   Local furniture sizes are full widths; mesh_box uses half extents. */
typedef struct {
    Mesh *mesh;
    ModelRoot root;
    Color wood, plank, linen, stone, yellow;
} RoomDrawing;
static void room_box(const RoomDrawing *r, float x, float y, float z,
                     float w, float h, float d, Color c) {
    building_box(r->mesh, r->root, x, y, z, .5f*w, .5f*h, .5f*d, c);
}
static void room_egg(const RoomDrawing *r, float x, float y, float z,
                     float w, float h, float d, Color c) {
    sphere(r->mesh, r->root, V3(x,y,z), V3(w,h,d), c, 9);
}
static void room_jar(const RoomDrawing *r,float x,float y,float z,float h,Color c){
    /* A shallow glazed vessel with a lip and real hollow opening; cache the
       canonical rotational surface rather than stacking cylinder props. */
    static Mesh jar;
    if(!jar.count){
        const LathePoint profile[]={{0,0},{.55f,0},{.75f,.08f},{.98f,.34f},
           {1,.56f},{.80f,.76f},{.58f,.88f},{.65f,.94f},{.68f,1},
           {.44f,1},{.42f,.91f},{.48f,.82f},{.56f,.60f},{.50f,.28f},{0,.14f}};
        mesh_revolve_profile(&jar,profile,sizeof profile/sizeof profile[0],20,true,NULL,NULL);
    }
    size_t first=r->mesh->count;
    if(jar.count)mesh_append_pose(r->mesh,&jar,(Transform){model_point(r->root,V3(x,y,z)),V3(.125f,h,.125f),quat_axis(V3(0,1,0),r->root.yaw)},c);
    else model_bone(r->mesh,r->root,V3(x,y,z),V3(x,y+h,z),.10f,.08f,c);
    mesh_surface_range(r->mesh,first,leaf_surface_preset("jade"),false);
}
static void room_table(const RoomDrawing *r, float x, float z, float w, float d, float h) {
    room_box(r,x,h,z,w,.08f,d,r->plank);
    for (int dx=-1; dx<=1; dx+=2)
        for (int dz=-1; dz<=1; dz+=2)
            room_box(r,x+dx*w*.41f,h*.5f,z+dz*d*.39f,.09f,h,.09f,r->wood);
}
static void room_shelf(const RoomDrawing *r, float x, float z, float w, float d) {
    room_box(r,x,.87f,z-d*.45f,w,1.74f,.08f,r->wood);
    for (int k=-1;k<=1;k+=2)
        room_box(r,x+k*(.5f*w-.045f),.87f,z,.09f,1.74f,d,r->wood);
    for (int i=0;i<3;++i) {
        float y=.24f+i*.51f;
        room_box(r,x,y,z+.04f,w-.08f,.06f,d+.14f,r->plank);
        for (int j=0;j<2;++j)
            room_jar(r,x+(j ? 1 : -1)*.22f*w,y+.035f,z,.23f,(i+j)%2 ? r->linen : r->yellow);
    }
}
static void room_chest(const RoomDrawing *r, float x, float z, float w, float d) {
    room_box(r,x,.23f,z,w,.46f,d,r->wood);
    room_box(r,x,.48f,z,w,.09f,d,r->plank);
    room_box(r,x,.31f,z+d*.51f,.14f,.14f,.04f,r->yellow);
}
static void room_floor_contents(Mesh *m,const Building *b,ModelRoot root,int floor) {
    RoomPlan plan=room_plan(b);float scale=room_scale(plan,floor==1),w=b->width*scale,d=b->length*scale;
    const RoomDrawing rr={m,root,RGB(.43f,.26f,.16f),RGB(.67f,.44f,.25f),
        b->town==3?RGB(.43f,.69f,.65f):b->town==5?RGB(.62f,.54f,.70f):RGB(.76f,.45f,.39f),
        RGB(.52f,.54f,.56f),RGB(.91f,.72f,.37f)};
    const RoomDrawing *r=&rr;int planks=(int)ceilf(w/.45f);
    for(int i=0;i<planks;i++){
        float width=(w-.18f)/planks,x=(i+.5f)*width-(w-.18f)*.5f;
        float depth=plan.round?(d-.23f)*sqrtf(fmaxf(0,1-powf(fabsf(x)/(.5f*w),2)))*.87f:d-.18f;
        size_t start=m->count;
        room_box(r,x,-.023f,0,width-.012f,.054f,depth,shade(r->plank,.86f+.18f*flora_roll(b->seed,i)));
        mesh_architecture_pigment(m,start,LEAF_PAINT_TIMBER);
    }
    /* Embroidered textile border, not an untextured flat rectangle. */
    float rw=fminf(2.55f,w*.37f),rd=fminf(2.65f,d*.36f),rz=d*.20f;
    room_box(r,0,.015f,rz,rw,.025f,rd,r->linen);
    for(int i=-1;i<=1;i+=2){
        room_box(r,i*(rw*.5f-.055f),.031f,rz,.045f,.006f,rd-.05f,r->yellow);
        room_box(r,0,.031f,rz+i*(rd*.5f-.055f),rw-.05f,.006f,.045f,r->yellow);
    }
    for(int i=-1;i<=1;i++)mesh_ring(m,model_point(root,V3(i*rw*.22f,.041f,rz)),.11f,.021f,16,r->yellow);
    RoomContents contents=room_contents(b,floor);
    for(size_t k=0;k<contents.count;k++){
        RoomSlot f=contents.slots[k];float x=f.x,z=f.z,a=f.width,c=f.depth;
        size_t first=m->count;
        switch(f.kind){
        case ROOM_BED:
            room_box(r,x,.21f,z,a,.23f,c,r->wood);
            room_box(r,x,.40f,z,a-.07f,.15f,c-.08f,RGB(.86f,.83f,.70f));
            room_box(r,x,.50f,z+.14f,a-.08f,.10f,c*.65f,r->linen);
            room_egg(r,x,.54f,z-c*.34f,a*.39f,.09f,.23f,RGB(.95f,.91f,.80f));
            room_box(r,x,.53f,z-c*.5f,a,.63f,.09f,r->wood);break;
        case ROOM_TABLE:
            room_table(r,x,z,a,c,.57f);room_jar(r,x-.12f,.64f,z,.17f,r->stone);
            room_egg(r,x+.19f,.67f,z,.10f,.08f,.10f,r->yellow);break;
        case ROOM_STOOL:room_table(r,x,z,a,c,.39f);break;
        case ROOM_BENCH:room_table(r,x,z,a,c,.37f);break;
        case ROOM_SHELF:case ROOM_GOODS:room_shelf(r,x,z,a,c);break;
        case ROOM_CHEST:room_chest(r,x,z,a,c);break;
        case ROOM_HEARTH:
            room_box(r,x,.22f,z,a,.44f,c,r->stone);room_box(r,x,.72f,z-.18f,a,1.0f,.18f,r->stone);
            mesh_architecture_pigment(m,first,LEAF_PAINT_BRICK);
            room_box(r,x,1.18f,z,a+.12f,.15f,c+.15f,r->plank);
            room_box(r,x,.49f,z+.1f,a*.67f,.48f,.12f,RGB(.20f,.13f,.12f));
            room_egg(r,x,.48f,z+.20f,.25f,.15f,.12f,RGB(1,.50f,.18f));break;
        case ROOM_PARTITION:
            room_box(r,x,.80f,z,a,1.60f,c,RGB(.87f,.77f,.59f));
            room_box(r,x,1.62f,z,a+.08f,.11f,c+.04f,r->wood);
            for(int i=-1;i<=1;i+=2)room_box(r,x+i*.49f*a,.80f,z,.13f,1.62f,c+.03f,r->wood);
            break;
        case ROOM_DISPLAY:
            room_table(r,x,z,a,c,.74f);room_box(r,x,.80f,z,a*.65f,.10f,c*.72f,r->linen);
            for(int i=-1;i<=1;i++)room_jar(r,x+i*.27f,.88f,z,.23f,i?r->yellow:r->linen);break;
        case ROOM_COUNTER:
            room_box(r,x,.43f,z,a,.86f,c,r->wood);room_box(r,x,.90f,z,a+.08f,.11f,c+.12f,r->plank);
            for(int i=0;i<4;i++)room_egg(r,x+(i-1.5f)*.37f,1.04f,z,.13f,.13f,.13f,i%2?r->linen:r->yellow);break;
        case ROOM_WORKBENCH:
            room_table(r,x,z,a,c,.71f);room_box(r,x+.20f,.81f,z,.34f,.13f,.12f,r->stone);
            room_box(r,x-.19f,.78f,z,.28f,.065f,.07f,r->wood);break;
        case ROOM_ANVIL:
            room_box(r,x,.21f,z,.48f,.42f,.50f,r->wood);room_box(r,x,.45f,z,.50f,.18f,.41f,r->stone);
            room_box(r,x,.61f,z,a,.17f,.33f,RGB(.33f,.35f,.40f));
            model_bone(m,root,V3(x+.30f,.62f,z),V3(x+.61f,.60f,z),.14f,.025f,r->stone);break;
        case ROOM_CRATE:room_box(r,x,.30f,z,a,.60f,c,r->plank);
            room_box(r,x,.32f,z+c*.51f,a,.09f,.045f,r->wood);break;
        case ROOM_SACK:room_egg(r,x,.32f,z,a*.5f,.34f,c*.5f,RGB(.84f,.71f,.47f));break;
        case ROOM_STAIRS:break; /* dedicated stair mesh below */
        case ROOM_COUNCIL:
            room_table(r,x,z,a,c,.72f);for(int i=-1;i<=1;i++)room_egg(r,x+i*.48f,.82f,z,.12f,.04f,.09f,r->yellow);break;
        }
    }
    cottage_lamp(m,root,0,(floor==1?plan.upper_height:plan.level)-.57f,0);
}
void model_room_door(Mesh *m,const Building *b,float angle){
    if(!room_door_valid(b))return;
    if(model_source_room_door(m,b,angle))return;
    RoomPlan p=room_plan(b);Vec3 hinge,tip;room_door_segment(p,angle,&hinge,&tip);
    float width=xzdist(hinge,tip),h=p.door_height-.065f;
    ModelRoot r={room_world(b,hinge),b->yaw+angle,1};
    Color timber=b->town==1?RGB(.45f,.31f,.24f):b->town==3?RGB(.42f,.56f,.39f):RGB(.49f,.27f,.16f);
    Color brace=shade(timber,.66f),golden=RGB(.85f,.65f,.29f);
    int boards=6;float w=width/boards;
    for(int k=0;k<boards;k++){
        size_t start=m->count;
        building_box(m,r,(k+.5f)*w,h*.5f,0,w*.496f,h*.5f,.055f,
                     shade(timber,.90f+.18f*flora_roll(b->seed,(unsigned)k)));
        mesh_architecture_pigment(m,start,LEAF_PAINT_TIMBER);
    }
    for(int side=-1;side<=1;side+=2){
        for(int k=0;k<2;k++)building_box(m,r,width*.5f,h*(k?.74f:.27f),side*.068f,width*.49f,.047f,.025f,brace);
        sphere(m,r,V3(width-.15f,h*.51f,side*.10f),V3(.063f,.060f,.045f),golden,12);
    }
    for(int k=0;k<2;k++){
        Vec3 at=V3(.035f,h*(k?.76f:.24f),0);
        model_bone(m,r,vadd(at,V3(0,-.075f,0)),vadd(at,V3(0,.075f,0)),.037f,.037f,RGB(.24f,.24f,.25f));
    }
}
static void room_entrance_mark(Mesh *m, ModelRoot r, const Building *b, float w, float l) {
    if (b->role != SHOP && b->role != WORKSHOP && b->role != STOREHOUSE && b->role != HALL)
        return;
    static const Color sign[] = {[SHOP]={.30f,.65f,.43f,1},[WORKSHOP]={.55f,.33f,.20f,1},
        [STOREHOUSE]={.76f,.59f,.26f,1},[HALL]={.35f,.36f,.69f,1}};
    const Color sign_wood=RGB(.32f,.20f,.17f), mark_gold=RGB(.96f,.80f,.40f);
    float x=w*.66f, y=2.275f,z=l+.53f;
    building_box(m,r,x,y+.60f,z,.05f,.05f,.325f,sign_wood);
    building_box(m,r,x,y,z,.44f,.325f,.07f,sign_wood);
    building_box(m,r,x,y,z+.09f,.385f,.27f,.03f,sign[b->role]);
    z+=.15f;
    switch (b->role) {
    case SHOP:
        sphere(m,r,V3(x,y-.035f,z),V3(.19f,.17f,.055f),mark_gold,10);
        mesh_arch(m,r,V3(x,y+.08f,z),.088f,.10f,.021f,.022f,10,RGB(1,.87f,.54f));
        for (int i=-3;i<=3;++i)
            building_box(m,r,i*.37f,2.59f,l+.66f,.185f,.043f,.525f,
                         i%2 ? RGB(.94f,.82f,.56f) : sign[SHOP]);
        break;
    case WORKSHOP:
        model_bone(m,r,V3(x-.22f,y+.12f,z),V3(x+.11f,y-.18f,z),.035f,.035f,mark_gold);
        model_bone(m,r,V3(x+.03f,y+.01f,z),V3(x+.19f,y+.18f,z),.058f,.064f,RGB(.88f,.90f,.92f));
        break;
    case STOREHOUSE:
        for (int i=-1;i<=1;i+=2)
            building_box(m,r,x+i*.14f,y-.05f,z,.10f,.115f,.038f,mark_gold);
        break;
    case HALL:
        building_box(m,r,x,y-.012f,z,.04f,.21f,.038f,mark_gold);
        building_box(m,r,x+.115f,y+.12f,z,.135f,.075f,.038f,mark_gold);
        break;
    default:break;
    }
}
static void room_platform(Mesh *m, ModelRoot r, RoomPlan p, bool upper, float top,
                          float depth, float border, Color c) {
    float y=top-depth;
    for(unsigned i=0;i<p.sides;++i) {
        Vec3 a=vmul(room_corner(p,upper,i),border),b=vmul(room_corner(p,upper,(i+1)%p.sides),border);
        Vec3 p0=model_point(r,V3(a.x,y,a.z)),p1=model_point(r,V3(b.x,y,b.z));
        Vec3 p2=model_point(r,V3(a.x,top,a.z)),p3=model_point(r,V3(b.x,top,b.z));
        mesh_flat(m,p0,p1,p3,shade(c,.78f));
        mesh_flat(m,p0,p3,p2,shade(c,.78f));
        mesh_flat(m,model_point(r,V3(0,top,0)),p2,p3,c);
    }
}
static void painted_wall_box(Mesh *m,ModelRoot face,float x,float y,float z,float sx,float sy,float sz,
                             Color color,const Building *b){
    size_t first=m->count;building_box(m,face,x,y,z,sx,sy,sz,color);
    LeafPaintPattern pattern=b->town==1?LEAF_PAINT_BRICK:b->town==5?LEAF_PAINT_CUTSTONE:LEAF_PAINT_PLASTER;
    mesh_architecture_pigment(m,first,pattern);
}
static void room_panel_with_windows(Mesh *m,ModelRoot face,float x,float width,float height,
                                    const Building *b,unsigned face_id,bool doorway_side,Color wall){
    LeafOpening holes[2];size_t n=room_window_bays(b,width,height,face_id,doorway_side,holes);
    ModelRoot bay={model_point(face,V3(x,height*.5f,0)),face.yaw,1};
    Mesh panel={0};
    if(!n||!geo_wall_panel(&panel,width,height,.22f,holes,n,RGB(1,1,1))){
        painted_wall_box(m,face,x,height*.5f,0,width*.5f,height*.5f,.11f,wall,b);
        mesh_free(&panel);return;
    }
    size_t start=m->count;
    mesh_append_pose(m,&panel,(Transform){bay.origin,V3(1,1,1),quat_axis(V3(0,1,0),bay.yaw)},wall);
    mesh_architecture_pigment(m,start,b->town==1?LEAF_PAINT_BRICK:b->town==5?LEAF_PAINT_CUTSTONE:LEAF_PAINT_PLASTER);
    mesh_free(&panel);
    bool human=town_defs[b->town].human;Color trim=human?RGB(.25f,.28f,.29f):RGB(.61f,.39f,.22f);
    Color glass=human?RGB(.57f,.72f,.67f):RGB(.93f,.79f,.43f);
    for(size_t k=0;k<n;k++){
        LeafOpening o=holes[k];Mesh part={0};
        if(geo_opening_frame(&part,o,.075f,.30f,RGB(1,1,1))){
            start=m->count;mesh_append_pose(m,&part,(Transform){bay.origin,V3(1,1,1),quat_axis(V3(0,1,0),bay.yaw)},trim);
            mesh_surface_range(m,start,leaf_surface_preset(human?"iron":"wood"),false);
        }
        mesh_free(&part);
        if(geo_opening_insert(&part,o,.035f,RGB(1,1,1))){
            start=m->count;mesh_append_pose(m,&part,(Transform){bay.origin,V3(1,1,1),quat_axis(V3(0,1,0),bay.yaw)},glass);
            LeafSurface pane=*leaf_surface_preset(human?"jade":"paper");pane.emission=human?.045f:.11f;
            mesh_surface_range(m,start,&pane,false);
        }
        mesh_free(&part);
        for(int side=-1;side<=1;side+=2){
            float z=side*.044f;
            building_box(m,bay,o.cx,o.cy,z,.023f,o.height*.47f,.027f,trim);
            building_box(m,bay,o.cx,o.cy,z,o.width*.46f,.023f,.027f,trim);
            building_box(m,bay,o.cx,o.cy-o.height*.5f-.08f,side*.11f,o.width*.61f,.045f,.13f,trim);
        }
    }
}
static void room_shell_native(Mesh *m, const Building *b, ModelRoot r, RoomPlan p, bool upper,
                              bool exterior, Color wall) {
    float base=upper?p.upper_floor:p.deck;
    float h=upper?p.upper_height:p.level;
    Color timber=b->town==5?RGB(.29f,.27f,.32f):RGB(.40f,.24f,.17f);
    Color stone=b->town==5?RGB(.40f,.40f,.46f):RGB(.53f,.48f,.41f);
    for(unsigned i=0;i<p.sides;++i) {
        Vec3 a=room_corner(p,upper,i),q=room_corner(p,upper,(i+1)%p.sides);
        Vec3 mid=vlerp(a,q,.5f);
        float span=xzdist(a,q);
        float yaw=atan2f(a.z-q.z,q.x-a.x);
        ModelRoot face={model_point(r,V3(mid.x,base,mid.z)), r.yaw+yaw,1};
        bool door=i==0&&!upper;
        Color surface=shade(wall,.94f+.03f*(i%3));
        if(door) {
            float leaf=(span-p.gap)*.5f;
            for(int sign=-1;sign<=1;sign+=2) {
                float x=sign*(p.gap+leaf)*.5f;
                room_panel_with_windows(m,face,x,leaf,h,b,i+(unsigned)(sign+1),true,surface);
                building_box(m,face,sign*(p.gap*.5f+.035f),p.door_height*.5f,.065f,
                             .045f,p.door_height*.5f,.09f,timber);

            }
            painted_wall_box(m,face,0,(p.door_height+h)*.5f,0,p.gap*.5f,(h-p.door_height)*.5f,.11f,surface,b);
            building_box(m,face,0,p.door_height+.045f,.1f,p.gap*.5f+.075f,.06f,.095f,timber);
        } else {
            room_panel_with_windows(m,face,0,span,h,b,i,false,surface);

        }
        building_box(m,face,0,h-.065f,.125f,span*.51f,.065f,.075f,timber);
        if(!door)
            building_box(m,face,0,.14f,.126f,span*.51f,.14f,.065f,stone);
        if(!exterior) continue;
        building_box(m,face,span*.5f,h*.5f,0,.095f,h*.5f,.14f,timber);
        /* Architect-facade timber seams belong to each actual wall face,
           not world-axis box overlays. Keep the lower door passage open. */
        if(!door && b->town!=1 && b->town!=5) {
            building_box(m,face,0,h*.32f,.126f,span*.49f,.043f,.053f,timber);
            if(!p.round && span>5)
                building_box(m,face,0,h*.5f,.13f,.074f,h*.49f,.068f,timber);
            if(b->town==0 || b->town==3 || b->town==2) {
                for(int sign=-1;sign<=1;sign+=2)
                    model_bone(m,face,V3(sign*(span*.47f),h*.33f,.15f),
                               V3(sign*(span*.32f),.18f,.15f),.043f,.043f,timber);
            }
        }
        if((b->town==1||b->town==5)&&!door)
            mesh_masonry(m,face,V3(0,.32f,.115f),span,.53f,b->town==5?.76f:.54f,.24f,surface,b->seed+i*17);

    }
}
static void room_stair_mesh(Mesh *m, ModelRoot r, RoomPlan p, bool upstairs) {
    Vec3 at=room_stair(p);
    Color plank=RGB(.52f,.34f,.23f), grain=RGB(.72f,.49f,.28f);
    if(upstairs) {
        building_box(m,r,at.x,p.upper_floor+.035f,at.z,.41f,.035f,.41f,plank);
        return;
    }
    const int steps=12;
    for(int k=0;k<steps;++k) {
        float y=p.deck+(p.upper_floor-p.deck)*k/steps;
        float z=at.z+1.0f-2.f*k/steps;
        building_box(m,r,at.x,y+.05f,z,.475f,.065f,.106f,k%2?plank:grain);
    }
    for(int i=-1;i<=1;i+=2)
        model_bone(m,r,V3(at.x+i*.42f,p.deck+.65f,at.z+1.05f),
                   V3(at.x+i*.42f,p.upper_floor+.54f,at.z-1.0f),.048f,.048f,plank);
}
void model_building_view(Mesh *m, const Building *b, int floor) {
    bool inside=floor>=0;
    if (!b->built)
        return;
    ModelRoot r = {b->pos, b->yaw, 1};
    RoomPlan plan=room_plan(b);
    float w=plan.w,l=plan.d,h=plan.deck+plan.level;
    static const Color walls[6][4] = {
        {{.92, .72, .53, 1}, {.86, .62, .55, 1}, {.87, .81, .62, 1}, {.67, .81, .73, 1}},
        {{.76, .45, .29, 1}, {.91, .68, .43, 1}, {.71, .37, .32, 1}, {.84, .58, .37, 1}},
        {{.81, .82, .75, 1}, {.67, .75, .78, 1}, {.74, .63, .50, 1}, {.84, .72, .65, 1}},
        {{.61, .79, .64, 1}, {.82, .76, .49, 1}, {.69, .75, .54, 1}, {.66, .80, .79, 1}},
        {{.94, .79, .54, 1}, {.89, .67, .39, 1}, {.78, .81, .62, 1}, {.88, .77, .63, 1}},
        {{.46, .47, .52, 1}, {.66, .50, .40, 1}, {.52, .57, .55, 1}, {.62, .54, .66, 1}}};
    static const Color roofs[6][4] = {
        {{.60, .25, .36, 1}, {.42, .48, .55, 1}, {.75, .40, .29, 1}, {.42, .38, .66, 1}},
        {{.34, .47, .46, 1}, {.47, .35, .30, 1}, {.36, .40, .49, 1}, {.54, .39, .33, 1}},
        {{.39, .50, .56, 1}, {.33, .36, .45, 1}, {.55, .37, .36, 1}, {.41, .52, .45, 1}},
        {{.25, .48, .44, 1}, {.61, .53, .27, 1}, {.33, .60, .45, 1}, {.43, .36, .31, 1}},
        {{.68, .35, .23, 1}, {.49, .53, .37, 1}, {.58, .34, .39, 1}, {.53, .42, .28, 1}},
        {{.30, .35, .38, 1}, {.47, .30, .43, 1}, {.36, .44, .48, 1}, {.55, .39, .30, 1}}};
    unsigned var=room_variant(b);
    Color wall=walls[b->town][var], roof=roofs[b->town][var];
    RoofStyle style=plan.roof;
    static const float rises[] = {1.62f, 1.90f, 2.10f, 1.82f, .77f,
                                  1.65f, 1.64f, 1.64f, 1.64f, 1.64f, 1.64f};
    float rise = 1.23f * (style == ROOF_GABLE && b->town == 2 ? 2.56f : rises[style])*(plan.source?plan.sy:1);
    if (b->hp <= 0) {
        for (int i = 0; i < 12; i++) {
            float x = (leaf_unit(leaf_hash(b->seed + i)) - .5f) * b->width,
                  z = (leaf_unit(leaf_hash(b->seed + i + 13)) - .5f) * b->length;
            mesh_box(m, model_point(r, V3(x, .18f, z)), V3(.5f, .18f, .22f), i * .7f, wall);
        }
        return;
    }
    if (b->role == FARM) {
        mesh_box(m, model_point(r, V3(0, .065f, 0)), V3(w, .07f, l), 0, RGB(.30f, .22f, .12f));
        for (int i = 0; i < 6; i++) {
            float x = lerpf(-w + .3f, w - .3f, i / 5.f);
            mesh_box(m, model_point(r, V3(x, .13f, 0)), V3(.18f, .1f, l - .1f), 0,
                     RGB(.49f, .32f, .13f));
            for (int j = 0; j < 8; j++) {
                float z = lerpf(-l + .3f, l - .3f, j / 7.f);
                mesh_tube(m, model_point(r, V3(x, .18f, z)), model_point(r, V3(x, .68f, z)), .03f,
                          .018f, 5, gold);
                sphere(m, r, V3(x, .65f, z), V3(.09f, .16f, .07f), gold, 8);
            }
        }
        if(!town_defs[b->town].human){
            /* R2 village garden: one branching bonsai, painted leafy masses
               at its true branch endpoints and a few curved leaf sprays. */
            ModelRoot garden={model_point(r,V3(0,.14f,-l+.85f)),r.yaw,.70f};
            if(game_sculpt_part(m,SC_GARDEN_TREE,true,garden,V3(0,0,0),V3(1,1,1),RGB(.96,.93,.90))){
                const Vec3 at[]={V3(-1.01f,2.46f,.15f),V3(.99f,2.32f,.28f),V3(.15f,2.97f,.02f),V3(.36f,2.47f,-.85f)};
                const Vec3 size[]={V3(.77f,.40f,.65f),V3(.76f,.38f,.61f),V3(.81f,.48f,.72f),V3(.60f,.36f,.58f)};
                Color leaf=b->town==5?RGB(.58,.72,.49):RGB(.38,.66,.29);
                size_t first=m->count;
                for(int k=0;k<4;k++)flora_sculpt(m,garden,SCULPT_CROWN,at[k],size[k],leaf,8,false);
                for(int side=-1;side<=1;side+=2)for(int k=0;k<5;k++)
                    organic_part(m,game_sculpt_mesh(SC_ORGANIC_LEAF,true),garden,V3(side*.61f,2.50f,-.42f),
                                 V3(.70f,.70f,.70f),.55f,side*(.30f+k*.20f),RGB(1,1,1));
                mesh_plant_pigment(m,first,0,1);mesh_vertex_weight(m,first,.26f);
            }
        }
        return;
    }
    /* Source architecture uses the same immutable mesh bank and grammar
       as the original painted-house-local, including its irregular faces. */
    if(inside&&plan.source&&model_source_building_cutaway(m,b,floor))return;
    if(!inside&&plan.source&&model_source_building_exterior(m,b)){
        if(!model_source_room_mark(m,b))room_entrance_mark(m,(ModelRoot){model_point(r,V3(0,plan.deck-.245f,0)),r.yaw,1},
                           b,w,room_front(plan,false));
        return;
    }
    if (floor!=1) {
        room_platform(m,r,plan,false,plan.deck,b->town==3?.26f:plan.deck,1.02f,RGB(.53f,.48f,.41f));
        room_shell_native(m,b,r,plan,false,!inside,wall);
        float front=room_front(plan,false);
        for(int step=0;step<6;++step) {
            float q=(step+1)/6.f;
            building_box(m,r,0,plan.deck*q*.5f,front+1.31f-step*.215f,
                         plan.gap*.49f,plan.deck*q*.5f,.115f,shade(wood,.94f+step*.025f));
        }
    }
    if (plan.upper && floor!=0) {
        room_platform(m,r,plan,true,plan.upper_floor,.18f,1.01f,wood);
        if(plan.round && !inside)
            room_platform(m,r,plan,false,h+.065f,.16f,1.07f,roof);
        room_shell_native(m,b,r,plan,true,!inside,wall);
    }
    float top=plan.upper?plan.upper_floor+plan.upper_height:h;
    if (!inside) {
        float s=room_scale(plan,plan.upper);
        size_t roof_start=m->count;
        mesh_profile_roof(m,(ModelRoot){model_point(r,V3(0,top,0)),r.yaw,1},
                          w*s+.32f,l*s+.32f,rise,style,roof);
        /* Painted shingle, thatch or slate from the source culture recipes. */
        LeafSurface roofing=*leaf_surface_preset(b->town==1||b->town==2||b->town==5?"stone":"wood");
        roofing.pattern=b->town==3&&(var&1)==0?SURFACE_WEAVE:SURFACE_SCALES;
        roofing.scale=2.3f;roofing.amount=.14f;
        mesh_surface_range(m,roof_start,&roofing,false);
        mesh_architecture_pigment(m,roof_start,b->town==3&&(var&1)==0?LEAF_PAINT_THATCH:LEAF_PAINT_SHINGLE);
        if(plan.round && plan.upper) {
            model_bone(m,r,V3(0,top+rise-.07f,0),V3(0,top+rise+.56f,0),.16f,.037f,gold);
            sphere(m,r,V3(0,top+rise+.21f,0),V3(.21f,.16f,.21f),RGB(.51f,.72f,.55f),12);
        }
        facade_culture(m,b,r,w,room_front(plan,false),h,rise,top,l,var,wall,roof);
    }
    if (!inside && b->town == 3) {
        /* Reed decks show their structural piles, keeping the existing floor. */
        for (int sx=-1;sx<=1;sx+=2)
            for (int sz=-1;sz<=1;sz+=2) {
                Vec3 a=V3(sx*w*.84f,-.72f,sz*l*.82f);
                model_bone(m,r,a,vadd(a,V3(0,.96f,0)),.14f,.14f,wood);
                model_bone(m,r,vadd(a,V3(0,.23f,0)),
                           vadd(a,V3(sx*.49f,.94f,sz*.37f)),.065f,.065f,wood);
            }
        Vec3 lotus=V3(0,top+rise+.13f,0);
        for (int k=0;k<6;++k) {
            float a=k*LEAF_TAU/6;
            model_ellipsoid(m,r,vadd(lotus,V3(.26f*sinf(a),0,.26f*cosf(a))),
                            V3(.14f,.19f,.13f),12,RGB(.81f,.69f,.38f));
        }
        model_ellipsoid(m,r,vadd(lotus,V3(0,.18f,0)),V3(.14f,.22f,.14f),12,RGB(.96f,.79f,.44f));
    }
    if (!inside)
        room_entrance_mark(m,(ModelRoot){model_point(r,V3(0,plan.deck-.245f,0)),r.yaw,1},
                           b,w,room_front(plan,false));
    if (b->role == SHRINE) {
        mesh_box(m, model_point(r, V3(0, .62f, -l + .85f)), V3(1.1f, .55f, .60f), 0,
                 RGB(.49f, .42f, .32f));
        model_ellipsoid(m, r, V3(0, 1.43f, -l + .85f), V3(.31f, .45f, .31f), 20, gold);
    }
    if (inside) {
        float y=floor==1?plan.upper_floor:plan.deck;
        float s=room_scale(plan,floor==1);
        (void)s;
        room_floor_contents(m,b,(ModelRoot){model_point(r,V3(0,y,0)),r.yaw,1},floor);
        if(plan.upper) room_stair_mesh(m,r,plan,floor==1);
    }
}
void model_building(Mesh *m,const Building *b,bool inside) {
    model_building_view(m,b,inside?0:-1);
}
/* Witness marker from witness.lisp: bronze-gold egg, rounded lip,
   stone pedestal and flat glowing seal. */
void model_shrine_base(Mesh *m,ModelRoot r){
    Color stone=RGB(.43f,.39f,.45f),brass=RGB(.86f,.63f,.27f);
    size_t first=m->count;
    if(!game_sculpt_part(m,SC_STONE_BASE,true,r,V3(0,0,0),V3(.78f,.65f,.78f),stone))
        model_bone(m,r,V3(0,0,0),V3(0,.35f,0),.78f,.48f,stone);
    const Mesh *cylinder=leaf_unit_mesh_cached("cylinder"),*egg=leaf_unit_mesh_cached("egg"),
               *torus=leaf_unit_mesh_cached("torus"),*ball=leaf_unit_mesh_cached("sphere");
    Quat q=quat_axis(V3(0,1,0),r.yaw);
    if(cylinder)mesh_append_pose(m,cylinder,(Transform){model_point(r,V3(0,.2f,0)),vmul(V3(.26f,1.06f,.26f),r.scale),q},stone);
    mesh_surface_range(m,first,leaf_surface_preset("stone"),false);
    first=m->count;
    if(egg)mesh_append_pose(m,egg,(Transform){model_point(r,V3(0,1.18f,0)),vmul(V3(.38f,.45f,.38f),r.scale),q},brass);
    if(torus)mesh_append_pose(m,torus,(Transform){model_point(r,V3(0,.94f,0)),vmul(V3(.40f,.18f,.40f),r.scale),q},brass);
    if(ball)mesh_append_pose(m,ball,(Transform){model_point(r,V3(0,1.66f,0)),vmul(V3(.10f,.10f,.10f),r.scale),q},brass);
    mesh_surface_range(m,first,leaf_surface_preset("gold"),false);
}
void model_shrine_glow(Mesh *m,ModelRoot r,float time){
    const Mesh *ring=leaf_unit_mesh_cached("ring");Color brass=RGB(.86f,.63f,.27f);Quat q=quat_axis(V3(0,1,0),r.yaw);
    size_t first=m->count;
    if(ring)mesh_append_pose(m,ring,(Transform){model_point(r,V3(0,.13f,0)),vmul(V3(.95f,1,.95f),r.scale),q},brass);
    LeafSurface glow=*leaf_surface_preset("glow");glow.emission=.42f+.22f*sinf(time);
    mesh_surface_range(m,first,&glow,false);mesh_retain_color(m,first,1);
}
void model_shrine(Mesh *m,ModelRoot r,float time,int colours){(void)colours;model_shrine_base(m,r);model_shrine_glow(m,r,time);}
/* Casting apparatus: the desktop renderer consumes the same geometry as
   other model code, with a local frame facing the active camera. */
typedef struct { Vec3 center, right, up, normal; float scale; } SpellBasis;
typedef struct { size_t offset; uint8_t kind; char symbol; } SpellMark;
enum { MARK_OTHER, MARK_WORD, MARK_NOUN, MARK_FORM, MARK_NUMBER, MARK_NAME, MARK_CAP = 96 };
static Color mark_tint(int kind) {
    const Color palette[] = {RGB(.60f,.60f,.70f), RGB(1,.78f,.35f), RGB(.4f,.95f,.85f),
                         RGB(1,.55f,.78f), RGB(1,1,1), RGB(.75f,.65f,1)};
    return palette[kind];
}
static int mark_word(const char *p, size_t n) {
    const char *const words[] = {"warp","thread","form","flow","hold","slide","bind","dye",
        "shift","turn","cast-off","cut","seal","rewrite","inspect","emit","travel","ward",
        "mend","report","shove","conjure","lay","use","set","commit","draft","read",
        "inscribe","becomes","rises","falls","send","restore","shelter","ask","say","foresee","affirm","invoke"};
    const char *const forms[] = {"let","each","while","repeat","word","when","else","echo","remember","change","otherwise","end"};
    const char *const nouns[] = {"wind","ink","fire","water","cold","charge","disc","ring","beam",
        "attract","repel","orbit","jet","updraft","self","air","current","nearest-foe"};
    for (size_t i=0;i<sizeof words/sizeof *words;++i)
        if (strlen(words[i])==n && !memcmp(words[i],p,n)) return MARK_WORD;
    for (size_t i=0;i<sizeof forms/sizeof *forms;++i)
        if (strlen(forms[i])==n && !memcmp(forms[i],p,n)) return MARK_FORM;
    for (size_t i=0;i<sizeof nouns/sizeof *nouns;++i)
        if (strlen(nouns[i])==n && !memcmp(nouns[i],p,n)) return MARK_NOUN;
    return MARK_NAME;
}
static int spell_marks(const char *source, SpellMark out[MARK_CAP]) {
    int n=0;
    if (!source) return 0;
    for (size_t i=0; source[i] && n<MARK_CAP;) {
        unsigned char c=(unsigned char)source[i];
        if (isspace(c)) { ++i; continue; }
        if (c=='/' && source[i+1]=='/') {
            while (source[i] && source[i]!='\n') ++i;
            continue;
        }
        size_t at=i++;
        SpellMark m={.offset=at};
        if (isdigit(c) || (c=='-' && isdigit((unsigned char)source[i]))) {
            while (isdigit((unsigned char)source[i]) || source[i]=='.') ++i;
            m.kind=MARK_NUMBER;
        } else if (isalpha(c) || c=='_') {
            while (isalnum((unsigned char)source[i]) || source[i]=='_' || source[i]=='-') ++i;
            m.kind=mark_word(source+at,i-at);
        } else
            m.symbol=(char)c;
        out[n++]=m;
    }
    return n;
}
static SpellBasis spell_basis(Vec3 eye, Vec3 aim, float fov, bool programmer) {
    Vec3 forward=vunit(vsub(aim,eye)), right=vunit(vcross(forward,V3(0,1,0)));
    if (fabsf(forward.y)>.999f) right=V3(1,0,0);
    Vec3 up=vunit(vcross(right,forward));
    float hh=tanf(fov*.5f);
    Vec3 center=vadd(vadd(eye,forward),vadd(vmul(up,hh*.23f),
                     vmul(right,hh*(programmer?-.24f:-.64f))));
    return (SpellBasis){center,right,up,vmul(forward,-1),hh*.35f};
}
static Vec3 basis_direction(SpellBasis b, Vec3 p) {
    return vadd(vadd(vmul(b.right,p.x),vmul(b.up,p.y)),vmul(b.normal,p.z));
}
static void orient_spell_mesh(Mesh *m, size_t from, SpellBasis b) {
    for (size_t i=from;i<m->count;++i) {
        Vertex *v=&m->v[i];
        v->position=vadd(b.center,vmul(basis_direction(b,v->position),b.scale));
        v->normal=basis_direction(b,v->normal);
    }
}
static void spell_gem(Mesh *m, Vec3 p, Vec3 s, Color c) {
    Vec3 top=vadd(p,V3(0,s.y,0)), bottom=vsub(p,V3(0,s.y,0));
    Vec3 q[]={vadd(p,V3(s.x,0,0)),vadd(p,V3(0,0,s.z)),
              vsub(p,V3(s.x,0,0)),vsub(p,V3(0,0,s.z))};
    for (int i=0;i<4;++i) {
        mesh_flat(m,top,q[(i+1)%4],q[i],c);
        mesh_flat(m,bottom,q[i],q[(i+1)%4],shade(c,.85f));
    }
}
static float warp_x(int i) { return -.94f+1.88f*i/15; }
void model_loom_animated(Mesh *m,Vec3 eye,Vec3 aim,float fov,float time,bool casting,
                        bool programmer,const char *source,size_t caret,LeafRitualPose motion) {
    SpellMark tokens[MARK_CAP];
    int count=spell_marks(source,tokens), hot=0;
    if(count>30)count=30;
    if(casting)hot=(int)clampf(floorf(motion.focus*count),0,fmaxf(0,count-1));
    else while(hot+1<count&&tokens[hot+1].offset<=caret)++hot;
    int completed=(int)clampf(floorf(count*motion.reveal),0,count);
    float active=clampf(count*motion.reveal-completed,0,1);
    size_t first=m->count;
    const Color timber=RGB(.55f,.32f,.17f), light=RGB(.84f,.55f,.30f), brass=RGB(1,.75f,.38f),
                bone=RGB(.98f,.87f,.68f), indigo=RGB(.36f,.27f,.56f), violet=RGB(.73f,.52f,.93f),
                red=RGB(.72f,.30f,.40f), cloth=RGB(.42f,.30f,.49f);
    float woven=.032f*(completed+active),sy=.09f+fminf(.41f,-.58f+woven);
    float sx=motion.shuttle,shed=motion.shed;
    for (int i=-1;i<=1;i+=2) {
        float x=1.15f*i,y=.64f*i;
        mesh_box(m,V3(x,0,-.05f),V3(.087f,.76f,.095f),0,timber);
        mesh_box(m,V3(x,0,.05f),V3(.053f,.72f,.045f),0,light);
        mesh_tube(m,V3(x+.024f,-.52f,.11f),V3(x+.024f,.48f,.11f),.012f,.012f,5,timber);
        mesh_tube(m,V3(-1.22f,y,-.025f),V3(1.22f,y,-.025f),.105f,.105f,10,timber);
        mesh_tube(m,V3(-1,y,.025f),V3(1,y,.025f),.089f,.089f,10,light);
        for (int j=-1;j<=1;j+=2) {
            mesh_ellipsoid(m,V3(x,.64f*j,.12f),V3(.10f,.10f,.045f),0,10,5,brass);
            mesh_tube(m,V3(1.20f*j,y,0),V3(1.35f*j,y,0),.055f,.055f,8,brass);
            float band=j<0?-.39f:.37f;
            mesh_tube(m,V3(x-.08f,band,.09f),V3(x+.08f,band,.09f),.014f,.014f,5,brass);
        }
    }
    float heddle=fminf(.48f,sy+.16f);
    mesh_box(m,V3(0,heddle,-.09f),V3(.995f,.055f,.055f),0,indigo);
    for (int i=0;i<16;++i) {
        float x=warp_x(i), depth=(i%2?-1:1)*shed*.080f;
        mesh_tube(m,V3(x,.655f,.11f),V3(x,.57f,.13f),.025f,.025f,6,bone);
        mesh_tube(m,V3(x,-.61f,.11f),V3(x,-.52f,.12f),.023f,.023f,6,violet);
        mesh_tube(m,V3(x,.57f,.105f),V3(x,sy,depth),.011f,.011f,5,bone);
        mesh_tube(m,V3(x,sy,depth),V3(x,-.54f,.105f),.011f,.011f,5,bone);
        mesh_tube(m,V3(x,heddle-.062f,.025f),V3(x,heddle+.062f,.025f),.010f,.010f,5,brass);
    }
    if (woven>.001f)
        mesh_box(m,V3(0,-.54f+.5f*woven,-.05f),V3(.96f,fmaxf(.016f,.5f*woven),.024f),0,cloth);
    Color dyes[]={indigo,indigo,violet,violet,red,red,brass};
    for (int row=0;row<completed;++row) {
        float y=-.55f+.032f*row;
        for (int i=0;i<15;++i) {
            float a=(row+i)%2?.055f:.081f;
            mesh_tube(m,V3(warp_x(i),y,a),V3(warp_x(i+1),y,.136f-a),.018f,.018f,4,dyes[row%7]);
        }
        int j=(row/6)%2?5-row%6:row%6;
        spell_gem(m,V3(-.84f+.336f*j,-.50f+.18f*(row/6),.13f),
                  V3(.037f,.041f,.030f),row==hot?brass:mark_tint(tokens[row].kind));
    }
    /* Partial pick visibly follows the moving shuttle and takes alternating
       over/under crossings. A token is not a floating disconnected gem. */
    if(casting&&completed<count&&active>.001f){
        float y=-.55f+.032f*completed;
        int segments=(int)clampf(ceilf(active*15),1,15);
        for(int i=0;i<segments;i++){
            float depth=(i+completed)%2?.055f:.081f;
            mesh_tube(m,V3(warp_x(i),y,depth),V3(warp_x(i+1),y,.136f-depth),.018f,.018f,4,dyes[completed%7]);
        }
    }
    mesh_ellipsoid(m,V3(sx,sy,.16f),V3(.235f,.073f,.067f),0,15,7,light);
    mesh_ellipsoid(m,V3(sx,sy,.207f),V3(.123f,.044f,.035f),0,10,5,timber);
    mesh_tube(m,V3(sx-.092f,sy,.233f),V3(sx+.092f,sy,.233f),.043f,.043f,10,violet);
    mesh_tube(m,V3(sx>0?-.94f:.94f,sy,.09f),V3(sx,sy,.235f),.014f,.014f,5,violet);
    for (int i=-1;i<=1;i+=2)
        mesh_ellipsoid(m,V3(sx+.18f*i,sy,.19f),V3(.044f,.043f,.041f),0,10,5,brass);
    const Vec3 lanyard[]={V3(1.15f,.72f,.05f),V3(1.30f,.87f,.05f),V3(1.45f,.72f,.05f),V3(1.24f,.65f,.05f)};
    for (int i=0;i<3;++i) mesh_tube(m,lanyard[i],lanyard[i+1],.025f,.025f,6,red);
    SpellBasis b=spell_basis(eye,aim,fov,programmer);
    if(!count)b.center=vadd(b.center,vmul(b.right,tanf(fov*.5f)*(programmer?.24f:.64f)));
    if (casting) b.right=vadd(b.right,vmul(b.normal,.05f));
    orient_spell_mesh(m,first,b);
    /* Like Poko's equipment, the handheld loom is outside terrain blight.
       The wood and purple silk remain identifiable in the colourless world. */
    mesh_retain_color(m,first,.95f);
    for(size_t i=first;i<m->count;++i) {
        Vertex *v=m->v+i;
        /* The original closeup has a separate glow batch for the weft.
           Emissive pigments survive the world grade while wood stays lit. */
        v->surface[0]=190;v->surface[2]=(uint8_t)(v->color.b>v->color.r?64+55*motion.glow:v->color.r>.8f?48+36*motion.glow:28);
        v->surface[3]=85;
    }
}
void model_loom_closeup(Mesh *m,Vec3 eye,Vec3 aim,float fov,float time,bool casting,
                        bool programmer,const char *source,size_t caret) {
    model_loom_animated(m,eye,aim,fov,time,casting,programmer,source,caret,
        leaf_ritual_pose(time,false,0,1,casting,1));
}
void model_loom(Mesh *m, ModelRoot root, float time, float activity) {
    Vec3 eye=vadd(root.origin,rotate_y(V3(0,.22f,-1),root.yaw));
    model_loom_closeup(m,eye,root.origin,1,time,activity>.1f,true,
                       "warp 2 1 2 thread wind flow orbit 1 bind",0);
}
static Vertex brush_vertex(Vec3 p,float radius,float u,float v,Color c,float turn) {
    float a=LEAF_TAU*u,w=.035f+.022f*sinf(5*a+.4f)+.013f*sinf(13*a);
    float r=radius*(1+.012f*sinf(a*7)+w*(2*v-1));
    float gap=smoothstep(-.94f,-.65f,cosf(4*a));
    c.a*=gap*smoothstep(0,.35f,v)*(1-smoothstep(.65f,1,v));
    c.g*=.93f;c.b*=.87f;
    return (Vertex){vadd(p,V3(r*cosf(a+turn),r*sinf(a+turn),0)),V3(0,0,1),c};
}
static void brush_circle(Mesh *m, Vec3 p, float radius, Color color, float phase) {
    for(int i=0;i<72;++i) for(int j=0;j<3;++j) {
        Vertex a=brush_vertex(p,radius,i/72.f,j/3.f,color,phase);
        Vertex b=brush_vertex(p,radius,(i+1)/72.f,j/3.f,color,phase);
        Vertex c=brush_vertex(p,radius,i/72.f,(j+1)/3.f,color,phase);
        Vertex d=brush_vertex(p,radius,(i+1)/72.f,(j+1)/3.f,color,phase);
        mesh_triangle(m,a,b,c);mesh_triangle(m,b,d,c);
    }
}
typedef struct { int parent, kind; size_t offset; } SealNode;
static Color ring_depth_color(Color hue,int depth) {
    /* Original hue-b / HSV depth mixture; keep soft parchment-gold. */
    float h=fmodf(.10f+.07f*depth,1)*6,s=.65f,x=1-s*fabsf(fmodf(h,2)-1),m=1-s;
    Color rainbow;
    switch((int)h){case 0:rainbow=RGB(1,x,m);break;case 1:rainbow=RGB(x,1,m);break;
        case 2:rainbow=RGB(m,1,x);break;case 3:rainbow=RGB(m,x,1);break;
        case 4:rainbow=RGB(x,m,1);break;default:rainbow=RGB(1,m,x);break;}
    return RGBA(.65f*hue.r+.35f*rainbow.r,.65f*hue.g+.35f*rainbow.g,.65f*hue.b+.35f*rainbow.b,.83f);
}
static void seal_layout(Mesh *m,const SealNode *nodes,int n,int owner,Vec3 p,float radius,
                        int depth,int hot,float activity,float time,Color hue,LeafRitualPose motion) {
    Color tint=owner==hot?RGBA(.85f,1,1,.96f):ring_depth_color(hue,depth);
    if(activity>.1f&&depth==0)tint=RGBA(hue.r,hue.g,hue.b,.98f);
    float reveal=depth?clampf((motion.reveal-owner/(float)fmaxf(1,n))*.8f+ .55f,.24f,1):1;
    tint.a*=motion.opacity*reveal;
    brush_circle(m,p,radius,tint,0);
    int kids=0;for(int i=1;i<n;++i)kids+=nodes[i].parent==owner;
    if(!kids||depth>=6||radius<.018f)return;
    float k=sinf(LEAF_PI/kids);
    float child=radius*(kids==1?.45f:kids==2?.38f:fminf(.38f,.62f*k/(1+k)));
    for(int i=1,j=0;i<n;++i)if(nodes[i].parent==owner) {
        float a=LEAF_PI*.5f-j++*LEAF_TAU/kids,rho=kids==1?0:.6f*radius;
        Vec3 q=vadd(p,V3(cosf(a)*rho,sinf(a)*rho,.004f));
        if(nodes[i].kind<0)seal_layout(m,nodes,n,i,q,child,depth+1,hot,activity,time,hue,motion);
        else {
            bool here=i==hot;Color mark=here?RGB(.9f,1,1):mark_tint(nodes[i].kind);
            float pulse=here?1.25f:1.f;
            if(activity>.1f&&here)pulse*=1+.12f*sinf(time*9)*motion.glow;
            mark.a=motion.opacity*clampf((motion.reveal-i/(float)fmaxf(1,n))*2+.34f,.12f,1);
            spell_gem(m,q,vmul(V3(.384f,.52f,.384f),child*pulse),mark);
        }
    }
}
typedef enum {
    PIGMENT_GOLD, PIGMENT_TIDE, PIGMENT_FROST, PIGMENT_FIRE, PIGMENT_STORM,
    PIGMENT_LEAF, PIGMENT_MIRROR, PIGMENT_EARTH, PIGMENT_MOON
} Pigment;
static Color pigment_tint(Pigment p) {
    static const Color hue[]={RGB(1,.73f,.28f),RGB(.24f,.93f,.98f),RGB(.83f,1,1),
        RGB(1,.49f,.13f),RGB(.87f,.65f,1),RGB(.65f,1,.65f),RGB(.88f,1,1),
        RGB(.95f,.74f,.42f),RGB(.48f,.76f,1)};
    return hue[p];
}
static Pigment pigment_source(const char *s,const SpellMark *marks,int n) {
    static const struct { const char *name; Pigment family; } words[]={
        {"drench",PIGMENT_TIDE},{"monsoon",PIGMENT_TIDE},{"tidewalk",PIGMENT_TIDE},
        {"wetness",PIGMENT_TIDE},{"water",PIGMENT_TIDE},{"rime",PIGMENT_FROST},
        {"shatter",PIGMENT_FROST},{"frost-state",PIGMENT_FROST},{"fracture",PIGMENT_FROST},
        {"cold",PIGMENT_FROST},{"surge",PIGMENT_STORM},{"chain",PIGMENT_STORM},
        {"tempest",PIGMENT_STORM},{"conduction",PIGMENT_STORM},{"charge",PIGMENT_STORM},
        {"vortex",PIGMENT_STORM},{"kindle",PIGMENT_FIRE},{"flare",PIGMENT_FIRE},
        {"heat",PIGMENT_FIRE},{"fire",PIGMENT_FIRE},{"mend",PIGMENT_LEAF},{"leech",PIGMENT_LEAF},
        {"bloom",PIGMENT_LEAF},{"windstep",PIGMENT_LEAF},{"growth",PIGMENT_LEAF},
        {"restore",PIGMENT_LEAF},{"shelter",PIGMENT_MIRROR},{"mending",PIGMENT_LEAF},{"quake",PIGMENT_EARTH},{"gust",PIGMENT_EARTH},
        {"ward",PIGMENT_MIRROR},{"mirror",PIGMENT_MIRROR},{"protection",PIGMENT_MIRROR},
        {"reflection",PIGMENT_MIRROR},{"radiance",PIGMENT_GOLD},{"pulse",PIGMENT_GOLD},
        {"impulse",PIGMENT_GOLD},{"health",PIGMENT_GOLD},{"vigor",PIGMENT_GOLD},
        {"signature",PIGMENT_GOLD},{"harmony",PIGMENT_MOON},{"rooting",PIGMENT_MOON}
    };
    for(int i=2;i<n;++i) if(!marks[i].symbol) {
        const char *p=s+marks[i].offset;
        for(size_t j=0;j<sizeof words/sizeof *words;++j) {
            size_t k=strlen(words[j].name);
            if (!strncmp(p,words[j].name,k) &&
                !isalnum((unsigned char)p[k]) && p[k]!='-' && p[k]!='_')
                return words[j].family;
        }
    }
    return PIGMENT_GOLD;
}
static float pigment_line(float d,float width) {
    return 1-smoothstep(fmaxf(0,width-.007f),width+.007f,fabsf(d));
}
static Vertex pigment_vertex(Vec3 p,float radius,float u,float r,Pigment family,Color hue,
                              float time,float age,float seed,float opacity) {
    float a=u*LEAF_TAU,turn=a+time*.55f+seed*.13f,x=r*cosf(a),z=r*sinf(a);
    float grain=leaf_noise(x*29+seed,z*29+seed);
    float ring=fmaxf(pigment_line(r-.82f,.012f),pigment_line(r-.67f,.008f));
    float ticks=pigment_line(sinf(12*turn),.20f)*smoothstep(.69f,.72f,r)*(1-smoothstep(.78f,.81f,r));
    float motif=0,trace=0;
    switch (family) {
    case PIGMENT_TIDE: motif=pigment_line(r-(.40f+.09f*sinf(3*turn+time*1.5f)),.017f);
        trace=pigment_line(sinf(29*r-5*time),.15f);break;
    case PIGMENT_FROST: motif=pigment_line(sinf(3*a),.085f)*(1-smoothstep(.49f,.56f,r));
        trace=pigment_line(sinf(3*a+13*r),.12f)*smoothstep(.20f,.26f,r);break;
    case PIGMENT_FIRE: motif=pigment_line(r-(.34f+.18f*cosf(5*turn-time*.9f)),.020f);
        trace=pigment_line(sinf(21*r+5*a-4*time),.13f);break;
    case PIGMENT_STORM: motif=pigment_line(r-(.25f+.26f*fabsf(sinf(3*turn))),.022f);
        trace=pigment_line(sinf(7*a+18*r-7*time),.11f)*(grain>.45f);break;
    case PIGMENT_LEAF: motif=pigment_line(r-(.30f+.19f*cosf(4*turn)),.018f);
        trace=pigment_line(sinf(4*a),.11f)*smoothstep(.13f,.24f,r);break;
    case PIGMENT_MIRROR: motif=pigment_line(r*cosf(fmodf(a+.5235988f,1.0471976f)-.5235988f)-.42f,.018f);
        trace=pigment_line(r-.51f,.009f);break;
    default: motif=fmaxf(pigment_line(r-.38f,.016f),
                         pigment_line(sinf(4*turn),.09f)*(1-smoothstep(.52f,.57f,r)));
        trace=pigment_line(r-(.18f+.06f*sinf(8*turn)),.012f);break;
    }
    float reveal=smoothstep(0,.30f,age+.09f);
    float arc=1-smoothstep(reveal,reveal+.035f,fmodf(u+seed*.071f,1));
    float inner=1-smoothstep(.51f,.66f,r),paper=.75f+.25f*grain;
    float lines=arc*paper*fmaxf(ring,fmaxf(ticks,inner*fmaxf(motif,.36f*trace)));
    float wash=(1-smoothstep(.68f,.88f,r))*(.22f+.35f*grain);
    float edge=fmaxf(pigment_line(r-.82f,.028f),pigment_line(r-.67f,.020f));
    float v=lerpf(.14f,1.2f+.6f*lines,smoothstep(.10f,.80f,lines));
    return (Vertex){vadd(p,V3(x*radius,0,z*radius)),V3(0,1,0),
        RGBA(hue.r*v,hue.g*v,hue.b*v,clampf(opacity*(.86f*lines+.20f*wash+.20f*edge),0,1))};
}
static void pigment_disc(Mesh *m,Vec3 p,float radius,Pigment family,float time,float age,
                         float seed,float opacity,bool low) {
    int steps=low?56:96,rows=low?29:48;
    Color hue=pigment_tint(family);
    Vertex last[97],next[97];
    for(int i=0;i<=steps;++i) last[i]=pigment_vertex(p,radius,(float)i/steps,0,family,hue,time,age,seed,opacity);
    for(int j=1;j<=rows;++j) {
        for(int i=0;i<=steps;++i) next[i]=pigment_vertex(p,radius,(float)i/steps,(float)j/rows,family,hue,time,age,seed,opacity);
        for(int i=0;i<steps;++i) {
            if (j>1) mesh_triangle(m,last[i],next[i],last[i+1]);
            mesh_triangle(m,last[i+1],next[i],next[i+1]);
        }
        memcpy(last,next,(size_t)(steps+1)*sizeof *last);
    }
}
/* The prose notation maps to the original semantic ring tree. Braces
   from old saved spells remain visible using the old tree path. */
size_t model_mandala_animated(Mesh *m,ModelRoot r,float time,float activity,const char *source,
                           size_t caret,bool low,LeafRitualPose motion) {
    SpellMark tokens[MARK_CAP];int n=spell_marks(source,tokens),count=1,owner=0,root=0,hot=-1;
    SealNode nodes[MARK_CAP]={{-1,-1,0}};
    if(source&&!mandala_legacy(source)) {
        MandalaArt art;mandala_art(source,caret,&art);
        count=art.count;root=art.root;hot=art.hot;
        for(int i=0;i<count;++i)nodes[i]=(SealNode){art.nodes[i].parent,art.nodes[i].kind,art.nodes[i].offset};
    } else {
        for(int i=0;i<n&&count<MARK_CAP;++i) {
            SpellMark k=tokens[i];
            if(k.symbol=='}'||k.symbol==')'){if(owner)owner=nodes[owner].parent;}
            else if(k.symbol=='{'||k.symbol=='('){nodes[count]=(SealNode){owner,-1,k.offset};owner=count++;}
            else if(!k.symbol){if(k.offset<=caret)hot=count;nodes[count++]=(SealNode){owner,k.kind,k.offset};}
        }
        for(int i=1;i<count;++i)if(nodes[i].kind<0&&nodes[i].parent==0){root=i;break;}
    }
    if(activity>.1f&&motion.reveal<1) {
        int target=(int)clampf(floorf(motion.focus*count),0,count-1);
        hot=target;
    }
    Pigment family=pigment_source(source,tokens,n);
    Color hue=pigment_tint(family);size_t start=m->count;
    seal_layout(m,nodes,count,root,V3(0,0,0),1.42f,0,hot,activity,time,hue,motion);
    SpellBasis air={vadd(r.origin,V3(0,4.1f+.06f*sinf(time*2),0)),
                    rotate_y(V3(1,0,0),r.yaw),V3(0,1,0),rotate_y(V3(0,0,1),r.yaw),r.scale};
    orient_spell_mesh(m,start,air);
    start=m->count;
    float ground=activity>.1f?1.75f:1.28f;
    brush_circle(m,V3(0,0,0),ground,RGBA(hue.r,hue.g,hue.b,.72f*motion.opacity),time*.45f);
    SpellBasis floor={vadd(r.origin,V3(0,.12f,0)),rotate_y(V3(1,0,0),time*.45f),
                       rotate_y(V3(0,0,-1),time*.45f),V3(0,1,0),r.scale};
    orient_spell_mesh(m,start,floor);
    size_t shell_end=m->count;
    pigment_disc(m,vadd(r.origin,V3(0,.17f,0)),(activity>.1f?1.84f:1.38f)*r.scale,
                 family,time,.28f*motion.reveal,activity>.1f?2:1,(activity>.1f?1:.81f)*motion.opacity,low);
    return shell_end;
}
size_t model_mandala_parts(Mesh *m,ModelRoot r,float time,float activity,const char *source,size_t caret,bool low) {
    return model_mandala_animated(m,r,time,activity,source,caret,low,leaf_ritual_pose(time,false,0,1,activity>.1f,1));
}
void model_mandala_quality(Mesh *m,ModelRoot r,float time,float activity,const char *source,size_t caret,bool low) {
    (void)model_mandala_parts(m,r,time,activity,source,caret,low);
}
void model_mandala_source(Mesh *m, ModelRoot r, float time, float activity, const char *source,
                          size_t caret) {
    model_mandala_quality(m,r,time,activity,source,caret,false);
}
void model_mandala(Mesh *m, ModelRoot r, float time, float activity) {
    model_mandala_source(m,r,time,activity,NULL,0);
}
static Color elem_color(Element e) {
    switch (e) {
    case FIRE:
        return RGB(1, .42f, .12f);
    case WATER:
        return RGB(.31f, .75f, .91f);
    case COLD:
    case ICE:
        return RGB(.62f, .89f, 1);
    case CONDUCTIVE:
    case CHARGE:
        return RGB(.89f, .70f, 1);
    case STEAM:
        return RGB(.78f, .83f, .82f);
    default:
        return RGB(.62f, .87f, .77f);
    }
}
static Color alpha_color(Color c,float a) { c.a=a; return c; }
static Color spell_mix(Color a,Color b,float t) {
    t=clampf(t,0,1);
    return RGBA(lerpf(a.r,b.r,t),lerpf(a.g,b.g,t),lerpf(a.b,b.b,t),lerpf(a.a,b.a,t));
}
static float spell_cloud(float x,float z) {
    return .55f*leaf_noise(x,z)+.29f*leaf_noise(x*2.07f+4,z*2.07f-3)+
           .16f*leaf_noise(x*4.24f-5,z*4.24f+7);
}
static Vertex vortex_vertex(Vec3 origin, float radius, float height, float u, float h, float yaw,
                            float time, float seed, Color tint, float family, Vec3 eye) {
    float a=u*LEAF_TAU;
    float r=(.10f+.80f*powf(h,1.5f))*(1+.065f*sinf(5*a+8*h));
    Vec3 p=V3(r*cosf(a)+.19f*h*h*sinf(4*h),h,r*sinf(a)+.16f*h*h*cosf(5*h));
    Vec3 n=V3(cosf(a),-1.2f*sqrtf(h),sinf(a));
    p=vadd(origin,rotate_y(V3(p.x*radius,p.y*height,p.z*radius),yaw));
    n=vunit(rotate_y(V3(n.x/radius,n.y/height,n.z/radius),yaw));
    /* The GLES2 port evaluates the reference pigment in the independently
       rotating shells' parametric space; the scene pass does alpha-over. */
    float turn=a-3.2f*time+h*5.3f+seed, vertical=h*11-2.6f*time;
    float x=3.8f*cosf(turn)+vertical,z=3.8f*sinf(turn)+.7f*vertical;
    float billow=spell_cloud(x,z),grain=leaf_noise(x*3.1f+seed*5,z*3.1f-1.8f*time);
    float spiral=4*a-24*h+9*time+3*spell_cloud(x*.65f,z*.65f);
    float belt=smoothstep(-.28f,.84f,sinf(spiral));
    float streak=smoothstep(.22f,.94f,sinf(9*a-47*h+18*time+5*grain));
    float edges=smoothstep(0,.075f,h)*(1-smoothstep(.82f,1,h));
    float side=powf(clampf(1-fabsf(vdot(n,vunit(vsub(eye,p)))),0,1),1.5f);
    float density=smoothstep(.10f,.78f,.65f*billow+.35f*belt),band=streak*(.18f+.35f*density);
    Color cloud=shade(tint,.51f+.70f*density+.22f*grain);
    Color wind=family>2.5f?RGB(.50f,.83f,.98f):family>1.5f?RGB(1,.38f,.055f):
        spell_mix(RGB(.90f,.90f,.84f),RGB(.69f,.46f,.98f),family);
    Color c=spell_mix(cloud,wind,band*clampf(.50f+.32f*family,0,1));
    if (family>1.5f && family<2.5f) {
        float flame=smoothstep(.44f,.87f,.74f*billow+.26f*belt);
        c=spell_mix(RGB(.46f,.095f,.035f),RGB(.99f,.31f,.028f),flame);
        c=spell_mix(c,RGB(1,.69f,.13f),.76f*streak*(.3f+.7f*flame));
    }
    float hot=family>1.5f&&family<2.5f?1.18f:1;
    c.a=clampf(hot*tint.a*edges*(.10f+.45f*density+.17f*band+.16f*side),0,1);
    return (Vertex){p,n,c};
}
static void vortex_layer(Mesh *m, Vec3 origin, float r, float h, float yaw, float time, float seed,
                         Color c, float family, Vec3 eye, bool low) {
    int n=low?24:48, rows=low?11:22;
    Vertex previous[49], next[49];
    for (int i=0;i<=n;++i)
        previous[i]=vortex_vertex(origin,r,h,(float)i/n,0,yaw,time,seed,c,family,eye);
    for (int j=1;j<=rows;++j) {
        for (int i=0;i<=n;++i)
            next[i]=vortex_vertex(origin,r,h,(float)i/n,(float)j/rows,yaw,time,seed,c,family,eye);
        for (int i=0;i<n;++i) {
            mesh_triangle(m,previous[i],next[i],previous[i+1]);
            mesh_triangle(m,previous[i+1],next[i],next[i+1]);
        }
        memcpy(previous,next,(size_t)(n+1)*sizeof *next);
    }
}
void model_atmospheric_view(Mesh *m,Mesh *volume, const Field *f, float time, Vec3 eye, bool low) {
    bool arcane=f->source==ARCANE;
    float h=arcane?7.8f:6.7f, fade=smoothstep(0,.6f,f->life);
    float r=f->radius*(.65f+.35f*fade);
    Vec3 origin=vadd(f->pos,V3(0,.035f,0));
    Color tint=f->element?elem_color(f->element):arcane?RGB(.67f,.45f,.88f):RGB(.54f,.54f,.51f);
    Color core=f->element==FIRE?RGB(.43f,.075f,.025f):f->element?tint:
               arcane?RGB(.53f,.30f,.76f):RGB(.45f,.45f,.44f);
    float family=f->element==FIRE?2:f->element==WATER?3:arcane?1:0;
    vortex_layer(m,origin,r*.72f,h,-1.4f*time,time,1.1f,alpha_color(core,fade*.85f),family,eye,low);
    vortex_layer(m,origin,r,h,.8f*time,time,4.9f,alpha_color(tint,fade),family,eye,low);
    /* The source volume wind ribbon has a real elliptical cross-section.
       Layer it inside the existing cloud rather than outlining a wire cone. */
    Color ribbon=family>2.5f?RGBA(.55f,.87f,1,.44f*fade):
        family>1.5f?RGBA(1,.62f,.12f,.48f*fade):family>.5f?RGBA(.72f,.50f,.96f,.32f*fade):RGBA(.87f,.89f,.84f,.32f*fade);
    for(int k=0;k<(low?1:3);k++){
        LeafVolumeFrame frame=leaf_volume_upright(origin,time*2.3f+k*LEAF_TAU/3);
        leaf_volume_paint(m,volume,&(LeafVolumeInstance){FX_WIND,frame,V3(r*.90f,h*.98f,r*.90f),ribbon,time,k,low});
    }
    if(f->element==FIRE)for(int k=0;k<(low?2:5);k++){
        float t=.17f+.13f*k,a=time*3.2f+2.39996f*k;
        float d=r*(.10f+.78f*powf(t,1.5f));
        Vec3 base=vadd(origin,V3(d*cosf(a),h*t,d*sinf(a)));
        LeafVolumeFrame flame=leaf_volume_along(base,V3(-.5f*sinf(a),1,.5f*cosf(a)));
        leaf_volume_paint(m,volume,&(LeafVolumeInstance){k%2?FX_FLAME_B:FX_FLAME_A,flame,
            V3(.65f,.95f+.20f*sinf(time*8+k),.62f),RGBA(1,.45f,.13f,.85f*fade),time,k,true});
    }
    /* Feathered brush strokes share the curved funnel silhouette; their
     * translucent ends vanish instead of leaving bright, wire-like helices. */
    for (int strand=0;strand<(low?3:5);++strand) {
        int len=low?16:32;
        Vertex previous[3];
        for (int k=0;k<=len;++k) {
            float t=(float)k/len,a=strand*2.39996f+time*2.3f+t*LEAF_TAU*1.8f;
            float base=.10f+.80f*powf(t,1.5f);
            float radius=r*base*(1+.065f*sinf(5*a+8*t));
            Vec3 bend=V3(r*.19f*t*t*sinf(4*t),0,r*.16f*t*t*cosf(5*t));
            Vec3 p=vadd(origin,vadd(bend,V3(radius*cosf(a),h*.96f*t,radius*sinf(a))));
            float w=(.055f+.085f*powf(t,.7f))*sinf(LEAF_PI*t);
            Vec3 offset=V3(.12f*cosf(a)*w,w,.12f*sinf(a)*w);
            Color hue=family>2.5f?RGB(.64f,.91f,.99f):family>1.5f?RGB(1,.60f,.15f):
                      family>.5f?RGB(.83f,.66f,.99f):RGB(.92f,.90f,.81f);
            float strength=fade*.48f*smoothstep(0,.16f,t)*(1-smoothstep(.60f,1,t));
            strength*=.55f+.45f*spell_cloud((float)strand+6*t,2*time);
            Vec3 n=V3(cosf(a),0,sinf(a));
            Vertex now[3]={{vsub(p,offset),n,alpha_color(hue,0)},{p,n,alpha_color(hue,strength)},
                           {vadd(p,offset),n,alpha_color(hue,0)}};
            if(k)for(int i=0;i<2;++i) {
                mesh_triangle(m,previous[i],now[i],previous[i+1]);
                mesh_triangle(m,previous[i+1],now[i],now[i+1]);
            }
            memcpy(previous,now,sizeof previous);
        }
    }
    int debris=arcane?34:26;
    if (low) debris/=2;
    for (int i=0;i<debris;++i) {
        float t=fmodf(i/34.f+.28f*time,1),a=i*2.39996f+time*(4.5f+.2f*i);
        float radius=r*(.10f+.78f*powf(t,1.5f));
        Vec3 p=vadd(origin,V3(radius*cosf(a),h*t,radius*sinf(a)));
        Color c=f->element==FIRE?RGB(1,.38f,.05f):arcane?tint:RGB(.39f,.33f,.25f);
        Vec3 size=f->element==FIRE?V3(.035f,.10f,.035f):arcane?V3(.10f,.16f,.10f):V3(.085f,.055f,.15f);
        spell_gem(m,p,size,alpha_color(c,fade*.9f));
        if (f->element==FIRE && i%(low?4:2)==0)
            mesh_tube(m,p,vadd(p,V3(.05f,.50f,.07f)),.091f,.012f,6,
                      alpha_color(RGB(1,.38f,.10f),fade*.63f));
        if ((f->element==WATER||f->element==COLD||f->element==ICE) && i%3==0)
            mesh_ellipsoid(m,p,V3(.07f,.17f,.08f),a,8,4,alpha_color(tint,fade*.65f));
    }
    for (int i=0;i<(low?6:13);++i) {
        float t=fmodf(i*.173f+time*.17f,1),a=i*2.39996f+time*.7f;
        float radius=r*(.10f+.44f*t);
        Vec3 p=vadd(origin,V3(radius*cosf(a),.25f+t*.52f,radius*sinf(a)));
        float size=.17f+.37f*t;
        mesh_ellipsoid(m,p,V3(size,.37f*size,size),a,8,4,
                       alpha_color(RGB(.52f,.48f,.42f),fade*(1-t)*.27f));
    }
}
/* Source force-weaving.lisp weave-items: two independent materials.
 * Glow remains additive, whereas dyed wind/fire is a real alpha-blended
 * volume with local UV pigment. Never bake a shader's hue into terrain. */
static Color weave_tint(const Field *f){
    switch(f->element){
    case FIRE:return RGB(1,.29f,.055f);
    case WATER:return RGB(.10f,.46f,.81f);
    case ICE:case COLD:return RGB(.65f,.87f,.98f);
    case STEAM:return RGB(.88f,.88f,.83f);
    case CHARGE:case CONDUCTIVE:return RGB(.75f,.55f,1);
    default:return f->source==ARCANE?RGB(.66f,.38f,.98f):RGB(.58f,.75f,.72f);
    }
}
static unsigned weave_family(Element e){
    switch(e){case WATER:return 1;case ICE:case COLD:return 2;case FIRE:return 3;case CHARGE:case CONDUCTIVE:return 4;default:return 0;}
}
/* Source air-vortex-items: parametric cloud, sculpted material ribbons,
   debris and two billowing dust emitters. Every layer shares the physical
   center and age, and expired fields emit nothing. */
VortexArt model_source_vortex(Mesh *paint,Mesh *cloud,Mesh *volume,Mesh *glow,
                              const Field *f,float age,Vec3 right,Vec3 up,bool low,bool reduced){
    VortexArt art={0};
    if(!f->active||!f->atmospheric||f->life<=0)return art;
    float fade=smoothstep(0,.35f,age)*smoothstep(0,.6f,f->life);
    art.fade=fade;
    if(fade<=0)return art;
    bool arcane=f->source==ARCANE;
    Element e=f->element;
    float r=f->radius*(.65f+.35f*fade),h=arcane?7.8f:6.7f;
    art.radius=r;art.height=h;
    Color tint=e!=NONE?weave_tint(f):arcane?RGB(.67f,.45f,.88f):RGB(.54f,.54f,.51f);
    Color core=e==FIRE?RGB(.43f,.075f,.025f):e!=NONE?tint:arcane?RGB(.53f,.30f,.76f):RGB(.45f,.45f,.44f);
    LeafVortexFamily family=e==FIRE?LEAF_VORTEX_FIRE:e==WATER?LEAF_VORTEX_WATER:arcane?LEAF_VORTEX_ARCANE:LEAF_VORTEX_NATURAL;
    Vec3 o=vadd(f->pos,V3(0,.035f,0));
    leaf_vortex_funnel(cloud,o,r*.72f,h,-1.4f*age,core,(LeafVortexStyle){.85f*fade,age,1.1f,family},low);
    leaf_vortex_funnel(cloud,o,r,h,.8f*age,tint,(LeafVortexStyle){fade,age,4.9f,family},low);
    art.clouds=2;
    unsigned count=e==FIRE||e==WATER?2:3;
    float opacity=e==FIRE?.30f:e==WATER?.44f:e==NONE?.32f:.68f;
    if(low&&count==3)count=2;
    for(unsigned i=0;i<count;i++){
        Color color=e!=NONE?tint:RGB(.72f,.75f,.75f);color.a*=fade*opacity;
        LeafVolumeFrame frame=leaf_volume_upright(o,i*LEAF_TAU/3+age*2.3f);
        leaf_volume_emit_shader(volume,&(LeafVolumeInstance){FX_WIND,frame,V3(r*.91f,h*.96f,r*.91f),color,age,(float)i,low},weave_family(e));
        art.ribbons++;
    }
    bool physical=e==FIRE||e==WATER||e==ICE||e==COLD||e==CHARGE||e==CONDUCTIVE;
    if(physical){
        unsigned n=e==FIRE?12:8;if(low)n/=2;
        for(unsigned i=0;i<n;i++){
            float t=fmodf(i/(float)n+age*(e==FIRE?.24f:.25f),1);
            float a=i*2.39996f+age*(e==FIRE?4.8f:4.5f);
            float rad=r*(.10f+.78f*powf(t,1.5f));
            Vec3 p=vadd(o,V3(rad*cosf(a),h*t,rad*sinf(a)));
            float tilt=e==FIRE?.45f:e==WATER?.75f:0;
            LeafVolumeFrame frame=leaf_volume_upright(p,a);
            Vec3 axis=frame.right;
            frame.right=vadd(vmul(axis,cosf(tilt)),vmul(frame.up,sinf(tilt)));
            frame.up=vadd(vmul(axis,-sinf(tilt)),vmul(frame.up,cosf(tilt)));
            LeafVolumeKind kind=e==FIRE?(i%2?FX_FLAME_B:FX_FLAME_A):e==WATER?FX_DROPLET:
                e==COLD||e==ICE?FX_ICE:(LeafVolumeKind)(FX_BOLT_0+(i+(unsigned)floorf(age*16))%3);
            Color color=e==FIRE?RGBA(1,.38f,.10f,.88f*fade):alpha_color(tint,.82f*fade);
            Vec3 size=e==FIRE?V3(.55f,.75f+t*.82f,.44f):V3(.26f,.60f,.26f);
            leaf_volume_emit_shader(volume,&(LeafVolumeInstance){kind,frame,size,color,age,(float)i,low},weave_family(e));
            art.material_bits++;
        }
    }
    unsigned n=arcane?34:26;if(low)n/=2;
    for(unsigned i=0;i<n;i++){
        float t=fmodf(i/(float)(low?17:34)+.28f*age,1),a=i*2.39996f+age*(4.5f+.2f*i);
        float rad=r*(.10f+.78f*powf(t,1.5f));Vec3 p=vadd(o,V3(rad*cosf(a),h*t,rad*sinf(a)));
        if(e==FIRE||arcane){
            Color c=e==FIRE?RGB(1,.38f,.05f):RGB(.58f,.39f,.94f);
            Vec3 size=e==FIRE?V3(.035f,.10f,.035f):V3(.10f,.16f,.10f);
            leaf_shell_gem(glow,p,size,a,c,(LeafShellStyle){(reduced?.45f:1)*(e==FIRE?.75f:.72f)*fade,0,i/34.f,0});
        }else spell_gem(paint,p,V3(.085f,.055f,.15f),RGB(.39f,.33f,.25f));
        art.debris++;
    }
    LeafParticlePass pass={right,up,low?33:66,low};
    unsigned bottom=low?20:40,top=low?13:26;
    const LeafEmitter lower={.kind=LEAF_SMOKE,.origin=vadd(o,V3(0,.25f,0)),.radius=.48f*r,.size=.95f,.speed=2.7f,.gravity=-1.3f,
        .seed=17,.from=RGBA(.52f,.48f,.42f,.35f*fade),.to=RGBA(.52f,.48f,.42f,0),.count=bottom};
    const LeafEmitter upper={.kind=LEAF_SMOKE,.origin=vadd(o,V3(0,.9f*h,0)),.radius=.78f*r,.size=1.35f,.speed=1.4f,.gravity=.2f,
        .seed=29,.from=RGBA(.55f,.58f,.62f,.30f*fade),.to=RGBA(.55f,.58f,.62f,0),.count=top};
    leaf_emitter_paint(paint,&pass,&lower,age);leaf_emitter_paint(paint,&pass,&upper,age);
    art.smoke=(low?33:66)-pass.remaining;
    return art;
}
typedef struct {const Terrain *terrain;float offset;} WeaveFloor;
static float weave_floor(const void *ctx,float x,float z){
    const WeaveFloor *floor=ctx;return water_magic_height(floor->terrain,x,z)+floor->offset;
}
static Vec3 weave_surface(const Terrain *terrain,const Field *f,Vec3 p){
    if(terrain)p.y+=water_magic_height(terrain,p.x,p.z)-water_magic_height(terrain,f->pos.x,f->pos.z);
    return p;
}
static void weave_orb(Mesh *m,Vec3 p,Vec3 radii,float yaw,Color hue,LeafShellStyle style,bool low){
    size_t first=m->count;
    mesh_ellipsoid(m,p,radii,yaw,low?10:18,low?5:9,hue);
    leaf_shell_style_range(m,first,style);
}
WeaveArt model_source_weave(Mesh *shell,Mesh *volume,const Field *f,const Terrain *terrain,float age,bool low,bool reduced){
    WeaveArt art={0};
    if(!f->active||f->atmospheric||f->radius<=.01f)return art;
    float fade=smoothstep(0,.22f,age)*smoothstep(0,.35f,f->life),r=f->radius;
    art.fade=fade;
    if(fade<=.001f)return art;
    float strength=reduced?.45f:1;
    bool arcane=f->source==ARCANE;Color tint=weave_tint(f);
    Vec3 o=vadd(f->pos,V3(0,.12f,0));
    WeaveFloor floor={terrain,terrain?f->pos.y-water_magic_height(terrain,f->pos.x,f->pos.z):0};
    if(f->shape==BEAM){
        weave_orb(shell,vadd(o,V3(0,.48f,0)),V3(fmaxf(.65f,r*.24f),.55f,r),f->yaw,tint,
            (LeafShellStyle){(arcane?1.9f:.7f)*fade*strength,0,age,.7f},low);
        art.beam=1;
    }else{
        leaf_shell_ring(shell,o,.94f*r,r,terrain?weave_floor:NULL,&floor,tint,
            (LeafShellStyle){(arcane?2.5f:.85f)*fade*strength,0,age,0},low);
        art.rings++;
        if(f->shape==RING){
            leaf_shell_ring(shell,o,.94f*.42f*r,.42f*r,terrain?weave_floor:NULL,&floor,tint,
                (LeafShellStyle){1.5f*fade*strength,0,age,0},low);art.rings++;
        }
        if(f->flow==ORBIT||f->flow==UPDRAFT){
            leaf_volume_emit_shader(volume,&(LeafVolumeInstance){FX_WIND,leaf_volume_upright(o,age*1.8f),
                V3(r,fminf(2.4f,fmaxf(.12f,f->height)),r),alpha_color(tint,fade*.48f),age,1,low},weave_family(f->element));
            art.wind=1;
        }
    }
    for(int i=0;i<9;i++){
        float phase=fmodf(i/9.f+age*.75f,1),a=i*2.39996f+age*(f->flow==ORBIT?3:.35f);
        float d=r*(f->flow==ATTRACT?.96f-.65f*phase:f->flow==REPEL?.15f+.8f*phase:.45f+.4f*phase);
        /* Ring motes follow its occupied annulus rather than its empty hole. */
        if(f->shape==RING)d=fmaxf(.42f*r,d);
        float h=fminf(fmaxf(.05f,f->height),.21f+(f->flow==UPDRAFT?2.4f:.45f)*phase);
        Vec3 p=f->shape==BEAM?vadd(o,rotate_y(V3(0,.35f+.18f*sinf(a),r*(2*phase-1)),f->yaw)):
                                vadd(o,V3(d*cosf(a),h,d*sinf(a)));
        p=weave_surface(terrain,f,p);
        if(f->element==FIRE){
            leaf_volume_emit_shader(volume,&(LeafVolumeInstance){i%2?FX_FLAME_B:FX_FLAME_A,leaf_volume_upright(p,a),
                V3(.35f,.55f,.35f),alpha_color(tint,.72f*fade),age,i,low},3);
            art.flames++;
        }else{
            weave_orb(shell,p,V3(.11f,.16f,.11f),0,tint,
                (LeafShellStyle){(arcane?2:1.1f)*fade*strength,0,age+i,.55f},low);
            art.motes++;
        }
    }
    return art;
}
static Vec3 lattice_pos(const Field *f,float rx,int n,int x,int y,int z) {
    return vadd(f->pos,rotate_y(V3(rx*(2.f*x/n-1),f->height*y/n,
                                    f->radius*(2.f*z/n-1)),f->yaw));
}
static Vec3 lattice_surface(const Terrain *t,const Field *f,Vec3 p) {
    p=weave_surface(t,f,p);
    p.y+=.12f;
    return p;
}
void model_weave_lattice_view(Mesh *m,const Field *f,const Terrain *terrain,float time,
                            bool low,float completion,Vec3 thread_origin,Vec3 carrier,Vec3 up) {
    if (!f->active || f->atmospheric || f->height<.1f || f->radius<.1f) return;
    const int n=4, sides=low?3:5;
    bool preview=completion>=0;
    float rx=f->shape==BEAM?fmaxf(.65f,f->radius*.24f):f->radius;
    Color tint=preview?(f->source==ARCANE?RGB(.75f,.32f,.96f):RGB(.27f,.80f,.73f)):weave_tint(f);
    tint.a=preview?.36f+.09f*sinf(4*time):.13f*smoothstep(0,.25f,f->life);
    for (int x=0;x<=n;++x) for (int y=0;y<=n;++y) for (int z=0;z<=n;++z) {
        Vec3 a=lattice_pos(f,rx,n,x,y,z);
        for (int i=0;i<3;++i) {
            int u=x+(i==0),v=y+(i==1),w=z+(i==2);
            if (u>n||v>n||w>n) continue;
            Vec3 b=lattice_pos(f,rx,n,u,v,w), midpoint=vlerp(a,b,.5f);
            if (!field_contains(f,midpoint) || (preview && midpoint.y-f->pos.y>f->height*completion))
                continue;
            mesh_tube(m,lattice_surface(terrain,f,a),lattice_surface(terrain,f,b),.014f,.014f,sides,tint);
        }
    }
    if (!preview) return;
    for (int i=-1;i<=1;++i) {
        Vec3 end=lattice_surface(terrain,f,vadd(f->pos,V3(i*.25f*f->radius,f->height*.55f,0)));
        mesh_tube(m,vadd(carrier,vmul(up,i*.015f)),end,.007f,.007f,4,alpha_color(tint,.25f));
    }
    const int corners[][3]={{1,0,1},{3,0,1},{1,4,3},{3,4,3}};
    for (int i=0;i<4;++i) {
        Vec3 end=lattice_surface(terrain,f,lattice_pos(f,rx,4,corners[i][0],corners[i][1],corners[i][2]));
        mesh_tube(m,thread_origin,end,.012f,.012f,4,alpha_color(tint,.22f));
        spell_gem(m,end,V3(.07f,.07f,.07f),alpha_color(tint,.75f));
    }
}
void model_weave_lattice(Mesh *m,const Field *f,const Terrain *terrain,float time,
                         bool low,float completion,Vec3 thread_origin) {
    model_weave_lattice_view(m,f,terrain,time,low,completion,thread_origin,thread_origin,V3(0,1,0));
}
bool model_loom_preview(Field *f,const char *source,Vec3 origin,float yaw,const Terrain *terrain,
                        float *completion) {
    Field spec;
    if(!spell_loom_preview_spec(source,&spec))return false;
    *f=spec;float d=spec.pos.z;
    f->pos=vadd(origin,rotate_y(V3(0,0,d),yaw));f->yaw=yaw;
    f->pos.y=terrain_height(terrain,f->pos.x,f->pos.z);
    SpellMark marks[MARK_CAP];int n=spell_marks(source,marks);*completion=fminf(1,n/12.f);
    return true;
}
static void field_material_part(Mesh *m,Vec3 p,Element element,bool arcane,float yaw,float time,
                                float fade,int index,bool low);
void model_field_view(Mesh *m,const Field *f,float time,Vec3 eye,bool low) {
    if (!f->active) return;
    if (f->atmospheric) { model_atmospheric_view(m,NULL,f,time,eye,low); return; }
    bool arcane=f->source==ARCANE;
    float fade=smoothstep(0,.35f,f->life),r=f->radius;
    Color c=f->element?elem_color(f->element):arcane?RGB(.66f,.38f,.98f):RGB(.58f,.75f,.72f);
    Vec3 p=vadd(f->pos,V3(0,.12f,0));
    if (f->shape==BEAM) {
        mesh_ellipsoid(m,vadd(p,V3(0,.48f,0)),V3(fmaxf(.65f,r*.24f),.55f,r),
                       f->yaw,low?12:20,low?5:8,alpha_color(c,fade*(arcane?.40f:.22f)));
    } else {
        mesh_ring(m,p,r,.026f,low?32:52,alpha_color(c,fade));
        if (f->shape==RING) mesh_ring(m,p,r*.42f,.023f,low?28:44,alpha_color(c,fade*.7f));
        if (f->flow==ORBIT || f->flow==UPDRAFT) {
            for(int j=0;j<(low?2:3);j++){
                LeafVolumeFrame frame=leaf_volume_upright(p,time*1.8f+j*LEAF_TAU/3);
                leaf_volume_emit(m,&(LeafVolumeInstance){FX_WIND,frame,V3(r,2.4f,r),alpha_color(c,fade*.48f),time,j,low});
            }
        }
    }
    for (int i=0;i<9;++i) {
        float q=fmodf(i/9.f+time*.75f,1),a=i*2.39996f+time*(f->flow==ORBIT?3.f:.35f);
        float d=r*(f->flow==ATTRACT?.96f-.65f*q:f->flow==REPEL?.15f+.8f*q:.45f+.4f*q);
        Vec3 v=f->shape==BEAM?vadd(p,rotate_y(V3(0,.35f+.18f*sinf(a),r*(2*q-1)),f->yaw)):
             vadd(p,V3(d*cosf(a),.21f+q*(f->flow==UPDRAFT?2.4f:.45f),d*sinf(a)));
        if (f->element!=NONE)
            field_material_part(m,v,f->element,arcane,a,time,fade,i,low);
        else if(f->flow==UPDRAFT||f->flow==ORBIT)
            leaf_volume_emit(m,&(LeafVolumeInstance){FX_LEAF,leaf_volume_upright(v,a),V3(.18f,.30f,.18f),alpha_color(c,fade),time,i,true});
        else mesh_ellipsoid(m,v,V3(.11f,.16f,.11f),0,8,4,alpha_color(c,fade));
    }
}
void model_field_quality(Mesh *m,const Field *f,float time,bool low) {
    model_field_view(m,f,time,vadd(f->pos,V3(0,4,-12)),low);
}
void model_field(Mesh *m, const Field *f, float time) {
    model_field_quality(m,f,time,false);
}
static void bolt_run(Mesh *m,Mesh *volume,Vec3 p,Vec3 travel,float time,float scale,Color hot) {
    LeafVolumeFrame frame=leaf_volume_along(vadd(p,vmul(travel,.16f*scale)),vmul(travel,-1));
    unsigned variant=(unsigned)fabsf(floorf(time*16))%3;
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){(LeafVolumeKind)(FX_BOLT_0+variant),frame,
        V3(scale*.78f,scale*1.25f,scale*.78f),hot,time,0,true});
}

typedef enum { VOLUME_FLAME,VOLUME_DROP,VOLUME_COMET,VOLUME_VAPOR } ShotProfile;
/* A normalized cached Leaf volume now replaces per-instance procedural
   tessellation. Only the vertex deformation and instance lighting animate. */
static void shot_volume(Mesh *m,Mesh *volume,SpellBasis b,Vec3 offset,Vec3 size,ShotProfile shape,
                        Color c,float phase,float time,bool low) {
    LeafVolumeKind kind=shape==VOLUME_FLAME?(phase>1?FX_FLAME_B:FX_FLAME_A):
        shape==VOLUME_DROP?FX_DROPLET:shape==VOLUME_COMET?FX_COMET:FX_VAPOR;
    LeafVolumeFrame f={vadd(b.center,basis_direction(b,offset)),b.right,b.up,b.normal};
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){kind,f,vmul(size,b.scale),c,time,phase,low});
}
/* Source ink blobs and moon shots have distinct silhouettes, rather than
 * inheriting the generic elemental comet. Shell paint is queued separately. */
bool model_source_projectile(Mesh *body,Mesh *glow,const Projectile *s,float time,bool low){
    if(!s->active||s->element!=NONE)return false;
    int n=low?10:18,r=low?6:10;
    Vec3 f=vlen(s->vel)>.001f?vunit(s->vel):V3(0,0,1);
    float yaw=atan2f(f.x,f.z),pitch=-asinf(clampf(f.y,-1,1));
    size_t first;
    if(s->enemy){
        mesh_ellipsoid(body,s->pos,V3(.36f,.36f,.36f),0,n,r,RGB(.12f,.055f,.23f));
        first=glow->count;
        for(int i=0;i<2;i++){
            float a=(3.5f-s->life)*(i?7:9),sign=i?-1:1;
            Vec3 p=vadd(s->pos,V3(sign*.28f*sinf(a),sign*.10f,sign*.28f*cosf(a)));
            float radius=i?.10f:.13f;
            mesh_ellipsoid(glow,p,V3(radius,radius,radius),0,n,r,RGB(.70f,.40f,1));
        }
        leaf_shell_style_range(glow,first,(LeafShellStyle){2.4f,0,.35f,.3f});
    }else{
        Quat q=quat_compose(quat_axis(V3(0,1,0),yaw),quat_axis(V3(1,0,0),pitch));
        const Mesh *egg=leaf_unit_mesh_cached("egg"),*torus=leaf_unit_mesh_cached("torus");
        if(egg)mesh_append_pose(body,egg,(Transform){vadd(s->pos,vmul(f,.05f)),V3(.15f,.15f,.42f),q},RGB(.72f,.92f,1));
        first=glow->count;
        if(torus)mesh_append_pose(glow,torus,(Transform){vsub(s->pos,vmul(f,.14f)),V3(.23f,.23f,.23f),quat_compose(q,quat_compose(quat_axis(V3(0,0,1),time*7),quat_axis(V3(1,0,0),LEAF_PI/2)))},RGB(.98f,.71f,.32f));
        for(int i=0;i<4;i++){
            Vec3 p=vsub(s->pos,vmul(f,.22f+i*.24f));float rad=.12f-i*.022f;
            if(egg)mesh_append_pose(glow,egg,(Transform){p,V3(rad,rad,.20f),q},RGBA(.44f,.73f,1,1-i*.18f));
        }
        leaf_shell_style_range(glow,first,(LeafShellStyle){2.1f,.09f,.65f,.3f});
    }
    return true;
}
void model_projectile_view(Mesh *m,Mesh *volume,const Projectile *s,float time,bool low) {
    if (!s->active) return;
    if(model_source_projectile(m,m,s,time,low))return;
    Vec3 forward=vlen(s->vel)>.001f?vunit(s->vel):V3(0,0,1);
    Vec3 right=vunit(vcross(V3(0,1,0),forward));
    if (fabsf(forward.y)>.999f) right=V3(1,0,0);
    Vec3 top=vunit(vcross(forward,right));
    SpellBasis wake={s->pos,right,vmul(forward,-1),top,1};
    /* Source element-shot-model: a compact leading volume and independent
       trailing parts. Local offsets follow flight, including vertical casts. */
    SpellBasis front={s->pos,right,forward,vmul(top,-1),1};
    if (s->element==FIRE) {
        shot_volume(m,volume,wake,V3(0,-.38f,0),V3(.80f,1.27f,.72f),VOLUME_FLAME,RGBA(1,.38f,.10f,.96f),0,time,low);
        shot_volume(m,volume,wake,V3(-.13f,-.08f,0),V3(.52f,.95f,.47f),VOLUME_FLAME,RGBA(1,.40f,.08f,.85f),2.1f,time,low);
        shot_volume(m,volume,wake,V3(.05f,-.29f,0),V3(.48f,.66f,.44f),VOLUME_FLAME,RGBA(1,.98f,.30f,.94f),2.1f,time,low);
    } else if (s->element==WATER) {
        shot_volume(m,volume,wake,V3(0,-.49f,0),V3(1.02f,1.14f,1),VOLUME_DROP,RGBA(.10f,.46f,.84f,.95f),0,time,low);
        shot_volume(m,volume,wake,V3(-.12f,.49f,.04f),V3(.35f,.47f,.33f),VOLUME_DROP,RGBA(.19f,.58f,.91f,.80f),2,time,low);
        shot_volume(m,volume,wake,V3(.14f,.69f,-.06f),V3(.22f,.35f,.22f),VOLUME_DROP,RGBA(.20f,.56f,.90f,.69f),3,time,low);
    } else if (s->element==COLD || s->element==ICE) {
        Vec3 p=vsub(s->pos,vmul(forward,.32f));
        LeafVolumeFrame ice=leaf_volume_along(p,forward);
        float roll=time*3.4f;
        Vec3 axis=ice.right;
        ice.right=vadd(vmul(axis,cosf(roll)),vmul(ice.forward,sinf(roll)));
        ice.forward=vadd(vmul(axis,-sinf(roll)),vmul(ice.forward,cosf(roll)));
        leaf_volume_paint(m,volume,&(LeafVolumeInstance){FX_ICE,ice,V3(.52f,1.05f,.52f),RGBA(.62f,.89f,1,.97f),time,1,low});
        LeafVolumeFrame frame={vadd(front.center,basis_direction(front,V3(-.12f,-.47f,-.10f))),front.right,front.up,front.normal};
        LeafVolumeInstance shard={FX_DROPLET,frame,V3(.31f,.4f,.31f),RGBA(.83f,.95f,1,.8f),time,2,low};
        if(volume)leaf_volume_emit_shader(volume,&shard,2);
        else leaf_volume_emit(m,&shard);
    } else if (s->element==CHARGE||s->element==CONDUCTIVE) {
        for(int k=0;k<2;k++){
            float angle=k?-time*2.3f:time*3.4f;
            LeafVolumeFrame frame=leaf_volume_along(vsub(s->pos,vmul(forward,k?.50f:.62f)),forward);
            Vec3 axis=frame.right;
            frame.right=vadd(vmul(axis,cosf(angle)),vmul(frame.forward,sinf(angle)));
            frame.forward=vadd(vmul(axis,-sinf(angle)),vmul(frame.forward,cosf(angle)));
            LeafVolumeKind kind=(LeafVolumeKind)(FX_BOLT_0+((unsigned)floorf(fmaxf(0,time)*16)+(k?9:3))%3);
            leaf_volume_paint(m,volume,&(LeafVolumeInstance){kind,frame,k?V3(.70f,.94f,.70f):V3(.92f,1.15f,.92f),
                k?RGBA(.96f,.81f,1,.86f):RGBA(.68f,.40f,1,.99f),time,k?4:3,low});
        }
    } else {
        LeafVolumeFrame frame={vadd(s->pos,vmul(forward,.30f)),wake.right,wake.up,wake.normal};
        LeafVolumeInstance comet={FX_COMET,frame,V3(.70f,1.18f,.70f),RGBA(.38f,.78f,1,.92f),time,1,low};
        if(volume)leaf_volume_emit_shader(volume,&comet,1);
        else leaf_volume_emit(m,&comet);
        shot_volume(m,volume,front,V3(0,-.14f,0),V3(.40f,.52f,.40f),VOLUME_DROP,RGBA(1,.92f,.62f,.94f),2,time,low);
        LeafVolumeFrame wind={vadd(s->pos,vmul(forward,.06f)),wake.right,wake.up,wake.normal};
        leaf_volume_paint(m,volume,&(LeafVolumeInstance){FX_WIND,wind,V3(.40f,.82f,.40f),RGBA(.68f,.90f,1,.62f),time,3,low});
    }
}
void model_projectile_quality(Mesh *m,const Projectile *s,float time,bool low) {
    model_projectile_view(m,NULL,s,time,low);
}
void model_projectile(Mesh *m, const Projectile *s, float time) {
    model_projectile_quality(m,s,time,false);
}
static void paint_splash(Mesh *m,Mesh *volume,Vec3 p,float radius,float age,float fade,bool low) {
    float e=clampf(age,0,1),rise=fmaxf(.025f,radius*(.035f+.87f*sinf(LEAF_PI*powf(e,.68f))));
    float r=radius*(.22f+.82f*(1-(1-e)*(1-e)));
    float alpha=fade*smoothstep(0,.13f,e);
    LeafVolumeFrame frame=leaf_volume_upright(p,.3f);
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){FX_WAVE,frame,V3(r,rise,r),RGBA(.70f,.89f,1,alpha),age,0,low});
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){FX_FOAM,frame,V3(r,rise,r),RGBA(1,1,1,alpha*.88f),age,0,low});
    for(int i=0;i<(low?6:11);++i) {
        float a=i*2.39996f,delay=.08f*leaf_unit(leaf_hash((uint32_t)i+31));
        float u=clampf((e-delay)/(1-delay),0,1),d=r*1.15f*(.79f+1.12f*u);
        float y=.85f*radius*fmaxf(.015f,(.53f+.25f*leaf_unit(leaf_hash((uint32_t)i+15)))*4*u*(1-u));
        float k=.85f*radius*(.105f+.055f*leaf_unit(leaf_hash((uint32_t)i+11)));
        Vec3 direction=vunit(V3(-.95f*cosf(a),-2.5f*(.5f-u),-.95f*sinf(a)));
        Vec3 x=vunit(vcross(direction,V3(0,0,1))),z=vunit(vcross(x,direction));
        SpellBasis b={vadd(p,V3(d*cosf(a),y,d*sinf(a))),x,direction,z,1};
        shot_volume(m,volume,b,V3(0,0,0),V3(k,k*(1.3f+fabsf(.5f-u)),k),VOLUME_DROP,
                    RGBA(.14f,.48f,.80f,.92f*fade*smoothstep(0,.10f,u)),0,age,true);
    }
}
static void grounded_flames(Mesh *m,Mesh *volume,Vec3 p,float radius,float height,float time,float fade,bool low) {
    int count=low?3:7;
    for (int i=0;i<count;++i) {
        float a=i*2.39996f,d=i?radius*(.64f+.32f*leaf_unit(leaf_hash((uint32_t)i+17))):0;
        float pulse=.68f+.25f*sinf(time*8+i*2.1f),h=height*(i?.32f+pulse:1.16f);
        SpellBasis b={vadd(p,V3(d*cosf(a),0,d*sinf(a))),rotate_y(V3(1,0,0),a),
                       V3(.10f*sinf(a+time),1,0),rotate_y(V3(0,0,1),a),1};
        shot_volume(m,volume,b,V3(0,0,0),V3(.62f*height,h,.51f*height),VOLUME_FLAME,
                    RGBA(1,.38f,.13f,.94f*fade),i%2?2.1f:0,time,true);
    }
    SpellBasis b={vadd(p,V3(.015f,.02f,0)),V3(1,0,0),V3(0,1,0),V3(0,0,1),1};
    shot_volume(m,volume,b,V3(0,0,0),V3(.35f*height,.74f*height,.30f*height),VOLUME_FLAME,
                RGBA(1,.98f,.35f,.94f*fade),2.1f,time,true);
}
static void field_material_part(Mesh *m,Vec3 p,Element element,bool arcane,float yaw,float time,
                                float fade,int index,bool low) {
    SpellBasis b={p,rotate_y(V3(1,0,0),yaw),V3(0,1,0),rotate_y(V3(0,0,1),yaw),1};
    if(element==FIRE) {
        Color tint=arcane?RGBA(1,.53f,.12f,.84f*fade):RGBA(1,.38f,.13f,.67f*fade);
        shot_volume(m,NULL,b,V3(0,0,0),V3(.35f,.55f,.35f),VOLUME_FLAME,tint,index%2?2.1f:0,time,true);
        if(arcane&&(index%2==0||!low))
            spell_gem(m,vadd(p,V3(.06f,.36f,.03f)),V3(.035f,.13f,.035f),RGBA(.88f,.58f,1,.55f*fade));
    } else if(element==WATER) {
        b.up=vunit(V3(.67f*cosf(yaw),.74f,.67f*sinf(yaw)));
        b.right=vunit(vcross(b.up,V3(0,0,1)));
        b.normal=vunit(vcross(b.right,b.up));
        shot_volume(m,NULL,b,V3(0,0,0),V3(.19f,.40f,.19f),VOLUME_DROP,
                    RGBA(.10f,.46f,.81f,(arcane?.88f:.68f)*fade),0,time,true);
        if(arcane) spell_gem(m,p,V3(.045f,.10f,.045f),RGBA(.63f,.57f,1,.60f*fade));
    } else if(element==ICE||element==COLD)
        leaf_volume_paint(m,NULL,&(LeafVolumeInstance){FX_ICE,leaf_volume_upright(p,yaw),V3(.26f,.32f,.26f),RGBA(.65f,.87f,.98f,.82f*fade),time,index,true});
    else if((element==CHARGE||element==CONDUCTIVE))
        bolt_run(m,NULL,p,rotate_y(V3(0,0,1),yaw),time,.24f,RGBA(.75f,.55f,1,fade));
    else mesh_ellipsoid(m,p,V3(.19f,.30f,.19f),yaw,10,5,RGBA(.88f,.88f,.83f,.36f*fade));
}

/* Inspired directly by art-water, art-steam, art-ice and art-tempest from
 * magic-art.lisp: mesh silhouettes are authored independently of spell rules. */
static void painted_pool(Mesh *m,Mesh *volume,Vec3 p,float radius,float time,float fade,bool low) {
    LeafVolumeFrame frame=leaf_volume_upright(p,.2f);
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){FX_POOL,frame,V3(radius,.55f,radius),RGBA(.075f,.34f,.61f,fade*.84f),time,0,low});
}
static void painted_swirl(Mesh *m,Vec3 p,float radius,float rise,float yaw,float width,Color c,bool low) {
    int n=low?12:24;
    Vertex previous[3];
    for(int j=0;j<=n;++j) {
        float t=(float)j/n,a=yaw+t*LEAF_TAU*.78f,r=radius*(.48f+.52f*t);
        Vec3 q=vadd(p,V3(r*cosf(a),rise*t,r*sinf(a)));
        float w=width*powf(fmaxf(0,sinf(LEAF_PI*t)),.6f);
        Color brush=alpha_color(c,c.a*smoothstep(0,.15f,t)*(1-smoothstep(.64f,1,t)));
        Vec3 normal=V3(0,1,0),side=V3(cosf(a)*w,0,sinf(a)*w);
        Vertex now[3]={{vsub(q,side),normal,alpha_color(c,0)},{q,normal,brush},{vadd(q,side),normal,alpha_color(c,0)}};
        if(j)for(int k=0;k<2;++k) {
            mesh_triangle(m,previous[k],now[k],previous[k+1]);
            mesh_triangle(m,previous[k+1],now[k],now[k+1]);
        }
        memcpy(previous,now,sizeof previous);
    }
}
static void frost_marks(Mesh *m,Mesh *volume,Vec3 p,float radius,float time,float grow,float fade,bool low) {
    Color tint=RGBA(.51f,.84f,.98f,.72f*fade);
    /* Six forked snow-crystal branches, grounded around the prism cluster. */
    for(int i=0;i<6;++i) {
        float a=i*LEAF_TAU/6;
        Vec3 dir=V3(cosf(a),0,sinf(a));
        Vec3 end=vadd(p,vmul(dir,radius*.88f)),joint=vadd(p,vmul(dir,radius*.56f));
        mesh_tube(m,p,end,.012f,.006f,4,tint);
        for(int side=-1;side<=1;side+=2)
            mesh_tube(m,joint,vadd(joint,vmul(rotate_y(dir,side*.8f),radius*.24f)),.010f,.004f,4,tint);
    }
    LeafVolumeFrame frame=leaf_volume_upright(p,.2f);
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){FX_ICE,frame,V3(radius*1.3f,radius*grow,radius*1.3f),
        RGBA(.62f,.89f,1,fade),time,0,low});
}
static void tempest_strike(Mesh *m,Mesh *volume,Vec3 p,float radius,float age,float fade,bool low) {
    float e=clampf(age/.72f,0,1);
    float flash=fade*(1-smoothstep(.15f,1,e));
    if(flash<.01f)return;
    Vec3 top=vadd(p,V3(0,2.7f+.45f*radius,0)),delta=vsub(p,top);
    float len=vlen(delta),side=fminf(len,1.2f+.26f*len);
    LeafVolumeFrame frame=leaf_volume_along(top,delta);
    LeafVolumeKind kind=(LeafVolumeKind)(FX_BOLT_0+((int)floorf(age*16))%3);
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){kind,frame,V3(side,len,side),RGBA(.46f,.27f,.90f,flash*.72f),age,0,low});
    leaf_volume_paint(m,volume,&(LeafVolumeInstance){kind,frame,V3(side*.3f,len,side*.3f),RGBA(.86f,.96f,1,flash),age,0,low});
    for(int k=0;k<(low?2:4);++k)
        painted_swirl(m,vadd(top,V3(0,-.1f*k,0)),radius*.70f,.38f,k*LEAF_TAU/4+age*3,
                     .075f,RGBA(.53f,.39f,.89f,.75f*flash),low);
    painted_swirl(m,p,radius*(.3f+.65f*e),.06f,age*1.5f,.08f,RGBA(.69f,.54f,1,flash),low);
}
static void ground_matter(Mesh *m,Mesh *volume, Vec3 p, Element e, float radius, float time, float life,float age,bool low) {
    float fade=clampf(life/.4f,0,1);
    p.y+=.095f;
    if(e==WATER) {
        painted_pool(m,volume,p,radius,time,fade,low);
        if(age<1)paint_splash(m,volume,p,radius,age,fade*(1-smoothstep(.25f,1,age)),low);
    } else if(e==FIRE) {
        mesh_ellipsoid(m,p,V3(radius*.83f,.027f,radius*.83f),.3f,low?16:30,5,RGBA(.45f,.13f,.04f,.44f*fade));
        grounded_flames(m,volume,p,radius*.44f,radius*(.43f+.26f*smoothstep(0,.16f,age)),time,fade,low);
    } else if(e==ICE||e==COLD) {
        frost_marks(m,volume,p,radius,time,fmaxf(.04f,smoothstep(0,.26f,age)),fade,low);
    } else if((e==CHARGE||e==CONDUCTIVE)) {
        tempest_strike(m,volume,p,radius,age,fade,low);
        for(int i=0;i<3;++i) {
            float a=i*2.1f+time;
            bolt_run(m,volume,vadd(p,V3(radius*.82f*cosf(a),.12f,radius*.82f*sinf(a))),
                     V3(cosf(a),0,sinf(a)),time,radius*.69f,RGBA(.82f,.61f,1,fade));
        }
    } else if(e==STEAM) {
        for(int i=0;i<(low?2:4);++i) {
            float a=i*2.39996f+time*1.8f,t=fmodf(time*.35f+i*.27f,1);
            Vec3 q=vadd(p,V3(radius*.38f*cosf(a),.08f+t*radius*.7f,radius*.38f*sinf(a)));
            float size=radius*(.45f+.46f*t);
            SpellBasis b={q,rotate_y(V3(1,0,0),a),V3(0,1,0),rotate_y(V3(0,0,1),a),1};
            shot_volume(m,volume,b,V3(0,0,0),V3(size,size*1.7f,size),VOLUME_VAPOR,
                        RGBA(.76f,.81f,.83f,fade*.58f*(1-t)),i,time,true);
            painted_swirl(m,vadd(p,V3(0,.1f+t*.65f,0)),radius*.7f,.5f,a,.06f,
                         RGBA(.76f,.81f,.83f,fade*.45f*(1-t)),low);
        }
    }
}

void model_spell_residue_view(Mesh *m,Mesh *volume,const Game *g,Vec3 focus,float range,bool low) {
    matter_effects(m,g,focus,low);
    for(int i=0;i<MAX_DOSES;++i) {
        const Dose *d=&g->doses[i];
        if(d->life>0&&d->element!=NONE&&xzdist(d->pos,focus)<range){
            if(d->element==ICE&&fabsf(d->pos.y-WATER_LEVEL)<.08f&&water_sample(g->terrain,d->pos.x,d->pos.z).wet){
                int n=low?20:40;Vec3 center=vadd(d->pos,V3(0,.045f,0));Color ice=RGBA(.54f,.84f,.94f,.88f);
                for(int k=0;k<n;k++){float a=k*LEAF_TAU/n,b=(k+1)*LEAF_TAU/n;
                    Vec3 u=vadd(center,V3(d->radius*cosf(a),0,d->radius*sinf(a))),v=vadd(center,V3(d->radius*cosf(b),0,d->radius*sinf(b)));
                    mesh_flat(m,center,v,u,shade(ice,.88f+.12f*sinf(3*a)));
                }
            }
            ground_matter(m,volume,d->pos,d->element,d->radius,g->time,d->life,clampf(4-d->life,0,4),low);
        }
    }
    for(int i=0;i<g->creature_count;++i) {
        const Creature *c=&g->creatures[i];
        if(!c->alive||c->element_time<=0||xzdist(c->body.pos,focus)>fminf(range,35)) continue;
        /* Persistent status art is now emitted once from elemental_auras,
         * according to authoritative status clocks, not the last element. */
        if(c->element==FIRE||c->element==WATER||c->element==ICE)continue;
        float age=fmaxf(0,3.2f-c->element_time);
        Vec3 p=vadd(c->body.pos,V3(0,.08f,0));
        if(c->element==COLD||c->element==STEAM||c->element==CHARGE||c->element==CONDUCTIVE)
            ground_matter(m,volume,p,c->element,.60f,g->time,c->element_time,age,true);
    }
}

void model_spell_residue(Mesh *m,const Game *g,Vec3 focus,float range,bool low) {
    model_spell_residue_view(m,NULL,g,focus,range,low);
}

static void spell_spray(Mesh *m,LeafParticlePass *pass,LeafParticleKind kind,Vec3 pos,float now,
                        float born,float duration,unsigned count,float radius,float size,
                        float speed,float gravity,Color a,Color b,float seed) {
    const LeafEmitter emitter={.kind=kind,.origin=pos,.start=born,.duration=duration,
        .radius=radius,.size=size,.speed=speed,.gravity=gravity,.seed=seed,.from=a,.to=b,.count=count};
    leaf_emitter_paint(m,pass,&emitter,now);
}

static void cast_ribbon(Mesh *m,LeafParticlePass *pass,Vec3 p,float radius,float rise,
                        float turns,float yaw,float half_width,float fade,Color hue) {
    int n=pass->low?24:42;
    Vec3 normal=vunit(vcross(pass->right,pass->up));
    Vertex prior[3];
    for(int i=0;i<=n;++i) {
        float t=(float)i/n,a=t*turns*LEAF_TAU+yaw, r=radius*(.4f+.6f*t);
        Vec3 at=vadd(p,V3(cosf(a)*r,t*rise,sinf(a)*r));
        Vec3 tangent=V3(-sinf(a)*turns*LEAF_TAU*r,rise,cosf(a)*turns*LEAF_TAU*r);
        Vec3 side=vunit(vcross(normal,tangent));
        float w=half_width*powf(fmaxf(0,sinf(LEAF_PI*t)),.62f);
        Color core=alpha_color(hue,fade*smoothstep(0,.15f,t)*(1-.65f*t));
        Color edge=alpha_color(shade(hue,.56f),0);
        Vertex now[3]={{vsub(at,vmul(side,w)),normal,edge},{at,normal,core},
                       {vadd(at,vmul(side,w)),normal,edge}};
        if(i)for(int k=0;k<2;++k) {
            mesh_triangle(m,prior[k],now[k],prior[k+1]);
            mesh_triangle(m,prior[k+1],now[k],now[k+1]);
        }
        memcpy(prior,now,sizeof prior);
    }
}

static void cast_glimmer(Mesh *m,LeafParticlePass *pass,Vec3 p,Pigment family,School school,
                         float now,float motion,bool drawing,bool safe,const char *source) {
    Color hue=pigment_tint(family), pale=alpha_color(hue,.72f);
    Vec3 air=vadd(p,V3(0,4.10f+.06f*sinf(2*now),0));
    if(drawing && school==MANDALA)
        spell_spray(m,pass,LEAF_STAR,air,now,0,0,50,2.6f,.07f,.8f,0,pale,shade(pale,.77f),13);
    if(motion<=0)return;
    float e=clampf(1-motion,0,1),age=e*.625f,born=now-age;
    float fade=(1-e)*(safe?.66f:1);
    Vec3 chest=vadd(p,V3(0,1.05f,0));
    bool shock=source&&(strstr(source,".pulse")||strstr(source,".impulse"));
    bool restore=family==PIGMENT_LEAF && source &&
                 (strstr(source,"mend")||strstr(source,"growth"));
    if(shock) {
        float reach=.18f+2.7f*(1-(1-e)*(1-e));
        mesh_ring(m,vadd(p,V3(0,.12f,0)),reach,.037f,pass->low?28:46,alpha_color(hue,fade));
        mesh_ring(m,vadd(p,V3(0,.15f,0)),reach*.70f,.054f,pass->low?24:38,
                  alpha_color(shade(hue,.72f),fade*fade));
        if(!safe)mesh_ellipsoid(m,vadd(p,V3(0,.20f,0)),V3(.85f*reach,.35f*reach,.85f*reach),
                               0,16,7,alpha_color(hue,fade*.12f));
        spell_spray(m,pass,LEAF_SPARK,chest,now,born,.625f,22,1,.10f,1.5f,-2,pale,shade(pale,.6f),21);
        spell_spray(m,pass,LEAF_STREAK,chest,now,born,.625f,20,1,.06f,2.2f,-4,pale,shade(pale,.6f),22);
        return;
    }
    if(restore) {
        float rise=2.4f*smoothstep(0,.25f,e);
        cast_ribbon(m,pass,p,.9f,rise,1.35f,2.2f*age,.07f,fade,hue);
        cast_ribbon(m,pass,p,.9f,rise,1.35f,LEAF_PI+2.2f*age,.06f,fade,RGB(.30f,.85f,.55f));
        mesh_ring(m,vadd(p,V3(0,.12f,0)),1.6f*(1-.4f*e),.065f,36,alpha_color(hue,.83f*fade));
        spell_spray(m,pass,LEAF_PETAL,vadd(chest,V3(0,1.4f,0)),now,born,.625f,26,1.1f,.12f,-2.2f,0,
                    pale,RGBA(.30f,.85f,.55f,.66f),27);
        spell_spray(m,pass,LEAF_STAR,chest,now,born,.625f,12,1.1f,.15f,0,0,pale,shade(pale,.65f),28);
        return;
    }
    if(school==LOOM) {
        const Color ash=RGBA(.75f,.32f,.96f,.65f);
        spell_spray(m,pass,LEAF_RUNE,chest,now,born,.625f,18,.85f,.075f,1.1f,-.40f,
                    ash,RGBA(.39f,.19f,.74f,.39f),41);
        return;
    }
    cast_ribbon(m,pass,vadd(p,V3(0,.14f,0)),1.05f,1.35f*e,.75f,age*4,
                .069f,fade*.74f,hue);
    spell_spray(m,pass,LEAF_GLYPH,air,now,born,.625f,13,1.34f,.09f,.62f,0,pale,shade(pale,.64f),31);
    spell_spray(m,pass,LEAF_RUNE,chest,now,born,.625f,21,.92f,.061f,.84f,-.30f,
                pale,shade(pale,.76f),32);
}

void model_spell_particles(Mesh *m,const Game *g,Vec3 eye,Vec3 aim,Vec3 focus,const char *source,
                           School school,bool drawing,float motion,bool low,bool reduced) {
    Vec3 forward=vunit(vsub(aim,eye)),right=vcross(forward,V3(0,1,0));
    right=vlen(right)>.01f?vunit(right):V3(1,0,0);
    LeafParticlePass pass={right,vunit(vcross(right,forward)),low?186u:510u,low};
    float now=g->time;
    if(drawing||motion>0) {
        SpellMark marks[MARK_CAP];
        int n=spell_marks(source,marks);
        cast_glimmer(m,&pass,g->hero.body.pos,pigment_source(source,marks,n),school,
                     now,motion,drawing,reduced,source);
    }
    for(int i=0;i<MAX_FIELDS;++i) {
        const Field *f=&g->fields[i];
        if(!f->active||!f->atmospheric||xzdist(focus,f->pos)>75)continue;
        bool arcane=f->source==ARCANE;
        float h=arcane?7.8f:6.7f,fade=smoothstep(0,.6f,f->life),r=f->radius*(.65f+.35f*fade);
        Vec3 p=vadd(f->pos,V3(0,.035f,0));
        Color dust=RGBA(.52f,.48f,.42f,fade*.35f),sky=RGBA(.55f,.58f,.62f,fade*.30f);
        spell_spray(m,&pass,LEAF_SMOKE,vadd(p,V3(0,.25f,0)),now,0,0,40,r*.48f,.95f,2.7f,-1.3f,
                    dust,alpha_color(dust,0),17);
        spell_spray(m,&pass,LEAF_SMOKE,vadd(p,V3(0,h*.90f,0)),now,0,0,26,r*.78f,1.35f,1.4f,.2f,
                    sky,alpha_color(sky,0),29);
        if(f->element==FIRE)
            spell_spray(m,&pass,LEAF_EMBER,vadd(p,V3(0,.30f,0)),now,0,0,20,r*.38f,.075f,2.2f,0,
                        RGBA(1,.63f,.12f,fade*.95f),RGBA(.73f,.17f,.045f,0),51);
        else if(arcane)
            spell_spray(m,&pass,LEAF_RUNE,vadd(p,V3(0,.52f,0)),now,0,0,18,r*.42f,.095f,1.7f,-.4f,
                        RGBA(.87f,.65f,1,fade*.65f),RGBA(.42f,.29f,1,.15f),51);
    }
    for(int i=0;i<MAX_DOSES&&pass.remaining>0;++i) {
        const Dose *d=&g->doses[i];
        if(d->life<=0||d->element==NONE||xzdist(focus,d->pos)>45)continue;
        float age=clampf(4-d->life,0,4),born=now-age;
        Vec3 p=vadd(d->pos,V3(0,.22f,0));
        float seed=(float)(i*7+21);
        Color a=alpha_color(elem_color(d->element),fminf(1,d->life/.4f));
        Color b=alpha_color(shade(a,.52f),0);
        if(d->element==WATER) {
            if(age<.85f)
                spell_spray(m,&pass,LEAF_DROPLET,p,now,born,.85f,21,d->radius*.68f,.075f,2.0f,-6,
                            RGBA(.14f,.48f,.80f,.72f),RGBA(.24f,.66f,1,0),seed);
        } else if(d->element==FIRE) {
            spell_spray(m,&pass,LEAF_EMBER,p,now,born,0,17,d->radius*.40f,.057f,1.7f,0,
                        a,b,seed);
            spell_spray(m,&pass,LEAF_FLAME,p,now,born,0,7,d->radius*.33f,.08f,.95f,0,
                        alpha_color(a,.47f),b,seed+1);
            spell_spray(m,&pass,LEAF_SMOKE,vadd(p,V3(0,.48f,0)),now,born,0,7,d->radius*.28f,
                        .24f,1.3f,0,RGBA(.29f,.26f,.24f,.26f),RGBA(.44f,.42f,.40f,0),seed+2);
        } else if((d->element==ICE||d->element==COLD)&&age<.95f)
            spell_spray(m,&pass,LEAF_ICEFLAKE,p,now,born,.95f,28,d->radius,.11f,1.4f,0,a,b,seed);
        else if((d->element==CHARGE||d->element==CONDUCTIVE))
            spell_spray(m,&pass,LEAF_STREAK,p,now,born,0,9,d->radius,.052f,1.8f,-3,a,b,seed);
        else if(d->element==STEAM)
            spell_spray(m,&pass,LEAF_SMOKE,p,now,born,0,16,.80f*d->radius,.25f,2.3f,0,
                        RGBA(.86f,.85f,.82f,.38f),RGBA(.71f,.70f,.68f,0),seed);
    }
    /* Legacy gameplay burst positions remain authoritative. The existing
       particles now paint as small, directional glints, not opaque spheres. */
    for(int i=0;i<MAX_PARTICLES&&pass.remaining;++i) {
        const Particle *p=&g->particles[i];
        if(p->life<=0||p->maxlife<=0||xzdist(focus,p->pos)>55)continue;
        float fade=clampf(p->life/p->maxlife,0,1),size=p->size*(.44f+.32f*fade);
        LeafParticleKind kind=(!low && i%4==0)?LEAF_STAR:LEAF_STREAK;
        LeafParticleSample sample={.position=p->pos,.axis=vunit(p->vel),.size=size,
            .stretch=kind==LEAF_STREAK?size*(1.8f+.33f*vlen(p->vel)):0,
            .color=alpha_color(p->color,fade*.84f)};
        leaf_particle_paint(m,&pass,kind,&sample);
    }
}

static void grass_tuft_form(Mesh *m,Vec3 p,Color c,float scale,float yaw,float tall) {
    /* shapes.lisp's three bent, unequal blades, with a low-poly pillow section. */
    static const float height[]={1.f,.72f,.86f}, lean[]={.55f,.80f,.35f};
    float width=.42f*scale;
    float growth=.75f*scale*tall;
    p.y+=.10f;
    for(int k=0;k<3;k++) {
        float angle=yaw+2.1f*k;
        Vec3 side=V3(cosf(angle),0,-sinf(angle)),tipward=V3(sinf(angle),0,cosf(angle));
        Vec3 base=p,mid=vadd(p,vadd(V3(0,growth*height[k]*.55f,0),
                                    vmul(tipward,width*lean[k]*.24f)));
        Vec3 tip=vadd(p,vadd(V3(0,growth*height[k],0),vmul(tipward,width*lean[k])));
        Vec3 base0=vsub(base,vmul(side,width*.40f)),base1=vadd(base,vmul(side,width*.40f));
        Vec3 mid0=vsub(mid,vmul(side,width*.32f)),mid1=vadd(mid,vmul(side,width*.32f));
        Vec3 ridge=vadd(mid,vmul(tipward,width*.09f));
        mesh_flat(m,base0,base1,ridge,shade(c,.86f));
        mesh_flat(m,base0,ridge,mid0,c);
        mesh_flat(m,base1,mid1,ridge,shade(c,.94f));
        mesh_flat(m,mid0,ridge,tip,c);
        mesh_flat(m,ridge,mid1,tip,shade(c,.96f));
    }
}
static void grass_tuft(Mesh *m,Vec3 p,uint32_t seed,Color pigment,float tall) {
    grass_tuft_form(m,p,flora_tint(pigment,.30f,seed),.7f+.9f*flora_roll(seed,3),LEAF_TAU*flora_roll(seed,9),tall);
}
static void flower(Mesh *m,Vec3 p,uint32_t seed,float tall) {
    float scale=.70f+.9f*flora_roll(seed,3),h=.48f*scale*tall,r=.115f*scale;
    Color petal=flora_roll(seed,28)<.55f?RGB(.95f,.57f,.47f):RGB(.93f,.86f,.65f);
    ModelRoot root={p,0,1};
    static Mesh petal_mesh;
    if(!petal_mesh.count){
        LeafIndexedMesh indexed={0};
        static const LeafPoint2 outline[]={{-1,0},{-.5f,-.38f},{.45f,-.47f},{1,0},{.45f,.47f},{-.5f,.38f}};
        if(indexed_pillow(&indexed,outline,6,(LeafPoint2){0,0},.13f,12,4)){
            Transform t={V3(0,0,0),V3(1,1,1),quat_axis(V3(1,0,0),-LEAF_PI*.5f)};
            if(indexed_transform(&indexed,&indexed,transform_matrix(t)))indexed_to_mesh(&petal_mesh,&indexed);
        }
        indexed_free(&indexed);
    }
    /* A low-resolution soil-rooted blossom: fuller lobes, fewer triangles
       than four hemispheres, with an actual gap between petal tips. */
    mesh_tube(m,p,vadd(p,V3(0,h,0)),.014f*scale,.009f*scale,5,RGB(.36f,.56f,.25f));
    size_t petals=m->count;
    for(int i=0;i<5;i++){
        float a=LEAF_TAU*(i/5.f+flora_roll(seed,12));
        Vec3 center=vadd(p,V3(.77f*r*cosf(a),h,.77f*r*sinf(a)));
        Transform t={center,V3(r,r*.8f,r*.90f),quat_axis(V3(0,1,0),-a)};
        if(petal_mesh.count)mesh_append_pose(m,&petal_mesh,t,shade(petal,.91f+.09f*(i%2)));
        else flora_dome(m,root,V3(r*cosf(a),h,r*sinf(a)),V3(r,.75f*r,r),petal,8);
    }
    flora_dome(m,root,V3(0,h+.025f,0),V3(.58f*r,.35f*r,.58f*r),RGB(.91f,.59f,.19f),8);
    mesh_retain_color(m,petals,.72f);mesh_vertex_weight(m,petals,.25f);
}
typedef struct {
    float x, z;
} WalkPoint;
static const WalkPoint opening_walks[][14] = {{{0, 8},
                                               {0, 5.1f},
                                               {3, 8},
                                               {8, 13},
                                               {11, 16},
                                               {14, 19},
                                               {16, 22},
                                               {17.5f, 25},
                                               {17.5f, 28},
                                               {17, 31},
                                               {18, 34},
                                               {20, 37},
                                               {22, 40},
                                               {23, 47}},
                                              {{0, 8}, {-5, 10}, {-12, 13}, {-19, 15}, {-30, 18}},
                                              {{8, 13}, {14, 14}, {21, 16}, {30, 20}},
                                              {{1, 3}, {0, -1}, {4, -8}, {10, -14}, {16, -20}}};
static float opening_walk_distance_limit(float x,float z,float limit){
    static const int counts[]={14,5,4,5};
    float best=limit*limit;
    for(int i=0;i<4;i++)for(int j=1;j<counts[i];j++){
        WalkPoint a=opening_walks[i][j-1],b=opening_walks[i][j];
        if(isfinite(limit)&&(x<fminf(a.x,b.x)-limit||x>fmaxf(a.x,b.x)+limit||
            z<fminf(a.z,b.z)-limit||z>fmaxf(a.z,b.z)+limit))continue;
        float dx=b.x-a.x,dz=b.z-a.z,t=clampf(((x-a.x)*dx+(z-a.z)*dz)/fmaxf(.0001f,dx*dx+dz*dz),0,1);
        float rx=x-(a.x+t*dx),rz=z-(a.z+t*dz);best=fminf(best,rx*rx+rz*rz);
    }
    return sqrtf(best);
}
float opening_walk_distance(float x,float z){return opening_walk_distance_limit(x,z,INFINITY);}
static float smooth01(float lo, float hi, float x) {
    float t = clampf((x - lo) / (hi - lo), 0, 1);
    return t * t * (3 - 2 * t);
}
void opening_pigments(float x, float z, float *wear, float *court) {
    *wear = *court = 0;
    if (x < -41 || x > 43 || z < -30 || z > 60)
        return;
    *wear = 1 - smooth01(1.15f, 4.2f, opening_walk_distance(x, z));
    *court = fmaxf(1 - smooth01(6.5f, 10, hypotf(x - 1.5f, z - 3.5f)),
                   1 - smooth01(7.5f, 10.6f, hypotf(x - 23, z - 43)));
}

/* The original opening's pre-existing footpaths are real shallow roadbeds.
   Settlement roads are still built by residents, not by this authored mesh. */
float opening_road_rise(float x,float z){
    if(x<-34||x>34||z<-24||z>50)return 0;
    if(x*x+z*z<49||(x+30)*(x+30)+(z-18)*(z-18)<25||
       (x-23)*(x-23)+(z-43)*(z-43)<49)return 0;
    float f=opening_walk_distance_limit(x,z,1.75f)/1.75f;
    return f>=1?0:.12f*(1-.30f*f*f)*(1-smooth01(.78f,1,f));
}
void model_opening_road_profile(Mesh *m,const Terrain *t,Vec3 focus,float range,bool low){
    if((t->seed&&!t->reference_grid)||hypotf(focus.x,focus.z-12)>range+55)return;
    static const int counts[]={14,5,4,5};
    unsigned segment=0;
    for(int i=0;i<4;i++)for(int j=1;j<counts[i];j++,segment++){
        WalkPoint a=opening_walks[i][j-1],b=opening_walks[i][j];
        float dx=b.x-a.x,dz=b.z-a.z,len=hypotf(dx,dz);
        if(len<.001f)continue;
        if(hypotf(focus.x-(a.x+b.x)*.5f,focus.z-(a.z+b.z)*.5f)>range+len)continue;
        int steps=(int)fmaxf(2,ceilf(len/(low?1.3f:.85f))),columns=low?8:12;size_t first=m->count;
        for(int k=0;k<steps;k++)for(int col=0;col<columns;col++){
            Vertex v[4];
            for(int h=0;h<4;h++){
                float u=(col+(h&1))/(float)columns,w=(k+(h>>1))/(float)steps;
                float across=2*u-1,side=across*1.75f;
                float x=a.x+dx*w+dz/len*side,z=a.z+dz*w-dx/len*side;
                float rise=opening_road_rise(x,z);
                float y=terrain_visual_height(t,x,z)+rise+
                    ((rise>.001f&&fabsf(across)<.95f)? .014f+.00004f*segment:-.035f);
                float shade=1-.53f*smooth01(.72f,.99f,fabsf(across));
                v[h]=(Vertex){V3(x,y,z),V3(0,1,0),t->reference_grid?RGB(.61f*shade,.38f*shade,.17f*shade):RGB(.78f*shade,.49f*shade,.21f*shade)};
            }
            Vec3 n=vunit(vcross(vsub(v[2].position,v[0].position),vsub(v[1].position,v[0].position)));
            for(int h=0;h<4;h++)v[h].normal=n;
            mesh_triangle(m,v[0],v[2],v[1]);mesh_triangle(m,v[1],v[2],v[3]);
        }
        LeafSurface clay={"opening earth",.85f,0,0,.08f,SURFACE_NOISE,1.5f,.14f,RGB(.48f,.32f,.17f)};
        mesh_surface_range(m,first,&clay,false);mesh_retain_color(m,first,1);
        mesh_architecture_pigment(m,first,LEAF_PAINT_EARTH);
    }
}
void model_opening_road(Mesh *m,const Terrain *t,Vec3 focus,float range){model_opening_road_profile(m,t,focus,range,false);}
static bool opening_area(float x, float z) {
    return -35 < x && x < 37 && -24 < z && z < 54;
}

/* Use Leaf's reusable rounded extrusion for the stone plinth. The native
   contour model is cached once, and the prop keeps the same footprint. */
/* Original lantern-roof-mesh: the four-sided lathe has a crisp curved
   eave, not a many-lobed cap. Flat normals reproduce its stone facets. */
void model_stone_lantern_roof(Mesh *m,ModelRoot r,Vec3 scale,Color color) {
    static const float profile[][2]={{0,.10f},{.8f,0},{1,0},{.89f,.075f},
        {.75f,.17f},{.60f,.30f},{.45f,.44f},{.29f,.60f},{.19f,.73f},
        {.12f,.86f},{.055f,.94f},{0,1}};
    size_t first=m->count;
    for(unsigned i=0;i+1<sizeof profile/sizeof *profile;i++){
        for(int k=0;k<4;k++){
            float a=LEAF_PI*.25f+k*LEAF_PI*.5f,b=a+LEAF_PI*.5f;
            float lo=profile[i][0],hi=profile[i+1][0];
            Vec3 p=model_point(r,V3(lo*cosf(a)*scale.x,profile[i][1]*scale.y,lo*sinf(a)*scale.z));
            Vec3 q=model_point(r,V3(hi*cosf(a)*scale.x,profile[i+1][1]*scale.y,hi*sinf(a)*scale.z));
            Vec3 u=model_point(r,V3(lo*cosf(b)*scale.x,profile[i][1]*scale.y,lo*sinf(b)*scale.z));
            Vec3 v=model_point(r,V3(hi*cosf(b)*scale.x,profile[i+1][1]*scale.y,hi*sinf(b)*scale.z));
            if(lo>0)mesh_flat(m,p,q,u,color);
            if(hi>0)mesh_flat(m,u,q,v,color);
        }
    }
    mesh_surface_range(m,first,leaf_surface_preset("stone"),false);
}
/* The Lisp torus has radius one and a circular .3 tube, not a flat
   painted ring. The drop is a lower hemisphere and a rising taper to 2. */
static void lantern_torus(Mesh *m,ModelRoot r,Vec3 at,Vec3 scale,Color c) {
    if(leaf_unit_mesh_economy_enabled()){const Mesh *shape=leaf_unit_mesh_cached("torus");
        if(shape){mesh_append_pose(m,shape,(Transform){model_point(r,at),vmul(scale,r.scale),quat_axis(V3(0,1,0),r.yaw)},c);return;}}
    FloraProfile profile[19];
    for(int i=0;i<=18;i++){float a=LEAF_TAU*i/18;profile[i]=(FloraProfile){1+.3f*cosf(a),.3f*sinf(a)};}
    flora_lathe(m,r,at,scale,0,0,profile,19,24,c,false);
}
static void lantern_drop(Mesh *m,ModelRoot r,Vec3 at,Vec3 scale,Color c){
    if(leaf_unit_mesh_economy_enabled()){const Mesh *shape=leaf_unit_mesh_cached("drop");
        if(shape){mesh_append_pose(m,shape,(Transform){model_point(r,at),vmul(scale,r.scale),quat_axis(V3(0,1,0),r.yaw)},c);return;}}
    FloraProfile profile[21];
    for(int i=0;i<=8;i++){
        float a=-LEAF_PI*.5f+i*LEAF_PI/16;
        profile[i]=(FloraProfile){i?cosf(a):0,sinf(a)};
    }
    for(int j=1;j<=12;j++){
        float y=j/6.f;profile[8+j]=(FloraProfile){j==12?0:powf(fmaxf(0,cosf(LEAF_PI*.25f*y)),1.6f),y};
    }
    flora_lathe(m,r,at,scale,0,0,profile,21,18,c,false);
}
/* One source-derived generator for both spellable and scenery lanterns.
   The original lit flame occupies the gap underneath the stone roof. */
void model_stone_lantern_base(Mesh *m,ModelRoot r,float lit){
    lit=clampf(lit,0,1);
    size_t first=m->count;
    const Color stone=RGB(.55f,.53f,.62f),post=RGB(.60f,.58f,.68f),
                rim=RGB(.50f,.48f,.58f);
    mesh_tube(m,model_point(r,V3(0,0,0)),model_point(r,V3(0,.26f,0)),.62f*r.scale,.31f*r.scale,18,stone);
    model_bone(m,r,V3(0,.25f,0),V3(0,1.30f,0),.18f,.18f,post);
    lantern_torus(m,r,V3(0,.95f,0),V3(.2f,.2f,.2f),rim);
    mesh_tube(m,model_point(r,V3(0,1.12f,0)),model_point(r,V3(0,1.26f,0)),.20f*r.scale,.40f*r.scale,18,rim);
    if(lit<.5f)mesh_box(m,model_point(r,V3(0,1.55f,0)),vmul(V3(.34f,.34f,.34f),r.scale),r.yaw,RGB(.35f,.33f,.42f));
    model_stone_lantern_roof(m,(ModelRoot){model_point(r,V3(0,1.80f,0)),r.yaw,r.scale},V3(.78f,.46f,.78f),RGB(.40f,.30f,.40f));
    lantern_drop(m,r,V3(0,2.22f,0),V3(.07f,.08f,.07f),RGB(.62f,.55f,.74f));
    mesh_surface_range(m,first,leaf_surface_preset("stone"),false);
    mesh_storybook_pigment(m,first,0);
}
void model_stone_lantern_flame(Mesh *m,ModelRoot r,float time,float lit){
    lit=clampf(lit,0,1);
    if(lit>.01f){
        const Color flame=RGB(1,.72f,.30f);
        size_t glow=m->count;
        float x=.11f+.09f*lit,y=.12f+.10f*lit;
        lantern_drop(m,r,V3(0,1.42f,0),V3(x,y,x),flame);
        LeafSurface surface=*leaf_surface_preset("glow");
        surface.emission=clampf(lit*(2.4f+.5f*sinf(time*9.f))/1.8f,0,1);
        mesh_surface_range(m,glow,&surface,false);
        mesh_storybook_pigment(m,glow,1);
    }
}
void model_stone_lantern(Mesh *m,ModelRoot r,float time,float lit){
    model_stone_lantern_base(m,r,lit);model_stone_lantern_flame(m,r,time,lit);
}
void model_opening_lantern(Mesh *m,ModelRoot r){model_stone_lantern(m,r,0,.65f);}
static void pavilion_quad(Mesh *m,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Color ink) {
    mesh_flat(m,a,b,c,ink);
    mesh_flat(m,a,c,d,ink);
}
static float pavilion_roof_y(float x) {
    float edge=fabsf(x),e2=edge*edge;
    return 3.f+.76f*(1.20f*(1.f-edge)+.15f*e2*e2);
}
static void pavilion_roof(Mesh *m,ModelRoot r,Color c) {
    size_t first=m->count;
    /* frontier-roof-mesh: closed continuous roof skin, not timber strips. */
    const float width=2.85f, depth=2.28f, thickness=.76f*.12f;
    for (int i=0;i<24;i++) {
        float u=i/12.f-1.f,v=(i+1)/12.f-1.f;
        float y=pavilion_roof_y(u),z=pavilion_roof_y(v);
        Vec3 a=model_point(r,V3(width*u,y,-depth)),b=model_point(r,V3(width*v,z,-depth));
        Vec3 d=model_point(r,V3(width*u,y,depth)),e=model_point(r,V3(width*v,z,depth));
        Vec3 q=V3(0,thickness*r.scale,0);
        pavilion_quad(m,a,d,e,b,c);
        pavilion_quad(m,vsub(a,q),vsub(b,q),vsub(e,q),vsub(d,q),shade(c,.64f));
        pavilion_quad(m,b,vsub(b,q),vsub(a,q),a,shade(c,.78f));
        pavilion_quad(m,d,vsub(d,q),vsub(e,q),e,shade(c,.78f));
        if(i==0) pavilion_quad(m,a,vsub(a,q),vsub(d,q),d,shade(c,.8f));
        if(i==23) pavilion_quad(m,e,vsub(e,q),vsub(b,q),b,shade(c,.8f));
    }
    mesh_architecture_pigment(m,first,LEAF_PAINT_SHINGLE);
}
static void opening_teahouse(Mesh *m, ModelRoot r) {
    if(model_source_structure(m,r,SOURCE_PAVILION,0,0))return;
    const Color beams=RGB(.50f,.25f,.17f),stone=RGB(.44f,.39f,.38f),
                roof=RGB(.32f,.22f,.25f);
    for(int i=-1;i<=1;i+=2) {
        for(int j=-1;j<=1;j+=2) {
            Vec3 at=V3(i*2.1f,.01f,j*1.7f);
            flora_sculpt(m,r,SCULPT_ROCK_B,at,V3(.49f,.40f,.49f),stone,8,false);
            mesh_tube(m,model_point(r,V3(at.x,.22f,at.z)),
                      model_point(r,V3(at.x,3.07f,at.z)),.20f,.20f,12,beams);
        }
        mesh_box(m,model_point(r,V3(0,2.96f,i*1.7f)),V3(2.46f,.16f,.19f),r.yaw,beams);
        mesh_box(m,model_point(r,V3(i*2.1f,2.96f,0)),V3(.15f,.15f,1.95f),r.yaw,beams);
    }
    size_t skin=m->count;
    pavilion_roof(m,r,roof);
    LeafSurface tile=*leaf_surface_preset("stone");tile.pattern=SURFACE_NONE;tile.amount=0;
    mesh_surface_range(m,skin,&tile,false);
    for(int rib=-2;rib<=2;rib++) {
        float x=rib*1.06f;
        for(int seg=0;seg<8;seg++) {
            float za=-2.25f+seg*.56f,zb=za+.56f;
            float y=pavilion_roof_y(x/2.85f)+.016f;
            model_bone(m,r,V3(x,y,za),V3(x,y,zb),.018f,.018f,shade(roof,.73f));
        }
    }
    mesh_tube(m,model_point(r,V3(0,3.93f,-2.30f)),model_point(r,V3(0,3.93f,2.30f)),
              .12f,.12f,12,RGB(.57f,.34f,.20f));
    mesh_tube(m,model_point(r,V3(0,.08f,-.65f)),model_point(r,V3(0,.58f,-.65f)),
              .78f,.78f,14,beams);
    mesh_tube(m,model_point(r,V3(0,.52f,-.65f)),model_point(r,V3(0,.64f,-.65f)),
              1.06f,1.06f,16,RGB(.68f,.43f,.26f));
    for(int i=-1;i<=1;i++)
        mesh_tube(m,model_point(r,V3(i*.48f,.66f,-.58f)),model_point(r,V3(i*.48f,.84f,-.58f)),
                  .17f,.085f,10,RGB(.63f,.78f,.63f));
    size_t paper_lamp=m->count;
    sphere(m,r,V3(0,2.54f,1.6f),V3(.32f,.45f,.32f),RGB(.97f,.67f,.36f),14);
    LeafSurface paper_surface=*leaf_surface_preset("paper");paper_surface.emission=.38f;
    mesh_surface_range(m,paper_lamp,&paper_surface,false);
    for(int band=0;band<3;band++) {
        float y=2.29f+band*.24f;
        float q=(y-2.54f)/.45f;
        mesh_ring(m,model_point(r,V3(0,y,1.6f)),.32f*sqrtf(1-q*q)*r.scale,.012f*r.scale,22,
            RGB(.67f,.40f,.19f));
    }
}
static void opening_monument(Mesh *m, ModelRoot r, float h) {
    Color stone = RGB(.42f, .40f, .45f), trim = RGB(.62f, .55f, .49f);
    mesh_box(m, model_point(r, V3(0, .16f, 0)), V3(.54f, .16f, .54f), r.yaw, stone);
    model_bone(m, r, V3(0, .29f, 0), V3(0, .29f + h, 0), .32f, .30f, stone);
    model_bone(m, r, V3(0, .26f + h, 0), V3(0, .36f + h, 0), .41f, .40f, trim);
    mesh_box(m, model_point(r, V3(0, .46f + h, 0)), V3(.44f, .14f, .44f), r.yaw, trim);
    if(!game_sculpt_part(m,SC_MOON_RELIEF,true,r,V3(0,h*.68f,.355f),V3(.34f,.34f,.32f),RGB(1,1,1))){
        for (int i = 0; i < 13; ++i) {
            float a = i * LEAF_TAU / 13, b = (i + 1) * LEAF_TAU / 13;
            model_bone(m, r, V3(.182f * cosf(a), h * .68f + .18f * sinf(a), .315f),
                       V3(.182f * cosf(b), h * .68f + .18f * sinf(b), .315f), .019f, .019f, gold);
        }
    }
}

static void opening_mushrooms(Mesh *m,ModelRoot r,uint32_t seed) {
    Color cap=leaf_unit(leaf_hash2(seed,6))<.5f?RGB(.86f,.34f,.46f):RGB(.95f,.74f,.34f);
    for(int i=0;i<3;i++) {
        float a=2.1f*i+6.f*leaf_unit(leaf_hash2(seed,4)),s=.55f+.9f*leaf_unit(leaf_hash2(seed+i,5));
        Vec3 p=V3(.5f*cosf(a),0,.5f*sinf(a));
        size_t stalk=m->count;
        mesh_tube(m,model_point(r,p),model_point(r,vadd(p,V3(0,.8f*s,0))),
                  .13f*s*r.scale,.13f*s*r.scale,8,RGB(.92f,.88f,.80f));
        mesh_surface_range(m,stalk,leaf_surface_preset("wax"),false);
        mesh_storybook_pigment(m,stalk,.56f);
        size_t top=m->count;
        flora_dome(m,r,vadd(p,V3(0,.72f*s,0)),V3(.55f*s,.42f*s,.55f*s),
                   flora_tint(cap,.12f,seed+i),9);
        LeafSurface bloom=*leaf_surface_preset("wax");bloom.emission=.40f;
        mesh_surface_range(m,top,&bloom,false);mesh_storybook_pigment(m,top,.45f);
    }
}

static const WalkPoint opening_round[] = {{-9, -5},   {-13.5f, -2}, {-16, 2},    {-19, -3},
                                          {12.5f, 5}, {15, 2},      {19, 5},     {22, 1},
                                          {-10, 18},  {-13, 21},    {-15.5f, 24}};
static const WalkPoint opening_pine[] = {{-17, -7}, {-22, -11}, {-24, -5}, {20, -9}, {25, -13},
                                         {28, -8},  {-17, 29},  {-21, 30}, {39, 47}, {42, 51}};
static const WalkPoint opening_rocks[] = {{-8.5f, -2}, {-14, 0}, {14, 6.5f}, {19, 2.5f}, {-11, 21},
                                          {-16, 26},   {9, 24},  {9, 35},    {34.5f, 48}};
static const WalkPoint opening_lanterns[] = {{-4, 8},        {4.8f, 7.6f},   {-7.5f, 2},
                                             {9, -2},        {11.5f, 18.5f}, {18.5f, 21},
                                             {20.5f, 32.5f}, {24, 38.5f}};
static const struct {
    float x, z, r;
} opening_beds[] = {{-10, -2, 3},   {-15, 3, 3.8f},     {14.5f, 4, 3},
                    {19, 1.5f, 4},  {-13.5f, 22, 3.8f}, {-19, 28, 3.6f},
                    {10, 23, 2.5f}, {10, 36, 2.5f},     {29, 45, 3}};
static const float opening_monument_angles[] = {.32f,  .92f,  1.50f, 2.12f,
                                                3.20f, 3.83f, 4.45f, 5.1f};
/* Cheap shadow decal follows the collision heightfield at every vertex.
   Two feather bands prevent a dark stencil edge. Source light is
   (-.4,.7,-.5); callers project the relevant caster height along +X,+Z. */
static Vec3 shadow_sample(const Terrain *t,Vec3 p) {
    p.y=terrain_height(t,p.x,p.z)+.045f;
    return p;
}
static void ground_shadow(Mesh *m,const Terrain *t,Vec3 p,float rx,float rz,float yaw,
                          float alpha,float exponent) {
    const int sides=20;const Color ink=RGBA(.15f,.12f,.22f,alpha);
    Vec3 center=shadow_sample(t,p);
    if(center.y<WATER_LEVEL+.08f||rx<=0||rz<=0||alpha<=0)return;
    Vertex ring[3][21];
    const float radius[]={.67f,.88f,1.f},opacity[]={1,.56f,0};
    for(int k=0;k<3;k++)for(int j=0;j<=sides;j++){
        float a=j*LEAF_TAU/sides,cs=cosf(a),sn=sinf(a);
        Vec3 q=rotate_y(V3(copysignf(powf(fabsf(cs),exponent)*rx*radius[k],cs),0,
                             copysignf(powf(fabsf(sn),exponent)*rz*radius[k],sn)),yaw);
        Color shade=ink;shade.a*=opacity[k];
        ring[k][j]=(Vertex){shadow_sample(t,vadd(p,q)),V3(0,1,0),shade};
    }
    Vertex mid={center,V3(0,1,0),ink};
    for(int j=0;j<sides;j++){
        mesh_triangle(m,mid,ring[0][j+1],ring[0][j]);
        for(int k=1;k<3;k++){
            mesh_triangle(m,ring[k-1][j],ring[k-1][j+1],ring[k][j]);
            mesh_triangle(m,ring[k][j],ring[k-1][j+1],ring[k][j+1]);
        }
    }
}
void model_ground_shadow(Mesh *m,const Terrain *t,Vec3 p,float rx,float rz,float yaw,float alpha) {
    ground_shadow(m,t,p,rx,rz,yaw,alpha,1);
}
void model_opening_shadows(Mesh *m,const Terrain *t,Vec3 focus,float range,uint32_t seed) {
    (void)seed;
    const WalkPoint *groves[]={opening_round,opening_pine,opening_rocks};
    const int counts[]={11,10,9};
    const float azimuth=atan2f(.4f,.5f);
    for(int group=0;group<3;group++)for(int i=0;i<counts[group];i++){
        WalkPoint p=groves[group][i];
        Vec3 origin=V3(p.x,terrain_height(t,p.x,p.z),p.z);
        uint32_t h=713u+55u*group+(unsigned)i;
        float random=flora_roll(h,3),scale=group==2?.7f+1.5f*random:.8f+.9f*random;
        if(origin.y<WATER_LEVEL+.25f||xzdist(focus,origin)>range||opening_walk_distance(p.x,p.z)<3.5f||land_use_clearance(t,p.x,p.z,group==2?.94f:scale*1.7f))continue;
        float height=(group==2?.72f:group==1?4.0f:3.52f)*scale;
        Vec3 crown=vadd(origin,V3(height*.4f/.7f,0,height*.5f/.7f));
        if(group<2){
            Vec3 trunk=vadd(origin,V3(height*.20f/.7f,0,height*.25f/.7f));
            ground_shadow(m,t,trunk,.24f*scale,height*.55f,azimuth,.34f,.72f);
        }
        ground_shadow(m,t,crown,(group==2?1.05f:1.65f)*scale,
            (group==2?1.18f:2.25f)*scale,azimuth,group==2?.36f:.43f,1.f);
    }
    for(int i=0;i<8;i++){
        WalkPoint p=opening_lanterns[i];
        Vec3 origin=V3(p.x,terrain_height(t,p.x,p.z),p.z);
        if(origin.y<=-.8f||xzdist(focus,origin)>range+3)continue;
        ground_shadow(m,t,vadd(origin,V3(.52f,0,.65f)),.19f,1.0f,azimuth,.36f,.70f);
        ground_shadow(m,t,vadd(origin,V3(1.12f,0,1.40f)),.55f,.62f,.15f*i,.49f,.50f);
    }
    Vec3 tea=V3(6.5f,terrain_height(t,6.5f,0),0);
    if(xzdist(focus,tea)<range+5){
        ground_shadow(m,t,vadd(tea,V3(2.1f,0,2.65f)),2.86f,2.35f,0,.46f,.52f);
        for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2)
            ground_shadow(m,t,vadd(tea,V3(i*2.1f+.91f,0,j*1.7f+1.13f)),.19f,1.55f,azimuth,.35f,.65f);
    }
}
/* Authored plant placements are permitted in the original opening's
   reserved landmark footprints. Actual world destruction still clears them. */
static bool opening_plant_alive(const Terrain *t,float x,float z,float radius){
    for(int i=0;i<t->scar_count;i++){
        const LandScar *scar=&t->scars[i];
        if(hypotf(x-scar->x,z-scar->z)<radius+scar->radius)return false;
    }
    return true;
}
static bool opening_reference_plant(const Terrain *t,WalkPoint p,float radius,float lo,float hi){
    float y=terrain_height(t,p.x,p.z);
    return y>=lo&&y<=hi&&opening_walk_distance(p.x,p.z)>(radius>0?3.5f:2.f);
}
static bool prop_circle(const Terrain *t, Vec3 p, float actor_radius, float x, float z,
                        float radius, float tall, float min_y) {
    float y = terrain_height(t, x, z);
    return y > min_y && p.y < y + tall && hypotf(p.x - x, p.z - z) < actor_radius + radius;
}
bool opening_prop_blocks(const Terrain *t, Vec3 p, float radius) {
    if(woodland_blocks(t,p,radius))return true;
    if (hypotf(p.x, p.z - 12) > 63)
        return false;
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            if (prop_circle(t, p, radius, 6.5f + i * 2.1f, j * 1.7f, .45f, 3.15f, -3))
                return true;
    if (prop_circle(t, p, radius, 6.5f, -.65f, 1, .66f, -3))
        return true;
    for (int i = 0; i < 8; ++i) {
        WalkPoint lamp = opening_lanterns[i];
        if (prop_circle(t, p, radius, lamp.x, lamp.z, .62f, 2.32f, -.8f))
            return true;
        float a = opening_monument_angles[i];
        if (prop_circle(t, p, radius, 23 + 10.9f * sinf(a), 43 + 10.9f * cosf(a), .54f,
                        i == 2 || i == 5 ? 1.7f : 2.6f, WATER_LEVEL + .3f))
            return true;
    }
    const WalkPoint *groves[] = {opening_round, opening_pine, opening_rocks};
    const int counts[] = {11, 10, 9};
    if(reference_scenery_active(t))return false;
    if(!t->seed){
        for(int group=0;group<3;group++)for(int i=0;i<counts[group];i++){
            WalkPoint q=groves[group][i];float r=group==2?1.1f:.7f;
            if(opening_reference_plant(t,q,r,-.8f,13)&&opening_plant_alive(t,q.x,q.z,r)&&
               prop_circle(t,p,radius,q.x,q.z,r,group==2?1.8f:3.1f,-1.0f))return true;
        }
        return false;
    }
    for (int group = 0; group < 3; ++group)
        for (int i = 0; i < counts[group]; ++i) {
            WalkPoint q = groves[group][i];
            if (hypotf(p.x - q.x, p.z - q.z) < radius + 1.2f &&
                opening_walk_distance(q.x, q.z) >= 3.5f &&
                !land_use_clearance(t,q.x,q.z,group==2?.94f:1.7f*(.8f+.9f*leaf_unit(leaf_hash2(713u+55u*group+(unsigned)i,3)))) &&
                prop_circle(t, p, radius, q.x, q.z, group == 2 ? .94f : .33f,
                            group == 2 ? 1.2f : 2.8f, WATER_LEVEL + .25f))
                return true;
        }
    return false;
}

/* Derive the proxy from the emitted mesh, once on scenery cache rebuild.
   Trunks take a narrow base proxy, foliage a broad upper proxy. The open
   pavilion reserves only its roof slab, leaving the open ground accessible. */
static void record_occluder(SceneryOccluders *o,Mesh *m,size_t first,float above,bool trunk){
    if(!o||first>=m->count||o->count>=SCENERY_OCCLUDER_LIMIT)return;
    Bounds b={V3(INFINITY,INFINITY,INFINITY),V3(-INFINITY,-INFINITY,-INFINITY)};
    Bounds base={V3(INFINITY,INFINITY,INFINITY),V3(-INFINITY,-INFINITY,-INFINITY)};
    for(size_t k=first;k<m->count;k++){
        Vec3 p=m->v[k].position;
        if(p.y<above){
            if(trunk){
                base.min=V3(fminf(base.min.x,p.x),fminf(base.min.y,p.y),fminf(base.min.z,p.z));
                base.max=V3(fmaxf(base.max.x,p.x),fmaxf(base.max.y,p.y),fmaxf(base.max.z,p.z));
            }
            continue;
        }
        b.min=V3(fminf(b.min.x,p.x),fminf(b.min.y,p.y),fminf(b.min.z,p.z));
        b.max=V3(fmaxf(b.max.x,p.x),fmaxf(b.max.y,p.y),fmaxf(b.max.z,p.z));
    }
    if(b.max.x>b.min.x&&b.max.y>b.min.y&&b.max.z>b.min.z){
        SceneryOccluder proxy={b.min,b.max,first,m->count-first};
        if(trunk&&base.max.x>base.min.x&&base.max.y>base.min.y&&base.max.z>base.min.z){
            proxy.base_min=base.min;proxy.base_max=base.max;proxy.has_base=true;
        }
        o->boxes[o->count++]=proxy;
    }
}
static void reference_tree(Mesh *,ModelRoot,FloraKind,uint32_t,int);
static void reference_boulder(Mesh *,ModelRoot,FloraKind,uint32_t,int);
static void reference_grass(Mesh *,Vec3,FloraKind,uint32_t);
static void opening_reference_groves(Mesh *m,const Terrain *t,Vec3 focus,float range,SceneryOccluders *o){
    const WalkPoint *groves[]={opening_round,opening_pine,opening_rocks};
    const int counts[]={11,10,9};
    const FloraKind kinds[]={FLORA_ROUND,FLORA_PINE,FLORA_ROCK};
    for(int group=0;group<3;group++){
        uint32_t key=713+55*group;
        for(int i=0;i<counts[group];i++){
            WalkPoint p=groves[group][i];float radius=group==2?1.1f:.7f;
            if(!opening_reference_plant(t,p,radius,-.8f,13))continue;
            uint32_t salt=key++,yaw_key=group==2?salt+100:salt;
            Vec3 origin=V3(p.x,terrain_height(t,p.x,p.z),p.z);
            if(xzdist(focus,origin)>range||!opening_plant_alive(t,p.x,p.z,radius))continue;
            ModelRoot root={origin,6.28f*leaf_unit(leaf_hash2(yaw_key,9)),flora_reference_scale(kinds[group],salt)};
            size_t first=m->count;
            if(group==2)reference_boulder(m,root,kinds[group],salt,14);
            else reference_tree(m,root,kinds[group],salt,14);
            mesh_retain_color(m,first,.45f);
            record_occluder(o,m,first,group==2?origin.y-.1f:origin.y+1.1f*root.scale,group!=2);
        }
    }
    for(int i=0;i<9;i++){
        uint32_t salt=1100+29*i,mushroom=1500+i;
        for(int k=0;k<26;k++){
            uint32_t h=29*i+k;
            float a=6.283f*leaf_unit(leaf_hash2(h,219)),r=opening_beds[i].r*sqrtf(leaf_unit(leaf_hash2(h,28)));
            WalkPoint p={opening_beds[i].x+r*cosf(a),opening_beds[i].z+r*sinf(a)};
            Vec3 origin=V3(p.x,terrain_height(t,p.x,p.z),p.z);
            if(opening_reference_plant(t,p,0,-.8f,9)){
                uint32_t key=salt++;
                if(xzdist(focus,origin)<range&&opening_plant_alive(t,p.x,p.z,.15f)){
                    size_t first=m->count;reference_grass(m,origin,FLORA_GRASS,key);mesh_retain_color(m,first,.45f);
                }
            }
            if(k<3&&!(i&1)&&opening_reference_plant(t,p,0,-1.2f,13)){
                uint32_t key=mushroom++;
                if(xzdist(focus,origin)<range&&opening_plant_alive(t,p.x,p.z,.15f)){
                    size_t first=m->count;opening_mushrooms(m,(ModelRoot){origin,0,1},key);mesh_retain_color(m,first,.45f);
                }
            }
        }
    }
}
static void opening_scenery(Mesh *m, const Terrain *t, Vec3 focus, float range, uint32_t seed,SceneryOccluders *o) {
    (void)seed;
    const WalkPoint *groves[] = {opening_round, opening_pine, opening_rocks};
    const int counts[] = {11, 10, 9};
    if(!reference_scenery_active(t)&&!t->seed)opening_reference_groves(m,t,focus,range,o);
    if(!reference_scenery_active(t)&&t->seed)for (int group = 0; group < 3; ++group)
        for (int i = 0; i < counts[group]; ++i) {
            WalkPoint p = groves[group][i];
            float y = terrain_height(t, p.x, p.z);
            uint32_t h=713u+55u*group+(unsigned)i+(group==2?100u:0);
            float random=leaf_unit(leaf_hash2(h,3)),scale=group==2?.7f+1.5f*random:.8f+.9f*random;
            ModelRoot r={V3(p.x,y,p.z),leaf_unit(leaf_hash2(h,9))*6.28f,scale};
            if (y < WATER_LEVEL + .25f || xzdist(focus, r.origin) > range ||
                opening_walk_distance(p.x, p.z) < 3.5f || land_use_clearance(t,p.x,p.z,group==2?.94f:scale*1.7f))
                continue;
            size_t first=m->count;
            if (group == 0) {
                flora_trunk(m,r,V3(.30f,2.6f,.30f),-.2f,RGB(.50f,.32f,.23f),14);
                size_t crown=m->count;
                flora_sculpt(m,r,SCULPT_CROWN,V3(0,3.6f,0),V3(2.1f,1.7f,2.1f),
                            flora_tint(RGB(.46f,.68f,.31f),.25f,h),14,false);
                mesh_surface_range(m,crown,leaf_surface_preset("leaf"),false);
                mesh_plant_pigment(m,crown,0,1);mesh_vertex_weight(m,crown,.35f);
            }
            else if (group == 1)
                conifer(m, r, h, 13, false);
            else
                flora_boulder(m,r,h,MEADOW,14);
            mesh_retain_color(m,first,.45f);
            record_occluder(o,m,first,group==2?y-.1f:y+1.1f*scale,group!=2);
        }
    for (int i = 0; i < 8; ++i) {
        WalkPoint p = opening_lanterns[i];
        Vec3 at = V3(p.x, terrain_height(t, p.x, p.z), p.z);
        if (t->seed && i>=4 && at.y > -.8f && xzdist(focus, at) < range + 3)
            model_opening_lantern(m, (ModelRoot){at, 0, 1});
        float a = opening_monument_angles[i], x = 23 + 10.9f * sinf(a), z = 43 + 10.9f * cosf(a);
        at = V3(x, terrain_height(t, x, z), z);
        if (at.y > WATER_LEVEL + .3f && xzdist(focus, at) < range + 3)
            opening_monument(m, (ModelRoot){at, a + LEAF_PI, 1}, i == 2 || i == 5 ? 1.1f : 2);
    }
    Vec3 tea = V3(6.5f, terrain_height(t, 6.5f, 0), 0);
    if (xzdist(focus, tea)<range+5){size_t first=m->count;
        opening_teahouse(m,(ModelRoot){tea,0,1});mesh_retain_color(m,first,.65f);
        record_occluder(o,m,first,tea.y+2.8f,false);}
    if(!reference_scenery_active(t)&&t->seed)for (int i = 0; i < 9; ++i)
        for (int k = 0; k < 26; ++k) {
            uint32_t h = 29u*i+k;
            float a = leaf_unit(leaf_hash2(h,219))*6.283f,
                  r = opening_beds[i].r*sqrtf(leaf_unit(leaf_hash2(h,28)));
            float x = opening_beds[i].x + cosf(a) * r, z = opening_beds[i].z + sinf(a) * r;
            Vec3 p = V3(x, terrain_height(t, x, z), z);
            if (p.y < WATER_LEVEL + .2f || xzdist(focus, p) > range ||
                opening_walk_distance(x, z) < 2 || land_use_clearance(t,x,z,.22f))
                continue;
            grass_tuft(m,p,h,RGB(.45f,.70f,.30f),1.f);
            if (k<3 && i%2==0)
                opening_mushrooms(m,(ModelRoot){p,0,1},1500u+(unsigned)(i+k));
            if (flora_roll(h,27)<.095f)
                flower(m,p,h,1.f);
        }
}

static Vec3 ground_point(const Terrain *t, float x, float z, float bias) {
    return V3(x, terrain_height(t, x, z) + bias, z);
}
/* The painted court is a continuous wash, not randomly colored tiles.
   Derive a shared smooth normal at every vertex from the collision surface. */
static Vertex court_paint(const Terrain *t,Vec3 p,float cx,float cz,bool wood_court) {
    float k=.24f;
    Vec3 n=vunit(V3(terrain_height(t,p.x-k,p.z)-terrain_height(t,p.x+k,p.z),
                 2*k,terrain_height(t,p.x,p.z-k)-terrain_height(t,p.x,p.z+k)));
    float wash=leaf_noise(p.x*.38f+7,p.z*.38f),grit=leaf_noise(p.x*5.1f,p.z*5.1f);
    float value=.91f+.13f*wash+.035f*grit;
    float r=hypotf(p.x-cx,p.z-cz),a=atan2f(p.z-cz,p.x-cx);
    Color stone=RGB(.50f*value,.46f*value,.42f*value);
    if(wood_court){
        float ring=fminf(fabsf(r-5.5f),fabsf(r-6.5f));
        float inlay=(1-smoothstep(.04f,.17f,ring));
        float seam=(1-smoothstep(.035f,.13f,fabsf(sinf(a*8))))*smoothstep(2.0f,3.5f,r);
        stone=color_mix(stone,RGB(.27f,.20f,.29f),.36f*inlay+.19f*seam);
        float moss=smoothstep(5.9f,7.1f,r)*smoothstep(.22f,.72f,wash);
        stone=color_mix(stone,RGB(.31f,.42f,.20f),moss*.82f);
    }
    Vertex v={p,n,stone};
    v.art[2]=LEAF_PAINT_PLASTER*24; /* irregular brush, no rectangular tile joints */
    return v;
}
static void hollow_shrine_courts(Mesh *m, const Terrain *t, Vec3 focus, float range) {
    /* Clean sandbox R9: Lantern Court, Stone Garden, Moon Pool, Open Parenthesis. */
    static const WalkPoint court[] = {{-30,18},{30,20},{-8,-38},{36,-40},
                                      {-152,-38},{156,40},{-22,164},{-112,108}};
    const Color stone = RGB(.62f, .60f, .70f), toe = RGB(.37f, .30f, .42f);
    const Color trim = RGB(.69f, .50f, .29f), top = RGB(.42f, .34f, .48f);
    for (int i = 0; i < 8; ++i) {
        float x = court[i].x, z = court[i].z;
        if (hypotf(focus.x - x, focus.z - z) > range + 12)
            continue;
        /* Subdivide the paving so each triangle follows the sampled floor. */
        /* Half-meter radial bands are narrower than every terrain
           triangle near the pond. Keep the entire disc, including its
           shoreward half, continuous instead of dropping triangles. */
        for (int band = 0; band < 14; ++band)
            for (int j = 0; j < 64; ++j) {
                float a = j * LEAF_TAU / 64, b = (j + 1) * LEAF_TAU / 64;
                float ri = .5f*band, ro = .5f*(band+1);
                float lift=i==7?.055f:.12f;
                Vec3 a0 = ground_point(t, x + ri * cosf(a), z + ri * sinf(a), lift),
                     a1 = ground_point(t, x + ro * cosf(a), z + ro * sinf(a), lift),
                     b0 = ground_point(t, x + ri * cosf(b), z + ri * sinf(b), lift),
                     b1 = ground_point(t, x + ro * cosf(b), z + ro * sinf(b), lift);
                Vertex v0=court_paint(t,a0,x,z,i==7),v1=court_paint(t,a1,x,z,i==7),
                       v2=court_paint(t,b0,x,z,i==7),v3=court_paint(t,b1,x,z,i==7);
                mesh_triangle(m,v0,v3,v1);
                if(band) mesh_triangle(m,v0,v2,v3);
            }
        if(i==7){
            /* Small exposed stones and creeping grass mark the edge, leaving
               deliberate gaps where foot traffic leads out of the court. */
            for(int j=0;j<52;j++){
                uint32_t h=leaf_hash2(j,711);float a=LEAF_TAU*j/52;
                float rr=6.86f+.05f*flora_roll(h,7);
                Vec3 p=ground_point(t,x+rr*cosf(a),z+rr*sinf(a),.04f);
                if(p.y<WATER_LEVEL+.35f||woodland_trail_distance(p.x,p.z)<1.30f)continue;
                mesh_beveled_box(m,p,V3(.35f,.085f,.19f),.04f,-a+LEAF_PI*.5f,
                    flora_tint(RGB(.41f,.38f,.36f),.12f,h));
                if(j%3!=0) {
                    Vec3 tuft=ground_point(t,x+(rr+.24f)*cosf(a),z+(rr+.24f)*sinf(a),0);
                    if(!land_use_clearance(t,tuft.x,tuft.z,.22f))grass_tuft(m,tuft,h,RGB(.42f,.59f,.29f),.34f);
                }
            }
        }
        for (int j = 0; j < 10; ++j) {
            float a = j * LEAF_TAU / 10, xx = x + 12 * cosf(a), zz = z + 12 * sinf(a);
            Vec3 p = ground_point(t, xx, zz, 0);
            if (p.y < WATER_LEVEL + .12f)
                continue;
            float h = 2.2f + .5f * sinf(3 * a);
            ModelRoot r = {p, a, 1};
            model_bone(m, r, V3(0, .08f, 0), V3(0, h, 0), .47f, .43f, stone);
            model_bone(m, r, V3(0, .02f, 0), V3(0, .23f, 0), .56f, .52f, toe);
            model_bone(m, r, V3(0, h - .19f, 0), V3(0, h - .04f, 0), .50f, .52f, trim);
            model_bone(m, r, V3(0, h - .04f, 0), V3(0, h + .13f, 0), .60f, .51f, top);
        }
    }
}
static void quotation_wood(Mesh *m,const Terrain *t,Vec3 focus,float range,uint32_t seed,SceneryOccluders *o,SceneryExclusion exclusion,void *user) {
    (void)seed;
    if(hypotf(focus.x+110,focus.z-112)>range+54)return;
    const WoodlandLayout *layout=woodland_layout(t);
    for(size_t i=0;i<layout->count;i++){
        const WoodlandPlant *p=&layout->plants[i];float d=xzdist(focus,p->position);
        if(d>range||land_use_clearance(t,p->position.x,p->position.z,p->radius>0?p->radius*2.8f:.2f)||(exclusion&&exclusion(user,p->position.x,p->position.z,p->radius)))continue;
        ModelRoot root={p->position,LEAF_TAU*flora_roll(p->seed,9),p->scale};
        int detail=d<22?14:8;size_t first=m->count;
        switch(p->kind){
        case WOOD_QUOTE:quote_tree(m,root,p->seed,detail);break;
        case WOOD_ROUND:model_tree(m,root,ORCHARD,p->seed,detail);break;
        case WOOD_PINE:conifer(m,root,p->seed,detail,false);break;
        case WOOD_ROCK:flora_boulder(m,root,p->seed,MEADOW,detail);break;
        case WOOD_MUSHROOM:if(d<43)opening_mushrooms(m,root,p->seed);break;
        case WOOD_GRASS:
            if(d<27){
                float tall=.60f+.35f*flora_roll(p->seed,12);
                grass_tuft(m,p->position,p->seed,RGB(.45f,.70f,.30f),tall);
                if(flora_roll(p->seed,27)<.095f)flower(m,p->position,p->seed,tall);
            }
            break;
        }
        if(p->radius>0)record_occluder(o,m,first,p->position.y+(p->kind==WOOD_ROCK?-.1f:1.05f*root.scale),p->kind!=WOOD_ROCK);
    }
}
static float source_flora_roll(uint32_t key,int channel){
    return leaf_unit(leaf_hash2((int32_t)key,channel));
}
static Color source_flora_tint(Color c,float amount,uint32_t key){
    float k=amount*(leaf_unit(leaf_hash2((int32_t)floorf((float)key*977.f),7))-.5f);
    return RGB(c.r+k,c.g+1.3f*k,c.b+k);
}
/* Canopies use the original model dimensions and source accepted-index salt.
   Retain the native continuous trunk/crown sculpt and compact distance LOD. */
static void reference_tree(Mesh *m,ModelRoot root,FloraKind kind,uint32_t key,int detail){
    Color trunk=source_flora_tint(RGB(.50f,.32f,.23f),.10f,key);
    if(kind==FLORA_QUOTE){
        quote_tree(m,root,key,detail);return;
    }
    if(kind==FLORA_WILLOW){
        flora_trunk(m,root,V3(.38f,2.6f,.38f),-.3f,source_flora_tint(RGB(.5f,.4f,.32f),.1f,key),detail);
        size_t first=m->count;
        flora_dome(m,root,V3(0,1.5f,0),V3(3.3f,1.6f,3.3f),source_flora_tint(RGB(.16f,.38f,.32f),.15f,key),detail);
        flora_dome(m,root,V3(0,2.3f,0),V3(2.6f,1.5f,2.6f),source_flora_tint(RGB(.38f,.60f,.42f),.20f,key),detail);
        mesh_plant_pigment(m,first,0,1);mesh_vertex_weight(m,first,.35f);return;
    }
    flora_trunk(m,root,V3(.30f,2.6f,.30f),-.2f,trunk,detail);
    if(kind==FLORA_ROUND){
        size_t first=m->count;
        flora_sculpt(m,root,SCULPT_CROWN,V3(0,3.6f,0),V3(2.1f,1.7f,2.1f),
                    source_flora_tint(RGB(.46f,.68f,.31f),.25f,key),detail,false);
        mesh_surface_range(m,first,leaf_surface_preset("leaf"),false);
        mesh_plant_pigment(m,first,0,1);mesh_vertex_weight(m,first,.35f);return;
    }
    static const FloraProfile simple[]={{0,.12f},{.70f,.04f},{1,0},{.78f,.20f},
        {.47f,.49f},{.16f,.83f},{0,1}};
    static const FloraProfile curved[]={{0,.12f},{.36f,.072f},{.70f,.04f},{1,0},
        {.89f,.078f},{.78f,.20f},{.63f,.33f},{.47f,.49f},{.30f,.66f},{.16f,.83f},{.068f,.93f},{0,1}};
    bool snow=kind==FLORA_SNOW_PINE;
    for(int i=0;i<(snow?4:3);i++){
        float width=2*(1-.27f*i);size_t first=m->count;
        flora_lathe(m,root,V3(0,1.4f+1.25f*i,0),V3(width,2.3f,width),0,0,
                    detail>10?curved:simple,detail>10?12:7,detail>10?20:10,
                    source_flora_tint(snow?RGB(.82f,.9f,.94f):RGB(.23f,.50f,.34f),.22f,key+i),true);
        if(!snow)mesh_surface_range(m,first,leaf_surface_preset("leaf"),false);
        mesh_plant_pigment(m,first,0,snow?.15f:1.f);mesh_vertex_weight(m,first,.15f+.1f*i);
    }
}
static void reference_boulder(Mesh *m,ModelRoot root,FloraKind kind,uint32_t key,int detail){
    if(kind!=FLORA_SANDSTONE)key+=100;
    FloraSculpt sculpt=(FloraSculpt)(SCULPT_ROCK_A+(int)(3*source_flora_roll(key,11)));
    if(kind==FLORA_SANDSTONE)
        flora_sculpt(m,root,sculpt,V3(0,.8f,0),V3(.9f,1.5f,.85f),source_flora_tint(RGB(.95f,.7f,.5f),.12f,key),detail,false);
    else if(kind==FLORA_ICE_ROCK)
        flora_sculpt(m,root,sculpt,V3(0,.5f,0),V3(1.1f,.95f,.95f),source_flora_tint(RGB(.8f,.9f,1),.1f,key),detail,false);
    else flora_sculpt(m,root,sculpt,V3(0,.5f,0),V3(1.15f,.95f,1),source_flora_tint(RGB(.74f,.72f,.8f),.12f,key),detail,true);
}
void model_puzzle_stone_base(Mesh *m,ModelRoot r){
    size_t first=m->count;
    ModelRoot turn=r;turn.yaw+=.4f;
    flora_sculpt(m,turn,SCULPT_ROCK_B,V3(0,.5f,0),V3(.85f,.8f,.8f),RGB(.55f,.54f,.66f),14,true);
    const Mesh *dome=leaf_unit_mesh_cached("dome"),*tuft=leaf_unit_mesh_cached("tuft");
    if(dome)mesh_append_pose(m,dome,(Transform){model_point(r,V3(0,.98f,.1f)),vmul(V3(.55f,.26f,.50f),r.scale),quat_axis(V3(0,1,0),r.yaw)},RGB(.4f,.62f,.4f));
    if(tuft)for(int i=0;i<2;i++)mesh_append_pose(m,tuft,(Transform){model_point(r,i?V3(-.3f,.95f,-.1f):V3(.35f,.97f,.15f)),
        vmul(i?V3(.26f,.32f,.26f):V3(.3f,.38f,.3f),r.scale),quat_axis(V3(0,1,0),r.yaw+(i?2:.5f))},RGB(.42f,.66f,.38f));
    mesh_surface_range(m,first,leaf_surface_preset("stone"),false);
}
void model_puzzle_stone_glow(Mesh *m,ModelRoot r,float time){
    const Mesh *ball=leaf_unit_mesh_cached("sphere");size_t first=m->count;
    if(ball)mesh_append_pose(m,ball,(Transform){model_point(r,V3(0,.7f,.78f)),vmul(V3(.2f,.2f,.04f),r.scale),quat_axis(V3(0,1,0),r.yaw)},gold);
    LeafSurface glow=*leaf_surface_preset("glow");glow.emission=clampf(.8f+.3f*sinf(time*2),0,1);mesh_surface_range(m,first,&glow,false);mesh_retain_color(m,first,1);
}
void model_puzzle_stone(Mesh *m,ModelRoot r,float time){model_puzzle_stone_base(m,r);model_puzzle_stone_glow(m,r,time);}
void model_moon_pool(Mesh *m,ModelRoot r,float time){
    const Mesh *ring=leaf_unit_mesh_cached("ring"),*ball=leaf_unit_mesh_cached("sphere");
    size_t first=m->count;
    if(ring)for(int i=0;i<2;i++){
        float size=i?3.3f:4.8f;
        mesh_append_pose(m,ring,(Transform){model_point(r,V3(0,i?.10f:.08f,0)),vmul(V3(size,1,size),r.scale),quat_axis(V3(0,1,0),r.yaw+(i?time*.4f:0))},RGB(.7f,.85f,1));
    }
    if(ball)for(int i=0;i<2;i++){float a=time*.7f+i*LEAF_PI;
        mesh_append_pose(m,ball,(Transform){model_point(r,V3(4.05f*cosf(a),.5f,4.05f*sinf(a))),vmul(V3(.14f,.14f,.14f),r.scale),quat_axis(V3(0,1,0),0)},RGB(.75f,.88f,1));}
    LeafSurface glow=*leaf_surface_preset("glow");glow.emission=.9f;mesh_surface_range(m,first,&glow,false);mesh_retain_color(m,first,1);
}
static void reference_grass(Mesh *m,Vec3 p,FloraKind kind,uint32_t key){
    key+=500;
    Color c=RGB(.45f,.7f,.3f);float tall=1;
    if(kind==FLORA_DRY_GRASS){c=RGB(.8f,.7f,.36f);tall=.9f;}
    else if(kind==FLORA_FEN_GRASS){c=RGB(.3f,.54f,.4f);tall=1.5f;}
    else if(kind==FLORA_FROST_GRASS){c=RGB(.8f,.9f,.94f);tall=.8f;}
    float scale=.7f+.9f*source_flora_roll(key,3);
    size_t first=m->count;
    grass_tuft_form(m,p,source_flora_tint(c,.3f,key),scale,6.28f*source_flora_roll(key,9),tall);
    mesh_plant_pigment(m,first,0,1);mesh_vertex_weight(m,first,.6f);
    if(source_flora_roll(key,27)<.095f){
        float y=.48f*scale*tall,r=.115f*scale;Color petals=source_flora_roll(key,28)<.55f?RGB(.95f,.57f,.47f):RGB(.93f,.86f,.65f);
        ModelRoot root={p,0,1};
        for(int k=0;k<4;k++){
            float a=1.5708f*k+6.28f*source_flora_roll(key,12);
            flora_dome(m,root,V3(r*cosf(a),y,r*sinf(a)),V3(r,.75f*r,r),petals,7);
        }
        flora_dome(m,root,V3(0,y+.035f,0),V3(.68f*r,.45f*r,.68f*r),RGB(.91f,.59f,.19f),7);
    }
}
static void reference_scenery(Mesh *m,const Terrain *t,Vec3 focus,float range,SceneryOccluders *o,SceneryExclusion exclusion,void *user){
    const FloraLayout *layout=flora_reference_layout(t);
    for(size_t i=0;i<layout->count;i++){
        const FloraPlacement *p=&layout->plants[i];FloraKind kind=(FloraKind)p->kind;
        float d=xzdist(focus,p->position),radius=p->radius;
        /* Extend distant tree silhouettes without extending expensive grass,
           bark relief or occlusion boxes beyond the old near budget. */
        float limit=radius>0?range+28.f:kind>=FLORA_GRASS?fminf(range,30.f):fminf(range,42.f);
        if(d>limit||land_use_clearance(t,p->position.x,p->position.z,radius>0?radius*1.45f:.2f)||
           (exclusion&&exclusion(user,p->position.x,p->position.z,radius)))continue;
        uint32_t key=p->key,yaw_key=(kind==FLORA_ROCK||kind==FLORA_ICE_ROCK)?key+100:key;
        ModelRoot root={p->position,6.28f*source_flora_roll(yaw_key,9),flora_reference_scale(kind,key)};
        size_t first=m->count;int detail=d<23?14:d<range?8:6;
        switch(kind){
        case FLORA_PINE:case FLORA_SNOW_PINE:case FLORA_ROUND:case FLORA_QUOTE:case FLORA_WILLOW:
            reference_tree(m,root,kind,key,detail);break;
        case FLORA_REED:fen_reeds(m,root,key);break;
        case FLORA_CACTUS:model_tree(m,root,STEPPE,key,detail);break;
        case FLORA_SPIRE:quartz_spires(m,root,key,RGB(.62f,.86f,.96f));break;
        case FLORA_MUSHROOM:root.scale=1;opening_mushrooms(m,root,key);break;
        case FLORA_ROCK:case FLORA_SANDSTONE:case FLORA_ICE_ROCK:reference_boulder(m,root,kind,key,detail);break;
        default:reference_grass(m,p->position,kind,key);break;
        }
        if(radius>0&&d<range)
            record_occluder(o,m,first,p->position.y+(kind>=FLORA_ROCK?-.1f:1.05f*root.scale),kind<FLORA_ROCK);
    }
}
void model_scenery_extras(Mesh *m,const Terrain *t,Vec3 p,float range,uint32_t seed,SceneryOccluders *o,SceneryExclusion exclusion,void *user){
    if (xzdist(p,V3(0,0,18))<range+55)opening_scenery(m,t,p,range,seed,o);
    if(!reference_scenery_active(t)&&t->seed)quotation_wood(m,t,p,range,seed,o,exclusion,user);
    hollow_shrine_courts(m,t,p,range);
}
bool model_scenery_chunk(Mesh *m,const Terrain *t,int cx,int cz,unsigned level,SceneryOccluders *o,SceneryExclusion exclusion,void *user){
    if(o)o->count=0;
    if(reference_scenery_active(t))return reference_scenery_chunk(m,t,cx,cz,level,o,exclusion,user);
    /* Procedural fallback: deterministic 3 by 3 generator cells per 24m chunk. */
    if(!t->seed)return false;
    for(int z=cz*3;z<cz*3+3;z++)for(int x=cx*3;x<cx*3+3;x++){
        uint32_t h=leaf_hash2(x,z)^t->seed;
        float wx=x*8+leaf_unit(h)*7,wz=z*8+leaf_unit(leaf_hash(h))*7;
        if(opening_area(wx,wz))continue;
        float y=terrain_height(t,wx,wz);if(y<WATER_LEVEL+.3f)continue;
        Biome b=terrain_biome(wx,wz,y);float chance=leaf_unit(leaf_hash(h+1));
        bool outside=region_at(V3(wx,y,wz))!=REGION_WOOD;
        int detail=level<=1?10:6;
        if(outside&&chance<.42f&&!land_use_clearance(t,wx,wz,3.3f)&&!(exclusion&&exclusion(user,wx,wz,3.3f))){
            ModelRoot r={V3(wx,y,wz),leaf_unit(h)*LEAF_TAU,.65f+leaf_unit(leaf_hash(h+2))*.55f};
            size_t f=m->count;model_tree(m,r,b,h,detail);record_occluder(o,m,f,y+1.05f*r.scale,true);
        }else if(outside&&chance>=.42f&&chance<.64f&&!land_use_clearance(t,wx,wz,2.3f)&&!(exclusion&&exclusion(user,wx,wz,2.3f))){
            size_t f=m->count;flora_boulder(m,(ModelRoot){V3(wx,y,wz),LEAF_TAU*flora_roll(h,9),.7f+1.5f*flora_roll(h,3)},h,b,detail);record_occluder(o,m,f,y-.1f,false);
        }
        if(level<=1)for(int j=0;j<3;j++){
            float xx=wx+leaf_unit(leaf_hash(h+j+5))*2,zz=wz+leaf_unit(leaf_hash(h+j+8))*2,yy=terrain_height(t,xx,zz);
            if(yy<WATER_LEVEL+.1f||land_use_clearance(t,xx,zz,.22f)||(exclusion&&exclusion(user,xx,zz,.22f)))continue;
            Color color=b==STEPPE||b==SABLE?RGB(.8f,.7f,.36f):b==FEN?RGB(.3f,.54f,.4f):b==SNOW||b==CROWN?RGB(.8f,.9f,.94f):RGB(.3f,.48f,.25f);
            grass_tuft(m,V3(xx,yy,zz),h+j,color,1);
        }
    }
    return !m->failed;
}
void model_terrain_detail_filtered(Mesh *m,const Terrain *t,Vec3 p,float range,uint32_t seed,SceneryOccluders *o,SceneryExclusion exclusion,void *user) {
    if(o)o->count=0;
    int gx = (int)floorf(p.x / 8), gz = (int)floorf(p.z / 8), n = (int)(range / 8) + 1;
    bool stock=reference_scenery_render(m,t,p,range,o,exclusion,user);
    if(!stock&&!t->seed)reference_scenery(m,t,p,range,o,exclusion,user);
    if(!stock&&t->seed)for (int z = gz - n; z <= gz + n; z++)
        for (int x = gx - n; x <= gx + n; x++) {
            uint32_t h = leaf_hash2(x, z) ^ seed;
            float wx = x * 8 + leaf_unit(h) * 7, wz = z * 8 + leaf_unit(leaf_hash(h)) * 7;
            float d = hypotf(wx - p.x, wz - p.z);
            if (d > range || opening_area(wx, wz))
                continue;
            float y = terrain_height(t, wx, wz);
            if (y < WATER_LEVEL + .3f)
                continue;
            Biome b = terrain_biome(wx, wz, y);
            float chance = leaf_unit(leaf_hash(h + 1));
            if (region_at(V3(wx,y,wz))!=REGION_WOOD && chance < .42f && !land_use_clearance(t,wx,wz,3.3f) && !(exclusion&&exclusion(user,wx,wz,3.3f))) {
                ModelRoot r = {V3(wx, y, wz), leaf_unit(h) * LEAF_TAU,
                               .65f + leaf_unit(leaf_hash(h + 2)) * .55f};
                size_t first=m->count;model_tree(m, r, b, h, d < 25 ? 14 : 8);
                record_occluder(o,m,first,y+1.05f*r.scale,true);
            } else if (region_at(V3(wx,y,wz))!=REGION_WOOD && chance >= .42f && chance < .64f && !land_use_clearance(t,wx,wz,2.3f) && !(exclusion&&exclusion(user,wx,wz,2.3f))) {
                size_t first=m->count;flora_boulder(m,(ModelRoot){V3(wx,y,wz),LEAF_TAU*flora_roll(h,9),
                                             .7f+1.5f*flora_roll(h,3)},h,b,d<25?14:8);
                record_occluder(o,m,first,y-.1f,false);
            }
            if (d < 22) {
                for (int i = 0; i < 3; i++) {
                    float xx = wx + leaf_unit(leaf_hash(h + i + 5)) * 2,
                          zz = wz + leaf_unit(leaf_hash(h + i + 8)) * 2,
                          yy = terrain_height(t, xx, zz);
                    if (yy<WATER_LEVEL+.10f || land_use_clearance(t,xx,zz,.22f) || (exclusion&&exclusion(user,xx,zz,.22f)) ||
                        hypotf(xx+112,zz-108)<13.5f ||
                        hypotf(xx+112,zz-96)<6.f || hypotf(xx+103,zz-87)<6.f) continue;
                    Color c=RGB(.45f,.70f,.30f);
                    float tall=1.f;
                    if (b==STEPPE || b==SABLE) {c=RGB(.80f,.70f,.36f);tall=.9f;}
                    else if (b==FEN) {c=RGB(.30f,.54f,.40f);tall=1.5f;}
                    else if (b==SNOW || b==CROWN) {c=RGB(.80f,.90f,.94f);tall=.8f;}
                    grass_tuft(m,V3(xx,yy,zz),h+(unsigned)i,c,tall);
                    if (flora_roll(h+(unsigned)i,27)<.095f)
                        flower(m,V3(xx,yy,zz),h+(unsigned)i,tall);
                }
            }
        }
    if (xzdist(p, V3(0, 0, 18)) < range + 55)
        opening_scenery(m, t, p, range, seed,o);
    if(!stock&&t->seed)quotation_wood(m,t,p,range,seed,o,exclusion,user);
    hollow_shrine_courts(m, t, p, range);
}
void model_terrain_detail_occluders(Mesh *m,const Terrain *t,Vec3 p,float range,uint32_t seed,SceneryOccluders *o){
    model_terrain_detail_filtered(m,t,p,range,seed,o,NULL,NULL);
}
void model_terrain_detail(Mesh *m,const Terrain *t,Vec3 p,float range,uint32_t seed){
    model_terrain_detail_occluders(m,t,p,range,seed,NULL);
}
void model_ruin(Mesh *mesh, ModelRoot root, int theme, bool claimed) {
    Color stone = theme == 0   ? RGB(.52f, .59f, .44f)
                  : theme == 1 ? RGB(.63f, .42f, .28f)
                               : RGB(.63f, .73f, .76f);
    for (int side = -1; side <= 1; side += 2)
        for (int j = 0; j < 13; j++) {
            float z = -21 + j * 3.5f, h = 1.3f + .65f * sinf(j * 2.1f + side);
            PART_BOX(V3(side * 14, h * .5f, z), V3(.48f, h * .5f, 1.72f),
                     shade(stone, .87f + .13f * cosf(j)));
            if (j % 3 == 0)
                PART_BOX(V3(side * 14, h * .5f + .6f, z), V3(.70f, h * .5f, .70f), stone);
        }
    for (int side = -1; side <= 1; side += 2)
        for (int i = -1; i <= 1; i += 2) {
            PART_BOX(V3(i * 8, 1.25f, side * 22), V3(5.7f, 1.25f, .48f), stone);
            PART_BOX(V3(i * 2.6f, 1.8f, side * 22), V3(.45f, 1.8f, .50f), shade(stone, .85f));
        }
    for (int z = -18; z <= 18; z += 3)
        for (int x = -11; x <= 11; x += 3)
            PART_BOX(V3(x, .035f, z), V3(1.45f, .035f, 1.45f),
                     shade(stone, .78f + .10f * leaf_unit(leaf_hash2(x, z))));
    for (int i = -1; i <= 1; i += 2) {
        BONE(V3(i * 3, 0, -7), V3(i * 3, 3.4f, -7), .35f, .36f, stone);
        PART_BOX(V3(i * 3, 3.48f, -7), V3(.49f, .2f, .48f), stone);
    }
    PART_BOX(V3(0, 3.7f, -7), V3(3.4f, .28f, .6f), stone);
    BONE(V3(0, 0, 0), V3(0, .9f, 0), .75f, .48f, stone);
    ELLIPSOID(V3(0, 1.18f, 0), V3(.24f, .34f, .24f), 18, claimed ? ink : gold);
    mesh_ring(mesh, model_point(root, V3(0, .10f, 0)), 3.2f, .08f, 64, gold);
}
void model_cave(Mesh *mesh, ModelRoot root, int theme, bool claimed) {
    Color rock = theme == 0   ? RGB(.35f, .44f, .35f)
                 : theme == 1 ? RGB(.57f, .34f, .24f)
                              : RGB(.45f, .57f, .65f);
    Color gem = theme == 0   ? RGB(.30f, .89f, .65f)
                : theme == 1 ? RGB(.99f, .63f, .28f)
                             : RGB(.59f, .89f, .99f);
    for (int z = -12; z < 12; z += 2)
        for (int i = 0; i < 14; i++) {
            float a = LEAF_PI * i / 13, b = LEAF_PI * (i + 1) / 13,
                  r = 5 + .17f * sinf(z * .7f + a * 5);
            Vec3 p = V3(cosf(a) * r, sinf(a) * r, z), q = V3(cosf(b) * r, sinf(b) * r, z),
                 u = vadd(q, V3(0, 0, 2)), v = vadd(p, V3(0, 0, 2));
            mesh_flat(mesh, model_point(root, p), model_point(root, q), model_point(root, u), rock);
            mesh_flat(mesh, model_point(root, p), model_point(root, u), model_point(root, v), rock);
        }
    for (int j = 0; j < 16; j++) {
        float z = -11 + j * 1.4f, x = (j % 2 ? 1 : -1) * 3.1f;
        BONE(V3(x, 4.1f, z), V3(x, 3.35f - .18f * sinf(j), z), .23f, .012f, rock);
        if (!claimed)
            BONE(V3(x, 0, z), V3(x + .16f, .6f + .2f * sinf(j), z), .22f, .025f, gem);
    }
}
void model_harbour(Mesh *mesh, ModelRoot root, int theme) {
    if(model_source_structure(mesh,root,SOURCE_FERRY,theme,0))return;
    (void)theme;
    PART_BOX(V3(0, .18f, 0), V3(4, .18f, 2.3f), wood);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            BONE(V3(i * 3.4f, 0, j * 1.85f), V3(i * 3.4f, 1.2f, j * 1.85f), .13f, .12f, wood);
    BONE(V3(0, .2f, 0), V3(0, 3.4f, 0), .10f, .06f, wood);
    PART_BOX(V3(0, 2.35f, 0), V3(1.1f, .85f, .06f), cream);
}
