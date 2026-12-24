#include "surface.h"
#include "texture.h"
#include <math.h>
#include <string.h>
#define P(N, R, M, E, S, PAT, K, A, C, SPEC, REF, FUZ, TRANS) \
    {N, R, M, E, S, PAT, K, A, C, SPEC, REF, FUZ, TRANS}
/* Names, roughness, style and pattern strengths follow leaf/surface.lisp.
   Optical channels are packed; normal maps remain future shader features. */
static const LeafSurface presets[] = {P("matte", .90f, 0, 0, 0, SURFACE_NONE, 1, 0, {0}, 0.05f, 0, 0, 0),
                                      P("plastic", .35f, 0, 0, 1, SURFACE_NONE, 1, 0, {0}, 0.55f, 0, 0, 0),
                                      P("lacquer", .18f, 0, 0, 0, SURFACE_NONE, 1, 0, {0}, 0.9f, 0.25f, 0, 0),
                                      P("gold", .28f, 1, 0, 1, SURFACE_NONE, 1, 0, {0}, 1, 0.5f, 0, 0),
                                      P("iron", .55f, 1, 0, 1, SURFACE_GRAIN, 2.5f, .25f, {0}, 0.8f, 0.25f, 0, 0),
                                      P("bronze", .40f, .90f, 0, 0, SURFACE_NOISE, 3, .35f, {0}, 0.9f, 0.35f, 0, 0),
                                      P("wood", .70f, 0, 0, 0, SURFACE_WOOD, 3.5f, .55f, {0}, 0.12f, 0, 0, 0),
                                      P("stone", .85f, 0, 0, 0, SURFACE_GRAIN, 2, .30f, {0}, 0.08f, 0, 0, 0),
                                      P("cobble", .90f, 0, 0, 0, SURFACE_SCALES, 2.5f, .50f, {0}, 0.05f, 0, 0, 0),
                                      P("brick", .90f, 0, 0, 0, SURFACE_BRICKS, 3, .80f, {0}, 0.05f, 0, 0, 0),
                                      P("marble", .25f, 0, 0, 1, SURFACE_MARBLE, 2, .55f, {0}, 0.6f, 0.15f, 0, 0),
                                      P("cloth", .95f, 0, 0, 0, SURFACE_WEAVE, 9, .15f, {0}, 0, 0, 0.35f, 0),
                                      P("silk", .35f, 0, 0, 1, SURFACE_NONE, 1, 0, {0}, 0.5f, 0, 0.25f, 0),
                                      P("fur", 1, 0, 0, 0, SURFACE_FUR, 9, .25f, {0}, 0, 0, 0.4f, 0),
                                      P("leaf", .60f, 0, 0, .4f, SURFACE_NONE, 1, 0, {0}, 0.2f, 0, 0.1f, 0.7f),
                                      P("paper", .95f, 0, 0, 0, SURFACE_GRAIN, 8, .15f, {0}, 0, 0, 0, 0.9f),
                                      P("jade", .20f, 0, 0, 1, SURFACE_NONE, 1, 0, {0}, 0.7f, 0.2f, 0, 0.5f),
                                      P("bone", .55f, 0, 0, 0, SURFACE_GRAIN, 6, .15f, {0}, 0.2f, 0, 0, 0),
                                      P("skin", .60f, 0, 0, .5f, SURFACE_NONE, 1, 0, {0}, 0.2f, 0, 0.25f, 0.25f),
                                      P("wax", .50f, 0, 0, 1, SURFACE_NONE, 1, 0, {0}, 0.3f, 0, 0, 0.8f),
                                      P("moss", 1, 0, 0, 0, SURFACE_NOISE, 12, .40f, {0}, 0, 0, 0.6f, 0),
                                      P("ice", .10f, 0, 0, 1, SURFACE_NONE, 1, 0, {0}, 1, 0.45f, 0, 0.4f),
                                      P("glass", .05f, 0, 0, 1, SURFACE_NONE, 1, 0, {0}, 1, 0.6f, 0, 0),
                                      P("ink", .30f, 0, 0, 0, SURFACE_HATCH, 5, .12f, {0}, 0.4f, 0.1f, 0, 0),
                                      P("glow", .40f, 0, .85f, 1, SURFACE_NONE, 1, 0, {0}, 0.1f, 0, 0, 0)};
