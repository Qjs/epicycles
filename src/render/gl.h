#ifndef EPI_RENDER_GL_H
#define EPI_RENDER_GL_H

#include <stdbool.h>

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#define EPI_GLSL_HEADER "#version 300 es\nprecision highp float;\n"
#else
#include <SDL3/SDL_opengl.h>
#define EPI_GLSL_HEADER "#version 330 core\n"

/* GL > 1.1 entry points, loaded at runtime through SDL_GL_GetProcAddress (Trebuchet pattern).
 * GL 1.1 functions (glClear, glViewport, glDrawArrays, glTexImage2D, ...) come from libGL. */
#define EPI_GL_FUNCS(X)                                                \
    X(PFNGLCREATESHADERPROC, glCreateShader)                           \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                           \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                         \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                             \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                   \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                           \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                         \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                           \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                             \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                           \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                 \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                         \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                               \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)               \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                                 \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                                 \
    X(PFNGLUNIFORM2FPROC, glUniform2f)                                 \
    X(PFNGLUNIFORM4FPROC, glUniform4f)                                 \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                     \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                     \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)               \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                               \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                               \
    X(PFNGLBUFFERDATAPROC, glBufferData)                               \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                         \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)     \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)             \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                         \
    X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate)                 \
    X(PFNGLBLENDEQUATIONPROC, glBlendEquation)                         \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                     \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                     \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)           \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)       \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)

#define EPI_GL_DECLARE(type, name) extern type epi_##name;
EPI_GL_FUNCS(EPI_GL_DECLARE)
#undef EPI_GL_DECLARE

#define glCreateShader epi_glCreateShader
#define glShaderSource epi_glShaderSource
#define glCompileShader epi_glCompileShader
#define glGetShaderiv epi_glGetShaderiv
#define glGetShaderInfoLog epi_glGetShaderInfoLog
#define glDeleteShader epi_glDeleteShader
#define glCreateProgram epi_glCreateProgram
#define glAttachShader epi_glAttachShader
#define glLinkProgram epi_glLinkProgram
#define glGetProgramiv epi_glGetProgramiv
#define glGetProgramInfoLog epi_glGetProgramInfoLog
#define glDeleteProgram epi_glDeleteProgram
#define glUseProgram epi_glUseProgram
#define glGetUniformLocation epi_glGetUniformLocation
#define glUniform1i epi_glUniform1i
#define glUniform1f epi_glUniform1f
#define glUniform2f epi_glUniform2f
#define glUniform4f epi_glUniform4f
#define glGenVertexArrays epi_glGenVertexArrays
#define glBindVertexArray epi_glBindVertexArray
#define glDeleteVertexArrays epi_glDeleteVertexArrays
#define glGenBuffers epi_glGenBuffers
#define glBindBuffer epi_glBindBuffer
#define glBufferData epi_glBufferData
#define glDeleteBuffers epi_glDeleteBuffers
#define glEnableVertexAttribArray epi_glEnableVertexAttribArray
#define glVertexAttribPointer epi_glVertexAttribPointer
#define glActiveTexture epi_glActiveTexture
#define glBlendFuncSeparate epi_glBlendFuncSeparate
#define glBlendEquation epi_glBlendEquation
#define glGenFramebuffers epi_glGenFramebuffers
#define glBindFramebuffer epi_glBindFramebuffer
#define glFramebufferTexture2D epi_glFramebufferTexture2D
#define glCheckFramebufferStatus epi_glCheckFramebufferStatus
#define glDeleteFramebuffers epi_glDeleteFramebuffers
#endif

/* Must be called with a current GL context. Returns false if an entry point is missing. */
bool gl_load(void);

/* Compile and link a program from vertex/fragment bodies (EPI_GLSL_HEADER is prepended).
 * Returns 0 on failure (log printed). */
GLuint gl_program(const char *vs_body, const char *fs_body);

#endif
