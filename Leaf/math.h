#ifndef LEAF_MATH_H
#define LEAF_MATH_H
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#define LEAF_PI 3.14159265358979323846f
#define LEAF_TAU (2.0f * LEAF_PI)
typedef struct {
    float x, y, z;
} Vec3;
typedef struct {
    float r, g, b, a;
} Color;
typedef struct {
    float m[16];
} Mat4;
typedef struct {
    float x, y, z, w;
} Quat;
#define V3(X, Y, Z) ((Vec3){(X), (Y), (Z)})
#define RGBA(R, G, B, A) ((Color){(R), (G), (B), (A)})
#define RGB(R, G, B) RGBA(R, G, B, 1)
static inline float clampf(float x, float a, float b) {
    return fmaxf(a, fminf(x, b));
}
static inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}
static inline float smoothstep(float a, float b, float x) {
    float t = clampf((x - a) / (b - a), 0, 1);
    return t * t * (3 - 2 * t);
}
static inline Vec3 vadd(Vec3 a, Vec3 b) {
    return V3(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline Vec3 vsub(Vec3 a, Vec3 b) {
    return V3(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline Vec3 vmul(Vec3 a, float s) {
    return V3(a.x * s, a.y * s, a.z * s);
}
static inline float vdot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
static inline Vec3 vcross(Vec3 a, Vec3 b) {
    return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float vlen(Vec3 a) {
    return sqrtf(vdot(a, a));
}
static inline Vec3 vunit(Vec3 a) {
    float n = vlen(a);
    return n > 1e-6f ? vmul(a, 1 / n) : V3(0, 1, 0);
}
static inline float xzdist(Vec3 a, Vec3 b) {
    return hypotf(a.x - b.x, a.z - b.z);
}
static inline Vec3 vlerp(Vec3 a, Vec3 b, float t) {
    return vadd(a, vmul(vsub(b, a), t));
}
static inline Color shade(Color a, float k) {
    return RGBA(a.r * k, a.g * k, a.b * k, a.a);
}
static inline Vec3 rotate_y_sc(Vec3 p,float s,float c){return V3(c*p.x+s*p.z,p.y,c*p.z-s*p.x);}
static inline Vec3 rotate_y(Vec3 p, float a) {
    float s = sinf(a), c = cosf(a);
    return rotate_y_sc(p,s,c);
}
Mat4 mat_identity(void);
Mat4 mat_mul(Mat4 a, Mat4 b);
Mat4 mat_perspective(float fov, float aspect, float near, float far);
Mat4 mat_look_at(Vec3 eye, Vec3 target);
uint32_t leaf_hash(uint32_t x);
uint32_t leaf_hash2(int32_t x, int32_t y);
float leaf_unit(uint32_t h);
float leaf_rng(uint32_t *state);
float leaf_noise(float x, float z);
float leaf_fbm(float x, float z, int octaves);
float leaf_ridged(float x, float z, int octaves);
float leaf_seed_field(uint32_t seed, float x, float z);
bool leaf_parse_seed(const char *text, uint32_t *out);
#endif