#undef P
size_t leaf_surface_count(void) {
    return sizeof presets / sizeof presets[0];
}
const LeafSurface *leaf_surface_at(size_t i) {
    return i < leaf_surface_count() ? &presets[i] : NULL;
}
const LeafSurface *leaf_surface_preset(const char *name) {
    if (!name)
        return NULL;
    for (size_t i = 0; i < leaf_surface_count(); i++)
        if (!strcmp(name, presets[i].name))
            return &presets[i];
    return NULL;
}
static float frac(float v) {
    return v - floorf(v);
}
static float smooth(float a, float b, float v) {
    float t = clampf((v - a) / (b - a), 0, 1);
    return t * t * (3 - 2 * t);
}
static float pattern2(LeafPattern pattern, float x, float y) {
    float n = leaf_tile_noise(x / 16.f, y / 16.f, 16, 123);
    switch (pattern) {
    case SURFACE_NONE:
        return 0;
    case SURFACE_NOISE:
        return n;
    case SURFACE_STRIPES:
        return smooth(.40f, .60f, frac(x));
    case SURFACE_SPOTS: {
        float u = frac(x) - .5f, v = frac(y) - .5f;
        return 1 - smooth(.12f, .24f, hypotf(u, v));
    }
    case SURFACE_SCALES: {
        float u = frac(x + .5f * ((int)floorf(y) & 1)) - .5f;
        return smooth(.28f, .48f, hypotf(u, frac(y) - .15f));
    }
    case SURFACE_WOOD:
        return smooth(.35f, .65f, .5f + .5f * sinf((x * .6f + n * .9f) * LEAF_TAU));
    case SURFACE_WEAVE:
        return .5f * (smooth(.40f, .60f, frac(x)) + smooth(.40f, .60f, frac(y)));
    case SURFACE_BRICKS: {
        float u = frac(x + .5f * ((int)floorf(y) & 1)), v = frac(y);
        return 1 - smooth(.03f, .07f, fminf(fminf(u, 1 - u), fminf(v, 1 - v)));
    }
    case SURFACE_MARBLE:
        return smooth(.78f, .95f, .5f + .5f * sinf((x + y * .6f + n) * LEAF_TAU));
    case SURFACE_FUR:
        return smooth(.50f, .82f, leaf_tile_noise(x / 8.f, y / 32.f, 16, 561));
    case SURFACE_CHECKER:
        return ((int)floorf(x) + (int)floorf(y)) & 1;
    case SURFACE_GRAIN:
        return smooth(.49f, .93f, n);
    case SURFACE_HATCH:
        return 1 - smooth(.05f, .15f, frac(x + y));
    case SURFACE_INLAY:
        return 1 - smooth(.02f, .10f, fminf(frac(x), frac(y)));
    }
    return 0;
}
float leaf_surface_pattern(const LeafSurface *s, Vec3 p, Vec3 n) {
    if (!s || s->pattern == SURFACE_NONE)
        return 0;
    float x = powf(fabsf(n.x), 5), y = powf(fabsf(n.y), 5), z = powf(fabsf(n.z), 5),
          sum = x + y + z;
    if (sum < 1e-6f)
        return pattern2(s->pattern, p.x * s->scale, p.z * s->scale);
    return (x * pattern2(s->pattern, p.z * s->scale, p.y * s->scale) +
            y * pattern2(s->pattern, p.x * s->scale, p.z * s->scale) +
            z * pattern2(s->pattern, p.x * s->scale, p.y * s->scale)) /
           sum;
}
static uint8_t byte(float value) {
    return (uint8_t)lroundf(255 * clampf(value, 0, 1));
}
void mesh_surface_range(Mesh *m, size_t first, const LeafSurface *s, bool paint) {
    if (!m || !s || first >= m->count)
        return;
    uint8_t packed[4] = {byte(fmaxf(s->roughness, 1.f / 255)), byte(s->metalness),
                         byte(s->emission), byte(s->smooth)};
    const uint8_t optics[4]={byte(s->specular),byte(s->reflection),byte(s->fuzz),byte(s->translucency)};
    for (size_t i = first; i < m->count; i++) {
        Vertex *v = &m->v[i];
        memcpy(v->surface, packed, 4);
        memcpy(v->optics,optics,4);
        if (paint && s->amount > 0 && s->pattern != SURFACE_NONE) {
            float k = clampf(s->amount * leaf_surface_pattern(s, v->position, v->normal), 0, 1);
            Color tint = s->pattern_color.a > 0 ? s->pattern_color : shade(v->color, .72f);
            v->color = RGBA(lerpf(v->color.r, tint.r, k), lerpf(v->color.g, tint.g, k),
                            lerpf(v->color.b, tint.b, k), v->color.a);
        }
    }
}
