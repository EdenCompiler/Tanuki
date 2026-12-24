#include "../Leaf/mesh_pack.h"
#include <stdlib.h>
#include "../Leaf/shapes.h"
#include "../Leaf/surface.h"
#include "hero_models.h"
#include "../Leaf/mesh_bank.h"
#include "models.h"
#include "sculpts.h"
#include "poses.h"
#include "gear.h"
#include "../Leaf/geometry.h"
#include "../Leaf/deform.h"
#include "../Leaf/fxgeo.h"
#include <string.h>
#include <stdio.h>
/* Ported from R9 sculpts.lisp, models.lisp and serpent-hero.lisp.
   Paint and silhouette share the same mesh rather than separate muzzle balls. */
static Mesh economy_face[5],economy_body,economy_ear,economy_paw;
static bool hero_economy,hero_economy_ready;
void hero_models_economy(bool enabled){hero_economy=enabled;}
static const Mesh *eco(const Mesh *base,const Mesh *small){return hero_economy&&small->count?small:base;}
static Mesh poko_face[5], poko_face_lite[5], poko_body, poko_ear, poko_paw, serpent_skull, serpent_jaw, serpent_hand[2], woven_tunic, rig_egg;
static Mesh kasa, fox_mask, poko_tails[7], moth_wings[2];
/* A bounded lazy bank: source shape coordinates, economy/full geometry. */
static Mesh serpent_tail_bank[2][SERPENT_BANK_COUNT][24];
static bool ready;
static const Color fur = {.48f, .30f, .17f, 1}, cream = {.92f, .73f, .48f, 1},
                   ink = {.045f, .027f, .024f, 1}, dark = {.14f, .085f, .065f, 1},
                   gold = {1, .78f, .35f, 1}, red = {.80f, .20f, .15f, 1},
                   leaf = {.39f,.78f,.60f,1};
static float sq(float x) {
    return x * x;
}
static float oval(float x, float y, float cx, float cy, float rx, float ry, float soft) {
    float d = sq((x - cx) / rx) + sq((y - cy) / ry);
    return 1 - smoothstep(1 - soft, 1 + soft, d);
}
static Vec3 sphere_uv(float u, float v, Vec3 r) {
    float theta = u * LEAF_TAU, phi = (clampf(v, 0, 1) - .5f) * LEAF_PI, c = cosf(phi);
    return V3(r.x * cosf(theta) * c, r.y * sinf(phi), r.z * sinf(theta) * c);
}
static LEAF_SURFACE(poko_head_surface) {
    (void)user;
    /* Dense painted-face sampling around the front and the eye line; the
       geometry is the same warped skull as the Lisp solid. The monotone
       warp allocates far fewer samples to the plain back of the skull. */
    float azimuth=u-.78f*sinf(LEAF_TAU*(u-.25f))/LEAF_TAU;
    float latitude=v-.65f*sinf(LEAF_TAU*(v-.50f))/LEAF_TAU;
    Vec3 p = sphere_uv(azimuth, latitude, V3(.307f, .253f, .263f));
    float cheek = 1 + .085f * expf(-sq((p.y + .075f) / .135f));
    p.x *= cheek;
    /* Invert the original coordinate warp by fixed-point iteration. */
    float z = p.z;
    for (int k = 0; k < 4; k++) {
        float m = .087f * expf(-(sq(p.x / .155f) + sq((p.y + .069f) / .105f))) *
                  smoothstep(.045f, .25f, z);
        z = p.z + m;
    }
    p.z = z;
    return p;
}
static LEAF_PAINT(poko_face_paint) {
    (void)normal;
    (void)u;
    (void)v;
    int state = *(const int *)user;
    float a = fabsf(p.x), front = smoothstep(.07f, .165f, p.z);
    float cheek = front * (1 - smoothstep(-.10f, .015f, p.y));
    Color c = RGB(.47f, .29f, .16f);
    Color light = RGB(.98f, .82f, .58f), brown = RGB(.115f, .068f, .052f),
          ochre = RGB(.64f, .315f, .085f), shine = RGB(1, .97f, .81f), pink = RGB(.85f, .33f, .23f);
#define LAY(C, A) c = color_mix(c, (C), clampf((A), 0, 1))
#define OVAL(CX, CY, RX, RY, S) (front * oval(a, p.y, (CX), (CY), (RX), (RY), (S)))
    LAY(light, cheek * (.6f + .4f * smoothstep(.12f, .27f, p.z)));
    LAY(brown, smoothstep(.045f, .148f, p.z) * smoothstep(.035f, .077f, a) *
                   oval(a, p.y - .22f * (a - .15f), .148f, .042f, .113f, .112f, .22f));
    if (state == 2 || state == 4)
        LAY(ink, front * oval(a, p.y - 6 * sq(a - .145f), .145f, .041f, .056f, .010f, .4f));
    else {
        float eh = state == 1 ? .033f : .051f;
        LAY(ink, OVAL(.145f, .058f, .063f, eh + .009f, .20f));
        LAY(ochre, OVAL(.143f, .057f, .052f, eh, .20f));
        LAY(ink, OVAL(.143f, .062f, .041f, eh * .91f, .20f));
        LAY(shine, OVAL(.126f, .063f + .37f * eh, .015f, .014f, .28f));
    }
    LAY(ink, smoothstep(.247f, .301f, p.z) * oval(p.x, p.y, 0, -.051f, .044f, .027f, .25f));
    LAY(shine,
        smoothstep(.27f, .31f, p.z) * oval(p.x, p.y, -.010f, -.042f, .015f, .007f, .4f) * .65f);
    LAY(ink, front * oval(p.x, p.y, 0, -.092f, .009f, .029f, .34f));
    if (state == 3 || state == 4) {
        LAY(ink, front * oval(p.x, p.y, 0, -.133f, .065f, .037f, .24f));
        LAY(pink, front * oval(p.x, p.y, 0, -.148f, .04f, .014f, .31f));
    } else
        /* The parametric grid samples the ink smile more sparsely than
           the original 114-cell isosurface. Keep it legible at game scale. */
        LAY(ink, front * oval(p.x, p.y - 3.6f * p.x * p.x, 0, -.125f, .073f, .010f, .45f));
    LAY(brown, .75f * OVAL(.175f, -.097f, .009f, .009f, .4f));
    LAY(brown, .75f * OVAL(.204f, -.110f, .008f, .008f, .4f));
    LAY(brown, .70f * OVAL(.178f, -.126f, .007f, .007f, .4f));
#undef OVAL
#undef LAY
    return c;
}
static LEAF_SURFACE(poko_body_surface) {
    (void)user;
    Vec3 p = sphere_uv(u, v, V3(1, .91f, 1));
    float width =
        .90f + .11f * expf(-sq((p.z + .50f) / .41f)) + .12f * expf(-sq((p.z - .42f) / .35f));
    p.x *= width;
    p.y += .08f * smoothstep(-.3f, .8f, p.z);
    return p;
}
static LEAF_PAINT(poko_body_paint) {
    (void)normal;
    (void)u;
    (void)v;
    (void)user;
    float a = (1 - smoothstep(-.45f, -.25f, p.y - .49f * p.z)) *
              (1 - .35f * smoothstep(.72f, .99f, fabsf(p.x)));
    return color_mix(fur, cream, a);
}
static LEAF_PAINT(ear_paint) {
    (void)normal;
    (void)u;
    (void)v;
    (void)user;
    return color_mix(dark, RGB(.88f, .55f, .41f),
                     smoothstep(.11f, .23f, p.z) * oval(p.x, p.y, 0, -.08f, .69f, .70f, .20f));
}
static LEAF_SURFACE(poko_ear_surface) {
    (void)user;return sphere_uv(u,v,V3(1,1,.50f));
}
static bool build_poko_ear(void){
    /* Same oval solid and inner pigment as the original Lisp sculpt. */
    return mesh_parametric(&poko_ear,poko_ear_surface,ear_paint,NULL,40,28);
}
static LEAF_SURFACE(paw_surface) {
    (void)user;
    Vec3 p = sphere_uv(u, v, V3(.92f, .91f, .72f));
    p.x *= .78f + .22f * smoothstep(-.45f, .55f, p.y);
    p.z -= .055f * cosf(8 * p.x) * smoothstep(.2f, .75f, p.y);
    return p;
}
static LEAF_PAINT(paw_paint) {
    (void)normal;
    (void)u;
    (void)v;
    (void)user;
    float a = (1 - smoothstep(-.18f, .15f, p.z)) * smoothstep(.32f, .62f, p.y) *
              fmaxf(oval(p.x, p.y, -.30f, .64f, .039f, .35f, .5f),
                    oval(p.x, p.y, .30f, .64f, .039f, .35f, .5f));
    return color_mix(dark, RGB(.055f, .034f, .028f), a);
}
/* Source sculpts.lisp: a warped ellipsoid, not a thin swept tube.
 * Paint is sampled in the unposed model coordinates, so the brush tip
 * remains dark through every deformation. */
static LEAF_SOLID(poko_tail_field){
    (void)user;
    float u=clampf(-p.z/.82f,0,1),width=.66f+.44f*sinf(LEAF_PI*u);
    return sdf_ellipsoid(V3(p.x/width,(p.y-.15f*u*u)/width,p.z),V3(0,0,-.36f),V3(.157f,.142f,.46f));
}
static LEAF_PAINT(tail_paint){
    (void)normal;(void)u;(void)v;(void)user;
    const Color tip=RGB(.14f,.11f,.10f),shadow=RGB(.15f,.09f,.065f),ochre=RGB(.44f,.28f,.16f);
    if(p.z<-.61f)return color_mix(tip,shadow,clampf((p.z+.90f)/.29f,0,1));
    if(p.z<-.38f)return color_mix(shadow,ochre,clampf((p.z+.61f)/.23f,0,1));
    return color_mix(ochre,fur,clampf((p.z+.38f)/.48f,0,1));
}
static Mat4 tail_transform(Vec3 p,Quat q){
    return transform_matrix((Transform){p,V3(1,1,1),q});
}
static bool build_poko_tails(void){
    Mesh *base=&poko_tails[3];
    if(!mesh_isosurface(base,poko_tail_field,tail_paint,NULL,(Bounds){V3(-.22f,-.19f,-.88f),V3(.22f,.32f,.16f)},24))return false;
    const Vec3 mid=V3(0,.025f,-.27f),tip=V3(0,.090f,-.55f);
    const SkinBone bones[]={{V3(0,0,0),mid},{mid,tip},{tip,V3(0,.145f,-.80f)}};
    SkinBinding binding={0};MorphTarget morph[2]={0};Mesh extremes[2]={0};bool ok=false;
    if(!mesh_bind_skin(&binding,base,bones,3,3,3.4f,.045f))goto done;
    for(int side=0;side<2;side++){
        float sign=side?1:-1;
        Quat a=quat_compose(quat_axis(V3(0,1,0),sign*.28f),quat_axis(V3(1,0,0),.08f));
        Quat b=quat_compose(quat_axis(V3(0,1,0),sign*.32f),quat_axis(V3(1,0,0),.06f));
        Quat ident={0,0,0,1};
        Mat4 mid_world=tail_transform(mid,a);
        Mat4 tip_world=mat_mul(mid_world,tail_transform(vsub(tip,mid),b));
        Mat4 matrices[]={mat_identity(),mat_mul(mid_world,tail_transform(vmul(mid,-1),ident)),
                                       mat_mul(tip_world,tail_transform(vmul(tip,-1),ident))};
        if(!mesh_pose_skin(&extremes[side],&binding,matrices,3)||
           !morph_target_make(&morph[side],base,&extremes[side]))goto done;
    }
    for(int i=0;i<7;i++)if(i!=3){
        MorphWeight weight={&morph[i>3],fabsf((i-3)/3.f)};
        if(!mesh_apply_morphs(&poko_tails[i],base,&weight,1))goto done;
    }
    ok=true;
done:
    skin_binding_free(&binding);
    for(int side=0;side<2;side++){morph_target_free(&morph[side]);mesh_free(&extremes[side]);}
    return ok;
}
int poko_tail_pose_index(float phase,float wag,float curl){
    float sample=3+3*clampf(wag*sinf(phase-.8f)+.37f*curl,-1,1);
    return (int)nearbyintf(sample);
}
const Mesh *poko_tail_pose_mesh(int index){
    return index>=0&&index<7&&(ready||hero_models_init())?&poko_tails[index]:NULL;
}
static float scale_cell(float u, float v) {
    float row = 22 * v;
    return smoothstep(-.35f, .82f,
                      .5f * (cosf(LEAF_TAU * (10 * u + .5f * row)) + cosf(LEAF_TAU * row)));
}
static LEAF_SOLID(serpent_head_sdf) {
    (void)user;
    float s = sdf_ellipsoid(p, V3(0, .025f, -.045f), V3(.224f, .160f, .230f));
    s = sdf_smooth_union(s, sdf_ellipsoid(p, V3(0, -.014f, .164f), V3(.190f, .114f, .250f)), .045f);
    s = sdf_smooth_union(s, sdf_ellipsoid(p, V3(0, -.031f, .352f), V3(.136f, .077f, .206f)), .045f);
    s = sdf_smooth_union(s, sdf_ellipsoid(p, V3(0, -.035f, .505f), V3(.098f, .061f, .087f)), .045f);
    for (int i = -1; i <= 1; i += 2) {
        s = sdf_smooth_union(
            s, sdf_ellipsoid(p, V3(i * .14f, .055f, .075f), V3(.102f, .089f, .147f)), .045f);
        s = sdf_subtract(s, sdf_ellipsoid(p, V3(i * .19f, .058f, .184f), V3(.059f, .043f, .062f)),
                         .013f);
    }
    return s;
}
static LEAF_PAINT(serpent_head_paint) {
    (void)normal;
    (void)u;
    (void)v;
    (void)user;
    float belly = 1 - smoothstep(-.099f, -.030f, p.y),
          plate = scale_cell(p.x * 3 + .5f, p.z + .30f),
          stripe = smoothstep(.08f, .19f, fabsf(p.x)) * smoothstep(-.16f, -.07f, p.z) *
                   (1 - smoothstep(.31f, .49f, p.z));
    return color_mix(RGB(.15f + .13f * plate - .07f * stripe, .38f + .15f * plate - .12f * stripe,
                         .27f + .085f * plate - .08f * stripe),
                     RGB(.86f, .73f, .45f), belly);
}
static LEAF_SOLID(jaw_sdf) {
    (void)user;
    float s = sdf_ellipsoid(p, V3(0, -.026f, .132f), V3(.162f, .062f, .185f));
    s = sdf_smooth_union(s, sdf_ellipsoid(p, V3(0, -.021f, .309f), V3(.113f, .040f, .210f)), .033f);
    return sdf_smooth_union(s, sdf_ellipsoid(p, V3(0, -.014f, .492f), V3(.081f, .032f, .069f)),
                            .033f);
}
static LEAF_PAINT(jaw_paint) {
    (void)normal;
    (void)u;
    (void)v;
    (void)user;
    float bar = smoothstep(-.25f, .22f, cosf(p.z * 90));
    return RGB(.68f + .14f * bar, .54f + .12f * bar, .30f + .09f * bar);
}
static LEAF_PAINT(serpent_tail_paint) {
    (void)p;
    (void)user;
    float belly = 1 - smoothstep(-.65f, -.09f, normal.y), sc = scale_cell(u, v),
          chev = smoothstep(.36f, .81f, cosf(LEAF_TAU * (v * 7.5f + .27f * cosf(LEAF_TAU * u)))),
          rib = smoothstep(-.22f, .58f, cosf(LEAF_TAU * v * 35));
    Color top = RGB(.12f + .13f * sc + .18f * chev, .34f + .14f * sc + .08f * chev,
                    .25f + .1f * sc - .08f * chev);
    return color_mix(top, RGB(.70f + .16f * rib, .53f + .19f * rib, .31f + .14f * rib), belly);
}
/* Straw lathe profile and carved festival mask, from R9 sculpts.lisp. */
/* The same shoulder/cage/waist profile as R9 creature-cloth-body. A
   cubic interpolation keeps the garment continuous between loft rings. */
