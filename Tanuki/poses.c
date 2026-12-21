#include "poses.h"
#define SAT(X) clampf((X),0,1)
#define W leaf_motion_window
#define BLIP leaf_motion_blip
#define S sinf
#define C cosf

static PokoPose sit(PokoPose p,float t) {
    float yawn=BLIP(t,9,1.6f,3);
    p.bob=-.20f;p.pitch=-.62f;p.squash=1.02f;
    p.hip_bl=p.hip_br=1.35f;p.knee_bl=p.knee_br=1.7f;
    p.hip_fl=p.hip_fr=p.knee_fl=p.knee_fr=0;
    p.head_pitch=.35f-.5f*yawn;p.mouth=.95f*yawn;p.blink=fmaxf(p.blink,.8f*yawn);
    p.tail_pitch=0;p.tail_curl=.9f;p.tail_wag=.18f;p.belly=1.04f;p.gourd=0;
    return p;
}
static PokoPose airborne(PokoPose p,float vy) {
    float r=smoothstep(-2,6,vy);
    p.bob=0;p.squash=lerpf(.97f,1.12f,r);p.pitch=lerpf(.08f,-.22f,r);
    p.hip_fl=lerpf(.45f,1,r);p.hip_fr=lerpf(.55f,.9f,r);
    p.knee_fl=p.knee_fr=lerpf(.2f,.9f,r);
    p.hip_bl=lerpf(-.25f,-.75f,r);p.hip_br=lerpf(-.15f,-.7f,r);
    p.knee_bl=p.knee_br=lerpf(.1f,.5f,r);
    p.ear_back=lerpf(-.4f,.9f,r);p.tail_pitch=lerpf(.9f,-.1f,r);p.tail_wag=.15f;
    p.head_pitch=lerpf(.05f,-.2f,r);p.mouth=lerpf(.2f,.5f,r);p.head_yaw=0;
    p.leaf_tilt=lerpf(.6f,-.5f,r);p.leaf_lift=lerpf(.12f,0,r);return p;
}
static PokoPose paddle(PokoPose p,float time,float speed){
    float f=time*(5.5f+2.3f*SAT(speed)),s=S(f),c=C(f);
    p.bob=-.075f+.035f*S(2*f);p.pitch=.22f;p.roll=.075f*s;p.twist=.025f*c;
    p.hip_fl=.65f+.66f*s;p.hip_fr=.65f-.66f*s;
    p.knee_fl=.28f+.55f*fmaxf(0,c);p.knee_fr=.28f+.55f*fmaxf(0,-c);
    p.hip_bl=-.26f-.52f*s;p.hip_br=-.26f+.52f*s;
    p.knee_bl=.25f+.38f*fmaxf(0,-c);p.knee_br=.25f+.38f*fmaxf(0,c);
    p.head_pitch=-.20f;p.head_yaw=0;p.ear_back=.35f;p.tail_pitch=.02f;p.tail_wag=.48f;p.tail_t=f*.70f;
    p.leaf_lift=.035f+.025f*c;p.leaf_tilt=.12f*s;return p;
}
PokoPose poko_locomotion(PokoPoseInput i) {
    PokoPose p=PokoPose_rest();
    float t=i.time,move=SAT(i.speed),run=SAT((i.speed-1)/.55f);
    float ph=i.stride*LEAF_TAU/3.2f,s=S(ph),c=C(ph);
    float amp=move*(.50f+.34f*run),lift=move*(.85f+.4f*run);
    float still=1-move,breath=S(t*2.1f),land=SAT(i.landing);
    p.bob=move*(.03f+.035f*run)*fabsf(s)+.008f*breath-.09f*land*C(land*2);
    p.pitch=.02f*move+.10f*run+.035f*move*S(2*ph);
    p.roll=.05f*move*s;p.twist=.07f*move*s;p.squash=1+.012f*breath-.20f*land;
    p.head_pitch=-.1f*run+.05f*move*S(1+2*ph)+.04f*still*S(t*.9f);
    p.head_yaw=.32f*still*S(t*.47f)*C(t*.19f);p.head_roll=.06f*still*S(t*.7f);
    p.blink=BLIP(t,3.7f,.17f,0);p.ear_l=.5f*BLIP(t,5.3f,.28f,1)*still;
    p.ear_r=.5f*BLIP(t,7.1f,.28f,2)*still;p.ear_back=.55f*run+.1f*move;
    p.tail_pitch=lerpf(.45f,.12f,move)-.15f*run;p.tail_wag=lerpf(.38f,.24f,move);
    p.tail_t=t*2.1f+ph*.5f;
    p.hip_fl=p.hip_br=amp*s;p.hip_fr=p.hip_bl=-amp*s;
    p.knee_fl=p.knee_br=lift*fmaxf(0,c);p.knee_fr=p.knee_bl=lift*fmaxf(0,-c);
    p.gourd=.25f*move*s+.05f*S(t*1.3f);p.leaf_tilt=.12f*move*S(.6f+ph)-.25f*run;p.leaf_lift=.02f*breath;
    p=PokoPose_blend(p,sit(p,t),i.rest);p=PokoPose_blend(p,airborne(p,i.vy),i.air);
    if(i.contact_gait && i.air<.01f && i.rest<.01f){
        p.bob=-.032f+.017f*move*fabsf(S(2*LEAF_TAU*i.contact_phase))-.05f*fabsf(i.lean);
        p.pitch=.12f*i.lean+.03f*move;p.roll=-.14f*i.turn;p.twist=.10f*i.turn;
        p.head_yaw+=.18f*i.turn;p.head_roll+=.08f*i.turn;
        p.tail_wag+=.19f*fabsf(i.turn);p.ear_back=fmaxf(p.ear_back,.40f*fabsf(i.lean));
    }
    return PokoPose_blend(p,paddle(p,t,i.speed),SAT(i.swim));
}
static PokoPose glide(PokoPose p,float t) {
    float sw=S(t*2.3f);p.bob=0;p.squash=.97f;p.pitch=.18f;p.roll=.06f*sw;
    p.hip_fl=p.hip_fr=1.05f;p.knee_fl=p.knee_fr=.1f;p.hip_bl=p.hip_br=-.75f;p.knee_bl=p.knee_br=.15f;
    p.ear_back=.9f;p.tail_pitch=.05f;p.tail_wag=.2f;p.tail_curl=0;p.head_pitch=-.18f;p.head_yaw=0;p.mouth=.35f;p.blink=0;
    p.leaf_lift=.62f;p.leaf_tilt=.08f*sw;p.leaf_spin=t*.7f;p.leaf_size=3.3f;p.glow=.55f;return p;
}
static PokoPose cast(PokoPose p,float t){
    float sw=S(t*2);p.pitch=-.78f;p.bob=-.04f;p.squash=1.04f;
    p.hip_fl=p.hip_fr=1.2f;p.knee_fl=p.knee_fr=1;p.paw_in_l=p.paw_in_r=.55f;p.hand_contact=1;
    p.hip_bl=p.hip_br=.1f;p.knee_bl=p.knee_br=.25f;p.head_pitch=-.5f+.04f*sw;
    p.head_yaw=0;p.head_roll=.05f*sw;p.blink=.3f;p.mouth=0;p.ear_back=-.2f;
    p.tail_pitch=.85f;p.tail_wag=.5f;p.tail_curl=0;p.leaf_lift=.32f+.05f*S(t*3);
    p.leaf_spin=t*2.4f;p.leaf_tilt=0;p.glow=.9f+.1f*S(t*7);p.gourd=.15f*sw;return p;
}
/* These immutable curves are the original Lisp attack timings.
   The general Leaf track sampler supplies the smooth key interpolation. */
