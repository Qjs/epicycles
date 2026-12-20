#include "render/gl.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#ifdef __EMSCRIPTEN__
bool gl_load(void) {
    return true;
}
#else
#define EPI_GL_DEFINE(type, name) type epi_##name;
EPI_GL_FUNCS(EPI_GL_DEFINE)
#undef EPI_GL_DEFINE

bool gl_load(void) {
#define EPI_GL_LOAD(type, name)                                     \
    epi_##name = (type)SDL_GL_GetProcAddress(#name);                \
    if (!epi_##name) {                                              \
        fprintf(stderr, "GL: missing entry point %s\n", #name);     \
        return false;                                               \
    }
    EPI_GL_FUNCS(EPI_GL_LOAD)
#undef EPI_GL_LOAD
    return true;
}
#endif

static GLuint compile(GLenum type, const char *body) {
    const char *src[2] = {EPI_GLSL_HEADER, body};
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 2, src, NULL);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof log, NULL, log);
        fprintf(stderr, "GL shader compile failed: %s\n", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

GLuint gl_program(const char *vs_body, const char *fs_body) {
    GLuint vs = compile(GL_VERTEX_SHADER, vs_body);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fs_body);
    if (!vs || !fs) {
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(p, sizeof log, NULL, log);
        fprintf(stderr, "GL program link failed: %s\n", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}
