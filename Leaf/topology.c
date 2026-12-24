#include "topology.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define TOPO_LIMIT 3000000u
#define NO_INDEX UINT32_MAX

typedef struct {
    int64_t x, y, z;
} Cell;

typedef struct {
    Vec3 pos;
    Cell cell;
    uint32_t next, parent, corner;
} Node;

typedef struct {
    uint32_t id[3], key[3], edge[3], original;
    Vec3 normal;
    bool duplicate;
} Face;

typedef struct {
    uint32_t a, b, face, opposite, index;
    int direction;
} Side;

typedef struct {
    Node *nodes;
    Face *faces;
    Side *sides;
    uint32_t *corners, *next_corner;
    size_t nodes_n, faces_n, sides_n;
} Graph;

static void graph_free(Graph *g) {
    free(g->nodes);
    free(g->faces);
    free(g->sides);
    free(g->corners);
    free(g->next_corner);
    *g = (Graph){0};
}

static int compare_ids(uint32_t a, uint32_t b) {
    return (a > b) - (a < b);
}

static int face_compare(const void *a, const void *b) {
    const Face *x = a, *y = b;
    for (int i = 0; i < 3; ++i) {
        int c = compare_ids(x->key[i], y->key[i]);
        if (c)
            return c;
    }
    return compare_ids(x->original, y->original);
}

static int side_compare(const void *a, const void *b) {
    const Side *x = a, *y = b;
    int c = compare_ids(x->a, y->a);
    return c ? c : compare_ids(x->b, y->b);
}

static int original_compare(const void *a, const void *b) {
    return compare_ids(((const Face *)a)->original, ((const Face *)b)->original);
}

static size_t cell_hash(Cell c, size_t mask) {
    uint32_t x = leaf_hash((uint32_t)c.x), y = leaf_hash((uint32_t)c.y),
             z = leaf_hash((uint32_t)c.z);
    return leaf_hash(x ^ (y * 0x9e3779b9u) ^ (z * 0x85ebca6bu)) & mask;
}

static bool point_cell(Vec3 p, double inv, Cell *out) {
    double x = floor((double)p.x * inv), y = floor((double)p.y * inv), z = floor((double)p.z * inv);
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || fabs(x) > 1.e15 || fabs(y) > 1.e15 ||
        fabs(z) > 1.e15)
        return false;
    *out = (Cell){(int64_t)x, (int64_t)y, (int64_t)z};
    return true;
}

static bool weld(Graph *g, const Mesh *m, float epsilon) {
    if (!m->count)
        return true;
    size_t count = m->count, cap = 8;
    while (cap < count)
        cap *= 2;
    uint32_t *buckets = malloc(cap * sizeof *buckets);
    if (!buckets)
        return false;
    memset(buckets, 0xff, cap * sizeof *buckets);
    double inv = 1.0 / epsilon, limit = (double)epsilon * epsilon;
    for (size_t i = 0; i < count; i++) {
        Vec3 p = m->v[i].position;
        Cell c;
        if (!point_cell(p, inv, &c)) {
            free(buckets);
            return false;
        }
        uint32_t found = NO_INDEX;
        for (int dx = -1; dx <= 1; dx++)
            for (int dy = -1; dy <= 1; dy++)
                for (int dz = -1; dz <= 1; dz++) {
                    Cell key = {c.x + dx, c.y + dy, c.z + dz};
                    for (uint32_t j = buckets[cell_hash(key, cap - 1)]; j != NO_INDEX;
                         j = g->nodes[j].next) {
                        const Node *n = &g->nodes[j];
                        if (n->cell.x != key.x || n->cell.y != key.y || n->cell.z != key.z ||
                            j >= found)
                            continue;
                        double x = (double)p.x - n->pos.x, y = (double)p.y - n->pos.y;
                        double z = (double)p.z - n->pos.z;
                        if (x * x + y * y + z * z <= limit)
                            found = j;
                    }
                }
        if (found == NO_INDEX) {
            found = (uint32_t)g->nodes_n++;
            size_t bucket = cell_hash(c, cap - 1);
            g->nodes[found] = (Node){p, c, buckets[bucket], found, NO_INDEX};
            buckets[bucket] = found;
        }
        g->corners[i] = found;
    }
    free(buckets);
    return true;
}