static LEAF_SURFACE(tunic_surface) {
    (void)user;
    static const Vec3 rings[] = {
        {-.99f,.071f,.071f}, {-.91f,.82f,.68f}, {-.67f,.96f,.74f},
        {-.19f,.72f,.65f}, {.19f,.75f,.71f}, {.55f,.94f,.76f},
        {.76f,.89f,.64f}, {.92f,.52f,.42f}, {.99f,.12f,.11f}
    };
    static const float offset[] = {0,0,-.04f,0,.035f,.045f,0,0,0};
    float y = 2 * v - 1;
    if (y <= -1 || y >= 1) return V3(0,y,0);
    int k = 0;
    while (k < 7 && y > rings[k+1].x) k++;
    float t = smoothstep(rings[k].x, rings[k+1].x, y);
    float a = LEAF_TAU * u;
    return V3(lerpf(rings[k].y,rings[k+1].y,t)*cosf(a), y,
              lerpf(rings[k].z,rings[k+1].z,t)*sinf(a)+lerpf(offset[k],offset[k+1],t));
}
static LEAF_PAINT(tunic_paint) {
    (void)p;(void)normal;(void)user;
    float fold = .88f + .10f*sinf(LEAF_TAU*(u*7+.12f*cosf(v*5)));
    return RGB(fold, fold, fold);
}
static LEAF_SURFACE(egg_surface) {
    (void)user;
    Vec3 p = sphere_uv(u,v,V3(1,1,1));
    p.x *= 1 - .10f*p.y;
    p.z *= 1 - .10f*p.y;
    return p;
}
static LEAF_SURFACE(kasa_shape) {
    (void)user;
    static const float radius[] = {0, .14f, .50f, 1, .98f, .60f, .20f, .07f, 0};
    static const float height[] = {.03f, .05f, .02f, 0, .035f, .19f, .34f, .40f, .43f};
    float t = clampf(v, 0, 1) * 8, a = LEAF_TAU * u;
    int side = t >= 8 ? 7 : (int)t;
    float r = lerpf(radius[side], radius[side + 1], t - side);
    float y = lerpf(height[side], height[side + 1], t - side);
    return V3(r * cosf(a), y + .006f * r * sinf(13 * a), r * sinf(a));
}
static LEAF_PAINT(kasa_paint) {
    (void)normal;
    (void)v;
    (void)user;
    float weave = .95f + .04f * cosf(u * 36 * LEAF_TAU) + .04f * cosf(vlen(V3(p.x, 0, p.z)) * 80);
    return shade(color_mix(RGB(.72f, .55f, .28f), RGB(.93f, .78f, .46f), p.y / .43f), weave);
}
static LEAF_SOLID(fox_mask_shape) {
    (void)user;
    float side = fabsf(p.x);
    float plate = sdf_ellipsoid(p, V3(0, 0, 0), V3(.38f, .46f, .13f));
    float x = side - .27f, y = p.y - .46f;
    Vec3 ear = V3(cosf(.5f) * x + sinf(.5f) * y, -sinf(.5f) * x + cosf(.5f) * y, p.z);
    plate = sdf_smooth_union(plate, sdf_ellipsoid(ear, V3(0, 0, 0), V3(.12f, .26f, .05f)), .03f);
    plate =
        sdf_smooth_union(plate, sdf_ellipsoid(p, V3(0, -.30f, .10f), V3(.15f, .24f, .15f)), .045f);
    x = side - .16f;
    y = p.y - .10f;
    Vec3 slit = V3(.88f * x + .48f * y, -.48f * x + .88f * y, p.z);
    return sdf_subtract(plate, sdf_ellipsoid(slit, V3(0, 0, 0), V3(.113f, .034f, .42f)), .01f);
}
static LEAF_PAINT(fox_mask_paint) {
    (void)normal;
    (void)u;
    (void)v;
    (void)user;
    float eye = oval(fabsf(p.x), p.y, .17f, .10f, .15f, .075f, .22f);
    float brow = oval(p.x, p.y, 0, .33f, .054f, .093f, .20f);
    float whiskers = fabsf(p.x) > .19f && p.y < -.02f && p.y > -.25f
                         ? smoothstep(.72f, .92f, cosf((p.y + .045f * fabsf(p.x)) * 69))
                         : 0;
    Color c =
        color_mix(RGB(.95f, .93f, .88f), RGB(.78f, .10f, .08f), fmaxf(whiskers, fmaxf(eye, brow)));
    return p.y < -.46f || p.y > .57f ? ink : c;
}
int hero_outfit_count(int slot) {
    return slot == 0 ? 4 : slot == 1 || slot == 2 ? 3 : 0;
}
const char *hero_outfit_name(int slot, int value) {
    static const char *const items[3][4] = {
        {"Magic leaf", "Straw hat", "Hachimaki", "Fox mask"},
        {"Bare fur", "Vermilion scarf", "Golden bell", NULL},
        {"Sake gourd", "Paper lantern", "Travelling light", NULL}};
    return value >= 0 && value < hero_outfit_count(slot) ? items[slot][value] : "";
}
bool hero_models_init(void) {
    if (ready)
        return true;
    static const char *face_keys[]={"TANUKI-HEAD","TANUKI-HEAD-HALF","TANUKI-HEAD-CLOSED","TANUKI-HEAD-TALK","TANUKI-HEAD-CLOSED-MOUTH"};
    for (int i = 0; i < 5; i++){
        char lite_key[64];snprintf(lite_key,sizeof lite_key,"(:%s :LITE)",face_keys[i]);
        if ((!leaf_reference_mesh(face_keys[i],&poko_face[i]) &&
             !mesh_parametric(&poko_face[i],poko_head_surface,poko_face_paint,&i,144,96)) ||
            (!leaf_reference_mesh(lite_key,&poko_face_lite[i]) &&
             !mesh_parametric(&poko_face_lite[i],poko_head_surface,poko_face_paint,&i,80,56)))return false;
    }
    if ((!leaf_reference_mesh("TANUKI-BODY",&poko_body)&&
         !mesh_parametric(&poko_body,poko_body_surface,poko_body_paint,NULL,36,24)) ||
        (!leaf_reference_mesh("TANUKI-EAR",&poko_ear)&&!build_poko_ear()) ||
        (!leaf_reference_mesh("TANUKI-PAW",&poko_paw)&&
         !mesh_parametric(&poko_paw,paw_surface,paw_paint,NULL,20,14)))return false;
    /* Keep the seven pose identities and animation selector. A partial bank
       must not mix reference and generated tail shapes mid-animation. */
    bool all_tails=true;
    for(int i=0;i<7;i++){
        char key[40];snprintf(key,sizeof key,"TANUKI-TAIL-POSE-%d",i);
        if(!leaf_reference_mesh(i==3?"TANUKI-TAIL":key,&poko_tails[i])){all_tails=false;break;}
    }
    if(!all_tails){for(int i=0;i<7;i++)mesh_free(&poko_tails[i]);if(!build_poko_tails())return false;}
    if (!leaf_reference_mesh("SERPENT-HEAD",&serpent_skull)&&
        !mesh_isosurface(&serpent_skull, serpent_head_sdf, serpent_head_paint, NULL,
                         (Bounds){V3(-.31f, -.23f, -.32f), V3(.31f, .26f, .64f)}, 36))
        return false;
    if (!leaf_reference_mesh("SERPENT-LOWER-JAW",&serpent_jaw)&&
        !mesh_isosurface(&serpent_jaw, jaw_sdf, jaw_paint, NULL,
                         (Bounds){V3(-.21f, -.14f, -.09f), V3(.21f, .06f, .58f)}, 28))
        return false;
    (void)leaf_reference_mesh("SERPENT-HAND-L",&serpent_hand[0]);
    (void)leaf_reference_mesh("SERPENT-HAND-R",&serpent_hand[1]);
    if ((!leaf_reference_mesh("CREATURE-CLOTH-BODY",&woven_tunic)&&!mesh_parametric(&woven_tunic,tunic_surface,tunic_paint,NULL,36,40)) ||
        !mesh_parametric(&rig_egg,egg_surface,NULL,NULL,16,10))
        return false;
    if ((!leaf_reference_mesh("KASA",&kasa)&&!mesh_parametric(&kasa, kasa_shape, kasa_paint, NULL, 72, 32)) ||
        (!leaf_reference_mesh("FOX-MASK",&fox_mask)&&!mesh_isosurface(&fox_mask, fox_mask_shape, fox_mask_paint, NULL,
                         (Bounds){V3(-.53f, -.58f, -.16f), V3(.53f, .73f, .28f)}, 36)))
        return false;
    /* Original tanuki-coat = matte illustration, no fur noise, rim or
       specular. All expressions share one geometry and material. */
    const LeafSurface coat={.name="tanuki-coat",.roughness=1,.smooth=.25f,.pattern=SURFACE_NONE};
    for(int i=0;i<5;i++){mesh_surface_range(&poko_face[i],0,&coat,false);mesh_surface_range(&poko_face_lite[i],0,&coat,false);}
    mesh_surface_range(&poko_body,0,&coat,false);
    mesh_surface_range(&poko_ear,0,&coat,false);
    mesh_surface_range(&poko_paw,0,&coat,false);
    for(int i=0;i<5;i++){mesh_storybook_coat(&poko_face[i],0,.75f);mesh_storybook_coat(&poko_face_lite[i],0,.75f);}
    mesh_storybook_coat(&poko_body,0,.75f);mesh_storybook_coat(&poko_ear,0,.75f);
    mesh_storybook_coat(&poko_paw,0,.75f);
    for(int i=0;i<7;i++){mesh_surface_range(&poko_tails[i],0,&coat,false);mesh_storybook_coat(&poko_tails[i],0,.75f);}
    mesh_surface_range(&serpent_skull,0,leaf_surface_preset("skin"),false);
    mesh_surface_range(&serpent_jaw,0,leaf_surface_preset("skin"),false);
    mesh_surface_range(&woven_tunic,0,leaf_surface_preset("cloth"),false);
    mesh_surface_range(&kasa,0,leaf_surface_preset("wood"),false);
    mesh_surface_range(&fox_mask,0,leaf_surface_preset("lacquer"),false);
    ready = true;
    return true;
}
static void poko_support_release(void);
void hero_models_destroy(void) {
    poko_support_release();
    for(int i=0;i<5;i++)mesh_free(economy_face+i);mesh_free(&economy_body);mesh_free(&economy_ear);mesh_free(&economy_paw);hero_economy=hero_economy_ready=false;
    for(int i=0;i<5;i++){mesh_free(&poko_face[i]);mesh_free(&poko_face_lite[i]);}
    mesh_free(&poko_body);
    for(int i=0;i<7;i++)mesh_free(&poko_tails[i]);
    mesh_free(&poko_ear);
    mesh_free(&poko_paw);
    for(int lod=0;lod<2;lod++)for(int bank=0;bank<SERPENT_BANK_COUNT;bank++)for(int frame=0;frame<24;frame++)mesh_free(&serpent_tail_bank[lod][bank][frame]);
    mesh_free(&serpent_skull);
    mesh_free(&serpent_jaw);
    mesh_free(&serpent_hand[0]);mesh_free(&serpent_hand[1]);
    mesh_free(&woven_tunic);
    mesh_free(&rig_egg);
    mesh_free(&kasa);
    mesh_free(&fox_mask);
    for(int i=0;i<2;i++)mesh_free(&moth_wings[i]);
    ready = false;
}
static Quat qmul(Quat a, Quat b) {
    return (Quat){a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                  a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                  a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                  a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
static Vec3 qapply(Quat q,Vec3 p){
    Vec3 u=V3(q.x,q.y,q.z),t=vmul(vcross(u,p),2);
    return vadd(p,vadd(vmul(t,q.w),vcross(u,t)));
}
static Quat source_euler(float pitch,float yaw,float roll){
    return qmul(quat_axis(V3(0,1,0),yaw),qmul(quat_axis(V3(1,0,0),pitch),quat_axis(V3(0,0,1),roll)));
}
static Color brush_equipped(uint8_t id,bool snake){
    switch(id){
    case REED_BRUSH+1:return snake?RGB(.38f,.69f,.31f):RGB(.43f,.78f,.39f);
    case EMBER_QUILL+1:return snake?RGB(.90f,.30f,.14f):RGB(.95f,.33f,.16f);
    case STORM_BRUSH+1:return snake?RGB(.36f,.68f,.94f):RGB(.48f,.82f,1);
    default:return snake?RGB(.48f,.30f,.17f):RGB(.50f,.32f,.21f);
    }
}
static Color charm_equipped(uint8_t id){
    switch(id){case JADE_CHARM+1:return RGB(.30f,.85f,.50f);case MOON_BELL+1:return RGB(1,.80f,.30f);case GLASS_TALISMAN+1:return RGB(.48f,.85f,1);default:return RGB(.65f,.60f,.52f);}
}
static Color wrap_equipped(uint8_t id,bool snake){
    switch(id){
    case WANDERER_SASH+1:return snake?RGB(.53f,.30f,.37f):RGB(.78f,.24f,.30f);
    case WARDEN_WRAP+1:return snake?RGB(.25f,.37f,.47f):RGB(.26f,.62f,.44f);
    case INKWEAVER_MANTLE+1:return snake?RGB(.38f,.30f,.58f):RGB(.43f,.34f,.83f);
    default:return snake?RGB(.25f,.37f,.47f):RGB(.40f,.35f,.30f);
    }
}

static Vec3 rot_x(Vec3 p, float a) {
    return V3(p.x, cosf(a) * p.y - sinf(a) * p.z, sinf(a) * p.y + cosf(a) * p.z);
}
typedef struct {const Mesh *source;Transform t;Color tint;} PokoPart;
typedef struct {PokoPart parts[16];unsigned count;bool enabled;} PokoParts;
static PokoPartSink poko_sink;
static void *poko_sink_user;
void hero_poko_part_sink(PokoPartSink sink,void *user){poko_sink=sink;poko_sink_user=user;}
typedef struct{const Mesh *source;Vec3 *positions;size_t count;Vec3 minimum,maximum;} PokoSupportAsset;
static PokoSupportAsset support_assets[32];
static void poko_support_release(void){
    for(unsigned i=0;i<32;i++){free(support_assets[i].positions);support_assets[i]=(PokoSupportAsset){0};}
}
static uint32_t position_hash(Vec3 p){
    uint32_t w[3];memcpy(w,&p,sizeof p);
    return (w[0]*UINT32_C(0x9e3779b1))^(w[1]*UINT32_C(0x85ebca6b))^(w[2]*UINT32_C(0xc2b2ae35));
}
static const PokoSupportAsset *poko_support_asset(const Mesh *source){
    PokoSupportAsset *a=NULL;
    for(unsigned i=0;i<32;i++){
        if(support_assets[i].source==source)return support_assets+i;
        if(!support_assets[i].source&&!a)a=support_assets+i;
    }
    if(!a||!source->count)return NULL;
    size_t cap=64;while(cap<source->count*2)cap*=2;
    uint32_t *slots=calloc(cap,sizeof *slots);Vec3 *positions=malloc(source->count*sizeof *positions);
    if(!slots||!positions){free(slots);free(positions);return NULL;}
    size_t count=0;Vec3 lo=source->v[0].position,hi=lo;
    for(size_t i=0;i<source->count;i++){
        Vec3 p=source->v[i].position;unsigned k=position_hash(p)&(cap-1);
        while(slots[k]&&memcmp(positions+slots[k]-1,&p,sizeof p))k=(k+1)&(cap-1);
        if(!slots[k]){positions[count]=p;slots[k]=(uint32_t)++count;
            lo=V3(fminf(lo.x,p.x),fminf(lo.y,p.y),fminf(lo.z,p.z));hi=V3(fmaxf(hi.x,p.x),fmaxf(hi.y,p.y),fmaxf(hi.z,p.z));}
    }free(slots);*a=(PokoSupportAsset){source,positions,count,lo,hi};return a;
}
static void poko_raw_part(Mesh *m,PokoParts *parts,const Mesh *source,Transform t,Color tint){
    if(parts->enabled&&parts->count<16){parts->parts[parts->count++]=(PokoPart){source,t,tint};return;}
    mesh_append_pose(m,source,t,tint);
}
static void poko_instance(Mesh *m,PokoParts *parts,const Mesh *src,ModelRoot root,Vec3 p,Vec3 scale,float pitch,float yaw,float roll,Color tint){
    Quat q=qmul(quat_axis(V3(0,1,0),root.yaw+yaw),qmul(quat_axis(V3(1,0,0),pitch),quat_axis(V3(0,0,1),roll)));
    poko_raw_part(m,parts,src,(Transform){model_point(root,p),vmul(scale,root.scale),q},tint);
}
static void instance(Mesh *m, const Mesh *src, ModelRoot root, Vec3 p, Vec3 scale, float pitch,
                     float yaw, float roll, Color tint) {
    Quat q = qmul(quat_axis(V3(0, 1, 0), root.yaw + yaw),
                  qmul(quat_axis(V3(1, 0, 0), pitch), quat_axis(V3(0, 0, 1), roll)));
    mesh_append_pose(m, src, (Transform){model_point(root, p), vmul(scale, root.scale), q}, tint);
}
static void source_equipment_part(Mesh *m,ModelRoot r,Vec3 parent,Quat pq,const char *mesh,Vec3 offset,Vec3 scale,Quat local,Color tint,const char *surface,float emission){
    const Mesh *src=leaf_unit_mesh_cached(mesh);if(!src)return;
    size_t first=m->count;
    mesh_append_pose(m,src,(Transform){model_point(r,vadd(parent,qapply(pq,offset))),vmul(scale,r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),qmul(pq,local))},tint);
    if(surface){const LeafSurface *preset=leaf_surface_preset(!strcmp(surface,"timber")?"wood":surface);if(preset){LeafSurface material=*preset;material.emission=emission;mesh_surface_range(m,first,&material,false);}}
}
static void bone(Mesh *m, ModelRoot r, Vec3 a, Vec3 b, float ra, float rb, Color c) {
    Vec3 p[4] = {model_point(r, a), model_point(r, vlerp(a, b, .25f)),
                 model_point(r, vlerp(a, b, .75f)), model_point(r, b)};
    float rad[4] = {ra * r.scale, (ra * .8f + rb * .2f) * r.scale * 1.16f,
                    (ra * .2f + rb * .8f) * r.scale, rb * r.scale};
    mesh_sweep(m, p, rad, 4, 12, c);
}
/* One skin surface from hip to ankle: a round kneecap never turns into
   two visible open-ended cylinders when the IK bends it sharply. */
static void poko_leg(Mesh *m, ModelRoot root, Vec3 hip, Vec3 knee, Vec3 foot,
                     float thigh, float shank) {
    /* Round the knee corner by a short quadratic joint fillet. Fixed
       endpoints keep the skin attached to the same hip, ankle and paw. */
    Vec3 before=vlerp(hip,knee,.70f), after=vlerp(knee,foot,.30f);
    Vec3 p[11];
    p[0]=hip; p[1]=vlerp(hip,before,.40f); p[2]=vlerp(hip,before,.75f);
    for(int i=0;i<5;i++) {
        float t=(float)i/4;
        p[3+i]=vlerp(vlerp(before,knee,t),vlerp(knee,after,t),t);
    }
    p[8]=vlerp(after,foot,.40f);p[9]=vlerp(after,foot,.75f);p[10]=foot;
    float radii[11]={thigh,1.08f*thigh,lerpf(thigh,shank,.60f),
        lerpf(thigh,shank,.83f),shank,shank,shank,lerpf(shank,.052f,.26f),
        lerpf(shank,.052f,.51f),lerpf(shank,.052f,.80f),.052f};
    for(int i=0;i<11;i++) {p[i]=model_point(root,p[i]);radii[i]*=root.scale;}
    size_t first=m->count;
    mesh_sweep(m,p,radii,11,18,dark);
    const LeafSurface coat={.name="tanuki-limb",.roughness=1,.smooth=.25f,.pattern=SURFACE_NONE};
    mesh_surface_range(m,first,&coat,false);
    mesh_storybook_coat(m,first,.75f);
}
static Vec3 rotate_roll(Vec3 p, float a) {
    return V3(cosf(a)*p.x-sinf(a)*p.y,sinf(a)*p.x+cosf(a)*p.y,p.z);
}
static Vec3 attached(Vec3 p, Vec3 joint, float pitch, float roll) {
    return vadd(joint,rot_x(rotate_roll(p,roll),pitch));
}
static Vec3 pivot(Vec3 p, Vec3 hips, float pitch) {
    return vadd(hips, rot_x(p, pitch));
}
static void headwear(Mesh *m, ModelRoot r, Vec3 head, float shape, float time, float cast,
                     uint8_t head_item, float glide,const PokoPose *motion_pose) {
    if (head_item == 1)
        instance(m, &kasa, r, vadd(head, V3(0, .178f, 0)), V3(.40f, .40f, .40f), .09f, 0, .09f,
                 RGB(1, 1, 1));
    else if (head_item == 2) {
        Vec3 p[31];
        float radii[31];
        for (int i = 0; i < 31; i++) {
            float a = LEAF_TAU * i / 30;
            p[i] = model_point(r, vadd(head, V3(.265f * sinf(a), .115f, .23f * cosf(a) * shape)));
            radii[i] = .032f * r.scale;
        }
        mesh_sweep(m, p, radii, 31, 7, RGB(.94f, .90f, .79f));
        model_ellipsoid(m, r, vadd(head, V3(0, .116f, .263f * shape)), V3(.034f, .033f, .009f), 14,
                        red);
        model_bone(m, r, vadd(head, V3(.07f, .10f, -.23f)), vadd(head, V3(.18f, .05f, -.34f)),
                   .025f, .014f, RGB(.94f, .90f, .79f));
    } else if (head_item == 3) {
        instance(m, &fox_mask, r, vadd(head, V3(.22f, .14f, .056f)), V3(.29f, .29f, .29f), -.15f,
                 .85f, -.45f, RGB(1, 1, 1));
    }
    if ((head_item == 0 || head_item == 1) && glide<.001f) {
        float elevation=motion_pose?motion_pose->leaf_lift:0;
        float twirl=motion_pose?motion_pose->leaf_spin:.16f*sinf(time*2);
        Vec3 leaf_pos=vadd(head,V3(0,(head_item==1?.355f:.266f)+elevation,-.02f));
        ModelRoot item={model_point(r,leaf_pos),r.yaw+1.18f+twirl,r.scale};
        size_t first=m->count;
        mesh_leaf(m, item, .46f, .16f, .055f, shade(leaf, 1 + cast * .12f));
        /* Tilt the leaf cap toward the front, retaining its curved blade
           and veins so it reads as a leaf, not a line at eye level. */
        float tilt=.347f+(motion_pose?motion_pose->leaf_tilt:0),sl=sinf(tilt),cl=cosf(tilt);
        for(size_t k=first;k<m->count;k++) {
            Vertex *v=&m->v[k];
            Vec3 p=rotate_y(vsub(v->position,item.origin),-r.yaw);
            Vec3 n=rotate_y(v->normal,-r.yaw);
            v->position=vadd(item.origin,rotate_y(V3(p.x,p.y*cl-p.z*sl,p.y*sl+p.z*cl),r.yaw));
            v->normal=rotate_y(V3(n.x,n.y*cl-n.z*sl,n.y*sl+n.z*cl),r.yaw);
        }
        LeafSurface leaf_mat=*leaf_surface_preset("leaf");
        leaf_mat.emission=motion_pose?.25f+.60f*motion_pose->glow:.34f;
        mesh_surface_range(m,first,&leaf_mat,false);
        model_bone(m, r, vadd(leaf_pos, V3(0, -.055f-elevation, 0)), leaf_pos, .016f, .010f,
                   shade(leaf, .64f));
    }
}
static LEAF_PAINT(scarf_paint) {
    (void)p;
    (void)normal;
    (void)v;
    (void)user;
    return color_mix(red, gold, .75f * smoothstep(.96f, 1, cosf(2 * LEAF_TAU * u)));
}
static void neckwear(Mesh *m, ModelRoot r, Vec3 neck, float time, uint8_t item) {
    if (item == 1) {
        model_ellipsoid(m, r, neck, V3(.245f, .072f, .21f), 20, red);
        Vec3 cloth[12], radius[12];
        for (int i = 0; i < 12; i++) {
            float t = i / 11.f;
            cloth[i] = model_point(
                r, vadd(neck, V3(.15f + .08f * t, -.018f - .11f * t, -.15f - .32f * t)));
            cloth[i].y += r.scale * .066f * sinf(time * 7 - t * 3) * t;
            radius[i] = vmul(V3(.062f * (1 - .46f * t), .023f, 0), r.scale);
        }
        mesh_sweep_painted(m, cloth, radius, 12, 8, scarf_paint, NULL);
        for (int i = -1; i <= 1; i += 2) {
            Vec3 c = model_point(r, vadd(neck, V3(0, i * .039f, 0)));
            mesh_ring(m, c, .190f * r.scale, .014f * r.scale, 24, gold);
        }
    } else if (item == 2) {
        mesh_ring(m, model_point(r, neck), .196f * r.scale, .012f * r.scale, 24, red);
        Vec3 bell = vadd(neck, V3(.016f * sinf(time * 4), -.06f, .216f));
        model_ellipsoid(m, r, bell, V3(.063f, .061f, .058f), 18, gold);
        model_bone(m, r, vadd(bell, V3(0, -.043f, .044f)), vadd(bell, V3(0, -.043f, -.044f)), .014f,
                   .014f, ink);
    }
}
static void hipwear(Mesh *m, ModelRoot r, Vec3 center, float time, float gait, uint8_t item) {
    center.x += .025f * sinf(time * 6) * gait;
    center.y += .03f * sinf(time * 6) * gait;
    if (item == 0) {
        model_ellipsoid(m, r, center, V3(.127f, .15f, .115f), 20, RGB(.86f, .62f, .24f));
        model_ellipsoid(m, r, vadd(center, V3(0, .14f, 0)), V3(.080f, .085f, .075f), 16, gold);
        model_bone(m, r, vadd(center, V3(0, .192f, 0)), vadd(center, V3(0, .244f, 0)), .037f, .031f,
                   dark);
    } else if (item == 1) {
        const float radius = .092f * r.scale;
        Vec3 a = vadd(center, V3(0, -.094f, 0)), b = vadd(center, V3(0, .094f, 0));
        model_bone(m, r, a, b, .084f, .084f, RGB(.99f, .72f, .36f));
        for (int i = 0; i < 7; i++) {
            Vec3 p = model_point(r, vlerp(a, b, i / 6.f));
            mesh_ring(m, p, radius, .012f * r.scale, 16,
                      i == 0 || i == 6 ? dark : RGB(.78f, .38f, .15f));
        }
        model_bone(m, r, b, vadd(b, V3(.033f, .10f, 0)), .013f, .011f, red);
    }
}
/* Distance-normalized four-paw gait; contacts are held in world coordinates
   until their stance ends or the limb can no longer reach its anchor.
   The state is rendering-only and never changes physics or save data. */
static float paw_floor(const Terrain *terrain,Vec3 p,Vec3 root) {
    float ground=terrain_height(terrain,root.x,root.z);
    /* Indoor decks, stairs and wading stand above the terrain mesh. */
    float floor=terrain_height(terrain,p.x,p.z);
    if(root.y-ground>.20f) floor=fmaxf(floor,root.y);
    return floor;
}
static Vec3 paw_on_ground(const Terrain *terrain,Vec3 p,Vec3 root,float scale,float lift) {
    float y=paw_floor(terrain,p,root);
    const Vec3 offsets[]={V3(.075f,0,0),V3(-.075f,0,0),V3(0,0,.095f),V3(0,0,-.095f)};
    for(int j=0;j<4;j++)
        y=fmaxf(y,paw_floor(terrain,vadd(p,vmul(offsets[j],scale)),root));
    p.y=y+(.065f+lift)*scale;
    return p;
}
void poko_contacts_step(PokoContacts *rig,const Terrain *terrain,ModelRoot root,
                        Vec3 velocity,bool grounded,bool free_walk,float dt) {
    float distance=rig->ready?xzdist(root.origin,rig->last_root):0;
    bool reset=!rig->ready||distance>1.2f||!rig->grounded||
               fabsf(remainderf(root.yaw-rig->last_yaw,LEAF_TAU))>1.1f;
    if(reset) { rig->ready=false; rig->phase=0; rig->turn=rig->lean=0; }
    float speed=hypotf(velocity.x,velocity.z)/5.f;
    float ease=1-expf(-9*fmaxf(0,dt));
    float turn=reset?0:clampf(remainderf(root.yaw-rig->last_yaw,LEAF_TAU)/fmaxf(dt,.001f)*.18f,-1,1);
    float lean=reset?0:clampf((speed-rig->last_speed)/fmaxf(dt,.001f)*.28f,-1,1);
    rig->turn=lerpf(rig->turn,turn,ease);rig->lean=lerpf(rig->lean,lean,ease);rig->last_speed=speed;
    float run=clampf((speed-.85f)/.8f,0,1);
    float cycle=lerpf(1.02f,1.68f,run)*root.scale,duty=lerpf(.36f,.22f,run);
    rig->phase=fmodf(rig->phase+distance/cycle,1.f);
    bool walking=grounded&&free_walk&&speed>.08f;
    Vec3 forward=speed>.08f?vunit(V3(velocity.x,0,velocity.z)):V3(sinf(root.yaw),0,cosf(root.yaw));
    float span=.5f*cycle*duty;
    for(int front=0;front<2;front++)for(int side=-1;side<=1;side+=2) {
        int i=2*front+(side>0);
        PawContact old=rig->feet[i],new_contact={0};
        Vec3 neutral=model_point(root,V3(side*(front?.22f:.20f),0,front?.411f:-.112f));
        neutral=paw_on_ground(terrain,neutral,root.origin,root.scale,0);
        Vec3 lead=paw_on_ground(terrain,vadd(neutral,vmul(forward,span)),root.origin,root.scale,0);
        float offset=front?(side>0?0:lerpf(.5f,.14f,run)):(side>0?.5f:lerpf(0,.64f,run));
        LeafContactPhase contact=leaf_contact_phase(rig->phase+offset,duty);
        bool stance=contact.stance;
        if(!walking) {
            new_contact.point=paw_on_ground(terrain,rig->ready&&grounded?
                vlerp(old.point,neutral,1-expf(-24*dt)):neutral,root.origin,root.scale,0);
        } else if(stance) {
            if(rig->ready&&old.stance&&xzdist(old.point,neutral)<.25f*root.scale)
                new_contact.point=old.point;
            else new_contact.point=rig->ready&&xzdist(old.point,lead)<.15f*root.scale?
                paw_on_ground(terrain,old.point,root.origin,root.scale,0):lead;
        } else {
            float swing=contact.progress, eased=swing*swing*(3-2*swing);
            Vec3 from=rig->ready?(old.stance?old.point:old.origin):vsub(neutral,vmul(forward,span));
            new_contact.point=paw_on_ground(terrain,vlerp(from,lead,eased),root.origin,root.scale,
                                            lerpf(.105f,.17f,run)*sinf(LEAF_PI*swing));
        }
        new_contact.stance=walking&&stance;
        new_contact.origin=(!walking||stance||!rig->ready)?new_contact.point:
                           old.stance?old.point:old.origin;
        rig->feet[i]=new_contact;
    }
    rig->ready=true;rig->terrain=terrain;rig->grounded=grounded;rig->last_root=root.origin;rig->last_yaw=root.yaw;
}
void poko_contacts_step_source(PokoContacts *rig,const Terrain *terrain,SourcePokoBody old,SourcePokoBody next,
                               float time,float dt,bool waterwalk,bool free_walk){
    if(!rig->ready)rig->source=(SourcePokoContacts){0};
    poko_source_contact_update(&rig->source,old,next,terrain_height,terrain,time,dt,waterwalk,free_walk);
    /* Source order FL FR BL BR maps to native storage BR BL FR FL. */
    for(unsigned k=0;k<4;k++){
        SourcePokoFoot f=rig->source.feet[k];
        rig->feet[3-k]=(PawContact){f.point,f.origin,f.stance};
    }
    rig->phase=rig->source.phase;rig->turn=rig->source.turn;rig->lean=rig->source.lean;
    rig->ready=rig->source.ready;rig->grounded=next.grounded;
    rig->last_root=next.pos;rig->last_yaw=next.yaw;rig->last_speed=hypotf(next.vel.x,next.vel.z)/7.f;
    rig->terrain=terrain;
}
static Vec3 paw_local(ModelRoot root,Vec3 p) {
    return vmul(rotate_y(vsub(p,root.origin),-root.yaw),1/root.scale);
}

/* Referenced handheld rig: 38 cm upper/lower rollers, five warp strings,
   cloth and shuttle. Attached to the character torso, never a floor prop. */
static void carried_loom(Mesh *m,ModelRoot actor,Vec3 anchor) {
    ModelRoot r={model_point(actor,anchor),actor.yaw-LEAF_PI*.5f,actor.scale};
    Mesh *mesh=m;ModelRoot root=r;
    Color timber=RGB(.53f,.29f,.14f),light=RGB(.69f,.40f,.22f),silk=RGB(.44f,.27f,.60f),bone=RGB(.95f,.86f,.68f);
    for(int side=-1;side<=1;side+=2) {
        PART_BOX(V3(side*.18f,0,0),V3(.018f,.126f,.027f),timber);
        model_bone(m,r,V3(-.19f,side*.112f,0),V3(.19f,side*.112f,0),.025f,.025f,light);
    }
    for(int i=-2;i<=2;++i)PART_BOX(V3(i*.065f,0,.021f),V3(.005f,.106f,.004f),bone);
    PART_BOX(V3(0,-.065f,.027f),V3(.166f,.047f,.009f),silk);
    model_ellipsoid(m,r,V3(0,.025f,.032f),V3(.073f,.018f,.016f),12,RGB(.72f,.45f,.24f));
    PART_BOX(V3(0,.087f,-.028f),V3(.21f,.027f,.008f),RGB(.42f,.16f,.17f));
}
void model_poko_motion(Mesh *m, ModelRoot r, float time, float gait,float cast,float strike,
                         float roll,bool talking,const uint8_t outfit[3],float rest,float hurt,HeroMotion motion) {
    size_t first=m->count;
    if(hero_economy&&!hero_economy_ready){
        hero_economy_ready=true;for(int i=0;i<5;i++)leaf_mesh_reduce_relative(poko_face_lite+i,.045f,economy_face+i);
        leaf_mesh_reduce_relative(&poko_body,.065f,&economy_body);
        leaf_mesh_reduce_relative(&poko_ear,.07f,&economy_ear);leaf_mesh_reduce_relative(&poko_paw,.07f,&economy_paw);
    }
    PokoParts parts={.enabled=poko_sink&&!motion.dodging};
    float air=clampf(motion.air,0,1), glide=clampf(motion.glide,0,1);
    float rise=smoothstep(-2,6,motion.vertical_speed);
    float land=clampf(motion.landing,0,1);
    float p=clampf(motion.slash_progress,0,1);
    float wind=smoothstep(0,.24f,p), hit=smoothstep(.24f,.38f,p), rec=smoothstep(.60f,1,p);
    float out=hit*(1-rec);
    float drum=0,tap=0;
    const PokoContacts *contacts=motion.contacts;
    float phase=contacts&&contacts->ready?contacts->phase*LEAF_TAU:time*7.5f;
    PokoPoseInput input={.time=time,.stride=motion.has_stride?motion.stride:phase*3.2f/LEAF_TAU,
        .speed=motion.has_stride?motion.speed:gait,.air=air,.vy=motion.vertical_speed,.swim=motion.swim,
        .landing=land,.rest=rest*(1-fmaxf(air,land)),.glide=glide,.cast=cast,
        .contact_gait=contacts&&contacts->ready&&contacts->grounded,
        .contact_phase=contacts?contacts->phase:0,.turn=contacts?contacts->turn:0,
        .lean=contacts?contacts->lean:0,.talking=talking,.talk_age=motion.talk_age};
    if(motion.drumming) {
        p=clampf(motion.drum_progress,0,1);
        input.action=POSE_DRUM;input.progress=p;
        drum=leaf_motion_window(p,0,.22f,.86f,1);
        tap=leaf_motion_window(p,.20f,.26f,.56f,.62f);
        strike=0;
    } else if(motion.combo) {
        input.action=POSE_CLAW;input.progress=p;input.combo=motion.combo;
        strike=out;
    }
    if(motion.dodging) {
        input.action=POSE_ROLL;input.progress=motion.dodge_progress;
    } else if(!input.action&&hurt>.001f) {
        input.action=POSE_HURT;input.progress=1-clampf(hurt,0,1);
    }
    gait*=1-air;
    rest=clampf(input.rest,0,1)*(1-fmaxf(gait,fmaxf(cast,fmaxf(strike,roll))));
    hurt=clampf(hurt,0,1);rest*=1-hurt;input.rest=rest;
    PokoPose pose=motion.scripted_pose?*motion.scripted_pose:poko_pose(input);
    static const uint8_t standard[] = {0, 0, 0};
    if(!outfit)outfit=standard;
    if(!ready&&!hero_models_init())return;
    float spin=pose.spin;
    if(motion.combo&&!motion.source_rig)r.yaw+=pose.twist;
    if(motion.dodging)roll=pose.curl;
    float lift=fmaxf(cast*.85f,strike*.68f);
    float pitch=pose.pitch, sway=pose.roll;
    if(!input.action && strike>.001f)pitch-=.57f*strike; /* legacy model preview */
    float bob=pose.bob;
    /* Root support compensates for the smaller C rig when it curls. */
    if(motion.dodging&&!motion.source_rig)bob-=.24f*pose.curl;
    float planting=contacts&&contacts->ready&&contacts->grounded&&
        xzdist(contacts->last_root,r.origin)<.7f&&!motion.dodging&&motion.combo!=3?
        (1-air)*(1-motion.swim)*(1-.55f*hurt):0;
    /* Lower the body as a connected pose when planted legs would overreach.
       Staggered roots and upslope paws retain the same original bone lengths. */
    if(planting>.01f&&!motion.source_rig) {
        float settle=0;
        for(int front=0;front<2;front++) for(int side=-1;side<=1;side+=2) {
            if(front&&(cast>.1f||strike>.1f||drum>.1f||talking)) continue;
            int i=2*front+(side>0);
            Vec3 goal=paw_local(r,contacts->feet[i].point);
            Vec3 nominal=V3(side*(front?.21f:.20f),front?.385f:.445f,front?.4f:-.04f);
            float dx=xzdist(nominal,goal),len=front?.32f:.39f;
            float reach=sqrtf(fmaxf(.012f,len*len-dx*dx));
            settle=fmaxf(settle,nominal.y+bob-goal.y-reach);
        }
        bob-=clampf(settle,0,.15f)*planting;
    }
    float lunge=pose.lunge+(!input.action?.08f*strike:0);
    Vec3 hips=V3(0,.505f+bob-.15f*roll,lunge);
    Vec3 torso=attached(V3(0,.07f,.24f),hips,pitch*.35f,sway*.50f);
    Vec3 trunk=attached(V3(0,.020f,.135f+.018f*pose.belly),hips,pitch*.47f,sway*.30f);
    Vec3 head=attached(V3(0,.195f,.337f),torso,pitch,sway);
    Quat source_hip_q=source_euler(.35f*pitch+spin,pose.twist,.5f*sway);
    Quat source_torso_q=qmul(source_hip_q,source_euler(.65f*pitch,0,.5f*sway));
    Quat source_body_q=qmul(source_hip_q,source_euler(.47f*pitch,0,.30f*sway));
    Quat source_head_q=qmul(source_torso_q,source_euler(pose.head_pitch,pose.head_yaw,pose.head_roll));
    if(motion.source_rig){
        hips=V3(0,.52f+pose.bob,pose.lunge);
        torso=vadd(hips,qapply(source_hip_q,V3(0,.07f,.24f)));
        trunk=vadd(vadd(hips,qapply(source_hip_q,V3(0,.035f,.10f))),qapply(source_body_q,V3(0,-.015f,.035f+.018f*pose.belly)));
        head=vadd(torso,qapply(source_torso_q,V3(0,.195f,.337f)));
    }
    float squash=clampf(pose.squash,.7f,1.3f);
    Vec3 body_scale=V3(.363f/sqrtf(squash),.392f*squash*(.79f+.21f*pose.belly),.525f/sqrtf(squash));
    if(motion.source_rig)poko_raw_part(m,&parts,eco(&poko_body,&economy_body),(Transform){model_point(r,trunk),vmul(body_scale,r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),source_body_q)},RGB(1,1,1));
    else poko_instance(m,&parts,eco(&poko_body,&economy_body),r,trunk,body_scale,pitch*.47f,0,sway*.30f,RGB(1,1,1));
    float blink=pose.blink;
    bool mouth=(talking && fmodf(time,.24f)<.16f)||pose.mouth>.24f;
    int state=(blink>=.72f)?(mouth?4:2):mouth?3:blink>=.30f?1:0;
    float head_pitch=pose.head_pitch+pitch*.29f, head_roll=pose.head_roll+sway*.42f;
    float head_yaw=pose.head_yaw;
    const Mesh *face=motion.high_detail?&poko_face[state]:eco(&poko_face_lite[state],&economy_face[state]);
    if(motion.source_rig)poko_raw_part(m,&parts,face,(Transform){model_point(r,head),V3(r.scale,r.scale,r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),source_head_q)},RGB(1,1,1));
    else poko_instance(m,&parts,face,r,head,V3(1,1,1),head_pitch,head_yaw,head_roll,RGB(1,1,1));
    for(int i=-1;i<=1;i+=2) {
        Vec3 ear=attached(rotate_y(V3(i*.188f,.199f,-.035f),head_yaw),head,head_pitch,head_roll);
        float flick=i>0?pose.ear_l:pose.ear_r;
        if(motion.source_rig){
            Vec3 pos=vadd(head,qapply(source_head_q,V3(i*.188f,.199f,-.035f)));
            Quat q=qmul(source_head_q,source_euler(-.7f*pose.ear_back,0,-i*(.35f+.5f*flick)));
            poko_raw_part(m,&parts,eco(&poko_ear,&economy_ear),(Transform){model_point(r,pos),vmul(V3(.089f,.103f,.085f),r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),q)},RGB(1,1,1));
        }else poko_instance(m,&parts,eco(&poko_ear,&economy_ear),r,ear,V3(.089f,.103f,.085f),head_pitch-.26f*pose.ear_back-.24f*lift,head_yaw,head_roll-i*(.35f+flick*.42f),RGB(1,1,1));
    }
    if(motion.source_rig){
        /* Source always carries the magic leaf, including with a cosmetic
           hat; its independent pivot follows the head during all actions. */
        Vec3 hinge=vadd(head,qapply(source_head_q,V3(0,.255f+(outfit[0]==1?.21f:0)+pose.leaf_lift,-.02f)));
        Quat q=qmul(source_head_q,source_euler(pose.leaf_tilt,.5f+pose.leaf_spin,.18f));
        Quat identity={0,0,0,1};float size=pose.leaf_size;
        source_equipment_part(m,r,hinge,q,"leaf",V3(0,0,0),V3(.21f*size,.20f,.27f*size),identity,RGB(.35f,.78f,.38f),"leaf",.20f);
        source_equipment_part(m,r,hinge,q,"leaf",V3(0,.012f,0),V3(.20f*size,.20f,.25f*size),identity,RGB(.55f,1,.55f),"leaf",.3f+2.2f*pose.glow);
        source_equipment_part(m,r,hinge,q,"capsule-6.5",V3(-.19f*size,0,0),V3(.011f,.0165f*size,.011f),source_euler(0,0,LEAF_PI*.5f),RGB(.25f,.55f,.28f),"leaf",0);
        if(outfit[0]==1)poko_raw_part(m,&parts,&kasa,(Transform){model_point(r,vadd(head,qapply(source_head_q,V3(0,.19f,-.02f)))),vmul(V3(.36f,.36f,.36f),r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),qmul(source_head_q,source_euler(-.08f,0,0)))},RGB(1,1,1));
        else if(outfit[0]==3)poko_raw_part(m,&parts,&fox_mask,(Transform){model_point(r,vadd(head,qapply(source_head_q,V3(-.255f,.16f,.07f)))),vmul(V3(.27f,.27f,.27f),r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),qmul(source_head_q,source_euler(.15f,-1.35f,.25f)))},RGB(1,1,1));
        else if(outfit[0]==2){
            source_equipment_part(m,r,head,source_head_q,"torus",V3(0,.105f,.01f),V3(.275f,.15f,.255f),source_euler(-.12f,0,0),RGB(.96f,.95f,.9f),"cloth",0);
            source_equipment_part(m,r,head,source_head_q,"sphere",V3(0,.125f,.262f),V3(.04f,.04f,.012f),identity,red,"lacquer",0);
            source_equipment_part(m,r,head,source_head_q,"egg",V3(0,.10f,-.245f),V3(.04f,.04f,.035f),identity,RGB(.96f,.95f,.9f),"cloth",0);
            for(int i=-1;i<=1;i+=2)source_equipment_part(m,r,head,source_head_q,"capsule-6.5",V3(i*.035f,.07f,-.285f),V3(.012f,.06f,.007f),source_euler(.5f+.2f*sinf(3*time),0,i*.2f),RGB(.96f,.95f,.9f),"cloth",0);
        }
    }else headwear(m,r,head,1,time,cast,outfit[0],glide,&pose);
    if(glide>.01f&&!motion.source_rig) {
        Vec3 pos=attached(V3(0,(outfit[0]==1?.355f:.266f)+.62f*glide,-.02f),head,0,0);
        ModelRoot leaf_root={model_point(r,pos),r.yaw+pose.leaf_spin,r.scale};
        mesh_leaf(m,leaf_root,.34f*pose.leaf_size,.098f*pose.leaf_size,
                  .04f+.04f*glide,shade(leaf,1.12f));
        model_bone(m,r,vadd(pos,V3(0,-.055f-.62f*glide,0)),pos,.016f,.010f,shade(leaf,.64f));
    }
    if(motion.source_rig){
        Vec3 local[4]={0};float weights[4]={0};PokoLegSolution legs[4];
        if(planting>.001f&&contacts){
            /* source order FL FR BL BR -> native order BR BL FR FL */
            const int map[4]={3,2,1,0};
            float ground=(1-air)*(input.action==POSE_ROLL||motion.combo==3?0:input.action==POSE_HURT?.45f:input.action==POSE_CLAW?.75f:1);
            for(int i=0;i<4;i++){
                local[i]=paw_local(r,contacts->feet[map[i]].point);
                weights[i]=ground*(i<2?(1-cast)*(1-pose.hand_contact)*(motion.combo||motion.drumming||talking?0:1):1);
            }
        }
        poko_source_leg_solutions(pose,local,weights,legs);
        for(int i=0;i<4;i++){
            PokoLegSolution j=legs[i];bool front=i<2;
            poko_leg(m,r,j.hip,j.knee,j.ankle,front?.083f:.090f,front?.068f:.072f);
            Quat q=source_euler(j.pitch,j.yaw,j.roll);
            Vec3 paw=vadd(j.ankle,qapply(q,V3(0,-.010f,.040f)));
            poko_raw_part(m,&parts,eco(&poko_paw,&economy_paw),(Transform){model_point(r,paw),vmul(V3(.076f,.086f,.055f),r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),qmul(q,quat_axis(V3(1,0,0),LEAF_PI*.5f)))},RGB(1,1,1));
            if(motion.strike_contact&&((motion.combo==1&&i==1)||(motion.combo==2&&i==0)))*motion.strike_contact=model_point(r,paw);
        }
    }else for (int front=0;front<2;front++) {
        for (int side=-1;side<=1;side+=2) {
            float a = phase+(side*(front?1:-1)>0?0:LEAF_PI);
            float hip_angle=front?(side>0?pose.hip_fl:pose.hip_fr):(side>0?pose.hip_bl:pose.hip_br);
            float knee_angle=front?(side>0?pose.knee_fl:pose.knee_fr):(side>0?pose.knee_bl:pose.knee_br);
            float step=sinf(a)*.145f*gait,up=fmaxf(0,cosf(a))*.085f*gait;
            if(!input.action&&!cast&&!air&&!rest){
                step=sinf(hip_angle)*.29f;up=.105f*knee_angle;
            }
            /* Original front chain is .20+.12, rear .25+.14.
               Use the torso parent for the front hips, rather than
               exaggerating a long leg bent at a right angle. */
            Vec3 hip=front?attached(V3(side*.21f,-.19f,.16f),torso,pitch,sway):
                           attached(V3(side*.20f,-.06f,-.04f),hips,pitch,sway);
            Vec3 foot=V3(side*.22f,.066f+up+.095f*roll,front?.411f+step:-.112f+step);
            if(rest>.001f) {
                Vec3 settled=front?V3(side*.22f,.066f,.45f):V3(side*.24f,.066f,.04f);
                foot=vlerp(foot,settled,rest);
            }
            if(air>.001f) {
                Vec3 relative=V3(side*lerpf(.23f,.31f,glide),
                    front?lerpf(-.22f,-.03f,rise):lerpf(-.31f,-.13f,rise),
                    front?lerpf(.17f,.28f,rise):lerpf(-.12f,-.28f,rise));
                if(glide>.001f) relative=vlerp(relative,V3(side*.31f,-.05f,front?.16f:-.22f),glide);
                foot=vlerp(foot,vadd(hip,relative),air);
            }
            bool attacking_side=motion.combo==3||(motion.combo==2?side>0:side<0);
            float gesture = front ? fmaxf(cast*.85f,strike*(attacking_side?1:.40f)) : 0;
            if(front && drum>.001f) {
                float alternate=side>0?pose.hand_tap_l:pose.hand_tap_r;
                Vec3 target=attached(V3(side*.18f,-.04f+.065f*tap*alternate,.41f+.045f*tap*(1-alternate)),trunk,pitch*.47f,sway*.30f);
                foot=vlerp(foot,target,drum);
                gesture=fmaxf(gesture,drum);
            }
            if (gesture > .01f && drum<.001f) {
                /* The claw reaches across the centerline while the other
                   forepaw recoils; the windup draws the striking paw back. */
                float inward=.24f*(side>0?pose.paw_in_l:pose.paw_in_r);
                Vec3 target = attached(V3(side*(.20f-inward),.17f,.65f+strike*.22f),hips,pitch,sway);
                foot = vlerp(foot,target,gesture);
            }
            if(front&&motion.combo&&motion.combo<3&&attacking_side)
                foot.z-=.12f*wind*(1-hit);
            if(motion.dodging) {
                Vec3 tucked=vadd(hip,V3(side*.035f,-.19f+roll*.09f,front?.08f:.09f));
                foot=vlerp(foot,tucked,roll);
            }
            if(planting>.01f) {
                float weight=planting*(front?(1-gesture)*(talking?0:1):1);
                if(front&&(motion.combo||motion.drumming)) weight=0;
                Vec3 goal=paw_local(r,contacts->feet[2*front+(side>0)].point);
                foot=vlerp(foot,goal,weight);
            }
            float upper=front?.20f:.25f,lower=front?.12f:.14f;
            LeafTwoBone limb=leaf_solve_two_bone(hip,foot,vadd(hip,V3(0,-.08f,front?-.35f:.30f)),upper,lower);
            Vec3 knee=limb.knee;foot=limb.ankle;
            if(motion.strike_contact&&front&&motion.combo<3&&motion.combo&&attacking_side)
                *motion.strike_contact=model_point(r,vadd(foot,V3(0,-.008f,.036f)));
            float knee_radius = front?.068f:.072f;
            poko_leg(m,r,hip,knee,foot,front?.083f:.090f,knee_radius);
            poko_instance(m,&parts,eco(&poko_paw,&economy_paw),r,vadd(foot,V3(0,-.008f-.020f*(1-gesture)*(1-roll),.036f)),V3(.076f,.086f,.055f),
                     1.5708f*(1-.8f*gesture),0,sway*.15f,RGB(1,1,1));
        }
    }
    /* Original seven baked tail morphs. The hip joint's scale never
       leaks into the child; root rotation and curl are independent. */
    float tc=.85f*pose.tail_curl;
    int tail_index=poko_tail_pose_index(pose.tail_t,pose.tail_wag,tc);
    Vec3 tail_root=attached(V3(0,.10f,-.31f),hips,pitch*.35f,sway*.50f);
    Quat hip_q=qmul(quat_axis(V3(1,0,0),pitch*.35f),quat_axis(V3(0,0,1),sway*.50f));
    if(motion.source_rig){hip_q=source_hip_q;tail_root=vadd(hips,qapply(hip_q,V3(0,.10f,-.31f)));}
    Quat tail_q=qmul(hip_q,qmul(quat_axis(V3(0,1,0),pose.tail_wag*sinf(pose.tail_t)+tc),
                              quat_axis(V3(1,0,0),.82f*pose.tail_pitch)));
    poko_raw_part(m,&parts,&poko_tails[tail_index],(Transform){model_point(r,tail_root),
                     vmul(V3(1,1+.15f*tc,1-.18f*tc),r.scale),
                     qmul(quat_axis(V3(0,1,0),r.yaw),tail_q)},RGB(1,1,1));
    /* Scroll, roller ends and the two bindings share the source node. */
    Quat torso_q=qmul(hip_q,qmul(quat_axis(V3(1,0,0),pitch*.65f),quat_axis(V3(0,0,1),sway*.50f)));
    if(motion.source_rig)torso_q=source_torso_q;
    Vec3 local_scroll=V3(.265f,.29f+.01f*squash,-.08f),tu=V3(torso_q.x,torso_q.y,torso_q.z);
    Vec3 ts=vmul(vcross(tu,local_scroll),2);
    Vec3 scroll_a=vadd(torso,vadd(local_scroll,vadd(vmul(ts,torso_q.w),vcross(tu,ts))));
    Quat scroll_q=qmul(qmul(quat_axis(V3(0,1,0),r.yaw),torso_q),
                     qmul(quat_axis(V3(0,1,0),.18f),quat_axis(V3(0,0,1),1.36f)));
    Vec3 origin=model_point(r,scroll_a),axis=V3(scroll_q.x,scroll_q.y,scroll_q.z);
    Vec3 yvec=V3(0,1,0),cross=vmul(vcross(axis,yvec),2);
    Vec3 up=vadd(yvec,vadd(vmul(cross,scroll_q.w),vcross(axis,cross)));
    const Mesh *cylinder=leaf_unit_mesh_cached("cylinder"),*ball=leaf_unit_mesh_cached("sphere"),*ring=leaf_unit_mesh_cached("torus");
    size_t sc=m->count;
    if(cylinder)mesh_append_pose(m,cylinder,(Transform){origin,vmul(V3(.056f,.54f,.056f),r.scale),scroll_q},RGB(.95f,.88f,.70f));
    mesh_surface_range(m,sc,leaf_surface_preset("paper"),false);mesh_retain_color(m,sc,.7f);
    LeafSurface vermilion=*leaf_surface_preset("lacquer");
    vermilion.roughness=.22f;vermilion.specular=.8f;vermilion.reflection=.2f;
    for(int i=0;i<2;i++){
        sc=m->count;
        if(ball)mesh_append_pose(m,ball,(Transform){vadd(origin,vmul(up,i*.54f*r.scale)),vmul(V3(.068f,.029f,.068f),r.scale),scroll_q},RGB(.80f,.20f,.15f));
        mesh_surface_range(m,sc,&vermilion,false);mesh_retain_color(m,sc,.7f);
        sc=m->count;
        if(ring)mesh_append_pose(m,ring,(Transform){vadd(origin,vmul(up,(i?.424f:.116f)*r.scale)),vmul(V3(.051f,.032f,.051f),r.scale),scroll_q},RGB(.43f,.24f,.15f));
        mesh_surface_range(m,sc,leaf_surface_preset("silk"),false);
    }
    hipwear(m,r,attached(V3(.33f+pose.gourd*.10f,-.03f,-.08f),hips,pitch*.35f,sway),time,gait,outfit[2]);
    if(motion.portable_loom)carried_loom(m,r,attached(V3(-.375f,.17f,-.14f),torso,pitch*.35f,sway));
    neckwear(m, r, vadd(head, V3(0, -.22f, -.08f)), time, outfit[1]);
    if(motion.equipped[0]){
        Vec3 joint=vadd(torso,qapply(torso_q,V3(-.29f,.24f,-.04f)));
        Quat q=qmul(torso_q,source_euler(.12f,-.18f,-1.20f));
        Color c=brush_equipped(motion.equipped[0],false);Quat identity={0,0,0,1};
        source_equipment_part(m,r,joint,q,"cylinder",V3(0,0,0),V3(.029f,.46f,.029f),identity,c,"timber",0);
        source_equipment_part(m,r,joint,q,"cylinder",V3(0,.28f,0),V3(.04f,.08f,.04f),identity,gold,"gold",0);
        source_equipment_part(m,r,joint,q,"drop",V3(0,.47f,0),V3(.07f,.16f,.055f),identity,c,"gold",.48f);
    }
    if(motion.equipped[1]){
        Quat identity={0,0,0,1};
        source_equipment_part(m,r,torso,torso_q,"capsule-6.5",V3(-.11f,-.01f,.37f),V3(.012f,.085f,.012f),identity,red,"silk",0);
        source_equipment_part(m,r,torso,torso_q,"egg",V3(-.11f,-.10f,.39f),V3(.07f,.08f,.036f),identity,charm_equipped(motion.equipped[1]),"gold",.32f);
    }
    if(motion.equipped[2]){
        Quat identity={0,0,0,1};
        source_equipment_part(m,r,hips,hip_q,"egg",V3(-.30f,.02f,-.14f),V3(.12f,.13f,.17f),identity,wrap_equipped(motion.equipped[2],false),"cloth",0);
        source_equipment_part(m,r,hips,hip_q,"sphere",V3(-.40f,.05f,-.12f),V3(.04f,.035f,.04f),identity,gold,"gold",0);
    }
    if(motion.dodging && spin>0&&!motion.source_rig) {
        /* Rotate the complete assembled mesh around the body center, so
           clothing, paws, tail and normals participate in the somersault. */
        Vec3 center=model_point(r,V3(0,.52f,.05f));
        float min_y=1e6f;
        for(size_t i=first;i<m->count;i++) {
            Vertex *v=&m->v[i];
            Vec3 q=rotate_y(vsub(v->position,center),-r.yaw);
            v->position=vadd(center,rotate_y(rot_x(q,spin),r.yaw));
            v->normal=rotate_y(rot_x(rotate_y(v->normal,-r.yaw),spin),r.yaw);
            min_y=fminf(min_y,v->position.y);
        }
        float clearance=fmaxf(0,r.origin.y-min_y);
        for(size_t i=first;i<m->count;i++) m->v[i].position.y+=clearance;
    }
    if(contacts&&contacts->ready&&contacts->grounded&&contacts->terrain&&
       xzdist(contacts->last_root,r.origin)<.7f) {
        /* Shared support correction on the assembled mesh, rather than
           detaching an individual paw or scaling a bone. */
        float support=0;
        bool raised=r.origin.y-terrain_height(contacts->terrain,r.origin.x,r.origin.z)>.20f;
        /* The original terrain query depends only on x/z and the fixed root.
           Triangle-expanded meshes repeat these coordinates many times. */
        enum { FLOOR_CACHE=4096 };
        struct { uint32_t x,z;float y;bool valid; } samples[FLOOR_CACHE]={0};
        for(size_t i=first;i<m->count;i++) {
            Vec3 p=m->v[i].position;
            if(p.y>r.origin.y+.7f*r.scale) continue;
            uint32_t x,z;memcpy(&x,&p.x,4);memcpy(&z,&p.z,4);
            unsigned k=((x*UINT32_C(0x9e3779b1))^(z*UINT32_C(0x85ebca6b)))>>20;
            float y;
            if(samples[k].valid&&samples[k].x==x&&samples[k].z==z)y=samples[k].y;
            else{y=terrain_height(contacts->terrain,p.x,p.z);samples[k].x=x;samples[k].z=z;samples[k].y=y;samples[k].valid=true;}
            if(raised)y=fmaxf(y,r.origin.y);
            support=fmaxf(support,y-p.y);
        }
        /* Same support test on immutable rigid parts, using unique source positions.
           Matrix AABB minimum avoids transforming the whole head when above the cutoff. */
        for(unsigned i=0;i<parts.count;i++){
            const PokoPart *part=parts.parts+i;Mat4 t=transform_matrix(part->t);
            const PokoSupportAsset *asset=poko_support_asset(part->source);
            if(asset){
                float min_y=t.m[13]+fminf(t.m[1]*asset->minimum.x,t.m[1]*asset->maximum.x)
                  +fminf(t.m[5]*asset->minimum.y,t.m[5]*asset->maximum.y)+fminf(t.m[9]*asset->minimum.z,t.m[9]*asset->maximum.z);
                if(min_y>r.origin.y+.7f*r.scale)continue;
            }
            size_t count=asset?asset->count:part->source->count;
            for(size_t v=0;v<count;v++){
                Vec3 q=asset?asset->positions[v]:part->source->v[v].position;
                float py=t.m[1]*q.x+t.m[5]*q.y+t.m[9]*q.z+t.m[13];
                if(py>r.origin.y+.7f*r.scale)continue;
                Vec3 p=V3(t.m[0]*q.x+t.m[4]*q.y+t.m[8]*q.z+t.m[12],py,t.m[2]*q.x+t.m[6]*q.y+t.m[10]*q.z+t.m[14]);
                uint32_t x,z;memcpy(&x,&p.x,4);memcpy(&z,&p.z,4);
                unsigned k=((x*UINT32_C(0x9e3779b1))^(z*UINT32_C(0x85ebca6b)))>>20;
                float y;
                if(samples[k].valid&&samples[k].x==x&&samples[k].z==z)y=samples[k].y;
                else{y=terrain_height(contacts->terrain,p.x,p.z);samples[k].x=x;samples[k].z=z;samples[k].y=y;samples[k].valid=true;}
                if(raised)y=fmaxf(y,r.origin.y);support=fmaxf(support,y-p.y);
            }
        }
        if(support>.001f){
            for(size_t i=first;i<m->count;i++)m->v[i].position.y+=support+.001f;
            for(unsigned i=0;i<parts.count;i++)parts.parts[i].t.translation.y+=support+.001f;
            if(motion.strike_contact&&isfinite(motion.strike_contact->y))motion.strike_contact->y+=support+.001f;
        }
    }
    for(unsigned i=0;i<parts.count;i++){
        PokoPart *part=parts.parts+i;
        if(!poko_sink(poko_sink_user,part->source,part->t,part->tint))
            mesh_append_pose(m,part->source,part->t,part->tint);
    }
}
void model_poko_animated(Mesh *m,ModelRoot r,float time,float gait,float cast,float strike,
                         float roll,bool talking,const uint8_t outfit[3],float rest,float hurt) {
    model_poko_motion(m,r,time,gait,cast,strike,roll,talking,outfit,rest,hurt,(HeroMotion){0});
}
void model_poko_outfit(Mesh *m, ModelRoot r,float time,float gait,float cast,float strike,float roll,
                       bool talking,const uint8_t outfit[3]) {
    model_poko_animated(m,r,time,gait,cast,strike,roll,talking,outfit,0,0);
}
void model_poko(Mesh *m, ModelRoot r, float time, float gait, float cast, float strike, float roll,
                bool talking) {
    model_poko_outfit(m, r, time, gait, cast, strike, roll, talking, NULL);
}
/* A single translated pose is the original grounding rule: the tail,
   pelvis, arms and accessories move together, never by changing bone lengths.
   HeightFn samples the same terrain triangles as collision. */
