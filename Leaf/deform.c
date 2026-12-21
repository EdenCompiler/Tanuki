#include "deform.h"

#include <stdlib.h>

static bool finite_vec(Vec3 a) {
    return isfinite(a.x) && isfinite(a.y) && isfinite(a.z);
}

static bool valid_mesh(const Mesh *mesh) {
    return mesh && !mesh->failed && mesh->count % 3 == 0 && mesh->count <= 3000000u &&
           (!mesh->count || mesh->v);
}

static bool replace(Mesh *dst, Mesh *tmp) {
    if (tmp->failed) {
        mesh_free(tmp);
        return false;
    }
    mesh_free(dst);
    *dst = *tmp;
    return true;
}

Vec3 deform_bend(Vec3 p, const void *data) {
    const Bend *b = data;
    if (!b || fabsf(b->angle) < 1.e-5f || b->length <= 0)
        return p;
    float radius = b->length / b->angle;
    float theta = p.y / radius, d = radius - p.z;
    return V3(p.x, d * sinf(theta), radius - d * cosf(theta));
}

Vec3 deform_twist(Vec3 p, const void *data) {
    const Twist *tw = data;
    return tw ? rotate_y(p, -tw->radians_per_unit * p.y) : p;
}

Vec3 deform_taper(Vec3 p, const void *data) {
    const Taper *t = data;
    if (!t || t->length <= 0)
        return p;
    float s = lerpf(t->from, t->to, clampf(p.y / t->length, 0, 1));
    return V3(p.x * s, p.y, p.z * s);
}

static Vec3 cofactor(Vec3 a, Vec3 b, Vec3 c, Vec3 n) {
    return vadd(vadd(vmul(vcross(b, c), n.x), vmul(vcross(c, a), n.y)), vmul(vcross(a, b), n.z));
}

static Vec3 normal_or(Vec3 n, Vec3 fallback) {
    float length = vlen(n);
    return isfinite(length) && length > 1.e-10f ? vmul(n, 1 / length) : fallback;
}

bool mesh_deform(Mesh *dst, const Mesh *src, MeshDeformer fn, const void *data) {
    if (!dst || !valid_mesh(src) || !fn)
        return false;
    Mesh tmp = {0};
    for (size_t i = 0; i < src->count; i += 3) {
        Vertex v[3];
        for (int k = 0; k < 3; ++k) {
            v[k] = src->v[i + k];
            Vec3 p = v[k].position;
            Vec3 ex = V3(.001f, 0, 0), ey = V3(0, .001f, 0), ez = V3(0, 0, .001f);
            Vec3 a = vmul(vsub(fn(vadd(p, ex), data), fn(vsub(p, ex), data)), 500);
            Vec3 b = vmul(vsub(fn(vadd(p, ey), data), fn(vsub(p, ey), data)), 500);
            Vec3 c = vmul(vsub(fn(vadd(p, ez), data), fn(vsub(p, ez), data)), 500);
            v[k].position = fn(p, data);
            if (!finite_vec(v[k].position) || !finite_vec(a) || !finite_vec(b) || !finite_vec(c)) {
                mesh_free(&tmp);
                return false;
            }
            v[k].normal = normal_or(cofactor(a, b, c, v[k].normal), v[k].normal);
        }
        mesh_triangle(&tmp, v[0], v[1], v[2]);
    }
    return replace(dst, &tmp);
}

bool mesh_transform(Mesh *dst, const Mesh *src, Mat4 matrix) {
    if (!dst || !valid_mesh(src))
        return false;
    const float *m = matrix.m;
    if (m[3] != 0 || m[7] != 0 || m[11] != 0 || m[15] != 1)
        return false;
    Vec3 a = V3(m[0], m[1], m[2]), b = V3(m[4], m[5], m[6]), c = V3(m[8], m[9], m[10]);
    Vec3 t = V3(m[12], m[13], m[14]);
    float determinant = vdot(a, vcross(b, c));
    if (!isfinite(determinant) || fabsf(determinant) < 1.e-12f || !finite_vec(t))
        return false;
    float handedness = determinant < 0 ? -1.f : 1.f;
    Mesh tmp = {0};
    for (size_t i = 0; i < src->count; i += 3) {
        Vertex v[3];
        for (int k = 0; k < 3; ++k) {
            v[k] = src->v[i + k];
            Vec3 p = v[k].position;
            v[k].position = vadd(t, vadd(vadd(vmul(a, p.x), vmul(b, p.y)), vmul(c, p.z)));
            v[k].normal = normal_or(vmul(cofactor(a, b, c, v[k].normal), handedness), v[k].normal);
            if (!finite_vec(v[k].position)) {
                mesh_free(&tmp);
                return false;
            }
        }
        mesh_triangle(&tmp, v[0], v[determinant < 0 ? 2 : 1], v[determinant < 0 ? 1 : 2]);
    }
    return replace(dst, &tmp);
}

