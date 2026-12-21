#include "lighting.h"

static Color mix(Color a,Color b,float t){
    return RGBA(lerpf(a.r,b.r,t),lerpf(a.g,b.g,t),lerpf(a.b,b.b,t),lerpf(a.a,b.a,t));
}
LeafAtmosphere leaf_atmosphere_default(void){
    return (LeafAtmosphere){
        .sun_dir=vunit(V3(-.4f,.7f,-.5f)),.sun=RGB(.75f,.80f,1.10f),
        .ambient=RGB(.25f,.27f,.40f),.fog=RGB(.12f,.10f,.20f),
        .horizon=RGB(.35f,.20f,.45f),.zenith=RGB(.02f,.03f,.12f),.water=RGB(.05f,.12f,.20f),
        .density=.012f,.fog_layer={-2,.075f,.35f,.65f},.clouds={.38f,.68f,.035f,.55f},
        .stars=1,.moon_size=.045f
    };
}
static float height_density(const LeafAtmosphere *a,float y){
    return expf(-fmaxf(0,a->fog_layer[1])*fmaxf(0,y-a->fog_layer[0]));
}
float leaf_fog_amount(const LeafAtmosphere *a,Vec3 eye,Vec3 p){
    float mean=(height_density(a,eye.y)+4*height_density(a,(eye.y+p.y)*.5f)+height_density(a,p.y))/6;
    float legacy=.35f+.65f*expf(-.05f*fmaxf(0,p.y+2));
    float density=lerpf(legacy,lerpf(mean,1,clampf(a->fog_layer[2],0,1)),clampf(a->fog_layer[3],0,1));
    return -expm1f(-vlen(vsub(p,eye))*fmaxf(0,a->density)*density);
}
Color leaf_illustration_light(Color pigment,Vec3 n,const LeafAtmosphere *a,float sh){
    float ndl=vdot(vunit(n),vunit(a->sun_dir));
    float wash=.33f*smoothstep(-.18f,.05f,ndl)+.34f*smoothstep(.30f,.52f,ndl);
    float k=clampf(.56f+.26f*vlen(V3(a->sun.r,a->sun.g,a->sun.b)),.66f,1.03f);
    Color warm=mix(RGB(.91f,.92f,1.05f),RGB(1.12f,1,.81f),clampf(a->sun.r,0,1));
    sh=clampf(sh,0,1);
    Color light=mix(RGB(.52f,.46f,.69f),warm,.30f+wash*(.35f+.65f*sh));
    float v=k*(.57f+.43f*sh);
    return RGBA(pigment.r*light.r*v,pigment.g*light.g*v,pigment.b*light.b*v,pigment.a);
}
static float aces(float x){
    x=fmaxf(0,x);return powf(clampf(x*(2.51f*x+.03f)/(x*(2.43f*x+.59f)+.14f),0,1),.4545f);
}
Color leaf_display_aces(Color linear,float exposure){
    return RGBA(aces(linear.r*exposure),aces(linear.g*exposure),aces(linear.b*exposure),linear.a);
}
Color leaf_atmosphere_wash(Color c,float restored){
    float l=.30f*c.r+.59f*c.g+.11f*c.b;
    return mix(RGBA(l,l,l,c.a),c,clampf(restored,0,1));
}
