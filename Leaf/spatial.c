#include "native_kernels.h"
#include "spatial.h"

#include <stdlib.h>
#include <string.h>

#define SPATIAL_LIMIT 500000u
#define SPATIAL_LINK_LIMIT 4000000u
#define CELL_SPILL 64u
#define NO_LINK UINT32_MAX

typedef struct {
    int32_t x0, z0, x1, z1;
} CellRect;

static bool valid_rect(RectXZ r) {
    return isfinite(r.min_x) && isfinite(r.min_z) && isfinite(r.max_x) && isfinite(r.max_z) &&
           r.min_x <= r.max_x && r.min_z <= r.max_z;
}

static bool cell_coord(float x, float size, int32_t *c) {
    double i = floor((double)x / size);
    if (i < INT32_MIN || i > INT32_MAX)
        return false;
    *c = (int32_t)i;
    return true;
}

static bool cell_bounds(RectXZ r, float size, CellRect *c) {
    return cell_coord(r.min_x, size, &c->x0) && cell_coord(r.min_z, size, &c->z0) &&
           cell_coord(r.max_x, size, &c->x1) && cell_coord(r.max_z, size, &c->z1);
}

static size_t max_cells(CellRect c, size_t limit) {
    uint64_t w = 1 + (int64_t)c.x1 - c.x0, h = 1 + (int64_t)c.z1 - c.z0;
    return limit / w < h ? limit + 1 : (size_t)(w * h);
}

void spatial_grid_free(SpatialGrid *g) {
    free(g->entries);
    free(g->cells);
    free(g->links);
    free(g->spill);
    *g = (SpatialGrid){0};
}

void spatial_scratch_free(SpatialScratch *s) {
    free(s->seen);
    free(s->ids);
    *s = (SpatialScratch){0};
}

static size_t cell_index(const SpatialGrid *g, int32_t x, int32_t z) {
    size_t mask = g->table_cap - 1;
    size_t slot = leaf_hash2(x, z) & mask;
    while (g->cells[slot].head != NO_LINK && (g->cells[slot].x != x || g->cells[slot].z != z))
        slot = (slot + 1) & mask;
    return slot;
}

bool spatial_grid_build(SpatialGrid *out, const SpatialEntry *entries, size_t n, float size) {
    if (!out || (n && !entries) || n > SPATIAL_LIMIT || !isfinite(size) || size <= 0)
        return false;
    SpatialGrid g = {.count = n, .cell_size = size};
    if (n) {
        size_t links = 0;
        for (size_t i = 0; i < n; ++i) {
            RectXZ r = entries[i].bounds;
            CellRect c;
            if (!valid_rect(r))
                return false;
            size_t count = cell_bounds(r, size, &c) ? max_cells(c, CELL_SPILL) : CELL_SPILL + 1;
            if (count > CELL_SPILL || count > SPATIAL_LINK_LIMIT - links)
                ++g.spill_count;
            else
                links += count;
        }
        if (links) {
            g.table_cap = 8;
            while (g.table_cap < 2 * links)
                g.table_cap *= 2;
            g.cells = malloc(g.table_cap * sizeof *g.cells);
            g.links = malloc(links * sizeof *g.links);
            if (!g.cells || !g.links)
                goto fail;
            memset(g.cells, 0xff, g.table_cap * sizeof *g.cells);
        }
        g.entries = malloc(n * sizeof *g.entries);
        g.spill = g.spill_count ? malloc(g.spill_count * sizeof *g.spill) : NULL;
        if (!g.entries || (g.spill_count && !g.spill))
            goto fail;
        memcpy(g.entries, entries, n * sizeof *g.entries);
        size_t at = 0, overflow = 0;
        for (uint32_t i = 0; i < n; ++i) {
            CellRect c;
            size_t count = cell_bounds(entries[i].bounds, size, &c) ? max_cells(c, CELL_SPILL)
                                                                    : CELL_SPILL + 1;
            if (count > CELL_SPILL || count > SPATIAL_LINK_LIMIT - at) {
                g.spill[overflow++] = i;
                continue;
            }
            for (int64_t x = c.x0; x <= c.x1; ++x)
                for (int64_t z = c.z0; z <= c.z1; ++z) {
                    size_t slot = cell_index(&g, (int32_t)x, (int32_t)z);
                    struct SpatialCell *cell = &g.cells[slot];
                    if (cell->head == NO_LINK) {
                        cell->x = (int32_t)x;
                        cell->z = (int32_t)z;
                        ++g.cell_count;
                    }
                    g.links[at] = (struct SpatialLink){i, cell->head};
                    cell->head = (uint32_t)at++;
                }
        }
    }
    spatial_grid_free(out);
    *out = g;
    return true;
fail:
    spatial_grid_free(&g);
    return false;
}

