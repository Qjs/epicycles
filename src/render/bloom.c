#include "render/bloom.h"

#include "render/gl.h"

#include <stdlib.h>

typedef struct {
    GLuint fbo, tex;
    int w, h;
} Target;

struct Bloom {
    Target full, half_a, half_b;
    GLuint copy_prog, blur_prog, vao;
    GLint copy_tex, copy_gain, blur_tex, blur_dir;
    int w, h;
};

/* Fullscreen triangle from gl_VertexID; no vertex buffer needed. */
static const char *VS =
    "out vec2 v_uv;\n"
    "void main(){ vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2));\n"
    "  v_uv = p; gl_Position = vec4(p*2.0-1.0, 0.0, 1.0); }\n";

static const char *FS_COPY =
    "in vec2 v_uv; out vec4 o_col; uniform sampler2D u_tex; uniform float u_gain;\n"
    "void main(){ o_col = texture(u_tex, v_uv) * u_gain; }\n";

static const char *FS_BLUR =
    "in vec2 v_uv; out vec4 o_col; uniform sampler2D u_tex; uniform vec2 u_dir;\n"
    "void main(){\n"
    "  const float w0 = 0.2270270270, w1 = 0.3162162162, w2 = 0.0702702703;\n"
    "  vec4 c = texture(u_tex, v_uv) * w0;\n"
    "  c += (texture(u_tex, v_uv + u_dir*1.3846153846) + texture(u_tex, v_uv - u_dir*1.3846153846)) * w1;\n"
    "  c += (texture(u_tex, v_uv + u_dir*3.2307692308) + texture(u_tex, v_uv - u_dir*3.2307692308)) * w2;\n"
    "  o_col = c;\n"
    "}\n";

static void target_free(Target *t) {
    if (t->fbo) glDeleteFramebuffers(1, &t->fbo);
    if (t->tex) glDeleteTextures(1, &t->tex);
    t->fbo = t->tex = 0;
}

static void target_make(Target *t, int w, int h) {
    target_free(t);
    t->w = w > 0 ? w : 1;
    t->h = h > 0 ? h : 1;
    glGenTextures(1, &t->tex);
    glBindTexture(GL_TEXTURE_2D, t->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t->fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->tex, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

Bloom *bloom_create(void) {
    Bloom *b = calloc(1, sizeof *b);
    if (!b) return NULL;
    b->copy_prog = gl_program(VS, FS_COPY);
    b->blur_prog = gl_program(VS, FS_BLUR);
    if (!b->copy_prog || !b->blur_prog) {
        free(b);
        return NULL;
    }
    b->copy_tex = glGetUniformLocation(b->copy_prog, "u_tex");
    b->copy_gain = glGetUniformLocation(b->copy_prog, "u_gain");
    b->blur_tex = glGetUniformLocation(b->blur_prog, "u_tex");
    b->blur_dir = glGetUniformLocation(b->blur_prog, "u_dir");
    glGenVertexArrays(1, &b->vao);
    return b;
}

void bloom_destroy(Bloom *b) {
    if (!b) return;
    target_free(&b->full);
    target_free(&b->half_a);
    target_free(&b->half_b);
    glDeleteProgram(b->copy_prog);
    glDeleteProgram(b->blur_prog);
    glDeleteVertexArrays(1, &b->vao);
    free(b);
}

void bloom_resize(Bloom *b, int w_px, int h_px) {
    if (w_px == b->w && h_px == b->h && b->full.fbo) return;
    b->w = w_px;
    b->h = h_px;
    target_make(&b->full, w_px, h_px);
    target_make(&b->half_a, w_px / 2, h_px / 2);
    target_make(&b->half_b, w_px / 2, h_px / 2);
}

void bloom_begin(Bloom *b) {
    glBindFramebuffer(GL_FRAMEBUFFER, b->full.fbo);
    glViewport(0, 0, b->full.w, b->full.h);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
}

static void draw_copy(Bloom *b, GLuint tex, float gain) {
    glUseProgram(b->copy_prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(b->copy_tex, 0);
    glUniform1f(b->copy_gain, gain);
    glBindVertexArray(b->vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

static void draw_blur(Bloom *b, const Target *src, Target *dst, float dx, float dy) {
    glBindFramebuffer(GL_FRAMEBUFFER, dst->fbo);
    glViewport(0, 0, dst->w, dst->h);
    glDisable(GL_BLEND);
    glUseProgram(b->blur_prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src->tex);
    glUniform1i(b->blur_tex, 0);
    glUniform2f(b->blur_dir, dx, dy);
    glBindVertexArray(b->vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void bloom_composite(Bloom *b, const float bg_rgb[3], float strength) {
    if (strength > 0.0f) {
        /* Downsample (linear filtering), then two blur iterations for a wide, soft halo. */
        glBindFramebuffer(GL_FRAMEBUFFER, b->half_a.fbo);
        glViewport(0, 0, b->half_a.w, b->half_a.h);
        glDisable(GL_BLEND);
        draw_copy(b, b->full.tex, 1.0f);
        for (int i = 0; i < 2; ++i) {
            const float s = (float)(i + 1);
            draw_blur(b, &b->half_a, &b->half_b, s / (float)b->half_a.w, 0.0f);
            draw_blur(b, &b->half_b, &b->half_a, 0.0f, s / (float)b->half_a.h);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, b->w, b->h);
    glClearColor(bg_rgb[0], bg_rgb[1], bg_rgb[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    draw_copy(b, b->full.tex, 1.0f);
    if (strength > 0.0f) {
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
        draw_copy(b, b->half_a.tex, strength);
    }
}