bool mesh_bounds(const Mesh *src, Bounds *out) {
    if (!valid_mesh(src) || !src->count || !out)
        return false;
    Vec3 lo = src->v[0].position, hi = lo;
    for (size_t i = 0; i < src->count; ++i) {
        Vec3 p = src->v[i].position;
        if (!finite_vec(p))
            return false;
        lo = V3(fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z));
        hi = V3(fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z));
    }
    *out = (Bounds){lo, hi};
    return true;
}

static void bernstein(float t, float out[4]) {
    float u = 1 - t;
    out[0] = u * u * u;
    out[1] = 3 * u * u * t;
    out[2] = 3 * u * t * t;
    out[3] = t * t * t;
}

typedef struct {
    const MeshLattice *lattice;
    Vec3 lo, span;
} LatticeContext;

static Vec3 lattice_at(Vec3 p, const void *data) {
    const LatticeContext *c = data;
    Vec3 d = vsub(p, c->lo), span = c->span;
    float x[4], y[4], z[4];
    bernstein(span.x > 1.e-6f ? d.x / span.x : .5f, x);
    bernstein(span.y > 1.e-6f ? d.y / span.y : .5f, y);
    bernstein(span.z > 1.e-6f ? d.z / span.z : .5f, z);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k)
                p = vadd(p, vmul(c->lattice->offsets[i][j][k], x[i] * y[j] * z[k]));
    return p;
}

bool mesh_lattice(Mesh *dst, const Mesh *src, const MeshLattice *lat) {
    Bounds box;
    if (!lat || !mesh_bounds(src, &box))
        return false;
    LatticeContext context = {lat, box.min, vsub(box.max, box.min)};
    return mesh_deform(dst, src, lattice_at, &context);
}

typedef struct {
    RadialField fn;
    void *user;
    float amount;
} RadialContext;

static Vec3 radial_at(Vec3 p, const void *data) {
    const RadialContext *r = data;
    if (p.x * p.x + p.z * p.z < 1.e-14f)
        return p;
    float scale = fmaxf(.05f, 1 + r->amount * r->fn(atan2f(p.z, p.x), p.y, r->user));
    return V3(p.x * scale, p.y, p.z * scale);
}

bool mesh_radial_relief(Mesh *dst, const Mesh *src, RadialField fn, void *user, float amount) {
    if (!fn || !isfinite(amount))
        return false;
    RadialContext r = {fn, user, amount};
    return mesh_deform(dst, src, radial_at, &r);
}

void morph_target_free(MorphTarget *out) {
    free(out->deltas);
    *out = (MorphTarget){0};
}

bool morph_target_make(MorphTarget *out, const Mesh *base, const Mesh *target) {
    if (!out || !valid_mesh(base) || !valid_mesh(target) || base->count != target->count)
        return false;
    Vec3 *delta = base->count ? malloc(2 * base->count * sizeof *delta) : NULL;
    if (!delta && base->count)
        return false;
    for (size_t i = 0; i < base->count; ++i) {
        delta[2 * i] = vsub(target->v[i].position, base->v[i].position);
        delta[2 * i + 1] = vsub(target->v[i].normal, base->v[i].normal);
        if (!finite_vec(delta[2 * i]) || !finite_vec(delta[2 * i + 1])) {
            free(delta);
            return false;
        }
    }
    morph_target_free(out);
    *out = (MorphTarget){base, base->count, delta};
    return true;
}