void model_serpent_grounded(Mesh *m, ModelRoot r, float time, float gait, float cast,
                            float strike, float roll, bool talking, const uint8_t outfit[3],
                            HeroMotion motion, HeightFn floor, const void *floor_ctx, bool grounded) {
    const size_t first=m->count;
    float air=clampf(motion.air,0,1);
    float pulse=motion.drumming?smoothstep(.06f,.38f,motion.drum_progress)*
                                   (1-smoothstep(.75f,1,motion.drum_progress)):0;
    float coil=motion.combo==3?smoothstep(0,.22f,motion.slash_progress)*
                                (1-smoothstep(.78f,1,motion.slash_progress)):pulse;
    if(motion.dodging) {
        roll=smoothstep(0,.20f,motion.dodge_progress)*(1-smoothstep(.75f,1,motion.dodge_progress));
        if(!motion.source_rig)r.yaw+=LEAF_PI*smoothstep(0,1,motion.dodge_progress);
    }
    if(motion.combo) strike=smoothstep(.06f,.38f,motion.slash_progress)*
                                (1-smoothstep(.68f,.97f,motion.slash_progress));
    gait*=1-air;
    static const uint8_t standard[] = {0, 0, 0};
    if (!outfit)
        outfit = standard;
    if (!ready && !hero_models_init())
        return;
    PokoPoseInput expressive={.time=time,.stride=motion.stride,.speed=motion.has_stride?motion.speed:gait,
        .air=air,.vy=motion.vertical_speed,.landing=motion.landing,.cast=cast,.talking=talking,.talk_age=motion.talk_age};
    if(motion.combo){expressive.action=POSE_CLAW;expressive.combo=motion.combo;expressive.progress=motion.slash_progress;}
    if(motion.drumming){expressive.action=POSE_DRUM;expressive.progress=motion.drum_progress;}
    if(motion.dodging){expressive.action=POSE_ROLL;expressive.progress=motion.dodge_progress;}
    else if(!expressive.action&&motion.hurt>.001f){expressive.action=POSE_HURT;expressive.progress=1-motion.hurt;}
    PokoPose expression=motion.scripted_pose?*motion.scripted_pose:poko_pose(expressive);
    SerpentFrame source_frame=serpent_pose_frame(expression,expressive,motion.has_stride,grounded);
    SerpentJoints source_joints=serpent_pose_joints(expression,expressive,motion.has_stride);
    if(motion.source_rig&&source_frame.bank==SERPENT_ROLL)r.yaw+=.50f*expression.spin;
    float bob=.012f*sinf(time*3)+.24f*expression.bob,hurt=clampf(motion.hurt,0,1);
    float phase=motion.has_stride?LEAF_TAU*motion.stride/1.25f:time*7;
    float tail_phase=motion.has_stride?LEAF_TAU*motion.stride/1.7f:time*(2+3*gait);
    float waist = .69f + bob - .09f * roll-.08f*pulse-.07f*motion.landing-.08f*hurt, reach = .10f * strike-.10f*hurt;
    Vec3 pelvis = V3(0,waist,reach);
    Vec3 chest = vadd(pelvis,V3(0,.32f,.12f*roll));
    Vec3 head = vadd(pelvis,V3(0,.60f,.055f+.10f*strike));
    if(motion.source_rig){pelvis=source_joints.pelvis;chest=source_joints.chest;head=source_joints.neck;}
    Color skin = RGB(.31f,.54f,.40f), cloth = wrap_equipped(motion.equipped[2],true),
          trim = RGB(.87f,.67f,.34f), linen = RGB(.83f,.73f,.48f);
    float torso_pitch=.38f*expression.pitch+.17f*roll+.10f*air+.12f*pulse;
    float head_pitch=.04f*sinf(time*2)+.65f*expression.head_pitch;
    if(motion.source_rig){torso_pitch=clampf(.25f*expression.pitch,-.25f,.25f);head_pitch=clampf(.5f*expression.head_pitch,-.35f,.35f);}
    instance(m,&rig_egg,r,vadd(pelvis,V3(0,.035f,0)),V3(.216f,.15f,.18f),0,0,0,skin);
    instance(m,&woven_tunic,r,pivot(V3(0,-.08f,0),chest,torso_pitch),
             V3(.27f,.37f,.195f),torso_pitch,0,0,cloth);
    instance(m,&rig_egg,r,pivot(V3(0,.135f,-.025f),chest,torso_pitch),
             V3(.297f,.087f,.19f),torso_pitch,0,0,RGB(.35f,.52f,.49f));
    for (int k=0;k<5;k++)
        instance(m,&rig_egg,r,pivot(V3(k*.075f-.15f,-.255f,.171f),chest,torso_pitch),
                 V3(.018f,.027f,.010f),torso_pitch,0,0,trim);
    instance(m,&rig_egg,r,pivot(V3(0,.025f,.195f),chest,torso_pitch),
             V3(.033f,.051f,.026f),torso_pitch,0,0,trim);
    Vec3 sash[33]; float sash_radius[33];
    for (int k=0;k<33;k++) {
        float angle = LEAF_TAU*k/32;
        sash[k] = model_point(r,vadd(pelvis,V3(.204f*cosf(angle),.10f,.145f*sinf(angle))));
        sash_radius[k] = .030f*r.scale;
    }
    mesh_sweep(m,sash,sash_radius,33,8,RGB(.70f,.27f,.27f));
    instance(m,&rig_egg,r,vadd(pelvis,V3(0,.10f,.18f)),V3(.065f,.052f,.024f),0,0,0,trim);
    instance(m,&rig_egg,r,vadd(head,V3(0,-.135f,0)),V3(.119f,.19f,.117f),head_pitch,0,0,skin);
    instance(m,&serpent_skull,r,head,V3(1,1,1),head_pitch,0,0,RGB(1,1,1));
    float mouth = motion.source_rig?clampf(expression.mouth,0,1):talking ? fabsf(sinf(time*11)) : fmaxf(strike*.30f,.72f*hurt);
    float jaw_pitch = head_pitch + mouth*.53f;
    Vec3 jaw = pivot(V3(0,-.092f,.025f),head,head_pitch);
    instance(m,&serpent_jaw,r,jaw,V3(1,1,1),jaw_pitch,0,0,RGB(1,1,1));
    instance(m,&rig_egg,r,pivot(V3(0,.002f,.25f),jaw,jaw_pitch),
             V3(.126f,.013f,.23f),jaw_pitch,0,0,RGB(.20f,.06f,.075f));
    if (mouth>.35f) {
        Color tongue = RGB(.65f,.26f,.26f);
        instance(m,&rig_egg,r,pivot(V3(0,.024f,.46f),jaw,jaw_pitch),
                 V3(.028f,.013f,.085f),jaw_pitch,0,0,tongue);
        for (int i=-1;i<=1;i+=2)
            instance(m,&rig_egg,r,pivot(V3(i*.016f,.024f,.525f),jaw,jaw_pitch),
                     V3(.011f,.009f,.050f),jaw_pitch,0,0,tongue);
    }
    float eye_open=1-.96f*expression.blink;
    Vec3 brush_hand = V3(0,0,0);
    for (int i=-1;i<=1;i+=2) {
        instance(m,&rig_egg,r,pivot(V3(i*.095f,.015f,.152f),chest,torso_pitch),
                 V3(.042f,.19f,.036f),torso_pitch,0,-i*.35f,linen);
        instance(m,&rig_egg,r,pivot(V3(i*.190f,.064f,.184f),head,head_pitch),
                 V3(.061f,.050f*eye_open,.038f),head_pitch,i*.64f,0,RGB(.98f,.74f,.26f));
        instance(m,&rig_egg,r,pivot(V3(i*.223f,.064f,.197f),head,head_pitch),
                 V3(.011f,.041f*eye_open,.012f),head_pitch,i*.66f,0,ink);
        instance(m,&rig_egg,r,pivot(V3(i*.227f,.064f+.019f*eye_open,.207f),head,head_pitch),
                 V3(.011f,.011f*eye_open,.009f),head_pitch,0,0,RGB(1,1,.9f));
        instance(m,&rig_egg,r,pivot(V3(i*.078f,-.007f,.545f),head,head_pitch),
                 V3(.014f,.011f,.011f),head_pitch,i*.28f,0,RGB(.10f,.14f,.11f));
        instance(m,&rig_egg,r,pivot(V3(i*.166f,.117f,.185f),head,head_pitch),
                 V3(.079f,.031f,.087f),head_pitch,i*.62f,-i*.12f,RGB(.19f,.37f,.26f));
        if (mouth>.20f)
            model_bone(m,r,pivot(V3(i*.085f,-.077f,.43f),head,head_pitch),
                       pivot(V3(i*.085f,-.127f,.43f),head,head_pitch),.016f,.001f,RGB(.98f,.91f,.72f));
        Vec3 shoulder = vadd(chest,V3(i*.24f,.13f,0));
        float punch = (motion.combo==2?i>0:motion.combo==3?false:i<0) ? strike : 0;
        Vec3 wrist = vadd(pelvis,V3(i*(.27f-.12f*cast+.13f*pulse+.08f*air),.045f+.42f*cast+.27f*punch+.23f*roll+.28f*pulse+.12f*air,
                                   i*.17f*gait*sinf(phase)+.38f*cast+.48f*punch+.20f*roll+.18f*pulse));
        Vec3 delta = vsub(wrist,shoulder);
        float distance = vlen(delta);
        if (distance > .499f) wrist = vadd(shoulder,vmul(delta,.499f/distance));
        Vec3 elbow = leaf_ik(shoulder,wrist,.25f,.25f,V3(i,-.25f,-.20f));
        if(motion.source_rig){SerpentArm arm=source_joints.arms[i>0?0:1];shoulder=arm.shoulder;elbow=arm.elbow;wrist=arm.wrist;}
        bone(m,r,shoulder,elbow,.085f,.065f,cloth);
        bone(m,r,elbow,wrist,.063f,.043f,skin);
        Vec3 cuff = vlerp(wrist,elbow,.18f);
        bone(m,r,cuff,vlerp(wrist,elbow,.34f),.047f,.050f,trim);
        if (i<0) brush_hand = wrist;
        if(motion.strike_contact&&motion.combo&&motion.combo<3&&((motion.combo==2&&i>0)||(motion.combo==1&&i<0)))
            *motion.strike_contact=model_point(r,wrist);
        float hand_angle = motion.source_rig?(cast>.08f?-1.15f:-.10f):-.10f-1.05f*cast-.52f*punch;
        if(motion.source_rig&&serpent_hand[i>0?0:1].count){
            instance(m,&serpent_hand[i>0?0:1],r,wrist,V3(.125f,.125f,.125f),hand_angle,0,0,skin);
            const Mesh *torus=leaf_unit_mesh_cached("torus");
            if(torus)instance(m,torus,r,vadd(wrist,V3(0,.04f,0)),V3(.054f,.027f,.054f),0,0,0,trim);
            continue;
        }
        instance(m,&rig_egg,r,pivot(V3(0,-.025f,0),wrist,hand_angle),
                 V3(.055f,.061f,.041f),hand_angle,0,0,skin);
        for (int k=0;k<4;k++) {
            float x = (k-1.5f)*.028f, drop = .068f-.010f*fabsf(k-1.4f);
            Vec3 a = pivot(V3(x,-.049f,.012f),wrist,hand_angle);
            Vec3 b = pivot(V3(x*1.11f,-.049f-drop*.66f,.026f+.022f*punch),wrist,hand_angle);
            Vec3 c = pivot(V3(x*1.11f,-.049f-drop,.044f+.043f*punch),wrist,hand_angle);
            bone(m,r,a,b,.017f,.014f,skin);
            bone(m,r,b,c,.014f,.009f,skin);
            model_bone(m,r,c,pivot(V3(x*1.11f,-.061f-drop,.055f+.043f*punch),wrist,hand_angle),
                       .010f,.002f,linen);
        }
        bone(m,r,pivot(V3(-i*.035f,-.014f,.017f),wrist,hand_angle),
             pivot(V3(-i*.063f,-.051f,.033f),wrist,hand_angle),.021f,.012f,skin);
    }
    Vec3 scroll = pivot(V3(.08f,.02f,-.19f),chest,torso_pitch);
    Vec3 sa = vadd(scroll,V3(-.136f,-.164f,0)), sb = vadd(scroll,V3(.136f,.164f,0));
    model_bone(m,r,sa,sb,.047f,.047f,RGB(.95f,.88f,.70f));
    model_ellipsoid(m,r,sa,V3(.056f,.035f,.056f),12,red);
    model_ellipsoid(m,r,sb,V3(.056f,.035f,.056f),12,red);
    Vec3 brush = vlerp(vadd(chest,V3(-.16f,.15f,-.18f)),brush_hand,cast);
    Vec3 brush_tip = vadd(brush,V3(-.12f+.18f*cast,.30f,.04f));
    Color brush_color=brush_equipped(motion.equipped[0],true);
    model_bone(m,r,vadd(brush,V3(.03f,-.11f,0)),brush_tip,.022f,.022f,brush_color);
    instance(m,&rig_egg,r,brush_tip,V3(.038f,.075f,.036f),0,0,-.20f,brush_color);
    size_t tail_first=m->count;
    if(motion.source_rig){
        unsigned lod=hero_economy?1:0;
        Mesh *tail=&serpent_tail_bank[lod][source_frame.bank][source_frame.index];
        if(!tail->count&&!lod){
            static const char *bank_names[]={"IDLE","SLITHER","CAST","STRIKE","COIL","ROLL","AIR"};
            char key[48];snprintf(key,sizeof key,"SERPENT-TAIL-%s-%u",bank_names[source_frame.bank],source_frame.index);
            (void)leaf_reference_mesh(key,tail);
        }
        if(!tail->count){
            Vec3 p[89],radii[89];
            unsigned n=lod?25:89;
            for(unsigned k=0;k<n;k++){
                float u=k/(float)(n-1),rad=serpent_pose_tail_radius(u);
                p[k]=serpent_pose_tail_point(source_frame.bank,source_frame.phase,u);
                radii[k]=V3(rad,.88f*rad,0);
            }
            mesh_sweep_painted(tail,p,radii,n,lod?16:40,serpent_tail_paint,NULL);
        }
        instance(m,tail,r,source_joints.tail,V3(1,1,1),0,0,0,RGB(1,1,1));
    }else{
    Vec3 p[40], radi[40];
    for (int k = 0; k < 40; k++) {
        float t = k / 39.f, rad = .018f + .196f * powf(1 - t, .65f),
              y = lerpf(waist, rad * .88f + .015f, smoothstep(0, .32f, t)), a = 1.7f * t;
        Vec3 normal = V3((.15f + .15f * gait) * t * sinf(tail_phase+LEAF_TAU*t), y,
                         reach-.024f-2*t);
        Vec3 curled = V3((coil>roll?1:-1)*.69f*sinf(a),y,reach-.024f-.9f*(1-cosf(a)));
        Vec3 point=vlerp(normal,curled,fmaxf(coil,roll));
        point.y+=air*.24f*t*t;
        p[k] = model_point(r,point);
        radi[k] = V3(rad * r.scale, .88f * rad * r.scale, 0);
    }
    mesh_sweep_painted(m, p, radi, 40, 28, serpent_tail_paint, NULL);
    }
    size_t tail_end=m->count;
    if (outfit[0] < 4)
        headwear(m,r,head,1.25f,time,cast,outfit[0],0,&expression);
    neckwear(m,r,vadd(head,V3(0,-.13f,0)),time,outfit[1]);
    hipwear(m,r,vadd(pelvis,V3(.21f,-.04f,-.045f)),time,gait,outfit[2]);
    if(motion.portable_loom)carried_loom(m,r,vadd(pelvis,V3(-.29f,.16f,-.10f)));
    if(floor&&grounded&&m->count>first) {
        float raise=0;
        for(size_t k=tail_first;k<tail_end;k++) {
            Vec3 q=m->v[k].position;
            raise=fmaxf(raise,floor(floor_ctx,q.x,q.z)-q.y);
        }
        /* Check other lower-body pieces too. Upper pieces are skipped
           unless the tail has already encountered an 
           extreme elevation rise. */
        for(size_t k=first;k<m->count;k++) {
            if(k>=tail_first&&k<tail_end)continue;
            Vec3 q=m->v[k].position;
            if(q.y<r.origin.y+.85f*r.scale+raise)
                raise=fmaxf(raise,floor(floor_ctx,q.x,q.z)-q.y);
        }
        if(raise>.003f){
            for(size_t k=first;k<m->count;k++)m->v[k].position.y+=raise+.003f;
            if(motion.strike_contact&&isfinite(motion.strike_contact->y))motion.strike_contact->y+=raise+.003f;
        }
    }
}

