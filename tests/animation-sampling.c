/* Standalone: cc -std=c11 tests/animation-sampling.c Leaf/{animation,math}.c -lm -o /tmp/leaf-anim-test */
#include "../Leaf/animation.h"
#include <assert.h>
#include <stdio.h>

static Transform translation(float x, float y) {
    return (Transform){V3(x,y,0),V3(1,1,1),(Quat){0,0,0,1}};
}
static bool near(float a,float b) { return fabsf(a-b)<.001f; }
int main(void) {
    Skeleton s={0};
    Clip a={.duration=2,.loop=true};
    Pose p;
    assert(skeleton_add(&s,"root",-1,translation(0,0)));
    assert(skeleton_add(&s,"child",0,translation(1,2)));
    assert(skeleton_add(&s,"single",1,translation(0,0)));
    /* Keys need not be ordered, and a track can omit the cycle boundaries. */
    assert(clip_key(&a,0,1.5f,translation(3,0)));
    assert(clip_key(&a,2,1.4f,translation(0,4)));
    assert(clip_key(&a,0,.5f,translation(1,0)));
    assert(!clip_key(&a,0,NAN,translation(0,0)));
    pose_sample(&s,&a,0,&p);
    assert(near(p.local[0].translation.x,2));
    assert(near(p.local[1].translation.y,2));
    assert(near(p.local[2].translation.y,4));
    assert(near(p.world[2].m[12],3));
    assert(near(p.world[2].m[13],6));
    pose_sample(&s,&a,-.25f,&p);
    assert(near(p.local[0].translation.x,2.5f));
    a.loop=false;
    pose_sample(&s,&a,0,&p);
    assert(near(p.local[0].translation.x,1));
    pose_sample(&s,&a,9,&p);
    assert(near(p.local[0].translation.x,3));
    Pose other;
    pose_rest(&s,&other);
    other.local[0]=translation(11,0);
    other.local[1]=translation(1,4);
    other.local[1].rotation=(Quat){0,0,0,-1}; /* Equivalent orientation, opposite sign. */
    float mask[LEAF_MAX_BONES]={.5f,0,1};
    pose_blend(&s,&p,&other,.5f,mask);
    assert(near(p.local[0].translation.x,5));
    assert(near(p.local[1].translation.y,2));
    assert(near(p.local[2].translation.y,2));
    assert(near(p.world[2].m[12],6));
    assert(near(p.world[2].m[13],4));
    Quat shortest=quat_mix(p.local[1].rotation,other.local[1].rotation,.5f);
    assert(near(fabsf(shortest.w),1));
    puts("Leaf clips: sparse sampling, looping seam, reverse time, hierarchy and masked blending passed");
    return 0;
}