static bool scratch_begin(SpatialScratch *s, size_t n) {
    if (!s)
        return false;
    if (s->capacity < n) {
        uint32_t *seen = calloc(n, sizeof *seen), *ids = malloc(n * sizeof *ids);
        if (!seen || !ids) {
            free(seen);
            free(ids);
            return false;
        }
        spatial_scratch_free(s);
        s->seen = seen;
        s->ids = ids;
        s->capacity = n;
    }
    if (++s->epoch == 0) {
        memset(s->seen, 0, s->capacity * sizeof *s->seen);
        ++s->epoch;
    }
    return true;
}

static bool overlaps(RectXZ a, RectXZ b) {
    return a.min_x <= b.max_x && a.max_x >= b.min_x && a.min_z <= b.max_z && a.max_z >= b.min_z;
}

static void gather(SpatialScratch *s, size_t *count, uint32_t i) {
    if (s->seen[i] == s->epoch)
        return;
    s->seen[i] = s->epoch;
    s->ids[(*count)++] = i;
}

static int compare(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

bool spatial_grid_query(const SpatialGrid *g, RectXZ rect, uint32_t mask, SpatialScratch *scratch,
                        uint32_t *payloads, size_t capacity, SpatialResult *result) {
    if (!g || g->cell_size <= 0 || !valid_rect(rect) || (capacity && !payloads) || !result)
        return false;
    *result = (SpatialResult){0};
    if (!g->count || !mask)
        return true;
    CellRect c;
    size_t limit = g->cell_count > 16 ? 2 * g->cell_count : 32;
    bool indexed = g->table_cap && cell_bounds(rect, g->cell_size, &c) &&
                   max_cells(c, limit) <= limit && scratch_begin(scratch, g->count);
    size_t n = 0;
    if (indexed) {
        for (size_t i = 0; i < g->spill_count; ++i)
            gather(scratch, &n, g->spill[i]);
        for (int64_t x = c.x0; x <= c.x1; ++x)
            for (int64_t z = c.z0; z <= c.z1; ++z) {
                size_t slot = cell_index(g, (int32_t)x, (int32_t)z);
                for (uint32_t j = g->cells[slot].head; j != NO_LINK; j = g->links[j].next)
                    gather(scratch, &n, g->links[j].entry);
            }
        qsort(scratch->ids, n, sizeof *scratch->ids, compare);
    } else {
        n = g->count;
    }
    result->examined = n;
    for (size_t j = 0; j < n; ++j) {
        const SpatialEntry *e = &g->entries[indexed ? scratch->ids[j] : j];
        if ((e->layer & mask) && overlaps(e->bounds, rect)) {
            if (result->matched < capacity)
                payloads[result->matched] = e->payload;
            ++result->matched;
        }
    }
    return true;
}

bool spatial_grid_circle_query(const SpatialGrid *g, float x, float z, float r, uint32_t mask,
                               SpatialScratch *s, uint32_t *payloads, size_t cap,
                               SpatialResult *result) {
    if (!isfinite(r) || r < 0)
        return false;
    return spatial_grid_query(g, (RectXZ){x - r, z - r, x + r, z + r}, mask, s, payloads, cap,
                              result);
}

bool spatial_grid_sweep_query(const SpatialGrid *g, Vec3 a, Vec3 b, float r, uint32_t mask,
                              SpatialScratch *s, uint32_t *payloads, size_t cap,
                              SpatialResult *result) {
    if (!isfinite(r) || r < 0 || !isfinite(a.x) || !isfinite(a.z) || !isfinite(b.x) ||
        !isfinite(b.z))
        return false;
    RectXZ swept = {fminf(a.x, b.x) - r, fminf(a.z, b.z) - r, fmaxf(a.x, b.x) + r,
                    fmaxf(a.z, b.z) + r};
    return spatial_grid_query(g, swept, mask, s, payloads, cap, result);
}

bool spatial_fixed_build(SpatialFixed *out, const SpatialEntry *entries, size_t n, float size) {
    if (!out || (n && !entries) || n > SPATIAL_FIXED_ENTRIES || !isfinite(size) || size <= 0)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (!valid_rect(entries[i].bounds))
            return false;
    memset(out->cells, 0xff, sizeof out->cells);
    if (n)
        memmove(out->entries, entries, n * sizeof *entries);
    out->count = n;
    out->cell_size = size;
    out->cell_count = out->spill_count = 0;
    SpatialGrid view = {.cells = out->cells, .table_cap = SPATIAL_FIXED_CELLS};
    size_t at = 0;
    for (uint32_t i = 0; i < n; ++i) {
        CellRect c;
        size_t count = cell_bounds(out->entries[i].bounds, size, &c) ? max_cells(c, CELL_SPILL)
                                                                     : CELL_SPILL + 1;
        if (count > CELL_SPILL || count > SPATIAL_FIXED_LINKS - at) {
            out->spill[out->spill_count++] = i;
            continue;
        }
        for (int64_t x = c.x0; x <= c.x1; ++x)
            for (int64_t z = c.z0; z <= c.z1; ++z) {
                size_t slot = cell_index(&view, (int32_t)x, (int32_t)z);
                SpatialCell *cell = &out->cells[slot];
                if (cell->head == NO_LINK) {
                    cell->x = (int32_t)x;
                    cell->z = (int32_t)z;
                    ++out->cell_count;
                }
                out->links[at] = (SpatialLink){i, cell->head};
                cell->head = (uint32_t)at++;
            }
    }
    return true;
}

bool spatial_fixed_query(const SpatialFixed *g, RectXZ rect, uint32_t mask, uint32_t *payloads,
                         size_t capacity, SpatialResult *result) {
    if (!g || !(g->cell_size > 0) || g->count > SPATIAL_FIXED_ENTRIES || g->spill_count > g->count)
        return false;
    /* The shared query implementation is const even though the owning dynamic
       view normally stores writable allocations for build/free. */
    const SpatialGrid view = {.entries = (SpatialEntry *)g->entries,
                              .cells = (SpatialCell *)g->cells,
                              .links = (SpatialLink *)g->links,
                              .spill = (uint32_t *)g->spill,
                              .count = g->count,
                              .table_cap = SPATIAL_FIXED_CELLS,
                              .cell_count = g->cell_count,
                              .spill_count = g->spill_count,
                              .cell_size = g->cell_size};
    uint32_t seen[SPATIAL_FIXED_ENTRIES] = {0}, ids[SPATIAL_FIXED_ENTRIES];
    SpatialScratch scratch = {.seen = seen, .ids = ids, .capacity = SPATIAL_FIXED_ENTRIES};
    return spatial_grid_query(&view, rect, mask, &scratch, payloads, capacity, result);
}

float spatial_distance_to_rect(float x, float z, RectXZ bounds) {
    float dx = fmaxf(0, fmaxf(bounds.min_x - x, x - bounds.max_x));
    float dz = fmaxf(0, fmaxf(bounds.min_z - z, z - bounds.max_z));
    return hypotf(dx, dz);
}

bool screen_sphere_visible(Vec3 eye,Vec3 forward,Vec3 right,Vec3 up,
                           float half_width,float half_height,Vec3 center,float radius) {
    if(!isfinite(half_width)||!isfinite(half_height)||half_width<=0||half_height<=0||
       !isfinite(radius)||radius<0)return true; /* fail open */
    Vec3 q=vsub(center,eye);
    float z=vdot(q,forward);
    if(!isfinite(z))return true;
    if(z < -radius)return false;
    float x=fabsf(vdot(q,right)),y=fabsf(vdot(q,up));
    return x<=z*half_width+radius*sqrtf(1+half_width*half_width)&&
           y<=z*half_height+radius*sqrtf(1+half_height*half_height);
}
float screen_relative_size(float diameter, float distance, float fov) {
    if (!isfinite(diameter) || diameter < 0 || !isfinite(distance) || !(fov > 0 && fov < LEAF_PI))
        return 0;
    if (distance <= .0001f)
        return 1;
    return fminf(1, diameter / (2 * distance * tanf(.5f * fov)));
}

size_t screen_select_lod(float fraction, const float *limits, size_t n, size_t prev, float h) {
    if (!limits || !n || limits[n - 1] != 0 || !isfinite(fraction) || !(h >= 0 && h <= .49f))
        return SIZE_MAX;
    for (size_t i = 1; i < n; ++i)
        if (!(limits[i] < limits[i - 1]))
            return SIZE_MAX;
    if (!isfinite(limits[0]))
        return SIZE_MAX;
    size_t selected = n - 1;
    for (size_t i = 0; i < n; ++i)
        if (fraction >= limits[i]) {
            selected = i;
            break;
        }
    if (prev < n && ((selected > prev && fraction >= limits[prev] * (1 - h)) ||
                     (selected < prev && fraction < limits[selected] * (1 + h))))
        return prev;
    return selected;
}

size_t leaf_near_xz(const float *xs,const float *zs,size_t count,float x,float z,
                    float radius,bool strict,uint32_t *ordinals,float *distances,size_t capacity){
    if(!xs||!zs||count>UINT32_MAX||!isfinite(radius)||radius<0||
       (capacity&&(!ordinals||!distances)))return 0;
    size_t matched=0;
    for(size_t base=0;base<count;base+=64){
        float local[64];size_t n=count-base<64?count-base:64;
        leaf_native_distance_xz(n,local,xs+base,zs+base,x,z);
        for(size_t j=0;j<n;j++){
            float distance=local[j];
            if(strict?distance<radius:distance<=radius){
                if(matched<capacity){ordinals[matched]=(uint32_t)(base+j);distances[matched]=distance;}
                matched++;
            }
        }
    }
    return matched;
}
