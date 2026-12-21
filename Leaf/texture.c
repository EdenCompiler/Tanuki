#include "texture.h"
#include <stdlib.h>
LEAF_FIELD(leaf_field_grain) {
    float n = leaf_fbm(u * .18f + seed * .0007f, v * 1.5f, 3);
    return .5f + .5f * sinf(u * 3.1f + n * 2.1f);
}
#include <stddef.h>
LEAF_FIELD(leaf_field_stone) {
    return clampf(.5f + .6f * leaf_fbm(u + seed * .003f, v, 5), 0, 1);
}
LEAF_FIELD(leaf_field_fabric) {
    (void)seed;
    return .5f + .35f * sinf(u * 6) * sinf(v * 6);
}
Color leaf_texture_sample(TextureRecipe r, float u, float v) {
    float t = clampf(r.field(u * r.scale, v * r.scale, r.seed), 0, 1);
    return RGBA(lerpf(r.low.r, r.high.r, t), lerpf(r.low.g, r.high.g, t),
                lerpf(r.low.b, r.high.b, t), lerpf(r.low.a, r.high.a, t));
}
bool leaf_texture_bake(TextureRecipe r, uint8_t *rgba, int w, int h) {
    if (!rgba || !r.field || w < 1 || h < 1 || w > 4096 || h > 4096)
        return false;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            Color c = leaf_texture_sample(r, (float)x / w, (float)y / h);
            size_t i = 4 * ((size_t)y * w + x);
            rgba[i] = (uint8_t)(255 * clampf(c.r, 0, 1));
            rgba[i + 1] = (uint8_t)(255 * clampf(c.g, 0, 1));
            rgba[i + 2] = (uint8_t)(255 * clampf(c.b, 0, 1));
            rgba[i + 3] = (uint8_t)(255 * clampf(c.a, 0, 1));
        }
    return true;
}

static float fract(float x) {
    return x - floorf(x);
}

static unsigned wrap(int n, unsigned period) {
    int i = n % (int)period;
    return (unsigned)(i < 0 ? i + (int)period : i);
}

static float lattice3(unsigned x, unsigned y, unsigned z, uint32_t seed) {
    return leaf_unit(
        leaf_hash(x * 374761393u + y * 668265263u + z * 1274126177u + seed * 2246822519u));
}

static float fade(float x) {
    return x * x * x * (x * (x * 6 - 15) + 10);
}

float leaf_tile_noise(float u, float v, unsigned period, uint32_t seed) {
    if (!period || period > 65536 || !isfinite(u) || !isfinite(v))
        return 0;
    u = fract(u) * period;
    v = fract(v) * period;
    int x = (int)floorf(u), y = (int)floorf(v);
    unsigned x0 = wrap(x, period), x1 = wrap(x + 1, period), y0 = wrap(y, period),
             y1 = wrap(y + 1, period);
    float s = fade(fract(u)), t = fade(fract(v));
    float a = lerpf(lattice3(x0, y0, 0, seed), lattice3(x1, y0, 0, seed), s);
    float b = lerpf(lattice3(x0, y1, 0, seed), lattice3(x1, y1, 0, seed), s);
    return 2 * lerpf(a, b, t) - 1;
}

float leaf_tile_fbm(float u, float v, unsigned period, unsigned octaves, uint32_t seed) {
    if (!period || period > 512 || !octaves || octaves > 8)
        return 0;
    float amplitude = 1, norm = 0, sum = 0;
    for (unsigned i = 0; i < octaves; ++i) {
        sum += amplitude * leaf_tile_noise(u, v, period, seed + i);
        norm += amplitude;
        amplitude *= .5f;
        period *= 2;
    }
    return sum / norm;
}

float leaf_tile_cells(float u, float v, unsigned period, uint32_t seed) {
    if (!period || period > 512 || !isfinite(u) || !isfinite(v))
        return 0;
    float x = fract(u) * period, y = fract(v) * period, best = 4;
    int ix = (int)floorf(x), iy = (int)floorf(y);
    for (int j = iy - 1; j <= iy + 1; ++j)
        for (int i = ix - 1; i <= ix + 1; ++i) {
            unsigned wx = wrap(i, period), wy = wrap(j, period);
            float dx = x - (i + lattice3(wx, wy, 5, seed));
            float dy = y - (j + lattice3(wx, wy, 9, seed));
            best = fminf(best, dx * dx + dy * dy);
        }
    return fminf(sqrtf(best), 1);
}

static float eased(float a, float b, float x) {
    return smoothstep(a, a == b ? a + 1 : b, x);
}

