#include "math.h"
Mat4 mat_identity(void) {
    return (Mat4){{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
}
Mat4 mat_mul(Mat4 a, Mat4 b) {
    Mat4 r = {{0}};
    for (int c = 0; c < 4; c++)
        for (int i = 0; i < 4; i++)
            for (int k = 0; k < 4; k++)
                r.m[4 * c + i] += a.m[4 * k + i] * b.m[4 * c + k];
    return r;
}
Mat4 mat_perspective(float fov, float aspect, float n, float f) {
    float s = 1 / tanf(fov * .5f);
    return (Mat4){{s / aspect, 0, 0, 0, 0, s, 0, 0, 0, 0, (f + n) / (n - f), -1, 0, 0,
                   2 * f * n / (n - f), 0}};
}
Mat4 mat_look_at(Vec3 eye, Vec3 target) {
    Vec3 f = vunit(vsub(target, eye)), r = vunit(vcross(f, V3(0, 1, 0))), u = vcross(r, f);
    return (Mat4){{r.x, u.x, -f.x, 0, r.y, u.y, -f.y, 0, r.z, u.z, -f.z, 0, -vdot(r, eye),
                   -vdot(u, eye), vdot(f, eye), 1}};
}
/* The same lowbias32/gradient noise and seed phases as Leaf R9. */
uint32_t leaf_hash(uint32_t x) {
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return x ^ (x >> 16);
}
uint32_t leaf_hash2(int32_t x, int32_t y) {
    return leaf_hash((uint32_t)x * 374761393u + (uint32_t)y * 668265263u);
}
float leaf_unit(uint32_t h) {
    return (h & 0xffffffu) * (1.0f / 16777216.0f);
}
float leaf_rng(uint32_t *s) {
    *s += 0x9e3779b9u;
    return leaf_unit(leaf_hash(*s));
}
static float quintic(float x) {
    return x * x * x * (x * (x * 6 - 15) + 10);
}
static float grad(int x, int z, float dx, float dz) {
    static const float G[8][2] = {{1, 0},
                                  {-1, 0},
                                  {0, 1},
                                  {0, -1},
                                  {.70710678f, .70710678f},
                                  {-.70710678f, .70710678f},
                                  {.70710678f, -.70710678f},
                                  {-.70710678f, -.70710678f}};
    uint32_t i = leaf_hash2(x, z) & 7;
    return G[i][0] * dx + G[i][1] * dz;
}
float leaf_noise(float x, float z) {
    int i = (int)floorf(x), j = (int)floorf(z);
    float a = x - i, b = z - j, u = quintic(a), v = quintic(b);
    return 1.4142f * lerpf(lerpf(grad(i, j, a, b), grad(i + 1, j, a - 1, b), u),
                           lerpf(grad(i, j + 1, a, b - 1), grad(i + 1, j + 1, a - 1, b - 1), u), v);
}
float leaf_fbm(float x, float z, int n) {
    float s = 0, a = 1, norm = 0;
    for (int i = 0; i < n; i++) {
        s += a * leaf_noise(x, z);
        norm += a;
        a *= .5f;
        x *= 2;
        z *= 2;
    }
    return s / norm;
}
float leaf_ridged(float x, float z, int n) {
    float s = 0, a = .5f;
    for (int i = 0; i < n; i++) {
        float r = 1 - fabsf(leaf_noise(x, z));
        s += a * r * r;
        a *= .5f;
        x *= 2;
        z *= 2;
    }
    return s;
}
float leaf_seed_field(uint32_t seed, float x, float z) {
    float a = .0001f * (seed % 65521u), b = .0001f * ((uint64_t)seed * 37 % 65519u),
          c = .0001f * ((uint64_t)seed * 97 % 65513u);
    return .54f * (float)sin(x * .007f + z * .003f + a) * (float)cos(z * .006f + b) +
           .30f * (float)sin(x * .021f - z * .016f + b) * (float)cos(z * .018f + c) +
           .16f * (float)sin(x * .049f + z * .042f + c);
}
bool leaf_parse_seed(const char *p, uint32_t *out) {
    uint32_t n = 0;
    int len = 0;
    for (; *p; p++) {
        if (*p < '0' || *p > '9' || ++len > 8)
            return false;
        n = n * 10 + (unsigned)(*p - '0');
    }
    if (!len)
        return false;
    *out = n;
    return true;
}