bool mesh_apply_morphs(Mesh *dst, const Mesh *base, const MorphWeight *weights, size_t count) {
    if (!dst || dst == base || !valid_mesh(base) || (count && !weights))
        return false;
    for (size_t j = 0; j < count; ++j) {
        const MorphTarget *t = weights[j].target;
        float w = weights[j].weight;
        if (!t || t->base != base || t->count != base->count || (t->count && !t->deltas) ||
            !isfinite(w) || w < -4 || w > 4)
            return false;
    }
    Mesh tmp = {0};
    for (size_t i = 0; i < base->count; i += 3) {
        Vertex v[3];
        for (int k = 0; k < 3; ++k) {
            v[k] = base->v[i + k];
            for (size_t j = 0; j < count; ++j) {
                const Vec3 *d = &weights[j].target->deltas[2 * (i + k)];
                v[k].position = vadd(v[k].position, vmul(d[0], weights[j].weight));
                v[k].normal = vadd(v[k].normal, vmul(d[1], weights[j].weight));
            }
            if (!finite_vec(v[k].position)) {
                mesh_free(&tmp);
                return false;
            }
            v[k].normal = normal_or(v[k].normal, base->v[i + k].normal);
        }
        mesh_triangle(&tmp, v[0], v[1], v[2]);
    }
    return replace(dst, &tmp);
}

bool mesh_paint_layer(Mesh *m, PaintFn paint, void *user) {
    Bounds b;
    if (!paint || !mesh_bounds(m, &b))
        return false;
    Vec3 span = vsub(b.max, b.min);
    for (size_t i = 0; i < m->count; ++i) {
        Vertex *v = &m->v[i];
        float x = span.x > 1.e-6f ? (v->position.x - b.min.x) / span.x : .5f;
        float y = span.y > 1.e-6f ? (v->position.y - b.min.y) / span.y : .5f;
        Color c = paint(v->position, v->normal, x, y, user);
        c = color_mix(v->color, c, clampf(c.a, 0, 1));
        c.a = v->color.a;
        v->color = c;
    }
    return true;
}

static Vertex lathe_vertex(LathePoint p, float u, float v, Vec3 normal, PaintFn paint, void *data) {
    float a = LEAF_TAU * u;
    Vec3 pos = V3(p.radius * cosf(a), p.y, p.radius * sinf(a));
    Vec3 n = V3(normal.x * cosf(a), normal.y, normal.x * sinf(a));
    return (Vertex){pos, n, paint ? paint(pos, n, u, v, data) : RGB(1, 1, 1)};
}

bool mesh_lathe(Mesh *dst, const LathePoint *p, size_t n, unsigned sides, bool caps, PaintFn paint,
                void *data) {
    if (!dst || !p || n < 2 || n > 256 || sides < 3 || sides > 256)
        return false;
    for (size_t j = 0; j < n; ++j)
        if (!isfinite(p[j].radius) || !isfinite(p[j].y) || p[j].radius < 0 ||
            (j && p[j].y < p[j - 1].y))
            return false;
    Mesh tmp = {0};
    for (size_t j = 0; j + 1 < n; ++j) {
        if ((p[j].radius == 0 && p[j + 1].radius == 0) ||
            (p[j].radius == p[j + 1].radius && p[j].y == p[j + 1].y))
            continue;
        Vec3 normal = vunit(V3(p[j + 1].y - p[j].y, p[j].radius - p[j + 1].radius, 0));
        float v = (float)j / (n - 1), w = (float)(j + 1) / (n - 1);
        for (unsigned k = 0; k < sides; ++k) {
            float u = (float)k / sides, t = (float)(k + 1) / sides;
            Vertex a = lathe_vertex(p[j], u, v, normal, paint, data);
            Vertex b = lathe_vertex(p[j], t, v, normal, paint, data);
            Vertex c = lathe_vertex(p[j + 1], u, w, normal, paint, data);
            Vertex d = lathe_vertex(p[j + 1], t, w, normal, paint, data);
            if (p[j].radius > 0)
                mesh_triangle(&tmp, a, c, b);
            if (p[j + 1].radius > 0)
                mesh_triangle(&tmp, b, c, d);
        }
    }
    if (caps)
        for (unsigned end = 0; end < 2; ++end) {
            LathePoint q = p[end ? n - 1 : 0];
            if (q.radius <= 0)
                continue;
            Vec3 normal = V3(0, end ? 1 : -1, 0);
            Vertex o = lathe_vertex((LathePoint){0, q.y}, 0, (float)end, normal, paint, data);
            for (unsigned k = 0; k < sides; ++k) {
                Vertex a = lathe_vertex(q, (float)k / sides, (float)end, normal, paint, data);
                Vertex b = lathe_vertex(q, (float)(k + 1) / sides, (float)end, normal, paint, data);
                mesh_triangle(&tmp, o, end ? b : a, end ? a : b);
            }
        }
    return replace(dst, &tmp);
}