static const LeafMotionKey wind_keys[]={LEAF_SCALAR_KEY(0,0),LEAF_SCALAR_KEY(.24f,1)};
static const LeafMotionKey hit_keys[]={LEAF_SCALAR_KEY(.24f,0),LEAF_SCALAR_KEY(.38f,1)};
static const LeafMotionKey recover_keys[]={LEAF_SCALAR_KEY(.60f,0),LEAF_SCALAR_KEY(1,1)};
static const LeafMotionTrack wind_track={wind_keys,2,LEAF_SCALAR,false,true};
static const LeafMotionTrack hit_track={hit_keys,2,LEAF_SCALAR,false,true};
static const LeafMotionTrack recover_track={recover_keys,2,LEAF_SCALAR,false,true};
PokoPose poko_action(PokoPose base,PokoAction action,float x,unsigned index) {
    PokoPose p=base;x=SAT(x);
    float w=W(x,0,.10f,.82f,1);
    switch(action){
    case POSE_CLAW:{
        float wind=leaf_track_sample(&wind_track,x).scalar,hit=leaf_track_sample(&hit_track,x).scalar,rec=leaf_track_sample(&recover_track,x).scalar;
        float out=hit*(1-rec),dir=index==2?-1:1;
        if(index==3){
            p.twist=LEAF_TAU*smoothstep(.12f,.82f,x);p.lunge=.30f*out;p.pitch=.12f*out;p.roll=-.30f*S(LEAF_PI*x);
            p.hip_fl=p.hip_fr=1.2f*out;p.knee_fl=p.knee_fr=.3f;p.paw_in_l=p.paw_in_r=-.5f*out;
            p.tail_pitch=.35f+.2f*out;p.tail_wag=.3f+.9f*out;p.tail_t=x*14;p.mouth=.8f*out;p.blink=.5f*out;p.ear_back=.9f;p.head_pitch=-.1f*out;
            PokoPose b=PokoPose_blend(base,p,w);b.twist=p.twist;return b;
        }
        float claw=1.55f*out-.65f*wind*(1-hit),other=-.35f*out;
        p.twist=dir*(.45f*wind-1.25f*hit+.85f*rec);p.lunge=-.085f*wind*(1-hit)+.28f*out;
        p.pitch=-.17f*wind*(1-hit)+.25f*out;p.hip_fr=index==2?other:claw;p.hip_fl=index==2?claw:other;
        p.knee_fr=index==2?0:.25f*out;p.knee_fl=index==2?.25f*out:0;
        p.paw_in_r=index==2?0:.5f*out;p.paw_in_l=index==2?.5f*out:0;
        p.mouth=.7f*out;p.blink=.55f*out;p.ear_back=.8f;p.tail_wag=.7f;p.tail_pitch=.25f;
        p.head_yaw=dir*.2f*out;p.roll=dir*(.12f*wind*(1-hit)-.19f*out);break;
    }
    case POSE_DRUM:{
        float up=W(x,0,.22f,.86f,1),q=31*(x-.2f),drum=W(x,.2f,.26f,.56f,.62f);
        float l=drum*fmaxf(0,S(q)),r=drum*fmaxf(0,-S(q)),thump=drum*fabsf(S(q));
        float blast=W(x,.58f,.66f,.68f,.84f);
        p.pitch=-1.02f*up;p.bob=-.05f*up;p.squash=1+.05f*up-.08f*blast;
        p.hip_fl=up+.28f*l;p.hip_fr=up+.28f*r;p.knee_fl=p.knee_fr=1.35f*up;
        p.paw_in_l=p.paw_in_r=.8f*up;p.hand_contact=up;p.hand_tap_l=fmaxf(l,blast);p.hand_tap_r=fmaxf(r,blast);
        p.hip_bl=p.hip_br=.2f*up;p.knee_bl=p.knee_br=.4f*up;p.belly=1+.10f*thump+.20f*blast;
        p.head_pitch=-.3f*up-.35f*blast;p.mouth=fmaxf(.8f*drum,blast);p.blink=.35f*up;p.ear_back=.6f*up;
        p.tail_pitch=up;p.tail_wag=.3f+.7f*drum;p.tail_t=x*30;p.glow=.15f+.9f*blast;p.leaf_lift=.22f*blast;p.leaf_spin=x*18;break;
    }
    case POSE_ROLL:{
        float curl=W(x,0,.18f,.80f,1);p.spin=LEAF_TAU*smoothstep(.04f,.96f,x);p.curl=curl;p.bob=.34f*curl;p.squash=1-.22f*curl;
        p.hip_fl=p.hip_fr=1.35f*curl;p.hip_bl=p.hip_br=1.5f*curl;p.knee_fl=p.knee_fr=1.9f*curl;p.knee_bl=p.knee_br=2*curl;
        p.head_pitch=.9f*curl;p.blink=curl;p.ear_back=curl;p.tail_pitch=1.1f*curl;p.tail_curl=.8f*curl;p.leaf_tilt=.4f*curl;p.mouth=0;
        PokoPose b=PokoPose_blend(base,p,W(x,0,.06f,.9f,1));b.spin=p.spin;return b;
    }
    case POSE_HURT:{
        float e=S(LEAF_PI*x);p.pitch=-.45f*e;p.lunge=-.28f*e;p.squash=1-.14f*e;p.roll=.28f*e*S(18*x);
        p.blink=1;p.mouth=.7f*e;p.ear_back=1;p.head_pitch=-.35f*e;p.tail_pitch=.9f*e;p.tail_wag=.1f;
        p.hip_fl=p.hip_fr=p.knee_fl=p.knee_fr=.5f*e;p.flash=.5f*(1-x);w=W(x,0,.08f,.7f,1);break;
    }
    default:return base;
    }
    return PokoPose_blend(base,p,w);
}
PokoPose poko_pose(PokoPoseInput i) {
    PokoPose p=poko_locomotion(i);
    p=PokoPose_blend(p,glide(p,i.time),i.glide);
    p=PokoPose_blend(p,cast(p,i.time),i.cast);
    p=poko_action(p,i.action,i.progress,i.combo);
    if(i.talking&&i.action==POSE_NONE){
        float t=i.talk_age,g=W(t,0,.20f,.85f,1.35f),nod=W(t,.10f,.32f,.47f,.82f);
        PokoPose q=p;q.bob=-.04f;q.pitch=-.52f*g;q.hip_fl=.95f*g;q.knee_fl=.65f*g;q.paw_in_l=.15f*g;
        q.head_pitch=.34f*nod-.08f-.06f*S(2.2f*i.time);q.head_yaw=0;q.head_roll=-.12f*g;
        q.ear_l=.30f*g;q.ear_r=-.12f*g;q.tail_wag=.65f;q.tail_t=i.time*3.4f;q.mouth=.10f*g;
        p=PokoPose_blend(p,q,smoothstep(0,.18f,t));
    }
    return p;
}
