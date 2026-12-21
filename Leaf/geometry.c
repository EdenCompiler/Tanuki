#include "geometry.h"
#include <stdlib.h>
#include <string.h>
float sdf_ellipsoid(Vec3 p, Vec3 c, Vec3 r) {
    p = vsub(p, c);
    float q0 = vlen(V3(p.x / r.x, p.y / r.y, p.z / r.z)),
          q1 = vlen(V3(p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)));
    return q1 > 1e-7f ? q0 * (q0 - 1) / q1 : -fminf(r.x, fminf(r.y, r.z));
}
float sdf_capsule(Vec3 p, Vec3 a, Vec3 b, float r) {
    Vec3 pa = vsub(p, a), ba = vsub(b, a);
    float k = clampf(vdot(pa, ba) / fmaxf(1e-8f, vdot(ba, ba)), 0, 1);
    return vlen(vsub(pa, vmul(ba, k))) - r;
}
float sdf_box(Vec3 p, Vec3 c, Vec3 h) {
    p = vsub(p, c);
    Vec3 q = V3(fabsf(p.x) - h.x, fabsf(p.y) - h.y, fabsf(p.z) - h.z);
    return vlen(V3(fmaxf(0, q.x), fmaxf(0, q.y), fmaxf(0, q.z))) +
           fminf(fmaxf(q.x, fmaxf(q.y, q.z)), 0);
}
float sdf_smooth_union(float a, float b, float k) {
    if (k <= 0)
        return fminf(a, b);
    float h = clampf(.5f + .5f * (b - a) / k, 0, 1);
    return lerpf(b, a, h) - k * h * (1 - h);
}
float sdf_subtract(float a, float b, float k) {
    return -sdf_smooth_union(-a, b, k);
}
static Vec3 matrix_point(Mat4 m, Vec3 p) {
    return V3(m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12],
              m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13],
              m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14]);
}
static Vec3 matrix_vector(Mat4 m, Vec3 p) {
    return V3(m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z,
              m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z,
              m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z);
}
void mesh_append_pose(Mesh *dst, const Mesh *src, Transform t, Color c) {
    Mat4 transform = transform_matrix(t);
    Transform nt = t;
    nt.translation = V3(0, 0, 0);
    nt.scale = V3(1 / fmaxf(.0001f, t.scale.x), 1 / fmaxf(.0001f, t.scale.y),
                  1 / fmaxf(.0001f, t.scale.z));
    Mat4 normal = transform_matrix(nt);
    for (size_t i = 0; i + 2 < src->count; i += 3) {
        Vertex v[3];
        for (int k = 0; k < 3; k++) {
            v[k] = src->v[i + k];
            v[k].position = matrix_point(transform, v[k].position);
            v[k].normal = vunit(matrix_vector(normal, v[k].normal));
            v[k].color = RGBA(v[k].color.r * c.r, v[k].color.g * c.g, v[k].color.b * c.b,
                              v[k].color.a * c.a);
        }
        mesh_triangle(dst, v[0], v[1], v[2]);
    }
}
static Vertex param_vertex(ParametricFn f, PaintFn paint, void *user, float u, float v) {
    Vec3 p = f(u, v, user), du = vsub(f(u + .0005f, v, user), f(u - .0005f, v, user)),
         dv = vsub(f(u, v + .0005f, user), f(u, v - .0005f, user));
    Vec3 n = vunit(vcross(dv, du));
    if (vlen(n) < .1f)
        n = vunit(p);
    return (Vertex){p, n, paint ? paint(p, n, u, v, user) : RGB(1, 1, 1)};
}
bool mesh_parametric(Mesh *m, ParametricFn f, PaintFn paint, void *user, int nu, int nv) {
    if (!f || nu < 3 || nv < 2 || nu > 160 || nv > 160)
        return false;
    Vertex *v = malloc((size_t)(nu + 1) * (nv + 1) * sizeof *v);
    if (!v)
        return false;
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++)
            v[j * (nu + 1) + i] = param_vertex(f, paint, user, (float)i / nu, (float)j / nv);
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            int k = j * (nu + 1) + i;
            mesh_triangle(m, v[k], v[k + nu + 1], v[k + nu + 2]);
            mesh_triangle(m, v[k], v[k + nu + 2], v[k + 1]);
        }
    free(v);
    return !m->failed;
}
static Vec3 sdf_normal(DistanceFn f, void *u, Vec3 p, float eps) {
    return vunit(V3(f(vadd(p, V3(eps, 0, 0)), u) - f(vsub(p, V3(eps, 0, 0)), u),
                    f(vadd(p, V3(0, eps, 0)), u) - f(vsub(p, V3(0, eps, 0)), u),
                    f(vadd(p, V3(0, 0, eps)), u) - f(vsub(p, V3(0, 0, eps)), u)));
}
static Vertex edge(Vertex v0, Vertex v1, float d0, float d1, DistanceFn f, PaintFn paint,
                   void *user, float eps) {
    /* Shared lattice edges must interpolate bit-for-bit identically even
       when neighbouring tetrahedra traverse in opposite directions. */
    Vec3 a=v0.position,b=v1.position;
    if(a.x>b.x||(a.x==b.x&&(a.y>b.y||(a.y==b.y&&a.z>b.z)))) {
        Vertex tmp=v0;v0=v1;v1=tmp;float d=d0;d0=d1;d1=d;
    }
    float t = clampf(d0 / (d0 - d1), 0, 1);
    Vec3 p = vlerp(v0.position, v1.position, t), n = sdf_normal(f, user, p, eps);
    return (Vertex){p, n, paint ? paint(p, n, 0, 0, user) : RGB(1, 1, 1)};
}
static void sdf_triangle(Mesh *m, Vertex a, Vertex b, Vertex c,Vec3 outside) {
    Vec3 n = vcross(vsub(b.position, a.position), vsub(c.position, a.position));
    /* The tetrahedral linear field, not an approximate analytical normal,
       determines orientation at a crease or CSG cut. */
    if (vdot(n, outside) < 0)
        mesh_triangle(m, c, b, a);
    else
        mesh_triangle(m, a, b, c);
}
static void tetra(Mesh *m, Vertex p[4], float d[4], DistanceFn f, PaintFn paint, void *u,
                  float eps) {
    int in[4], out[4], ni = 0, no = 0;
    for (int i = 0; i < 4; i++) {
        if (d[i] < 0)
            in[ni++] = i;
        else
            out[no++] = i;
    }
    if (!ni || !no)
        return;
    Vec3 negative=V3(0,0,0),positive=V3(0,0,0);
    for(int i=0;i<ni;i++)negative=vadd(negative,p[in[i]].position);
    for(int i=0;i<no;i++)positive=vadd(positive,p[out[i]].position);
    Vec3 outside=vsub(vmul(positive,1.f/no),vmul(negative,1.f/ni));
    if (ni == 1 || no == 1) {
        int a = ni == 1 ? in[0] : out[0];
        int *b = ni == 1 ? out : in;
        Vertex v[3];
        for (int i = 0; i < 3; i++)
            v[i] = edge(p[a], p[b[i]], d[a], d[b[i]], f, paint, u, eps);
        sdf_triangle(m, v[0], v[1], v[2],outside);
    } else {
        Vertex a = edge(p[in[0]], p[out[0]], d[in[0]], d[out[0]], f, paint, u, eps),
               b = edge(p[in[0]], p[out[1]], d[in[0]], d[out[1]], f, paint, u, eps),
               c = edge(p[in[1]], p[out[0]], d[in[1]], d[out[0]], f, paint, u, eps),
               e = edge(p[in[1]], p[out[1]], d[in[1]], d[out[1]], f, paint, u, eps);
        sdf_triangle(m, a, b, c,outside);
        sdf_triangle(m, b, e, c,outside);
    }
}
bool mesh_isosurface(Mesh *m, DistanceFn f, PaintFn paint, void *u, Bounds b, int n) {
    if (!m||!f||n<4||n>80||
        !isfinite(b.min.x)||!isfinite(b.min.y)||!isfinite(b.min.z)||
        !isfinite(b.max.x)||!isfinite(b.max.y)||!isfinite(b.max.z)||
        b.max.x<=b.min.x||b.max.y<=b.min.y||b.max.z<=b.min.z)
        return false;
    int s = n + 1;
    size_t size = (size_t)s * s * s;
    float *sample = malloc(size * sizeof *sample);
    if (!sample)
        return false;
    Vec3 scale = vmul(vsub(b.max, b.min), 1.f / n);
    float eps = fmaxf(.0001f, vlen(scale) * .04f);
    for (int z = 0; z < s; z++)
        for (int y = 0; y < s; y++)
            for (int x = 0; x < s; x++) {
                float d=f(vadd(b.min,V3(x*scale.x,y*scale.y,z*scale.z)),u);
                if(!isfinite(d)){free(sample);return false;}
                /* Prevent vanishing triangles where an analytic surface
                   passes exactly through a grid vertex. A tiny cell-relative
                   displacement preserves the sign and the shape. */
                float gap=fminf(scale.x,fminf(scale.y,scale.z))*.012f;
                if(fabsf(d)<gap)d=d<0?-gap:gap;
                sample[(z*s+y)*s+x]=d;
            }
    static const int tet[6][4] = {{0, 1, 3, 7}, {0, 3, 2, 7}, {0, 2, 6, 7},
                                  {0, 6, 4, 7}, {0, 4, 5, 7}, {0, 5, 1, 7}};
    for (int z = 0; z < n; z++)
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                Vertex p[8];
                float d[8];
                unsigned mask = 0;
                for (int i = 0; i < 8; i++) {
                    int a = x + (i & 1), bb = y + ((i >> 1) & 1), c = z + ((i >> 2) & 1);
                    p[i] = (Vertex){.position =
                                        vadd(b.min, V3(a * scale.x, bb * scale.y, c * scale.z))};
                    d[i] = sample[(c * s + bb) * s + a];
                    if (d[i] < 0)
                        mask |= 1u << i;
                }
                if (!mask || mask == 255)
                    continue;
                for (int i = 0; i < 6; i++) {
                    Vertex v[4];
                    float ds[4];
                    for (int j = 0; j < 4; j++) {
                        int k = tet[i][j];
                        v[j] = p[k];
                        ds[j] = d[k];
                    }
                    tetra(m, v, ds, f, paint, u, eps);
                }
            }
    free(sample);
    return !m->failed;
}
void mesh_sweep_painted(Mesh *m, const Vec3 *p, const Vec3 *r, int n, int sides, PaintFn paint,
                        void *u) {
    if (n < 2 || n > 128 || sides < 3 || sides > 64)
        return;
    Vertex *v = malloc((size_t)n * (sides + 1) * sizeof *v);
    if (!v) {
        m->failed = true;
        return;
    }
    Vec3 prev = V3(1, 0, 0);
    for (int j = 0; j < n; j++) {
        Vec3 axis = vunit(vsub(p[j < n - 1 ? j + 1 : j], p[j ? j - 1 : j]));
        Vec3 tangent = vsub(prev, vmul(axis, vdot(prev, axis)));
        if (vlen(tangent) < .1f)
            tangent = vcross(axis, V3(0, 1, 0));
        if (vlen(tangent) < .1f)
            tangent = vcross(axis, V3(0, 0, 1));
        tangent = vunit(tangent);
        prev = tangent;
        Vec3 bin = vunit(vcross(axis, tangent));
        for (int k = 0; k <= sides; k++) {
            float angle = k * LEAF_TAU / sides;
            Vec3 n0 = vadd(vmul(tangent, cosf(angle)), vmul(bin, sinf(angle)));
            Vec3 q = vadd(
                p[j], vadd(vmul(tangent, cosf(angle) * r[j].x), vmul(bin, sinf(angle) * r[j].y)));
            v[j * (sides + 1) + k] = (Vertex){
                q, n0,
                paint ? paint(q, n0, (float)k / sides, (float)j / (n - 1), u) : RGB(1, 1, 1)};
        }
    }
    for (int j = 0; j < n - 1; j++)
        for (int k = 0; k < sides; k++) {
            int i = j * (sides + 1) + k;
            mesh_triangle(m, v[i], v[i + 1], v[i + sides + 2]);
            mesh_triangle(m, v[i], v[i + sides + 2], v[i + sides + 1]);
        }
    for (int j = 0; j < n; j += n - 1)
        for (int k = 0; k < sides; k++) {
            Vertex a = v[j * (sides + 1) + k], b = v[j * (sides + 1) + k + 1];
            Vertex c = {p[j], vunit(vsub(p[j], p[j ? j - 1 : j + 1])), a.color};
            if (j)
                mesh_triangle(m, b, a, c);
            else
                mesh_triangle(m, a, b, c);
        }
    free(v);
}
void mesh_leaf(Mesh *m, ModelRoot r, float length, float width, float lift, Color c) {
    Vec3 spine[12];
    float rad[12];
    for (int i = 0; i < 12; i++) {
        float t = i / 11.f;
        float z = length * (t - .2f), w = width * sinf(t * LEAF_PI);
        Vec3 mid = V3(.04f * sinf(t * LEAF_PI), lift * sinf(t * LEAF_PI), z);
        spine[i] = model_point(r, mid);
        rad[i] = .008f * r.scale;
        if (i == 11)
            continue;
        float t1 = (i + 1) / 11.f, w1 = width * sinf(t1 * LEAF_PI);
        Vec3 next = V3(.04f * sinf(t1 * LEAF_PI), lift * sinf(t1 * LEAF_PI), length * (t1 - .2f));
        for (int side = -1; side <= 1; side += 2) {
            Vec3 a = model_point(r, mid), b = model_point(r, vadd(mid, V3(side * w, -w * .18f, 0))),
                 d = model_point(r, vadd(next, V3(side * w1, -w1 * .18f, 0))),
                 e = model_point(r, next);
            Color cc = side > 0 ? c : shade(c, .83f);
            mesh_flat(m, a, b, d, cc);
            mesh_flat(m, a, d, e, cc);
        }
        if (i % 2 == 0) {
            for (int side = -1; side <= 1; side += 2)
                mesh_tube(m, model_point(r, mid),
                          model_point(r, vadd(next, V3(side * w1 * .85f, -w1 * .14f, 0))),
                          .003f * r.scale, .001f * r.scale, 5, shade(c, .62f));
        }
    }
    mesh_sweep(m, spine, rad, 12, 6, shade(c, .62f));
}