static float field_eval(const TextureField *f, float u, float v, unsigned depth, unsigned *fuel) {
    if (!f || !isfinite(u) || !isfinite(v) || depth > 32 || !*fuel)
        return 0;
    --*fuel;
    /* Keep each child in its own full expression; it spends shared fuel. */
    float a, b, c;
    switch (f->op) {
    case TEX_CONSTANT:
        return f->x;
    case TEX_CUSTOM:
        return f->custom?f->custom(u,v,f->seed):0;
    case TEX_NOISE:
        return .5f + .5f * leaf_tile_noise(u, v, f->period, f->seed);
    case TEX_FBM:
        return clampf(.5f + .55f * leaf_tile_fbm(u, v, f->period, f->octaves, f->seed), 0, 1);
    case TEX_CELLS:
        return leaf_tile_cells(u, v, f->period, f->seed);
    case TEX_SAW:
        return fract(f->x * u + f->y * v);
    case TEX_STRIPES:
        a = fract(f->x * u + f->y * v);
        if (f->variation <= 0)
            return a < f->softness;
        return eased(0, f->variation, a) * (1 - eased(f->softness, f->softness + f->variation, a));
    case TEX_WAVE:
        return .5f + .5f * sinf(LEAF_TAU * (f->x * u + f->y * v));
    case TEX_CHECKER:
        return fmodf(floorf(f->x * u) + floorf(f->y * v), 2) == 0;
    case TEX_GRADIENT:
        return f->x == 0 ? u : v;
    case TEX_BRICKS: {
        if (!f->period || f->period > 512 || !f->octaves || f->octaves > 512)
            return 0;
        /* Here period/octaves are column/row counts, x/y are mortar/stagger. */
        float yy = fract(v) * f->octaves;
        int row = (int)floorf(yy);
        float xx = fract(u) * f->period + ((row & 1) ? clampf(f->y, -1, 1) : 0);
        int col = (int)floorf(xx);
        float fx = fract(xx), fy = fract(yy);
        float edge = fminf(fminf(fx, 1 - fx), 1.6f * fminf(fy, 1 - fy));
        float tone =
            leaf_unit(leaf_hash(7919u * wrap(col, f->period) + 104729u * (unsigned)row + f->seed));
        return (f->x > 0 ? eased(f->x, 2 * f->x, edge) : 1) * (1 - f->variation * tone);
    }
    case TEX_SHIFT:
        return field_eval(f->a, u + f->x, v + f->y, depth + 1, fuel);
    case TEX_TILE:
        return field_eval(f->a, u * f->x, v * f->y, depth + 1, fuel);
    case TEX_WARP:
        b = field_eval(f->b, u, v, depth + 1, fuel);
        c = field_eval(f->b, v + .37f, u + .61f, depth + 1, fuel);
        return field_eval(f->a, u + f->x * (b - .5f), v + f->x * (c - .5f), depth + 1, fuel);
    case TEX_ANTIALIAS: {
        unsigned n = f->period;
        if (!n || n > 8 || f->x <= 0)
            return 0;
        float total = 0;
        for (unsigned j = 0; j < n; ++j)
            for (unsigned i = 0; i < n; ++i)
                total += field_eval(f->a, u + f->x * ((i + .5f) / n - .5f),
                                    v + f->x * ((j + .5f) / n - .5f), depth + 1, fuel);
        return total / (n * n);
    }
    default:
        a = field_eval(f->a, u, v, depth + 1, fuel);
        switch (f->op) {
        case TEX_INVERT:
            return 1 - a;
        case TEX_CONTRAST:
            return clampf(.5f + f->x * (a - .5f), 0, 1);
        case TEX_SMOOTH:
            return eased(f->x, f->y, a);
        case TEX_REMAP:
            return lerpf(f->x, f->y, a);
        case TEX_RIDGED:
            return 1 - fabsf(2 * a - 1);
        default:
            break;
        }
        b = field_eval(f->b, u, v, depth + 1, fuel);
        switch (f->op) {
        case TEX_ADD:
            return a + b;
        case TEX_MUL:
            return a * b;
        case TEX_MIN:
            return fminf(a, b);
        case TEX_MAX:
            return fmaxf(a, b);
        case TEX_MIX:
            c = field_eval(f->c, u, v, depth + 1, fuel);
            return lerpf(a, b, c);
        default:
            return 0;
        }
    }
}

float leaf_texture_field(const TextureField *field, float u, float v) {
    unsigned fuel = 4096;
    float sample = field_eval(field, u, v, 0, &fuel);
    return isfinite(sample) ? sample : 0;
}