static double segment_distance2(Vec3 p, SkinBone bone) {
    Vec3 d = vsub(bone.end, bone.start), v = vsub(p, bone.start);
    float cap = fmaxf(vdot(d, d), 1.e-12f);
    Vec3 q = vsub(v, vmul(d, clampf(vdot(v, d) / cap, 0, 1)));
    return (double)q.x * q.x + (double)q.y * q.y + (double)q.z * q.z;
}

void skin_binding_free(SkinBinding *b) {
    free(b->vertices);
    *b = (SkinBinding){0};
}

bool mesh_bind_skin(SkinBinding *out, const Mesh *base, const SkinBone *bones, unsigned bone_count,
                    unsigned influences, float falloff, float softness) {
    if (!out || !valid_mesh(base) || !bones || !bone_count || bone_count > UINT16_MAX ||
        !influences || influences > LEAF_SKIN_INFLUENCES || !isfinite(falloff) || falloff <= 0 ||
        !isfinite(softness) || softness <= 0)
        return false;
    for (unsigned j = 0; j < bone_count; ++j)
        if (!finite_vec(bones[j].start) || !finite_vec(bones[j].end))
            return false;
    if (influences > bone_count)
        influences = bone_count;
    SkinVertex *vertices = base->count ? calloc(base->count, sizeof *vertices) : NULL;
    if (!vertices && base->count)
        return false;
    double soft2 = (double)softness * softness;
    for (size_t i = 0; i < base->count; ++i) {
        Vec3 p = base->v[i].position;
        if (!finite_vec(p)) {
            free(vertices);
            return false;
        }
        double nearest[LEAF_SKIN_INFLUENCES] = {INFINITY, INFINITY, INFINITY, INFINITY};
        SkinVertex *v = &vertices[i];
        for (unsigned b = 0; b < bone_count; ++b) {
            double d = segment_distance2(p, bones[b]);
            if (!isfinite(d)) {
                free(vertices);
                return false;
            }
            for (unsigned slot = 0; slot < influences; ++slot)
                if (d < nearest[slot]) {
                    for (unsigned j = influences - 1; j > slot; --j) {
                        nearest[j] = nearest[j - 1];
                        v->bones[j] = v->bones[j - 1];
                    }
                    nearest[slot] = d;
                    v->bones[slot] = (uint16_t)b;
                    break;
                }
        }
        /* Divide by the largest influence before the power, avoiding overflow
           and retaining the same normalized weights as the R9 expression. */
        double weights[LEAF_SKIN_INFLUENCES], sum = 0;
        for (unsigned j = 0; j < influences; ++j) {
            weights[j] = pow((soft2 + nearest[0]) / (soft2 + nearest[j]), .5 * falloff);
            sum += weights[j];
        }
        for (unsigned j = 0; j < influences; ++j)
            v->weights[j] = (float)(weights[j] / sum);
    }
    skin_binding_free(out);
    *out = (SkinBinding){base, vertices, base->count, bone_count};
    return true;
}

typedef struct {
    Vec3 a, b, c, translation;
    Vec3 na, nb, nc;
} SkinMatrix;