void model_serpent_hero_outfit(Mesh *m, ModelRoot r, float time, float gait, float cast,
                               float strike, float roll, bool talking, const uint8_t outfit[3]) {
    model_serpent_grounded(m,r,time,gait,cast,strike,roll,talking,outfit,(HeroMotion){0},NULL,NULL,false);
}

void model_serpent_hero(Mesh *m, ModelRoot r, float time, float gait, float cast, float strike,
                        float roll, bool talking) {
    model_serpent_hero_outfit(m, r, time, gait, cast, strike, roll, talking, NULL);
}

/* Named story folk: native translations of creatures.lisp. Their pose and
   materials are visual only; they don't allocate simulation actors. */
/* A single feathered surface per wing; a painted violet eyespot is part
   of the silk, not a floating solid sphere. The caller can submit it in
   the transparent queue, so banking never doubles its opacity. */
static Vertex cho_wing_vertex(ModelRoot r,int side,float flap,float u,float v,float glow) {
    float blade=sinf(LEAF_PI*u);
    float across=.17f*powf(fmaxf(0,blade),.82f)*v;
    Vec3 local=V3(side*(.025f+.407f*u),.026f*blade*(1-v*v),-.04f+across);
    Vec3 hinge=V3(.04f*side,.03f,.04f);
    float angle=-side*flap;
    Vec3 n=rotate_y(rotate_roll(V3(0,1,0),angle),r.yaw);
    float patch=hypotf((u-.57f)/.12f,(v-.02f)/.32f);
    float eyespot=1-smoothstep(.68f,1.1f,patch);
    float edge=smoothstep(0,.19f,blade)*smoothstep(0,.15f,1-fabsf(v));
    Color c=RGB(lerpf(.96f,.37f,eyespot),lerpf(.92f,.27f,eyespot),lerpf(.80f,.53f,eyespot));
    c.a=lerpf(.15f,.94f,edge);
    c=shade(c,1+.045f*glow);
    return (Vertex){model_point(r,vadd(hinge,rotate_roll(local,angle))),n,c};
}
void model_cho_body(Mesh *m, ModelRoot r, float time, float glow) {
    if (!ready && !hero_models_init()) return;
    Color body=RGB(.95f,.88f,.73f);
    size_t start=m->count;
    instance(m,&rig_egg,r,V3(0,0,0),V3(.055f,.055f,.15f),0,0,0,body);
    instance(m,&rig_egg,r,V3(0,.02f,.14f),V3(.055f,.055f,.055f),0,0,0,body);
    for(int side=-1;side<=1;side+=2) {
        Vec3 base=V3(side*.03f,.07f,.18f),tip=V3(side*.075f,.161f,.221f);
        Vec3 bend=V3(side*.052f,.135f,.202f+.008f*sinf(time*5));
        bone(m,r,base,bend,.009f,.007f,body);
        bone(m,r,bend,tip,.007f,.002f,body);
    }
    LeafSurface silk=*leaf_surface_preset("silk");silk.roughness=.86f;silk.emission=.22f+.14f*glow;
    mesh_surface_range(m,start,&silk,false);
    mesh_retain_color(m,start,1.f);
}
void model_cho_wings(Mesh *m, ModelRoot r, float time, float glow) {
    const float flap=.9f*sinf(time*24);
    size_t start=m->count;
    for(int side=-1;side<=1;side+=2)
        for(int i=0;i<24;i++) for(int j=0;j<12;j++) {
            float u0=i/24.f,u1=(i+1)/24.f,v0=-1+j/6.f,v1=-1+(j+1)/6.f;
            Vertex a=cho_wing_vertex(r,side,flap,u0,v0,glow);
            Vertex b=cho_wing_vertex(r,side,flap,u1,v0,glow);
            Vertex c=cho_wing_vertex(r,side,flap,u1,v1,glow);
            Vertex d=cho_wing_vertex(r,side,flap,u0,v1,glow);
            mesh_triangle(m,a,b,c);mesh_triangle(m,a,c,d);
        }
    LeafSurface silk=*leaf_surface_preset("silk");silk.roughness=.95f;
    silk.emission=fminf(.75f,.24f+.25f*glow);silk.smooth=.25f;
    mesh_surface_range(m,start,&silk,false);
    mesh_retain_color(m,start,1.f);
}
void model_cho(Mesh *m,ModelRoot r,float time,float glow) {
    model_cho_body(m,r,time,glow);
    model_cho_wings(m,r,time,glow);
}
ModelRoot cho_orbit(Vec3 player, float time, bool drawing) {
    float a = time*1.25f;
    Vec3 offset = drawing ? V3(1.8f,3.2f,0)
                         : V3(1.3f*cosf(a),2.3f+.25f*sinf(a*2.1f),1.3f*sinf(a));
    return (ModelRoot){vadd(player,offset),LEAF_PI*.5f-a,2.4f};
}
ModelRoot cho_arena_orbit(Vec3 player,float time,bool drawing){
    ModelRoot r=cho_orbit(player,time,drawing);
    /* Local dojo is the original arena rotated 180 degrees. */
    r.origin=vadd(player,rotate_y(vsub(r.origin,player),LEAF_PI));
    r.yaw+=LEAF_PI;
    return r;
}
void model_cho_source(Mesh *body,Mesh *glow,ModelRoot root,float time,float light){
    const Mesh *sphere=leaf_unit_mesh_cached("sphere"),*horn=leaf_unit_mesh_cached("horn"),
               *wing=leaf_unit_mesh_cached("leaf"),*insect=game_sculpt_mesh(SC_INSECT_BODY,true);
    if(!sphere||!horn||!wing||!insect)return;
    Color cream=RGB(.92f,.84f,.70f);
    size_t first=body->count;
    instance(body,insect,root,V3(0,0,0),V3(.055f,.15f,.055f),LEAF_PI*.5f,0,0,cream);
    instance(body,sphere,root,V3(0,.02f,.14f),V3(.055f,.055f,.055f),0,0,0,cream);
    LeafSurface silk=*leaf_surface_preset("silk");silk.emission=.4f;
    mesh_surface_range(body,first,&silk,false);
    first=body->count;
    for(int s=-1;s<=1;s+=2)instance(body,horn,root,V3(s*.03f,.07f,.18f),V3(.06f,.13f,.06f),-.5f,0,-s*.3f,cream);
    silk.emission=0;mesh_surface_range(body,first,&silk,false);
    first=glow->count;
    instance(glow,sphere,root,V3(0,0,0),V3(.30f,.26f,.30f),0,0,0,RGB(1,.93f,.65f));
    leaf_glow_style_range(glow,first,.5f*light);
    float flap=.9f*sinf(time*24);
    Quat yaw=quat_axis(V3(0,1,0),root.yaw);
    for(int side=-1;side<=1;side+=2){
        float roll=-side*flap;Vec3 joint=V3(side*.04f,.03f,.04f);
        Quat hinge=qmul(yaw,quat_axis(V3(0,0,1),roll));
        Quat turn=qmul(hinge,quat_axis(V3(0,1,0),side>0?LEAF_PI:0));
        Vec3 pos=vadd(joint,rotate_roll(V3(side*.20f,0,-.04f),roll));
        first=glow->count;
        mesh_append_pose(glow,wing,(Transform){model_point(root,pos),vmul(V3(.22f,.08f,.34f),root.scale),turn},RGB(.96f,.92f,.80f));
        leaf_glow_style_range(glow,first,.4f+light);
        pos=vadd(joint,rotate_roll(V3(side*.24f,.014f,-.04f),roll));
        first=glow->count;
        mesh_append_pose(glow,sphere,(Transform){model_point(root,pos),vmul(V3(.05f,.012f,.05f),root.scale),hinge},RGB(.35f,.25f,.55f));
        leaf_glow_style_range(glow,first,.6f);
    }
}
static void folk_loop(Mesh *m, ModelRoot r, Vec3 center, Vec3 axes, int plane, float rim, Color color) {
    Vec3 p[33];
    float radii[33];
    for (int i=0; i<=32; ++i) {
        float a = i*LEAF_TAU/32;
        Vec3 radius = plane==0 ? V3(axes.x*cosf(a),0,axes.z*sinf(a))
                    : plane==1 ? V3(0,axes.y*cosf(a),axes.z*sinf(a))
                               : V3(axes.x*cosf(a),axes.y*sinf(a),0);
        p[i] = model_point(r,vadd(center,radius));
        radii[i] = rim*r.scale;
    }
    mesh_sweep(m,p,radii,33,8,color);
}
static void folk_dome(Mesh *m, ModelRoot r, Vec3 origin, Vec3 size, float pitch, Color color) {
    Vertex prev[25], ring[25];
    for (int j=0;j<=10;++j) {
        float v = (LEAF_PI*.5f)*j/10;
        for (int i=0;i<=24;++i) {
            float a = LEAF_TAU*i/24;
            Vec3 p = V3(size.x*cosf(a)*cosf(v),size.y*sinf(v),size.z*sinf(a)*cosf(v));
            Vec3 n=vunit(V3(p.x/(size.x*size.x),p.y/(size.y*size.y),p.z/(size.z*size.z)));
            ring[i]=(Vertex){model_point(r,pivot(p,origin,pitch)),
                             rotate_y(rot_x(n,pitch),r.yaw),color};
        }
        for (int i=0;j && i<24;++i) {
            mesh_triangle(m,prev[i],ring[i],ring[i+1]);
            mesh_triangle(m,prev[i],ring[i+1],prev[i+1]);
        }
        memcpy(prev,ring,sizeof prev);
    }
}
/* Original creatures.lisp parts: transform the node, never its scale,
 * before attaching a child. Retention = 1 - source corruptible. */
