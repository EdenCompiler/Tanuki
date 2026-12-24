#include "animation.h"
#include <string.h>
#include <stdio.h>
Quat quat_axis(Vec3 a, float r) {
    a = vunit(a);
    float s = sinf(r * .5f);
    return (Quat){a.x * s, a.y * s, a.z * s, cosf(r * .5f)};
}
static Quat normalize(Quat q) {
    float k = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return k > 1e-6f ? (Quat){q.x / k, q.y / k, q.z / k, q.w / k} : (Quat){0, 0, 0, 1};
}
Quat quat_compose(Quat a,Quat b) {
    return normalize((Quat){a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
        a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
        a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
        a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z});
}
Quat quat_mix(Quat a, Quat b, float w) {
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0)
        b = (Quat){-b.x, -b.y, -b.z, -b.w};
    return normalize(
        (Quat){lerpf(a.x, b.x, w), lerpf(a.y, b.y, w), lerpf(a.z, b.z, w), lerpf(a.w, b.w, w)});
}
Mat4 transform_matrix(Transform t) {
    Quat q = normalize(t.rotation);
    float x = q.x, y = q.y, z = q.z, w = q.w;
    Mat4 m = {{(1 - 2 * y * y - 2 * z * z) * t.scale.x, (2 * x * y + 2 * w * z) * t.scale.x,
               (2 * x * z - 2 * w * y) * t.scale.x, 0, (2 * x * y - 2 * w * z) * t.scale.y,
               (1 - 2 * x * x - 2 * z * z) * t.scale.y, (2 * y * z + 2 * w * x) * t.scale.y, 0,
               (2 * x * z + 2 * w * y) * t.scale.z, (2 * y * z - 2 * w * x) * t.scale.z,
               (1 - 2 * x * x - 2 * y * y) * t.scale.z, 0, t.translation.x, t.translation.y,
               t.translation.z, 1}};
    return m;
}
bool skeleton_add(Skeleton *s, const char *n, int parent, Transform t) {
    if (s->count >= LEAF_MAX_BONES || parent >= s->count || parent < -1)
        return false;
    Bone *b = &s->bones[s->count++];
    b->parent = parent;
    b->rest = t;
    snprintf(b->name, sizeof b->name, "%.23s", n);
    return true;
}
void pose_rest(const Skeleton *s, Pose *p) {
    p->count = s->count;
    for (int i = 0; i < s->count; i++)
        p->local[i] = s->bones[i].rest;
    pose_evaluate(s, p);
}
static Transform mix(Transform a, Transform b, float w) {
    return (Transform){vlerp(a.translation, b.translation, w), vlerp(a.scale, b.scale, w),
                       quat_mix(a.rotation, b.rotation, w)};
}
bool clip_key(Clip *c, uint8_t b, float t, Transform x) {
    if (c->count >= LEAF_MAX_KEYS || b >= LEAF_MAX_BONES || !isfinite(t) || !isfinite(c->duration) || t < 0 || t > c->duration)
        return false;
    c->keys[c->count++] = (Keyframe){t, b, x};
    return true;
}
void pose_sample(const Skeleton *s, const Clip *c, float time, Pose *p) {
    /* One scan per clip, not one scan for every bone. Sparse clips still
       inherit the rest pose, and looping tracks interpolate across the wrap. */
    p->count = s->count;
    for (int i=0; i<s->count; i++)
        p->local[i]=s->bones[i].rest;
    if (!c || !isfinite(c->duration) || c->duration<=0.f || !isfinite(time)) {
        pose_evaluate(s,p);
        return;
    }
    float t=c->loop ? fmodf(time,c->duration) : clampf(time,0.f,c->duration);
    if (t<0.f) t+=c->duration;
    const Keyframe *lo[LEAF_MAX_BONES]={0}, *hi[LEAF_MAX_BONES]={0};
    const Keyframe *first[LEAF_MAX_BONES]={0}, *last[LEAF_MAX_BONES]={0};
    for (int i=0; i<c->count; i++) {
        const Keyframe *k=&c->keys[i];
        int b=k->bone;
        if (b>=s->count) continue;
        if (k->time<=t && (!lo[b] || k->time>=lo[b]->time)) lo[b]=k;
        if (k->time>=t && (!hi[b] || k->time<=hi[b]->time)) hi[b]=k;
        if (c->loop) {
            if (!first[b] || k->time<=first[b]->time) first[b]=k;
            if (!last[b] || k->time>=last[b]->time) last[b]=k;
        }
    }
    for (int b=0; b<s->count; b++) {
        const Keyframe *a=lo[b], *d=hi[b];
        float left=a?a->time:0.f, right=d?d->time:0.f;
        if (c->loop && first[b]) {
            if (!a) { a=last[b]; left=a->time-c->duration; }
            if (!d) { d=first[b]; right=d->time+c->duration; }
        }
        if (a && d && right>left)
            p->local[b]=mix(a->transform,d->transform,(t-left)/(right-left));
        else if (a || d)
            p->local[b]=(a?a:d)->transform;
    }
    pose_evaluate(s,p);
}
void pose_blend(const Skeleton *s, Pose *a, const Pose *b, float amount, const float *mask) {
    for (int i = 0; i < s->count; i++)
        a->local[i] = mix(a->local[i], b->local[i], clampf(amount * (mask ? mask[i] : 1), 0, 1));
    pose_evaluate(s, a);
}
void pose_evaluate(const Skeleton *s, Pose *p) {
    for (int i = 0; i < s->count; i++) {
        Mat4 m = transform_matrix(p->local[i]);
        int parent = s->bones[i].parent;
        p->world[i] = parent < 0 ? m : mat_mul(p->world[parent], m);
    }
}
Gait gait_sample(float time, float speed, float offset) {
    float p = time * 7.5f + offset, g = clampf(speed, 0, 1);
    return (Gait){p, sinf(p) * .22f * g, fmaxf(0, cosf(p)) * .12f * g, .035f * sinf(p * 2) * g};
}