Color leaf_texture_ramp(const TextureStop *stops, size_t n, float value) {
    if (!stops || !n)
        return RGB(0, 0, 0);
    if (value <= stops[0].value)
        return stops[0].color;
    for (size_t i = 1; i < n; ++i)
        if (value <= stops[i].value) {
            Color a = stops[i - 1].color, b = stops[i].color;
            float t =
                (value - stops[i - 1].value) / fmaxf(1.e-6f, stops[i].value - stops[i - 1].value);
            return RGBA(lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t),
                        lerpf(a.a, b.a, t));
        }
    return stops[n - 1].color;
}

static bool map_size(const uint8_t *rgba, unsigned w, unsigned h) {
    return rgba && w && h && w <= 4096 && h <= 4096;
}

static void store_color(uint8_t *rgba, Color c) {
    rgba[0] = (uint8_t)lroundf(255 * clampf(c.r, 0, 1));
    rgba[1] = (uint8_t)lroundf(255 * clampf(c.g, 0, 1));
    rgba[2] = (uint8_t)lroundf(255 * clampf(c.b, 0, 1));
    rgba[3] = (uint8_t)lroundf(255 * clampf(c.a, 0, 1));
}

bool leaf_texture_color_map(const TextureField *field, const TextureStop *stops, size_t count,
                            uint8_t *rgba, unsigned width, unsigned height) {
    if (!field || !stops || !count || !map_size(rgba, width, height))
        return false;
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(stops[i].value) || (i && stops[i].value < stops[i - 1].value))
            return false;
    for (unsigned j = 0; j < height; ++j)
        for (unsigned i = 0; i < width; ++i) {
            float value = leaf_texture_field(field, (i + .5f) / width, (j + .5f) / height);
            store_color(rgba + 4 * ((size_t)j * width + i), leaf_texture_ramp(stops, count, value));
        }
    return true;
}

bool leaf_texture_normal_map(const TextureField *field, float strength, uint8_t *rgba,
                             unsigned width, unsigned height) {
    if (!field || !isfinite(strength) || strength < 0 || !map_size(rgba, width, height))
        return false;
    float du = 1.f / width, dv = 1.f / height;
    for (unsigned j = 0; j < height; ++j)
        for (unsigned i = 0; i < width; ++i) {
            float u = (i + .5f) * du, v = (j + .5f) * dv;
            float dx = leaf_texture_field(field, u + du, v) - leaf_texture_field(field, u - du, v);
            float dy = leaf_texture_field(field, u, v + dv) - leaf_texture_field(field, u, v - dv);
            Vec3 n = vunit(V3(-4 * strength * dx, -4 * strength * dy, 1));
            store_color(rgba + 4 * ((size_t)j * width + i),
                        RGB(.5f + n.x * .5f, .5f + n.y * .5f, .5f + n.z * .5f));
        }
    return true;
}

bool leaf_texture_orm_map(const TextureField *occlusion, const TextureField *roughness,
                          const TextureField *metalness, uint8_t *rgba, unsigned width,
                          unsigned height) {
    if (!map_size(rgba, width, height))
        return false;
    for (unsigned j = 0; j < height; ++j)
        for (unsigned i = 0; i < width; ++i) {
            float u = (i + .5f) / width, v = (j + .5f) / height;
            Color c = RGB(occlusion ? leaf_texture_field(occlusion, u, v) : 1,
                          roughness ? leaf_texture_field(roughness, u, v) : .6f,
                          metalness ? leaf_texture_field(metalness, u, v) : 0);
            store_color(rgba + 4 * ((size_t)j * width + i), c);
        }
    return true;
}

void leaf_material_free(LeafMaterialMaps *m){
    if(!m)return;
    free(m->albedo);free(m->normal);free(m->orm);*m=(LeafMaterialMaps){0};
}
bool leaf_material_bake(LeafMaterialMaps *out,const LeafMaterialRecipe *r,unsigned w,unsigned h){
    if(!out||!r||!w||!h||w>4096||h>4096||!r->pigment||!r->ramp||!r->ramp_count||
       !isfinite(r->normal_strength)||r->normal_strength<0)return false;
    LeafMaterialMaps m={.width=w,.height=h};size_t size=(size_t)w*h*4;
    m.albedo=malloc(size);m.normal=malloc(size);m.orm=malloc(size);
    TextureField flat={.op=TEX_CONSTANT,.x=.5f};
    if(!m.albedo||!m.normal||!m.orm||
       !leaf_texture_color_map(r->pigment,r->ramp,r->ramp_count,m.albedo,w,h)||
       !leaf_texture_normal_map(r->height?r->height:&flat,r->normal_strength,m.normal,w,h)||
       !leaf_texture_orm_map(r->occlusion,r->roughness,r->metalness,m.orm,w,h)){
        leaf_material_free(&m);return false;
    }
    leaf_material_free(out);*out=m;return true;
}