typedef struct { Vec3 at; Quat rotation; } FolkJoint;
static Vec3 folk_rotate(Quat q,Vec3 p){
    Vec3 u=V3(q.x,q.y,q.z),t=vmul(vcross(u,p),2);
    return vadd(p,vadd(vmul(t,q.w),vcross(u,t)));
}
static FolkJoint folk_joint(FolkJoint parent,Vec3 at,Vec3 turn){
    Quat q=qmul(quat_axis(V3(0,1,0),turn.y),qmul(quat_axis(V3(1,0,0),turn.x),quat_axis(V3(0,0,1),turn.z)));
    return (FolkJoint){vadd(parent.at,folk_rotate(parent.rotation,at)),qmul(parent.rotation,q)};
}
static FolkPartSink folk_sink;static void *folk_sink_user;
void hero_folk_part_sink(FolkPartSink sink,void *user){folk_sink=sink;folk_sink_user=user;}
static void folk_part(Mesh *m,ModelRoot r,FolkJoint parent,const Mesh *src,
                      Vec3 at,Vec3 turn,Vec3 size,Color color,const char *surface,float emit,float retain){
    if(!src)return;
    FolkJoint j=folk_joint(parent,at,turn);
    Transform t={model_point(r,j.at),vmul(size,r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),j.rotation)};
    if(folk_sink&&folk_sink(folk_sink_user,src,t,color,surface,emit,retain))return;
    size_t first=m->count;
    mesh_append_pose(m,src,t,color);
    LeafSurface mat=*leaf_surface_preset(surface);mat.emission=clampf(emit,0,1);
    mesh_surface_range(m,first,&mat,false);mesh_retain_color(m,first,retain);
}
static void folk_limb(Mesh *m,ModelRoot r,Vec3 a,Vec3 b,float ra,float rb,bool muscle,Color color,const char *surface,float retain){
    size_t first=m->count;
    if(!leaf_append_joint_limb(m,r,a,b,ra,rb,muscle,color))bone(m,r,a,b,ra,rb,color);
    LeafSurface mat=*leaf_surface_preset(surface);
    mesh_surface_range(m,first,&mat,false);mesh_retain_color(m,first,retain);
}
static Vec3 folk_point(FolkJoint j,Vec3 p){return vadd(j.at,folk_rotate(j.rotation,p));}
static const FolkJoint folk_identity={{0,0,0},{0,0,0,1}};
#define PART(NAME,J,AT,TURN,SIZE,COLOR,SURFACE,EMIT,RETAIN) \
    folk_part(m,r,J,leaf_unit_mesh_cached(NAME),AT,TURN,SIZE,COLOR,SURFACE,EMIT,RETAIN)