bool mesh_pose_skin(Mesh *dst, const SkinBinding *binding, const Mat4 *matrices, unsigned count) {
    if (!dst || !binding || dst == binding->base || !valid_mesh(binding->base) ||
        binding->count != binding->base->count || !matrices || !count ||
        binding->bone_count != count || count > UINT16_MAX ||
        (binding->count && !binding->vertices))
        return false;
    SkinMatrix *prepared = malloc(count * sizeof *prepared);
    if (!prepared)
        return false;
    for (unsigned j = 0; j < count; ++j) {
        const float *m = matrices[j].m;
        SkinMatrix *s = &prepared[j];
        s->a = V3(m[0], m[1], m[2]);
        s->b = V3(m[4], m[5], m[6]);
        s->c = V3(m[8], m[9], m[10]);
        s->translation = V3(m[12], m[13], m[14]);
        float d = vdot(s->a, vcross(s->b, s->c));
        if (m[3] != 0 || m[7] != 0 || m[11] != 0 || m[15] != 1 || d <= 1.e-8f || !isfinite(d) ||
            !finite_vec(s->translation)) {
            free(prepared);
            return false;
        }
        s->na = vmul(vcross(s->b, s->c), 1 / d);
        s->nb = vmul(vcross(s->c, s->a), 1 / d);
        s->nc = vmul(vcross(s->a, s->b), 1 / d);
    }
    Mesh tmp = {0};
    for (size_t i = 0; i < binding->count; i += 3) {
        Vertex v[3];
        for (unsigned k = 0; k < 3; ++k) {
            Vertex b = binding->base->v[i + k];
            const SkinVertex *sv = &binding->vertices[i + k];
            Vec3 p = V3(0, 0, 0), n = p;
            for (unsigned slot = 0; slot < LEAF_SKIN_INFLUENCES; ++slot) {
                unsigned bone = sv->bones[slot];
                float w = sv->weights[slot];
                if (!isfinite(w) || w < 0 || bone >= count) {
                    free(prepared);
                    mesh_free(&tmp);
                    return false;
                }
                if (w == 0)
                    continue;
                const SkinMatrix *s = &prepared[bone];
                Vec3 pos = vadd(s->translation,
                                vadd(vadd(vmul(s->a, b.position.x), vmul(s->b, b.position.y)),
                                     vmul(s->c, b.position.z)));
                Vec3 norm = vadd(vadd(vmul(s->na, b.normal.x), vmul(s->nb, b.normal.y)),
                                 vmul(s->nc, b.normal.z));
                p = vadd(p, vmul(pos, w));
                n = vadd(n, vmul(norm, w));
            }
            v[k] = b;
            v[k].position=p;
            v[k].normal=normal_or(n,b.normal);
        }
        mesh_triangle(&tmp, v[0], v[1], v[2]);
    }
    free(prepared);
    return replace(dst, &tmp);
}

static float relief_falloff(float distance, float radius) {
    if (!isfinite(radius) || radius <= 0)
        return 0;
    float t = clampf(1 - distance / radius, 0, 1);
    return t * t * (3 - 2 * t);
}

float relief_stamp(float x, float y, float cx, float cy, float radius, float height) {
    return height * relief_falloff(hypotf(x - cx, y - cy), radius);
}

float relief_stroke(float x, float y, const Vec3 *pts, size_t n, float width, float height) {
    if (!pts || n < 2 || width <= 0)
        return 0;
    float distance = INFINITY;
    for (size_t i = 1; i < n; ++i) {
        float dx = pts[i].x - pts[i - 1].x, dy = pts[i].y - pts[i - 1].y;
        float ox = x - pts[i - 1].x, oy = y - pts[i - 1].y;
        float t = clampf((ox * dx + oy * dy) / fmaxf(dx * dx + dy * dy, 1.e-12f), 0, 1);
        float qx = ox - t * dx, qy = oy - t * dy;
        distance = fminf(distance, qx * qx + qy * qy);
    }
    return height * relief_falloff(sqrtf(distance), width);
}

typedef struct {
    float half_width, half_height, thickness;
    ReliefField field;
    PaintFn paint;
    void *data;
} ReliefContext;

static float relief_at(const ReliefContext *r, float x, float y) {
    return r->field ? fmaxf(-.98f * r->thickness, r->field(x, y, r->data)) : 0;
}

static Vertex relief_vertex(const ReliefContext *r, Vec3 p, Vec3 n) {
    float u = .5f + p.x / (2 * r->half_width), v = .5f + p.y / (2 * r->half_height);
    return (Vertex){p, n, r->paint ? r->paint(p, n, u, v, r->data) : RGB(1, 1, 1)};
}

static Vertex relief_front(const ReliefContext *r, float x, float y, float dx, float dy) {
    float slope_x = (relief_at(r, x + dx, y) - relief_at(r, x - dx, y)) / (2 * dx);
    float slope_y = (relief_at(r, x, y + dy) - relief_at(r, x, y - dy)) / (2 * dy);
    Vec3 n = vunit(V3(-slope_x, -slope_y, 1));
    return relief_vertex(r, V3(x, y, relief_at(r, x, y)), n);
}

static void relief_back_wall(Mesh *m, const ReliefContext *r, Vertex a, Vertex b) {
    Vec3 p = a.position, q = b.position, normal = vunit(V3(q.y - p.y, p.x - q.x, 0));
    Vec3 back_a = V3(p.x, p.y, -r->thickness), back_b = V3(q.x, q.y, -r->thickness);
    Vertex va = relief_vertex(r, back_a, normal), vb = relief_vertex(r, back_b, normal);
    Vertex ta = relief_vertex(r, p, normal), tb = relief_vertex(r, q, normal);
    mesh_triangle(m, va, vb, tb);
    mesh_triangle(m, va, tb, ta);
    Vec3 rear = V3(0, 0, -1);
    mesh_triangle(m, relief_vertex(r, V3(0, 0, -r->thickness), rear),
                  relief_vertex(r, back_b, rear), relief_vertex(r, back_a, rear));
}

