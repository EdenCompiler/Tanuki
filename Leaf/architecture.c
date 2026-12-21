#include "precision.h"
#include "architecture.h"
static float profile(RoofStyle s, float x) {
    float a = fabsf(x);
    switch (s) {
    case ROOF_GAMBREL:
        return a < .52f ? 1 - a * .48f : lerpf(.75f, 0, (a - .52f) / .48f);
    case ROOF_SWEPT:
        return powf(1 - a, .62f) - .18f * sinf(a * LEAF_PI);
    case ROOF_BARREL:
        return sqrtf(fmaxf(0, 1 - a * a));
    case ROOF_SHED:
        return (x + 1) * .5f;
    case ROOF_MONITOR:
        return a < .35f ? 1 - .20f * a : a < .43f ? .62f * (1 - (a - .43f)) : .52f * (1 - a) / .57f;
    default:
        return 1 - a;
    }
}
static void local_tri(Mesh *m, ModelRoot r, Vec3 a, Vec3 b, Vec3 c, Color col) {
    mesh_flat(m, model_point(r, a), model_point(r, b), model_point(r, c), col);
}
void mesh_profile_roof(Mesh *m, ModelRoot r, float w, float d, float rise, RoofStyle s, Color col) {
    if (s == ROOF_HIP || s == ROOF_PYRAMID) {
        /* Four identical construction planes meet at a ridge (hip) or apex
           (pyramid). Use rectangular eaves, never an inscribed ellipse. */
        Vec3 edges[] = {V3(-w,0,d),V3(w,0,d),V3(w,0,-d),V3(-w,0,-d)};
        float ridge = s == ROOF_HIP ? d*.43f : 0;
        Vec3 peaks[] = {V3(0,rise,ridge),V3(0,rise,ridge),
                        V3(0,rise,-ridge),V3(0,rise,-ridge)};
        for (int face=0;face<4;++face) {
            int next=(face+1)%4;
            for (int row=0;row<6;++row) {
                float u=row/6.f,v=(row+1)/6.f;
                Vec3 a=vlerp(edges[face],peaks[face],u);
                Vec3 b=vlerp(edges[next],peaks[next],u);
                Vec3 c=vlerp(edges[next],peaks[next],v);
                Vec3 d0=vlerp(edges[face],peaks[face],v);
                Color tile=shade(col,.89f+.035f*(face%3)+.025f*(row%2));
                local_tri(m,r,a,b,c,tile);
                if (xzdist(c,d0)>.001f)
                    local_tri(m,r,a,c,d0,tile);
            }
            mesh_tube(m,model_point(r,edges[face]),model_point(r,peaks[face]),
                      .035f*r.scale,.028f*r.scale,5,shade(col,.70f));
        }
        if (ridge>0)
            mesh_tube(m,model_point(r,peaks[0]),model_point(r,peaks[2]),
                      .036f*r.scale,.036f*r.scale,6,shade(col,.70f));
        return;
    }
    if (s == ROOF_BELL || s == ROOF_LOTUS || s == ROOF_CAP) {
        int n = 32, steps = 12;
        float start = 0;
        for (int j = 0; j < steps; j++)
            for (int i = 0; i < n; i++) {
                Vec3 p[4];
                for (int k = 0; k < 4; k++) {
                    float t = (j + (k >= 2)) / (float)steps,
                          a = start + (i + (k == 1 || k == 2)) * LEAF_TAU / n;
                    float radius = s == ROOF_CAP     ? sqrtf(fmaxf(0, 1 - t * t))
                                   : s == ROOF_BELL  ? powf(1 - t, .62f)
                                   : s == ROOF_LOTUS ? powf(1 - t, .75f) * (1 + .09f * cosf(a * 6))
                                                     : 1 - t;
                    float h = rise * t;
                    p[k] = V3(cosf(a) * w * radius, h, sinf(a) * d * radius);
                }
                Color c = shade(col, .94f + .06f * sinf(i * 2.1f));
                local_tri(m, r, p[0], p[1], p[2], c);
                local_tri(m, r, p[0], p[2], p[3], c);
            }
        for (int i = 0; i < n; i++) {
            Vec3 points[10];
            float rad[10];
            float a = start + i * LEAF_TAU / n;
            for (int k = 0; k < 10; k++) {
                float t = k / 9.f, rr = s == ROOF_CAP    ? sqrtf(fmaxf(0, 1 - t * t))
                                        : s == ROOF_BELL ? powf(1 - t, .62f)
                                        : s == ROOF_LOTUS
                                            ? powf(1 - t, .75f) * (1 + .09f * cosf(a * 6))
                                            : 1 - t;
                points[k] =
                    model_point(r, V3(cosf(a) * w * rr, rise * t + .035f, sinf(a) * d * rr));
                rad[k] = .035f * r.scale;
            }
            mesh_sweep(m, points, rad, 10, 6, shade(col, .7f));
        }
        return;
    }
    int n = s == ROOF_BARREL || s == ROOF_SWEPT || s == ROOF_GAMBREL ? 20 : 8;
    for (int i = 0; i < n; i++) {
        float x = -1 + 2.f * i / n, x1 = -1 + 2.f * (i + 1) / n, y = rise * profile(s, x),
              y1 = rise * profile(s, x1);
        Color c = shade(col, .92f + .07f * cosf(i * .8f));
        local_tri(m, r, V3(x * w, y, -d), V3(x1 * w, y1, -d), V3(x1 * w, y1, d), c);
        local_tri(m, r, V3(x * w, y, -d), V3(x1 * w, y1, d), V3(x * w, y, d), c);
        local_tri(m, r, V3(x * w, 0, -d), V3(x1 * w, 0, -d), V3(x1 * w, y1, -d), shade(col, .78f));
        local_tri(m, r, V3(x * w, 0, -d), V3(x1 * w, y1, -d), V3(x * w, y, -d), shade(col, .78f));
        local_tri(m, r, V3(x * w, 0, d), V3(x1 * w, y1, d), V3(x1 * w, 0, d), shade(col, .83f));
        local_tri(m, r, V3(x * w, 0, d), V3(x * w, y, d), V3(x1 * w, y1, d), shade(col, .83f));
        if (i % 2 == 0)
            mesh_tube(m, model_point(r, V3(x * w, y + .035f, -d)),
                      model_point(r, V3(x * w, y + .035f, d)), .035f * r.scale, .035f * r.scale, 6,
                      shade(col, .72f));
    }
}
void mesh_masonry(Mesh *m, ModelRoot r, Vec3 c, float w, float h, float bw, float bh, Color color,
                  uint32_t seed) {
    LeafMasonrySpec spec={w,h,bw,bh,.09f,.025f,.014f,seed};
    /* Large or distant panels use the same seam positions and colors but
       cheaper boxes. At wall-piece scale retain genuine chamfered bricks. */
    bool detailed=w/bw*h/bh<=155.f;
    precision_masonry_emit(m,r,c,spec,color,detailed);
}
void mesh_arch(Mesh *m, ModelRoot r, Vec3 base, float radius, float rise, float thickness,
               float depth, int n, Color color) {
    if (n < 4 || n > 64)
        return;
    for (int i = 0; i < n; i++) {
        float a = i * LEAF_PI / n, b = (i + 1) * LEAF_PI / n;
        Vec3 in0 = vadd(base, V3(radius * cosf(a), rise * sinf(a), 0)),
             in1 = vadd(base, V3(radius * cosf(b), rise * sinf(b), 0)),
             out0 = vadd(base, V3((radius + thickness) * cosf(a), (rise + thickness) * sinf(a), 0)),
             out1 = vadd(base, V3((radius + thickness) * cosf(b), (rise + thickness) * sinf(b), 0));
        Color c = shade(color, .88f + .11f * cosf(i * 2));
        for (int j = -1; j <= 1; j += 2) {
            Vec3 z = V3(0, 0, j * depth * .5f);
            local_tri(m, r, vadd(in0, z), vadd(in1, z), vadd(out1, z), c);
            local_tri(m, r, vadd(in0, z), vadd(out1, z), vadd(out0, z), c);
        }
        for (int j = 0; j < 2; j++) {
            Vec3 a0 = j ? out0 : in0, a1 = j ? out1 : in1, z = V3(0, 0, depth * .5f);
            local_tri(m, r, vsub(a0, z), vsub(a1, z), vadd(a1, z), shade(c, .8f));
            local_tri(m, r, vsub(a0, z), vadd(a1, z), vadd(a0, z), shade(c, .8f));
        }
    }
}
void mesh_baluster(Mesh *m, ModelRoot r, Vec3 a, Vec3 b, float radius, Color c) {
    Vec3 p[11];
    float rad[11];
    for (int i = 0; i < 11; i++) {
        float t = i / 10.f;
        p[i] = model_point(r, vlerp(a, b, t));
        rad[i] =
            r.scale * radius * (.62f + .4f * sinf(LEAF_PI * t) + .15f * sinf(t * LEAF_TAU * 3));
    }
    mesh_sweep(m, p, rad, 11, 10, c);
}