#define ZERO V3(0,0,0)
void model_bunbuku(Mesh *m,ModelRoot r,float time,float talk,float ajar){
    const Color iron=RGB(.28f,.27f,.32f),lid=RGB(.34f,.33f,.38f),
        fur=RGB(.52f,.40f,.30f),dark=RGB(.15f,.11f,.11f),cream=RGB(.92f,.84f,.70f);
    float breath=.02f*sinf(time*1.8f),nod=.1f+.12f*talk*sinf(time*9);
    float eye_h=fmaxf(.008f,.07f-18*fmaxf(0,sinf(time*.9f)-.96f));
    FolkJoint base=folk_identity;
    PART("sphere",base,V3(0,.82f+breath,0),ZERO,V3(1,.84f,1),iron,"fur",0,.7f);
    PART("egg",base,V3(0,.74f,.45f),ZERO,V3(.60f,.56f,.55f),cream,"fur",0,.7f);
    PART("ring",base,V3(0,.92f,0),ZERO,V3(1,1,1),gold,"gold",.3f,1);
    PART("dome",base,V3(0,1.50f+.5f*ajar,0),V3(-.35f*ajar,0,0),V3(.64f,.26f,.64f),lid,"fur",0,.7f);
    PART("drop",base,V3(0,1.74f+.5f*ajar,0),ZERO,V3(.09f,.09f,.09f),gold,"fur",0,.7f);
    if(ajar>.05f){
        ModelRoot mark={model_point(r,V3(0,1.9f+1.2f*ajar,0)),r.yaw+.4f*time,.4f*r.scale};
        Vec3 pts[33];float radii[33];
        for(int i=0;i<=32;i++){float u=i/32.f,y=2*u-1;pts[i]=model_point(mark,V3(.60f*(1-y*y)-.30f,y,0));radii[i]=(.035f+.105f*sinf(LEAF_PI*u))*mark.scale;}
        size_t first=m->count;
        mesh_sweep(m,pts,radii,33,12,RGB(1,.95f,.6f));
        LeafSurface glow=*leaf_surface_preset("glow");glow.emission=1;mesh_surface_range(m,first,&glow,false);mesh_retain_color(m,first,1);
    }
    FolkJoint head=folk_joint(base,V3(0,1.18f,.62f),V3(nod,0,0));
    PART("sphere",head,ZERO,ZERO,V3(.46f,.40f,.42f),fur,"fur",0,.75f);
    PART("egg",head,V3(0,-.08f,.33f),V3(LEAF_PI/2,0,0),V3(.21f,.28f,.17f),RGB(.93f,.88f,.80f),"fur",0,.75f);
    PART("egg",head,V3(0,0,.58f),ZERO,V3(.065f,.055f,.055f),dark,"fur",0,.75f);
    for(int side=-1;side<=1;side+=2){
        PART("sphere",head,V3(side*.19f,.08f,.30f),V3(0,0,side*.5f),V3(.13f,.09f,.10f),dark,"fur",0,.75f);
        PART("sphere",head,V3(side*.19f,.09f,.38f),ZERO,V3(.045f,eye_h,.03f),cream,"fur",.6f,1);
        PART("sphere",head,V3(side*.19f,.22f,.34f),V3(0,0,-side*.3f),V3(.10f,.022f,.03f),RGB(.85f,.85f,.85f),"fur",0,.75f);
        PART("ear",head,V3(side*.29f,.33f,-.06f),V3(0,0,-side*.25f),V3(.12f,.13f,.07f),dark,"fur",0,.75f);
        const Mesh *paw=game_sculpt_mesh(SC_PAW,true);
        for(int i=0;i<2;i++)folk_part(m,r,base,paw,V3(side*.45f,.14f,i?-.45f:.5f),ZERO,V3(.18f,.26f,.14f),RGB(.12f,.095f,.095f),"fur",0,.75f);
    }
    folk_limb(m,r,V3(.80f,.86f,.05f),V3(1.05f,1,.05f),.17f,.12f,true,iron,"fur",.7f);
    folk_limb(m,r,V3(1.05f,1,.05f),V3(1.20f,1.26f,.05f),.12f,.09f,true,iron,"fur",.7f);
    PART("torus",base,V3(-.96f,1,0),V3(0,0,LEAF_PI/2),V3(.44f,.14f,.44f),RGB(.22f,.21f,.26f),"fur",0,.7f);
    folk_limb(m,r,V3(0,.55f,-.86f),V3(0,.62f,-1.2f),.20f,.19f,false,fur,"fur",.75f);
    folk_limb(m,r,V3(0,.62f,-1.2f),V3(0,.78f,-1.5f),.19f,.07f,false,dark,"fur",.75f);
}
void model_ume(Mesh *m,ModelRoot r,float time,float talk){
    Color bark=RGB(.38f,.26f,.22f),cream=RGB(.92f,.84f,.70f);
    float sway=.04f*sinf(time*1.1f),nod=.1f*talk*sinf(time*8);
    FolkJoint trunk=folk_joint(folk_identity,ZERO,V3(sway,0,.5f*sway));
    Vec3 a=folk_point(trunk,V3(0,.05f,0)),b=folk_point(trunk,V3(0,1.05f,0)),c=folk_point(trunk,V3(0,2.1f,0));
    folk_limb(m,r,a,b,.42f,.39f,true,bark,"cloth",.7f);
    folk_limb(m,r,b,c,.39f,.30f,true,bark,"cloth",.7f);
    FolkJoint face=folk_joint(trunk,V3(0,1.55f,.34f),V3(nod,0,0));
    for(int side=-1;side<=1;side+=2){
        PART("sphere",face,V3(side*.14f,.1f,.05f),ZERO,V3(.07f,.05f,.04f),cream,"cloth",1,1);
        FolkJoint shoulder=folk_joint(trunk,V3(side*.34f,side>0?1.5f:1.45f,0),V3(0,0,-side));
        FolkJoint elbow=folk_joint(shoulder,V3(0,side>0?.55f:.5f,0),V3(0,0,side*.5f));
        FolkJoint hand=folk_joint(elbow,V3(0,side>0?.38f:.36f,0),ZERO);
        folk_limb(m,r,shoulder.at,elbow.at,.10f,.075f,true,bark,"cloth",.7f);
        folk_limb(m,r,elbow.at,hand.at,.075f,.035f,true,bark,"cloth",.7f);
    }
    PART("egg",face,V3(0,-.04f,.08f),ZERO,V3(.055f,.10f,.06f),RGB(.30f,.20f,.17f),"cloth",0,.7f);
    PART("sphere",face,V3(0,-.20f,.04f),ZERO,V3(.14f,.025f,.03f),RGB(.2f,.12f,.1f),"cloth",0,.7f);
    PART("sphere",trunk,V3(0,2.55f,0),ZERO,V3(.62f,.46f,.62f),RGB(233/255.f,139/255.f,177/255.f),"cloth",.25f,1);
    PART("sphere",trunk,V3(.55f,2.2f,.1f),ZERO,V3(.4f,.32f,.4f),RGB(242/255.f,167/255.f,195/255.f),"cloth",.25f,1);
    PART("sphere",trunk,V3(-.55f,2.25f,-.1f),ZERO,V3(.42f,.34f,.42f),RGB(248/255.f,193/255.f,214/255.f),"cloth",.25f,1);
    const float radius[]={1.4f,1.2f,1.6f},speed[]={.8f,.7f,.9f},height[]={1.6f,1.9f,1.2f},
                amp[]={.6f,.5f,.7f},yspeed[]={1.3f,1.1f,1.2f},pitch[]={1.7f,1.3f,2.1f},yaw[]={2.3f,1.9f,1.1f};
    for(int i=0;i<3;i++){
        float phase=i*2.1f+time*speed[i];
        PART("leaf",folk_identity,V3(radius[i]*cosf(phase),height[i]+amp[i]*sinf(time*yspeed[i]),radius[i]*sinf(phase)),
                V3(time*pitch[i],time*yaw[i],0),V3(.07f,.05f,.10f),RGB(1,214/255.f,228/255.f),"glow",1,1);
    }
}
#undef ZERO
#undef PART