static bool relief_dims(Mesh *out, float w, float h, float t) {
    return out && isfinite(w) && isfinite(h) && isfinite(t) && w >= 1.e-5f && h >= 1.e-5f &&
           t >= 1.e-5f;
}

bool mesh_relief_panel(Mesh *out, float width, float height, float thickness, unsigned cols,
                       unsigned rows, ReliefField field, PaintFn paint, void *user) {
    if (!relief_dims(out, width, height, thickness) || !cols || cols > 256 || !rows || rows > 256)
        return false;
    const ReliefContext r = {.5f * width, .5f * height, thickness, field, paint, user};
    size_t stride = cols + 1, count = stride * (rows + 1);
    Vertex *grid = malloc(count * sizeof *grid);
    if (!grid)
        return false;
    float dx = width / cols, dy = height / rows;
    for (unsigned y = 0; y <= rows; ++y)
        for (unsigned x = 0; x <= cols; ++x) {
            Vertex v =
                relief_front(&r, x * dx - r.half_width, y * dy - r.half_height, dx * .5f, dy * .5f);
            if (!finite_vec(v.position)) {
                free(grid);
                return false;
            }
            grid[y * stride + x] = v;
        }
    Mesh tmp = {0};
    for (unsigned y = 0; y < rows; ++y)
        for (unsigned x = 0; x < cols; ++x) {
            size_t i = y * stride + x;
            mesh_triangle(&tmp, grid[i], grid[i + 1], grid[i + stride + 1]);
            mesh_triangle(&tmp, grid[i], grid[i + stride + 1], grid[i + stride]);
        }
    for (unsigned i = 0; i < cols; ++i) {
        relief_back_wall(&tmp, &r, grid[i], grid[i + 1]);
        relief_back_wall(&tmp, &r, grid[rows * stride + i + 1], grid[rows * stride + i]);
    }
    for (unsigned j = 0; j < rows; ++j) {
        relief_back_wall(&tmp, &r, grid[j * stride + cols], grid[(j + 1) * stride + cols]);
        relief_back_wall(&tmp, &r, grid[(j + 1) * stride], grid[j * stride]);
    }
    free(grid);
    return replace(out, &tmp);
}

bool mesh_relief_medallion(Mesh *out, float radius, float thickness, unsigned sides, unsigned rings,
                           ReliefField field, PaintFn paint, void *user) {
    if (!relief_dims(out, radius, radius, thickness) || sides < 3 || sides > 256 || !rings ||
        rings > 128)
        return false;
    const ReliefContext r = {radius, radius, thickness, field, paint, user};
    Vertex *grid = malloc((size_t)sides * rings * sizeof *grid);
    if (!grid)
        return false;
    float dr = radius / rings;
    for (unsigned j = 0; j < rings; ++j)
        for (unsigned i = 0; i < sides; ++i) {
            float angle = i * (LEAF_TAU / sides), d = (j + 1) * dr;
            Vertex v = relief_front(&r, d * cosf(angle), d * sinf(angle), dr * .5f, dr * .5f);
            if (!finite_vec(v.position)) {
                free(grid);
                return false;
            }
            grid[j * sides + i] = v;
        }
    const Vertex hub = relief_front(&r, 0, 0, dr * .5f, dr * .5f);
    if (!finite_vec(hub.position)) {
        free(grid);
        return false;
    }
    Mesh tmp = {0};
    for (unsigned i = 0; i < sides; ++i) {
        unsigned k = (i + 1) % sides;
        mesh_triangle(&tmp, hub, grid[i], grid[k]);
        for (unsigned j = 0; j + 1 < rings; ++j) {
            unsigned p = j * sides, q = (j + 1) * sides;
            mesh_triangle(&tmp, grid[p + i], grid[q + i], grid[q + k]);
            mesh_triangle(&tmp, grid[p + i], grid[q + k], grid[p + k]);
        }
        relief_back_wall(&tmp, &r, grid[(rings - 1) * sides + i], grid[(rings - 1) * sides + k]);
    }
    free(grid);
    return replace(out, &tmp);
}
