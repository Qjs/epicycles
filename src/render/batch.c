#include "render/batch.h"

#include "render/gl.h"

#include <math.h>
#include <stdlib.h>

/* Vertex: clip x,y | uv | rgba | edge (pixels from centre to the AA edge; < 0 = soft sprite). */
typedef struct { float x, y, u, v, r, g, b, a, edge; } Vert;

struct SpriteBatch {
    GLuint prog, vao, vbo;
    Vert *verts;
    int count, cap;
    float view[4];
    float px_to_clip_x, px_to_clip_y; /* clip units per pixel */
    EpiBlend blend;
};

static const char *VS =
    "layout(location=0) in vec2 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "layout(location=2) in vec4 a_col;\n"
    "layout(location=3) in float a_edge;\n"
    "out vec2 v_uv; out vec4 v_col; out float v_edge;\n"
    "void main(){ v_uv=a_uv; v_col=a_col; v_edge=a_edge; gl_Position=vec4(a_pos,0.0,1.0); }\n";

static const char *FS =
    "in vec2 v_uv; in vec4 v_col; in float v_edge;\n"
    "out vec4 o_col;\n"
    "void main(){\n"
    "  float d = length(v_uv);\n"
    "  float a;\n"
    "  if (v_edge < 0.0) { a = exp(-4.0*d*d) * (1.0 - smoothstep(0.8, 1.0, d)); }\n"
    "  else { a = clamp((1.0 - d) * v_edge, 0.0, 1.0); }\n"
    "  a *= v_col.a;\n"
    "  o_col = vec4(v_col.rgb * a, a);\n"
    "}\n";

SpriteBatch *batch_create(void) {
    SpriteBatch *b = calloc(1, sizeof *b);
    if (!b) {
        return NULL;
    }
    b->prog = gl_program(VS, FS);
    if (!b->prog) {
        free(b);
        return NULL;
    }
    glGenVertexArrays(1, &b->vao);
    glGenBuffers(1, &b->vbo);
    glBindVertexArray(b->vao);
    glBindBuffer(GL_ARRAY_BUFFER, b->vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void *)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vert), (void *)(4 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vert), (void *)(8 * sizeof(float)));
    glBindVertexArray(0);
    b->px_to_clip_x = b->px_to_clip_y = 0.002f;
    return b;
}

void batch_destroy(SpriteBatch *b) {
    if (!b) {
        return;
    }
    glDeleteBuffers(1, &b->vbo);
    glDeleteVertexArrays(1, &b->vao);
    glDeleteProgram(b->prog);
    free(b->verts);
    free(b);
}

void batch_set_viewport(SpriteBatch *b, int w_px, int h_px) {
    b->px_to_clip_x = 2.0f / (float)(w_px > 0 ? w_px : 1);
    b->px_to_clip_y = 2.0f / (float)(h_px > 0 ? h_px : 1);
}

void batch_begin(SpriteBatch *b, const float view[4], EpiBlend blend) {
    for (int i = 0; i < 4; ++i) {
        b->view[i] = view[i];
    }
    b->blend = blend;
    b->count = 0;
}

static Vert *reserve(SpriteBatch *b, int n) {
    if (b->count + n > b->cap) {
        int cap = b->cap ? b->cap : 4096;
        while (cap < b->count + n) {
            cap *= 2;
        }
        Vert *nv = realloc(b->verts, (size_t)cap * sizeof(Vert));
        if (!nv) {
            return NULL;
        }
        b->verts = nv;
        b->cap = cap;
    }
    Vert *v = b->verts + b->count;
    b->count += n;
    return v;
}

static void to_clip(const SpriteBatch *b, EpiVec2 p, float *x, float *y) {
    *x = p.x * b->view[0] + b->view[2];
    *y = p.y * b->view[1] + b->view[3];
}