/* Source world wisp is pure additive light; the bundled combat wisp is
 * a distinct blue flame with its own tapered tail and windup swelling. */
static void spirit_glow(Mesh *m,ModelRoot r,const Mesh *src,Vec3 p,Vec3 size,Quat q,Color color,float energy){
    if(!src)return;size_t first=m->count;
    mesh_append_pose(m,src,(Transform){model_point(r,p),vmul(size,r.scale),qmul(quat_axis(V3(0,1,0),r.yaw),q)},color);
    leaf_glow_style_range(m,first,energy);mesh_retain_color(m,first,1);
}
void model_source_wisp(Mesh *glow,ModelRoot root,float time,float calm,bool enemy,float swell){
    const Mesh *ball=leaf_unit_mesh_cached("sphere"),*drop=leaf_unit_mesh_cached("drop");Quat ident={0,0,0,1};
    if(enemy){
        Vec3 center=V3(0,.9f+.12f*sinf(time*3),0);
        Color blue=RGB(143/255.f,214/255.f,1);
        spirit_glow(glow,root,ball,center,V3(.30f+.2f*swell,.38f+.25f*swell,.30f+.2f*swell),ident,blue,1+2*swell);
        spirit_glow(glow,root,ball,center,V3(.14f,.18f,.14f),ident,RGB(1,1,1),3);
        Vec3 p[11];float r[11];
        for(int i=0;i<=10;i++){float u=i/10.f;p[i]=model_point(root,vadd(center,V3(0,-.1f-.78f*u,-.05f-1.3f*(.25f*u*u+.75f*u))));r[i]=root.scale*1.3f*.17f*(1-.9f*u);}
        size_t first=glow->count;mesh_sweep(glow,p,r,11,10,blue);leaf_glow_style_range(glow,first,1.2f);
    }else{
        calm=clampf(calm,0,1);
        float x=(1-calm)*.25f*sinf(time*13),y=1.3f+.25f*sinf(time*1.7f)+(1-calm)*.1f*sinf(time*17);
        spirit_glow(glow,root,drop,V3(x,y-.12f,0),V3(.24f,.24f,.24f),ident,
                    RGB(.45f+.55f*calm,.4f+.4f*calm,.9f-.5f*calm),1.2f+1.5f*calm);
        spirit_glow(glow,root,ball,V3(x,y,0),V3(.56f,.56f,.56f),ident,
                    RGBA(.4f+.6f*calm,.5f+.5f*calm,.8f,.5f),.5f);
    }
}
static bool source_moth_wings(void){
    if(moth_wings[0].count&&moth_wings[1].count)return true;
    const LeafPoint2 outline[]={{0,-.15f},{.55f,-.5f},{1,-.25f},{1.05f,.2f},{.6f,.55f},{.05f,.15f}};
    LeafIndexedMesh wing={0};
    if(!indexed_pillow(&wing,outline,6,(LeafPoint2){.5f,0},.05f,32,10))return false;
    bool ok=indexed_transform(&wing,&wing,transform_matrix((Transform){V3(0,0,0),V3(1,1,1),quat_axis(V3(1,0,0),-LEAF_PI/2)}))&&indexed_to_mesh(&moth_wings[0],&wing);
    indexed_free(&wing);Mat4 mirror=mat_identity();mirror.m[0]=-1;
    return ok&&mesh_transform(&moth_wings[1],&moth_wings[0],mirror);
}
void model_source_moth(Mesh *body,Mesh *glow,ModelRoot r,float time,float perched){
    if(!source_moth_wings())return;
    perched=clampf(perched,0,1);float flap=(1-.7f*perched)*.9f*sinf(time*20);
    FolkJoint root=folk_identity;
    Vec3 at=V3(0,1.2f+.2f*(1-perched)*sinf(time*2),0);
    FolkJoint thorax=folk_joint(root,at,V3(LEAF_PI/2,0,0));
    folk_part(body,r,root,leaf_unit_mesh_cached("egg"),at,V3(LEAF_PI/2,0,0),V3(.09f,.26f,.09f),RGB(.85f,.8f,.7f),"matte",0,0);
    for(int i=0;i<2;i++){
        int side=i?-1:1;
        FolkJoint w=folk_joint(thorax,V3(side*.08f,0,.04f),V3(0,0,side*flap));
        spirit_glow(glow,r,&moth_wings[i],w.at,V3(.42f,.42f,.42f),w.rotation,RGB(244/255.f,232/255.f,200/255.f),.6f+.8f*perched);
    }
}

