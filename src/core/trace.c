#include "core/trace.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

/* 4-neighbours first so walks prefer straight steps over diagonals. */
static const int NX[8] = {1, 0, -1, 0, 1, -1, -1, 1};
static const int NY[8] = {0, 1, 0, -1, 1, 1, -1, -1};

static int neighbour_count(const EpiEdgeMap *e, int x, int y) {
    int n = 0;
    for (int k = 0; k < 8; ++k) {
        const int xx = x + NX[k], yy = y + NY[k];
        if (xx >= 0 && yy >= 0 && xx < e->w && yy < e->h && e->on[yy * e->w + xx]) {
            ++n;
        }
    }
    return n;
}

typedef struct {
    EpiChain *items;
    int count, cap;
} ChainList;

static bool list_push(ChainList *l, EpiChain c) {
    if (l->count == l->cap) {
        const int cap = l->cap ? l->cap * 2 : 64;
        EpiChain *ni = realloc(l->items, (size_t)cap * sizeof *ni);
        if (!ni) {
            return false;
        }
        l->items = ni;
        l->cap = cap;
    }
    l->items[l->count++] = c;
    return true;
}

/* Walk from (x,y) along unvisited on-pixels. scratch must hold w*h points. Returns length. */
static int walk(const EpiEdgeMap *e, unsigned char *visited, int x, int y, EpiVec2 *scratch) {
    int n = 0;
    for (;;) {
        visited[y * e->w + x] = 1;
        scratch[n++] = (EpiVec2){(float)x, (float)y};
        int next = -1;
        for (int k = 0; k < 8; ++k) {
            const int xx = x + NX[k], yy = y + NY[k];
            if (xx >= 0 && yy >= 0 && xx < e->w && yy < e->h && e->on[yy * e->w + xx] && !visited[yy * e->w + xx]) {
                next = k;
                break;
            }
        }
        if (next < 0) {
            return n;
        }
        x += NX[next];
        y += NY[next];
    }
}

static int cmp_chain_desc(const void *a, const void *b) {
    const int ca = ((const EpiChain *)a)->count, cb = ((const EpiChain *)b)->count;
    return (ca < cb) - (ca > cb);
}

int epi_trace_chains(const EpiEdgeMap *e, int min_len, EpiChain **out) {
    *out = NULL;
    if (!e || !e->on || e->w < 1 || e->h < 1) {
        return 0;
    }
    const size_t n = (size_t)e->w * (size_t)e->h;
    unsigned char *visited = calloc(n, 1);
    EpiVec2 *scratch = malloc(n * sizeof(EpiVec2));
    ChainList list = {0};
    if (!visited || !scratch) {
        free(visited), free(scratch);
        return -1;
    }
    /* Pass 0 starts at endpoints (open curves walked end to end); pass 1 picks up loops. */
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < e->h; ++y) {
            for (int x = 0; x < e->w; ++x) {
                const int i = y * e->w + x;
                if (!e->on[i] || visited[i] || (pass == 0 && neighbour_count(e, x, y) != 1)) {
                    continue;
                }
                const int len = walk(e, visited, x, y, scratch);
                if (len < min_len) {
                    continue;
                }
                EpiChain c = {malloc((size_t)len * sizeof(EpiVec2)), len};
                if (!c.pts || !list_push(&list, c)) {
                    free(c.pts);
                    epi_chains_free(list.items, list.count);
                    free(visited), free(scratch);
                    return -1;
                }
                memcpy(c.pts, scratch, (size_t)len * sizeof(EpiVec2));
            }
        }
    }
    free(visited);
    free(scratch);
    if (list.count > EPI_MAX_CHAINS) {
        qsort(list.items, (size_t)list.count, sizeof(EpiChain), cmp_chain_desc);
        for (int i = EPI_MAX_CHAINS; i < list.count; ++i) {
            free(list.items[i].pts);
        }
        list.count = EPI_MAX_CHAINS;
    }
    *out = list.items;
    return list.count;
}

static float dist2(EpiVec2 a, EpiVec2 b) {
    const float dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy;
}