static void quad(SpriteBatch *b, const float cx[4], const float cy[4], const float u[4], const float v[4],
                 const float rgba[4], float edge) {
    Vert *q = reserve(b, 6);
    if (!q) {
        return;
    }
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; ++i) {
        const int k = order[i];
        q[i] = (Vert){cx[k], cy[k], u[k], v[k], rgba[0], rgba[1], rgba[2], rgba[3], edge};
    }
}

void batch_line(SpriteBatch *b, EpiVec2 a, EpiVec2 c, float width_px, const float rgba[4]) {
    float ax, ay, bx, by;
    to_clip(b, a, &ax, &ay);
    to_clip(b, c, &bx, &by);
    /* Direction in pixel space so thickness is uniform regardless of aspect. */
    const float dx = (bx - ax) / b->px_to_clip_x, dy = (by - ay) / b->px_to_clip_y;
    const float len = sqrtf(dx * dx + dy * dy);
    const float half = 0.5f * width_px + 1.0f; /* +1 px for the AA fringe */
    float nx = 0.0f, ny = 1.0f, tx = 1.0f, ty = 0.0f;
    if (len > 1e-6f) {
        tx = dx / len, ty = dy / len;
        nx = -ty, ny = tx;
    }
    /* Extend the ends by the fringe so consecutive segments join without gaps. */
    const float ex = tx * 0.5f * width_px * b->px_to_clip_x, ey = ty * 0.5f * width_px * b->px_to_clip_y;
    const float ox = nx * half * b->px_to_clip_x, oy = ny * half * b->px_to_clip_y;
    const float cx[4] = {ax - ex + ox, bx + ex + ox, bx + ex - ox, ax - ex - ox};
    const float cy[4] = {ay - ey + oy, by + ey + oy, by + ey - oy, ay - ey - oy};
    const float u[4] = {0, 0, 0, 0};
    const float v[4] = {1, 1, -1, -1};
    quad(b, cx, cy, u, v, rgba, half);
}

void batch_ring(SpriteBatch *b, EpiVec2 centre, float radius, float width_px, const float rgba[4]) {
    const float r_px = radius * fabsf(b->view[0]) / b->px_to_clip_x;
    if (r_px < 1.5f) {
        return;
    }
    int segs = (int)(r_px * 0.5f);
    segs = segs < 12 ? 12 : (segs > 96 ? 96 : segs);
    EpiVec2 prev = {centre.x + radius, centre.y};
    for (int i = 1; i <= segs; ++i) {
        const float a = 6.2831853f * (float)i / (float)segs;
        const EpiVec2 p = {centre.x + radius * cosf(a), centre.y + radius * sinf(a)};
        batch_line(b, prev, p, width_px, rgba);
        prev = p;
    }
}

void batch_sprite(SpriteBatch *b, EpiVec2 p, float size_px, const float rgba[4]) {
    float x, y;
    to_clip(b, p, &x, &y);
    const float hx = 0.5f * size_px * b->px_to_clip_x, hy = 0.5f * size_px * b->px_to_clip_y;
    const float cx[4] = {x - hx, x + hx, x + hx, x - hx};
    const float cy[4] = {y - hy, y - hy, y + hy, y + hy};
    const float u[4] = {-1, 1, 1, -1};
    const float v[4] = {-1, -1, 1, 1};
    quad(b, cx, cy, u, v, rgba, -1.0f);
}

void batch_end(SpriteBatch *b) {
    if (b->count == 0) {
        return;
    }
    glEnable(GL_BLEND);
    glBlendEquation(b->blend == EPI_BLEND_MAX ? GL_MAX : GL_FUNC_ADD);
    if (b->blend == EPI_BLEND_ADD || b->blend == EPI_BLEND_MAX) {
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
    } else {
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    glUseProgram(b->prog);
    glBindVertexArray(b->vao);
    glBindBuffer(GL_ARRAY_BUFFER, b->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)b->count * sizeof(Vert)), b->verts, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, b->count);
    glBindVertexArray(0);
    glBlendEquation(GL_FUNC_ADD);
    b->count = 0;
}