/* The original margin-creatures.lisp uses the SAME named rig for story NPCs
   and the Moon Dojo. Animation moves a whole joint, including its features. */
static void folk_tilt(Mesh *m,size_t first,ModelRoot r,Vec3 pivot_point,float pitch,float roll){
    Vec3 center=model_point(r,pivot_point);
    for(size_t i=first;i<m->count;i++){
        Vertex *v=&m->v[i];Vec3 p=rotate_y(vsub(v->position,center),-r.yaw);
        v->position=vadd(center,rotate_y(rot_x(rotate_roll(p,roll),pitch),r.yaw));
        v->normal=vunit(rotate_y(rot_x(rotate_roll(rotate_y(v->normal,-r.yaw),roll),pitch),r.yaw));
    }
}
static void folk_surface(Mesh *m,size_t first,const char *name,float emit){
    LeafSurface mat=*leaf_surface_preset(name);mat.emission=emit;mesh_surface_range(m,first,&mat,false);
    if(emit>0)mesh_retain_color(m,first,1);
}
static void folk_sculpt(Mesh *m,ModelRoot root,GameSculpt id,bool lite,Vec3 p,Vec3 scale,float pitch,float yaw,float roll,Color col){
    const Mesh *src=game_sculpt_mesh(id,lite);
    if(src)instance(m,src,root,p,scale,pitch,yaw,roll,col);
    else model_ellipsoid(m,root,p,scale,18,col);
}
void model_margin_folk_pose(Mesh *mesh,ModelRoot root,MarginFolk role,float time,float talk,bool lite){
    if(!ready&&!hero_models_init())return;
    talk=clampf(talk,0,1);
    size_t first=mesh->count;
    Color page=RGB(.97f,.92f,.84f),wood=RGB(.42f,.28f,.18f);
    const char *body_surface=role==FOLK_GAMA?"skin":role==FOLK_DARUMA?"lacquer":"fur";
    if(role==FOLK_GAMA){
        Color reed=RGB(.34f,.46f,.22f);
        ELLIPSOID(V3(0,.035f,0),V3(1.05f,.045f,1.05f),24,RGB(.18f,.46f,.30f));
        ELLIPSOID(V3(.7f,.07f,-.4f),V3(.14f,.06f,.14f),14,RGB(1,.70f,.85f));
        folk_sculpt(mesh,root,SC_CLOTH_BODY,lite,V3(0,.52f+.035f*sinf(time*2.2f),-.05f),V3(.72f,.52f,.70f),0,0,0,reed);
        ELLIPSOID(V3(0,.46f,.34f),V3(.50f,.40f,.40f),20,RGB(.86f,.84f,.58f));
        float lid=clampf(.05f+12*fmaxf(0,sinf(time*.8f)-.95f),0,.95f);
        float throat=1+.18f*sinf(time*2.2f)+.2f*talk*sinf(time*12);
        size_t head=mesh->count;
        ELLIPSOID(V3(0,.98f,.30f),V3(.52f,.34f,.48f),24,RGB(.36f,.50f,.24f));
        ELLIPSOID(V3(0,.91f,.72f),V3(.40f,.030f,.06f),16,RGB(.16f,.10f,.08f));
        ELLIPSOID(V3(0,.78f,.60f),vmul(V3(.24f,.17f,.2f),throat),18,RGB(.90f,.80f,.50f));
        for(int s=-1;s<=1;s+=2){
            ELLIPSOID(V3(s*.24f,1.26f,.44f),V3(.17f,.17f,.17f),18,reed);
            size_t eye=mesh->count;
            ELLIPSOID(V3(s*.24f,1.28f,.52f),V3(.115f,.115f,.10f),18,RGB(.98f,.90f,.40f));
            folk_surface(mesh,eye,"glow",.37f);
            ELLIPSOID(V3(s*.24f,1.28f,.61f),V3(.045f,.10f*(1-lid),.025f),14,ink);
        }
        folk_tilt(mesh,head,root,V3(0,.98f,.30f),.08f+.12f*talk*sinf(time*8),0);
        for(int s=-1;s<=1;s+=2){
            Vec3 shoulder=V3(s*.41f,.64f,.06f),elbow=V3(s*.57f,.40f,.24f),hand=V3(s*.56f,.28f,.47f);
            bone(mesh,root,shoulder,elbow,.12f,.082f,reed);bone(mesh,root,elbow,hand,.085f,.062f,reed);
            folk_sculpt(mesh,root,SC_PAW,lite,hand,V3(.11f,.085f,.16f),0,0,0,reed);
            instance(mesh,&rig_egg,root,V3(s*.50f,.18f,-.30f),V3(.22f,.15f,.40f),0,s*.4f,0,RGB(.32f,.44f,.20f));
        }
        size_t scroll=mesh->count;PART_BOX(V3(.1f,.32f,.74f),V3(.34f,.022f,.22f),RGB(.89f,.78f,.56f));
        folk_tilt(mesh,scroll,root,V3(.1f,.32f,.74f),.5f,0);folk_surface(mesh,scroll,"paper",.18f);
        BONE(V3(-.56f,.27f,.47f),V3(-.65f,.53f,.58f),.021f,.007f,wood);
    }else if(role==FOLK_KON){
        Color robe=RGB(.52f,.20f,.26f),fox=RGB(.92f,.52f,.20f);
        folk_sculpt(mesh,root,SC_CLOTH_BODY,lite,V3(0,.68f,0),V3(.55f,.68f,.52f),0,0,0,robe);
        size_t sash=mesh->count;folk_loop(mesh,root,V3(0,.78f,0),V3(.38f,0,.35f),0,.03f,gold);folk_surface(mesh,sash,"gold",.25f);
        ELLIPSOID(V3(0,1.06f,.12f),V3(.30f,.26f,.22f),20,page);
        Vec3 h=V3(0,1.5f,.08f);size_t head=mesh->count;
        if(!model_fox_head(mesh,(ModelRoot){model_point(root,h),root.yaw,.90f*root.scale},fox,lite))
            ELLIPSOID(h,V3(.32f,.28f,.38f),20,fox);
        ELLIPSOID(vadd(h,V3(0,-.04f,.50f)),V3(.045f,.04f,.04f),12,ink);
        float flick=.25f*fmaxf(0,sinf(time*.9f));
        for(int s=-1;s<=1;s+=2){
            Vec3 ear=vadd(h,V3(s*.19f,.22f,-.04f));
            BONE(ear,vadd(ear,V3(s*.105f,.34f+flick,0)),.105f,.006f,fox);
            BONE(vadd(ear,V3(0,0,.056f)),vadd(ear,V3(s*.09f,.24f+flick,.079f)),.056f,.004f,ink);
            size_t eye=mesh->count;
            instance(mesh,&rig_egg,root,vadd(h,V3(s*.12f,.06f,.408f)),V3(.065f,.025f,.03f),0,0,-s*.4f,RGB(1,.8f,.3f));
            folk_surface(mesh,eye,"glow",.36f);
            ELLIPSOID(vadd(h,V3(s*.20f,-.06f,.30f)),V3(.04f,.012f,.04f),12,robe);
        }
        instance(mesh,&kasa,root,V3(0,1.70f,.08f),V3(.44f,.26f,.44f),0,0,0,RGB(1,1,1));
        folk_tilt(mesh,head,root,h,.05f+.10f*talk*sinf(time*9),0);
        for(int s=-1;s<=1;s+=2){
            Vec3 shoulder=V3(s*.43f,1.04f,.06f),elbow=V3(s*.54f,.86f,.08f),paw=V3(s*.54f,.70f,.1f);
            bone(mesh,root,shoulder,elbow,.14f,.105f,robe);bone(mesh,root,elbow,paw,.105f,.068f,robe);
            folk_sculpt(mesh,root,SC_PAW,lite,paw,V3(.09f,.09f,.10f),0,0,0,RGB(.30f,.14f,.12f));
        }
        float wag=.3f*sinf(time*1.9f);Vec3 p0=V3(0,.5f,-.45f),p1=vadd(p0,rot_x(rotate_roll(V3(0,.55f,0),wag),-.9f));
        Vec3 p2=vadd(p1,rot_x(rotate_roll(V3(0,.50f,0),1.5f*wag),-1.2f));
        bone(mesh,root,p0,p1,.20f,.26f,fox);bone(mesh,root,p1,p2,.26f,.10f,page);
        ELLIPSOID(p2,V3(.10f,.10f,.10f),14,page);
        BONE(V3(-.70f,.03f,.10f),V3(-.62f,1.83f,.10f),.028f,.024f,wood);
        ELLIPSOID(V3(-.62f,1.78f,.10f),V3(.24f,.20f,.24f),18,RGB(.82f,.72f,.45f));
    }else if(role==FOLK_DARUMA){
        float rock=.05f*sinf(time*1.3f),nod=.08f*talk*sinf(time*9);
        ELLIPSOID(V3(0,.95f,0),V3(.92f,.95f,.92f),28,RGB(.80f,.12f,.10f));
        instance(mesh,&rig_egg,root,V3(0,1.18f,.67f),V3(.52f,.46f,.34f),nod,0,0,page);
        for(int s=-1;s<=1;s+=2){
            size_t brow=mesh->count;PART_BOX(V3(s*.22f,1.46f,.94f),V3(.17f,.035f,.04f),ink);
            folk_tilt(mesh,brow,root,V3(s*.22f,1.46f,.94f),nod,-s*.45f);
            ELLIPSOID(V3(s*.20f,1.30f,.96f),V3(.095f,.09f,.04f),18,s>0?ink:page);
            instance(mesh,&rig_egg,root,V3(s*.17f,1.06f,.96f),V3(.19f,.05f,.04f),0,0,-s*.70f,ink);
        }
        ELLIPSOID(V3(.17f,1.33f,1.f),V3(.025f,.025f,.02f),12,RGB(1,1,1));
        ELLIPSOID(V3(0,1.18f,1.f),V3(.06f,.05f,.04f),14,RGB(.86f,.66f,.52f));
        ELLIPSOID(V3(0,.90f,.92f),V3(.30f,.12f,.06f),18,ink);
        size_t goldpart=mesh->count;
        folk_loop(mesh,root,V3(0,.55f,0),V3(.87f,0,.87f),0,.032f,gold);
        PART_BOX(V3(0,.50f,.91f),V3(.14f,.18f,.02f),gold);folk_surface(mesh,goldpart,"gold",.25f);
        folk_dome(mesh,root,V3(0,1.78f,-.05f),V3(.58f,.16f,.50f),0,RGB(.95f,.97f,1));
        folk_tilt(mesh,first,root,V3(0,0,0),rock,.6f*rock);
    }else if(role==FOLK_FUKURO){
        Color owl=RGB(.46f,.34f,.22f);
        size_t stump=mesh->count;BONE(V3(0,0,0),V3(0,.55f,0),.55f,.55f,RGB(.36f,.26f,.20f));
        ELLIPSOID(V3(0,.56f,0),V3(.50f,.017f,.50f),24,RGB(.62f,.46f,.30f));folk_surface(mesh,stump,"wood",0);
        for(int ring=1;ring<=3;ring++)folk_loop(mesh,root,V3(0,.578f,0),V3(.13f*ring,0,.13f*ring),0,.008f,RGB(.44f,.31f,.21f));
        ELLIPSOID(V3(0,1.20f,0),V3(.52f,.70f,.46f),24,owl);
        ELLIPSOID(V3(0,1.14f,.27f),V3(.36f,.52f,.28f),20,RGB(.90f,.80f,.62f));
        Vec3 h=V3(0,1.88f,0);float turn=.35f*sinf(time*.5f),nod=.06f+.10f*talk*sinf(time*8);
        float lid=clampf(14*fmaxf(0,sinf(time*.7f)-.94f),0,.92f);
        ModelRoot head={model_point(root,h),root.yaw+turn,root.scale};size_t headfirst=mesh->count;
        model_ellipsoid(mesh,head,V3(0,0,0),V3(.44f,.34f,.38f),24,RGB(.48f,.36f,.24f));
        model_ellipsoid(mesh,head,V3(0,-.02f,.18f),V3(.36f,.28f,.18f),20,RGB(.92f,.84f,.66f));
        model_bone(mesh,head,V3(0,-.06f,.34f),V3(0,-.06f,.47f),.069f,.006f,gold);
        for(int s=-1;s<=1;s+=2){
            size_t eye=mesh->count;model_ellipsoid(mesh,head,V3(s*.15f,.06f,.30f),V3(.115f,.115f*(1-lid),.06f),20,RGB(1,.85f,.30f));
            folk_surface(mesh,eye,"glow",.5f);
            model_ellipsoid(mesh,head,V3(s*.15f,.06f,.355f),V3(.05f,.05f*(1-lid),.02f),14,ink);
            size_t lens=mesh->count;folk_loop(mesh,head,V3(s*.15f,.06f,.365f),V3(.105f,.105f,0),2,.013f,gold);folk_surface(mesh,lens,"gold",.3f);
            Vec3 plume[5];float widths[5];
            for(int k=0;k<5;k++){float f=k*.25f;plume[k]=model_point(head,V3(s*(.22f+.20f*f+.16f*f*f),.24f+.76f*f,-.03f*f));widths[k]=head.scale*.13f*(.02f+.98f*powf(1-f,.85f));}
            mesh_sweep(mesh,plume,widths,5,12,owl);
        }
        model_bone(mesh,head,V3(-.057f,.06f,.36f),V3(.057f,.06f,.36f),.013f,.013f,gold);
        folk_tilt(mesh,headfirst,root,h,nod,0);
        for(int s=-1;s<=1;s+=2){
            folk_sculpt(mesh,root,SC_WING,lite,V3(s*.48f,1.66f,-.04f),V3(.35f,.87f,.63f),0,s*.12f,s*3.02f,RGB(.40f,.30f,.20f));
            folk_sculpt(mesh,root,SC_PAW,lite,V3(s*.14f,.62f,.20f),V3(.12f,.065f,.15f),0,0,0,gold);
        }
        size_t book=mesh->count;PART_BOX(V3(0,1.02f,.44f),V3(.30f,.025f,.22f),RGB(.50f,.16f,.16f));
        folk_tilt(mesh,book,root,V3(0,1.02f,.44f),-.5f,0);
        size_t pages=mesh->count;PART_BOX(V3(0,1.05f,.44f),V3(.27f,.02f,.19f),page);
        folk_tilt(mesh,pages,root,V3(0,1.02f,.44f),-.5f,0);folk_surface(mesh,pages,"paper",.25f);
    }
    /* Keep authored metal and paper accents; only unassigned vertices receive
       the role's default surface. Preserve illustration color retention. */
    LeafSurface mat=*leaf_surface_preset(body_surface);
    for(size_t i=first;i<mesh->count;i++){
        Vertex *v=&mesh->v[i];
        if(!v->surface[0]&&!v->surface[1]&&!v->surface[2]&&!v->surface[3]){
            v->surface[0]=(uint8_t)lroundf(mat.roughness*255);v->surface[1]=(uint8_t)lroundf(mat.metalness*255);
            v->surface[3]=(uint8_t)lroundf(mat.smooth*255);v->optics[0]=(uint8_t)lroundf(mat.specular*255);
            v->optics[1]=(uint8_t)lroundf(mat.reflection*255);v->optics[2]=(uint8_t)lroundf(mat.fuzz*255);
            v->optics[3]=(uint8_t)lroundf(mat.translucency*255);
        }
    }
    mesh_storybook_pigment(mesh,first,.70f);
}
void model_margin_folk(Mesh *mesh,ModelRoot root,MarginFolk role,float time){
    model_margin_folk_pose(mesh,root,role,time,0,false);
}
