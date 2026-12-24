#include "motion.h"

static float wrap(float x,float n) {
    float a=fmodf(x,n);
    return a<0?a+n:a;
}
float leaf_motion_window(float x,float a,float b,float c,float d) {
    return smoothstep(a,b,x)*(1-smoothstep(c,d,x));
}
float leaf_motion_blip(float time,float period,float width,float seed) {
    if(period<=0 || width<=0) return 0;
    float x=wrap(time+seed*1.7f,period);
    return x<width?sinf(LEAF_PI*x/width):0;
}
float leaf_secondary_wave(float clock,float amplitude,float frequency,float lag) {
    return amplitude*sinf(clock*frequency-lag);
}
LeafContactPhase leaf_contact_phase(float phase,float duty) {
    float x=wrap(phase,1),d=clampf(duty,.05f,.95f);
    return (LeafContactPhase){x<d,x<d?0:(x-d)/(1-d)};
}
Vec3 leaf_stride_target(float phase,float duty,float stride,float lift,float amount) {
    float x=wrap(phase,1),d=clampf(duty,.1f,.9f);
    bool swing=x>=d;
    float p=swing?(x-d)/(1-d):x/d;
    float h=sinf(LEAF_PI*p);
    return V3(0,swing?amount*lift*h*h:0,amount*stride*(swing?lerpf(-1,1,smoothstep(0,1,p)):lerpf(1,-1,p)));
}
LeafTwoBone leaf_solve_two_bone(Vec3 hip,Vec3 target,Vec3 pole,float upper,float lower) {
    Vec3 delta=vsub(target,hip);
    float raw=vlen(delta);
    if(upper<=0 || lower<=0) return (LeafTwoBone){hip,hip,true};
    Vec3 axis=raw>1e-5f?vmul(delta,1/raw):V3(0,-1,0);
    float eps=fminf(1e-5f,fminf(upper,lower)*.25f);
    float d=clampf(raw,fabsf(upper-lower)+eps,upper+lower-eps);
    Vec3 p=vsub(pole,hip),projected=vsub(p,vmul(axis,vdot(p,axis)));
    Vec3 bend=vdot(projected,projected)>1e-8f?vunit(projected):
        vunit(vcross(axis,fabsf(axis.z)<.8f?V3(0,0,1):V3(1,0,0)));
    float along=(upper*upper+d*d-lower*lower)/(2*d);
    float height=sqrtf(fmaxf(0,upper*upper-along*along));
    return (LeafTwoBone){vadd(hip,vadd(vmul(axis,along),vmul(bend,height))),
        vadd(hip,vmul(axis,d)),fabsf(d-raw)>1e-4f};
}
static Quat qnorm(Quat q) {
    float k=sqrtf(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
    return k>1e-6f?(Quat){q.x/k,q.y/k,q.z/k,q.w/k}:(Quat){0,0,0,1};
}
static Quat qslerp(Quat a,Quat b,float t) {
    a=qnorm(a);b=qnorm(b);
    float d=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;
    if(d<0){b=(Quat){-b.x,-b.y,-b.z,-b.w};d=-d;}
    if(d>.9995f)return quat_mix(a,b,t);
    float angle=acosf(clampf(d,-1,1)),s=sinf(angle);
    float x=sinf((1-t)*angle)/s,y=sinf(t*angle)/s;
    return qnorm((Quat){a.x*x+b.x*y,a.y*x+b.y*y,a.z*x+b.z*y,a.w*x+b.w*y});
}
bool leaf_track_valid(const LeafMotionTrack *t) {
    if(!t||!t->keys||!t->count||t->kind<LEAF_SCALAR||t->kind>LEAF_ROTATION)return false;
    for(unsigned i=0;i<t->count;i++){
        const LeafMotionKey *k=t->keys+i;
        if(!isfinite(k->time)||k->time<0||(i&&k->time<=t->keys[i-1].time))return false;
        if(t->kind==LEAF_SCALAR&&!isfinite(k->value.scalar))return false;
        if(t->kind==LEAF_VECTOR&&(!isfinite(k->value.vector.x)||!isfinite(k->value.vector.y)||!isfinite(k->value.vector.z)))return false;
        if(t->kind==LEAF_ROTATION&&(!isfinite(k->value.rotation.x)||!isfinite(k->value.rotation.y)||!isfinite(k->value.rotation.z)||!isfinite(k->value.rotation.w)))return false;
    }
    return true;
}
LeafMotionValue leaf_track_sample(const LeafMotionTrack *t,float seconds) {
    if(!t||!t->keys||!t->count)return (LeafMotionValue){.scalar=0};
    const LeafMotionKey *k=t->keys;
    unsigned lo=0,hi=t->count-1;
    float first=k[0].time,last=k[hi].time;
    if(!isfinite(seconds))seconds=first;
    if(t->loop&&last>first)seconds=first+wrap(seconds-first,last-first);
    if(seconds<=first)return k[0].value;
    if(seconds>=last)return k[hi].value;
    while(hi-lo>1){unsigned m=lo+(hi-lo)/2;if(k[m].time<=seconds)lo=m;else hi=m;}
    float u=(seconds-k[lo].time)/(k[hi].time-k[lo].time);
    if(t->smooth)u=smoothstep(0,1,u);
    if(t->kind==LEAF_VECTOR)return (LeafMotionValue){.vector=vlerp(k[lo].value.vector,k[hi].value.vector,u)};
    if(t->kind==LEAF_ROTATION)return (LeafMotionValue){.rotation=qslerp(k[lo].value.rotation,k[hi].value.rotation,u)};
    return (LeafMotionValue){.scalar=lerpf(k[lo].value.scalar,k[hi].value.scalar,u)};
}

bool leaf_rig_clip_valid(const Skeleton *rig,const LeafRigClip *clip) {
    if(!rig||!clip||(!clip->channels&&clip->count))return false;
    for(unsigned j=0;j<clip->count;j++){
        const LeafRigChannel *c=clip->channels+j;
        if(c->bone>=rig->count||c->property<LEAF_TRANSLATE||c->property>LEAF_ROTATE||
           !leaf_track_valid(&c->track)||c->track.kind!=(c->property==LEAF_ROTATE?LEAF_ROTATION:LEAF_VECTOR))return false;
        for(unsigned k=0;k<j;k++)if(clip->channels[k].bone==c->bone&&clip->channels[k].property==c->property)return false;
    }
    return true;
}
void leaf_rig_sample(const Skeleton *rig,const LeafRigClip *clip,float seconds,Pose *out) {
    out->count=rig->count;
    for(int j=0;j<rig->count;j++)out->local[j]=rig->bones[j].rest;
    if(clip)for(unsigned j=0;j<clip->count;j++){
        const LeafRigChannel *c=clip->channels+j;
        if(c->bone>=rig->count)continue;
        LeafMotionValue v=leaf_track_sample(&c->track,seconds);
        Transform *t=out->local+c->bone;
        switch(c->property){
        case LEAF_TRANSLATE:t->translation=v.vector;break;
        case LEAF_SCALE:t->scale=v.vector;break;
        case LEAF_ROTATE:t->rotation=qnorm(v.rotation);break;
        }
    }
    pose_evaluate(rig,out);
}
void leaf_rig_crossfade(const Skeleton *rig,const LeafRigClip *from,float from_time,
                        const LeafRigClip *to,float to_time,float weight,const float *mask,Pose *out) {
    Pose target;
    leaf_rig_sample(rig,from,from_time,out);leaf_rig_sample(rig,to,to_time,&target);
    pose_blend(rig,out,&target,weight,mask);
}

LeafRitualPose leaf_ritual_pose(float clock,bool preparing,float remaining,float duration,
                                bool casting,float release_alpha) {
    float progress=preparing?clampf(1-remaining/fmaxf(.001f,duration),0,1):1;
    float release=casting&&!preparing?clampf(release_alpha,0,1):0;
    float reveal=preparing?lerpf(.12f,1,smoothstep(0,1,progress)):1;
    float speed=casting?8.f:3.8f;
    return (LeafRitualPose){.reveal=reveal,.focus=progress,.glow=preparing?.35f+.65f*progress:
          casting?.35f+.65f*release:.45f,.shuttle=.92f*sinf(clock*speed),
          .shed=clampf(cosf(clock*3*LEAF_PI)*2.2f,-1,1),.release=release,
          .opacity=casting&&!preparing?.55f+.45f*release:1};
}