static bool graph_make(Graph *g, const Mesh *m, float epsilon, bool with_sides,
                       bool skip_duplicates) {
    if (!m || m->failed || (m->count && !m->v) || m->count % 3 || m->count > TOPO_LIMIT ||
        !isfinite(epsilon) || epsilon <= 0)
        return false;
    if (!m->count)
        return true;
    g->nodes = malloc(m->count * sizeof *g->nodes);
    g->corners = malloc(m->count * sizeof *g->corners);
    g->faces = malloc((m->count / 3) * sizeof *g->faces);
    if (!g->nodes || !g->corners || !g->faces || !weld(g, m, epsilon))
        goto fail;
    for (uint32_t i = 0; i < m->count; i += 3) {
        uint32_t a = g->corners[i], b = g->corners[i + 1], c = g->corners[i + 2];
        Vec3 normal = vcross(vsub(m->v[i + 1].position, m->v[i].position),
                             vsub(m->v[i + 2].position, m->v[i].position));
        /* Area is measured relative to the chosen weld distance; an
           absolute cutoff mislabeled legitimate fine triangles on tiny
           facial sculpts as holes. */ 
        double min_cross=(double)epsilon*epsilon*.5;
        if (a == b || b == c || c == a || (double)vdot(normal, normal) <= fmax(1e-28,min_cross*min_cross))
            continue;
        uint32_t lo = a < b ? a : b, hi = a > b ? a : b;
        uint32_t x = c < lo ? c : lo, z = c > hi ? c : hi;
        uint32_t y = a ^ b ^ c ^ x ^ z;
        g->faces[g->faces_n++] =
            (Face){.id = {a, b, c}, .key = {x, y, z}, .original = i, .normal = normal};
    }
    qsort(g->faces, g->faces_n, sizeof *g->faces, face_compare);
    for (size_t i = 1; i < g->faces_n; ++i)
        g->faces[i].duplicate =
            !memcmp(g->faces[i].key, g->faces[i - 1].key, sizeof g->faces[i].key);
    qsort(g->faces, g->faces_n, sizeof *g->faces, original_compare);
    if (!with_sides || !g->faces_n)
        return true;
    g->sides = malloc(3 * g->faces_n * sizeof *g->sides);
    g->next_corner = malloc(3 * g->faces_n * sizeof *g->next_corner);
    if (!g->sides || !g->next_corner)
        goto fail;
    for (uint32_t i = 0; i < g->faces_n; ++i) {
        Face *f = &g->faces[i];
        if (skip_duplicates && f->duplicate)
            continue;
        for (uint32_t k = 0; k < 3; ++k) {
            uint32_t a = f->id[k], b = f->id[(k + 1) % 3], c = f->id[(k + 2) % 3];
            g->sides[g->sides_n++] = (Side){a < b ? a : b, a < b ? b : a, i, c, k, a < b ? 1 : -1};
            g->next_corner[i * 3 + k] = g->nodes[a].corner;
            g->nodes[a].corner = i * 3 + k;
        }
    }
    qsort(g->sides, g->sides_n, sizeof *g->sides, side_compare);
    return true;
fail:
    graph_free(g);
    return false;
}

static uint32_t node_root(Graph *g, uint32_t k) {
    while (k != g->nodes[k].parent) {
        g->nodes[k].parent = g->nodes[g->nodes[k].parent].parent;
        k = g->nodes[k].parent;
    }
    return k;
}

static size_t edge_end(const Graph *g, size_t i) {
    size_t end = i + 1;
    while (end < g->sides_n && !side_compare(&g->sides[i], &g->sides[end]))
        ++end;
    return end;
}

bool mesh_topology(const Mesh *m, float epsilon, MeshTopology *result) {
    Graph g = {0};
    if (!result || !graph_make(&g, m, epsilon, true, false))
        return false;
    MeshTopology t = {.vertices = m->count, .triangles = m->count / 3, .faces = g.faces_n};
    for (size_t i = 0; i < g.faces_n; ++i) {
        const Face *f = &g.faces[i];
        t.duplicate_triangles += f->duplicate;
        Vec3 a = g.nodes[f->id[0]].pos, b = g.nodes[f->id[1]].pos, c = g.nodes[f->id[2]].pos;
        t.signed_volume += (double)vdot(a, vcross(b, c)) / 6.0;
    }
    for (size_t k = 0; k < g.sides_n;) {
        size_t end = edge_end(&g, k);
        const Side *s = &g.sides[k];
        g.nodes[node_root(&g, s->a)].parent = node_root(&g, s->b);
        ++t.edges;
        t.boundary_edges += end - k == 1;
        t.nonmanifold_edges += end - k > 2;
        t.inconsistent_edges += end - k == 2 && s->direction == g.sides[k + 1].direction;
        k = end;
    }
    for (uint32_t i = 0; i < g.nodes_n; ++i)
        if (g.nodes[i].corner != NO_INDEX) {
            ++t.welded_vertices;
            t.components += node_root(&g, i) == i;
        }
    t.degenerate_triangles = t.triangles - t.faces;
    t.euler = (int64_t)t.welded_vertices - (int64_t)t.edges + (int64_t)t.faces;
    t.watertight = t.faces && !t.boundary_edges && !t.nonmanifold_edges && !t.inconsistent_edges &&
                   !t.duplicate_triangles;
    graph_free(&g);
    *result = t;
    return true;
}

