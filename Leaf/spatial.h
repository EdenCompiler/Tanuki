#ifndef LEAF_SPATIAL_H
#define LEAF_SPATIAL_H

#include "math.h"
#include <stddef.h>

typedef struct {
    float min_x, min_z, max_x, max_z;
} RectXZ;
typedef struct {
    RectXZ bounds;
    uint32_t payload, layer;
} SpatialEntry;

typedef struct SpatialCell {
    int32_t x, z;
    uint32_t head;
} SpatialCell;
typedef struct SpatialLink {
    uint32_t entry, next;
} SpatialLink;

/* Immutable after construction; no pointers into game state or caller entries
   retained. Scratch can be reused across grids; one scratch per caller/thread. */
typedef struct {
    SpatialEntry *entries;
    struct SpatialCell *cells;
    struct SpatialLink *links;
    uint32_t *spill;
    size_t count, table_cap, cell_count, spill_count;
    float cell_size;
} SpatialGrid;
typedef struct {
    uint32_t *seen, *ids;
    uint32_t epoch;
    size_t capacity;
} SpatialScratch;
typedef struct {
    size_t matched, examined;
} SpatialResult;

bool spatial_grid_build(SpatialGrid *grid, const SpatialEntry *entries, size_t count,
                        float cell_size);
void spatial_grid_free(SpatialGrid *grid);
void spatial_scratch_free(SpatialScratch *scratch);
/* Exact closed AABB overlap, in insertion order with no repeated entries.
   Match count can exceed capacity; only the prefix is written in that case.
   A NULL scratch is valid and requests an exact linear scan. */
bool spatial_grid_query(const SpatialGrid *grid, RectXZ rect, uint32_t mask,
                        SpatialScratch *scratch, uint32_t *payloads, size_t capacity,
                        SpatialResult *result);
bool spatial_grid_circle_query(const SpatialGrid *grid, float x, float z, float radius,
                               uint32_t mask, SpatialScratch *scratch, uint32_t *payloads,
                               size_t capacity, SpatialResult *result);
bool spatial_grid_sweep_query(const SpatialGrid *grid, Vec3 start, Vec3 end, float radius,
                              uint32_t mask, SpatialScratch *scratch, uint32_t *payloads,
                              size_t capacity, SpatialResult *result);
/* The same index in a bounded, pointer-free snapshot for worlds with known
   static capacities. Copies remain valid and no destructor is necessary. */
#define SPATIAL_FIXED_ENTRIES 1024u
#define SPATIAL_FIXED_CELLS 8192u
#define SPATIAL_FIXED_LINKS 8192u
typedef struct {
    SpatialEntry entries[SPATIAL_FIXED_ENTRIES];
    SpatialCell cells[SPATIAL_FIXED_CELLS];
    SpatialLink links[SPATIAL_FIXED_LINKS];
    uint32_t spill[SPATIAL_FIXED_ENTRIES];
    size_t count, cell_count, spill_count;
    float cell_size;
} SpatialFixed;
bool spatial_fixed_build(SpatialFixed *out, const SpatialEntry *entries, size_t count,
                         float cell_size);
bool spatial_fixed_query(const SpatialFixed *grid, RectXZ rect, uint32_t mask, uint32_t *payloads,
                         size_t capacity, SpatialResult *result);

float spatial_distance_to_rect(float x, float z, RectXZ rect);
/* Conservative sphere-vs-perspective planes. Half extents are tangents
   of the view angles; objects intersecting a plane remain visible. */
bool screen_sphere_visible(Vec3 eye,Vec3 forward,Vec3 right,Vec3 up,
                           float half_width,float half_height,Vec3 center,float radius);
float screen_relative_size(float diameter, float distance, float fov);
/* Thresholds descend strictly to zero. Previous == SIZE_MAX disables
   hysteresis; returns SIZE_MAX for invalid inputs. */
size_t screen_select_lod(float fraction, const float *thresholds, size_t count, size_t previous,
                         float hysteresis);

/* R38 packed f32 distance kernel. Stable input ordinals, exact strict/inclusive
   comparison, caller-owned outputs. Returns total hits, writes a bounded prefix. */
size_t leaf_near_xz(const float *xs,const float *zs,size_t count,float x,float z,
                    float radius,bool strict,uint32_t *ordinals,float *distances,size_t capacity);
#endif