static int cmp_index_by_len_desc(const void *a, const void *b, const EpiChain *chains) {
    const int ca = chains[*(const int *)a].count, cb = chains[*(const int *)b].count;
    return (ca < cb) - (ca > cb);
}

static const EpiChain *s_sort_chains; /* qsort has no context argument in C17 */
static int cmp_index_thunk(const void *a, const void *b) {
    return cmp_index_by_len_desc(a, b, s_sort_chains);
}

EpiStatus epi_trace_order(EpiChain *chains, int n, long max_points, EpiPolyline *out) {
    memset(out, 0, sizeof *out);
    if (!chains || n <= 0) {
        return EPI_ERR_NO_EDGES;
    }
    int *idx = malloc((size_t)n * sizeof(int));
    if (!idx) {
        return EPI_ERR_MEMORY;
    }
    for (int i = 0; i < n; ++i) {
        idx[i] = i;
    }
    s_sort_chains = chains;
    qsort(idx, (size_t)n, sizeof(int), cmp_index_thunk);

    /* Keep the longest chains whose total fits the point budget; the longest is always kept
     * (clipped to the hard cap in the pathological case of one enormous chain). */
    const long cap = max_points < EPI_MAX_PATH_POINTS ? max_points : EPI_MAX_PATH_POINTS;
    int kept = 0;
    long total = 0;
    while (kept < n) {
        long c = chains[idx[kept]].count;
        if (kept == 0 && c > EPI_MAX_PATH_POINTS) {
            chains[idx[0]].count = EPI_MAX_PATH_POINTS;
            c = EPI_MAX_PATH_POINTS;
        }
        if (kept > 0 && total + c > cap) {
            break;
        }
        total += c;
        ++kept;
    }
    if (kept == 0 || total == 0) {
        free(idx);
        return EPI_ERR_NO_EDGES;
    }

    out->pts = malloc((size_t)total * sizeof(EpiVec2));
    out->pen_down = calloc((size_t)total, 1);
    unsigned char *used = calloc((size_t)kept, 1);
    if (!out->pts || !out->pen_down || !used) {
        free(idx), free(used);
        epi_polyline_free(out);
        return EPI_ERR_MEMORY;
    }

    int cur = 0; /* idx[0] is the longest; it is walked as stored */
    bool reversed = false;
    for (int step = 0; step < kept; ++step) {
        const EpiChain *c = &chains[idx[cur]];
        used[cur] = 1;
        if (out->count > 0) {
            out->pen_down[out->count - 1] = 0; /* jump into this chain */
        }
        for (int i = 0; i < c->count; ++i) {
            out->pts[out->count] = c->pts[reversed ? c->count - 1 - i : i];
            out->pen_down[out->count] = 1;
            ++out->count;
        }
        const EpiVec2 tail = out->pts[out->count - 1];
        float best = FLT_MAX;
        int best_k = -1;
        bool best_rev = false;
        for (int k = 0; k < kept; ++k) {
            if (used[k]) {
                continue;
            }
            const EpiChain *o = &chains[idx[k]];
            const float d0 = dist2(tail, o->pts[0]);
            const float d1 = dist2(tail, o->pts[o->count - 1]);
            if (d0 < best) {
                best = d0, best_k = k, best_rev = false;
            }
            if (d1 < best) {
                best = d1, best_k = k, best_rev = true;
            }
        }
        if (best_k < 0) {
            break;
        }
        cur = best_k;
        reversed = best_rev;
    }
    if (out->count > 0) {
        out->pen_down[out->count - 1] = 0; /* no segment after the last point */
    }
    free(idx);
    free(used);
    return EPI_OK;
}

void epi_chains_free(EpiChain *c, int n) {
    if (!c) {
        return;
    }
    for (int i = 0; i < n; ++i) {
        free(c[i].pts);
    }
    free(c);
}

void epi_polyline_free(EpiPolyline *p) {
    if (p) {
        free(p->pts);
        free(p->pen_down);
        memset(p, 0, sizeof *p);
    }
}