static bool replace(Mesh *dst, Mesh *tmp) {
    if (!dst || tmp->failed) {
        mesh_free(tmp);
        return false;
    }
    mesh_free(dst);
    *dst = *tmp;
    return true;
}

bool mesh_clean(Mesh *dst, const Mesh *m, float epsilon, bool snap) {
    Graph g = {0};
    if (!dst || !graph_make(&g, m, epsilon, false, true))
        return false;
    Mesh tmp = {0};
    for (size_t i = 0; i < g.faces_n; ++i) {
        Face *f = &g.faces[i];
        if (!f->duplicate) {
            Vertex v[3];
            for (int k = 0; k < 3; ++k) {
                v[k] = m->v[f->original + k];
                if (snap)
                    v[k].position = g.nodes[f->id[k]].pos;
            }
            mesh_triangle(&tmp, v[0], v[1], v[2]);
        }
    }
    graph_free(&g);
    return replace(dst, &tmp);
}

bool mesh_crease_normals(Mesh *dst, const Mesh *m, float epsilon, float angle) {
    Graph g = {0};
    if (!dst || !isfinite(angle) || angle < 0 || angle > LEAF_PI ||
        !graph_make(&g, m, epsilon, true, true))
        return false;
    Mesh tmp = {0};
    float cutoff = cosf(angle);
    for (size_t i = 0; i < g.faces_n; ++i) {
        const Face *f = &g.faces[i];
        if (f->duplicate)
            continue;
        Vec3 base = vunit(f->normal);
        Vertex v[3];
        for (int k = 0; k < 3; ++k) {
            Vec3 sum = V3(0, 0, 0);
            for (uint32_t j = g.nodes[f->id[k]].corner; j != NO_INDEX; j = g.next_corner[j]) {
                Vec3 n = g.faces[j / 3].normal;
                if (vdot(base, vunit(n)) >= cutoff - 1.e-6f)
                    sum = vadd(sum, n);
            }
            v[k] = m->v[f->original + k];
            v[k].normal = vdot(sum, sum) > 1.e-15f ? vunit(sum) : base;
        }
        mesh_triangle(&tmp, v[0], v[1], v[2]);
    }
    graph_free(&g);
    return replace(dst, &tmp);
}

typedef struct {
    Vec3 sum, sharp_sum, updated;
    unsigned degree, sharp;
} Neighborhood;

static Vertex midpoint(Vertex a,Vertex b,Vec3 pos) {
    Vertex v={pos,vunit(vadd(a.normal,b.normal)),
        RGBA(lerpf(a.color.r,b.color.r,.5f),lerpf(a.color.g,b.color.g,.5f),
             lerpf(a.color.b,b.color.b,.5f),lerpf(a.color.a,b.color.a,.5f)),{0}};
    for(int k=0;k<4;k++){
        v.surface[k]=(uint8_t)(((unsigned)a.surface[k]+b.surface[k]+1)/2);
        v.optics[k]=(uint8_t)(((unsigned)a.optics[k]+b.optics[k]+1)/2);
        v.art[k]=(uint8_t)(((unsigned)a.art[k]+b.art[k]+1)/2);
    }
    return v;
}

static bool loop_step(Mesh *out, const Mesh *m, float eps, float angle) {
    Graph g = {0};
    if (!graph_make(&g, m, eps, true, true))
        return false;
    if (!g.faces_n) {
        graph_free(&g);
        return true;
    }
    if (g.faces_n > TOPO_LIMIT / 12) {
        graph_free(&g);
        return false;
    }
    Vec3 *edge_pos = malloc(g.sides_n * sizeof *edge_pos);
    Neighborhood *adj = calloc(g.nodes_n, sizeof *adj);
    if (!edge_pos || !adj) {
        free(edge_pos);
        free(adj);
        graph_free(&g);
        return false;
    }
    float cutoff = cosf(angle);
    for (size_t i = 0; i < g.sides_n;) {
        size_t end = edge_end(&g, i);
        const Side *s = &g.sides[i];
        Vec3 a = g.nodes[s->a].pos, b = g.nodes[s->b].pos;
        bool sharp = end - i != 2 || vdot(vunit(g.faces[s->face].normal),
                                          vunit(g.faces[g.sides[i + 1].face].normal)) < cutoff;
        Neighborhood *na = &adj[s->a], *nb = &adj[s->b];
        na->sum = vadd(na->sum, b);
        nb->sum = vadd(nb->sum, a);
        ++na->degree;
        ++nb->degree;
        if (sharp) {
            ++na->sharp;
            ++nb->sharp;
            na->sharp_sum = vadd(na->sharp_sum, b);
            nb->sharp_sum = vadd(nb->sharp_sum, a);
            edge_pos[i] = vmul(vadd(a, b), .5f);
        } else {
            Vec3 c = g.nodes[s->opposite].pos, d = g.nodes[g.sides[i + 1].opposite].pos;
            edge_pos[i] = vadd(vmul(vadd(a, b), .375f), vmul(vadd(c, d), .125f));
        }
        for (size_t j = i; j < end; ++j)
            g.faces[g.sides[j].face].edge[g.sides[j].index] = (uint32_t)i;
        i = end;
    }
    for (size_t i = 0; i < g.nodes_n; ++i) {
        Neighborhood *n = &adj[i];
        Vec3 p = g.nodes[i].pos;
        n->updated = p;
        if (n->sharp == 2)
            n->updated = vadd(vmul(p, .75f), vmul(n->sharp_sum, .125f));
        else if (!n->sharp && n->degree >= 3) {
            float beta = n->degree == 3 ? .1875f : .375f / n->degree;
            n->updated = vadd(vmul(p, 1 - n->degree * beta), vmul(n->sum, beta));
        }
    }
    for (size_t i = 0; i < g.faces_n; ++i) {
        const Face *f = &g.faces[i];
        if (f->duplicate)
            continue;
        Vertex a = m->v[f->original], b = m->v[f->original + 1], c = m->v[f->original + 2];
        Vertex x = midpoint(a, b, edge_pos[f->edge[0]]);
        Vertex y = midpoint(b, c, edge_pos[f->edge[1]]);
        Vertex z = midpoint(c, a, edge_pos[f->edge[2]]);
        a.position = adj[f->id[0]].updated;
        b.position = adj[f->id[1]].updated;
        c.position = adj[f->id[2]].updated;
        mesh_triangle(out, a, x, z);
        mesh_triangle(out, x, b, y);
        mesh_triangle(out, z, y, c);
        mesh_triangle(out, x, y, z);
    }
    free(edge_pos);
    free(adj);
    graph_free(&g);
    return !out->failed;
}

bool mesh_loop_subdivide(Mesh *dst, const Mesh *m, float epsilon, float angle,
                         unsigned iterations) {
    if (!dst || !m || !isfinite(epsilon) || epsilon <= 0 || !isfinite(angle) || angle < 0 ||
        angle > LEAF_PI || iterations > 4)
        return false;
    if (!iterations) {
        if (m->failed || m->count % 3 || m->count > TOPO_LIMIT || (m->count && !m->v))
            return false;
        if (dst == m)
            return true;
        Mesh copy = {0};
        for (size_t i = 0; i < m->count; i += 3)
            mesh_triangle(&copy, m->v[i], m->v[i + 1], m->v[i + 2]);
        return replace(dst, &copy);
    }
    Mesh stage = {0};
    for (unsigned i = 0; i < iterations; ++i) {
        Mesh next = {0};
        bool ok = loop_step(&next, i ? &stage : m, epsilon, angle);
        mesh_free(&stage);
        if (!ok) {
            mesh_free(&next);
            return false;
        }
        stage = next;
    }
    bool ok = mesh_crease_normals(dst, &stage, epsilon, angle);
    mesh_free(&stage);
    return ok;
}

bool mesh_write_obj(const Mesh *m, FILE *out) {
    if (!m || !out || m->failed || m->count % 3 || (m->count && !m->v) ||
        fputs("# Leaf procedural mesh\n", out) == EOF)
        return false;
    for (size_t i = 0; i < m->count; ++i) {
        Vec3 p = m->v[i].position;
        if (fprintf(out, "v %.9g %.9g %.9g\n", p.x, p.y, p.z) < 0)
            return false;
    }
    for (size_t i = 0; i < m->count; ++i) {
        Vec3 n = m->v[i].normal;
        if (fprintf(out, "vn %.9g %.9g %.9g\n", n.x, n.y, n.z) < 0)
            return false;
    }
    for (size_t i = 1; i < m->count; i += 3)
        if (fprintf(out, "f %zu//%zu %zu//%zu %zu//%zu\n", i, i, i + 1, i + 1, i + 2, i + 2) < 0)
            return false;
    return !ferror(out);
}
