// See gl_loader.h.

#include "gl_loader.h"

#ifdef _WIN32

#define GL_GLEXT_PROTOTYPES 1
#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h> // WebGL 2 (docs/web_port.md)
#else
#include <SDL3/SDL_opengl.h>
#endif

#include <cstdio>

namespace {

#define PC_GL_FUNC(ret, name, params, args)                                                    \
    static ret(APIENTRY* pc_##name) params;                                                    \
    extern "C" ret APIENTRY name params {                                                      \
        return pc_##name args;                                                                 \
    }

PC_GL_FUNC(void, glActiveTexture, (GLenum texture), (texture))
PC_GL_FUNC(void, glAttachShader, (GLuint program, GLuint shader), (program, shader))
PC_GL_FUNC(void, glBindBuffer, (GLenum target, GLuint buffer), (target, buffer))
PC_GL_FUNC(void, glBindFramebuffer, (GLenum target, GLuint framebuffer), (target, framebuffer))
PC_GL_FUNC(void, glBindRenderbuffer, (GLenum target, GLuint renderbuffer), (target, renderbuffer))
PC_GL_FUNC(void, glBindSampler, (GLuint unit, GLuint sampler), (unit, sampler))
PC_GL_FUNC(void, glBindVertexArray, (GLuint array), (array))
PC_GL_FUNC(void, glBlendEquation, (GLenum mode), (mode))
PC_GL_FUNC(void, glBlitFramebuffer,
           (GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1,
            GLbitfield mask, GLenum filter),
           (srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter))
PC_GL_FUNC(void, glBufferData, (GLenum target, GLsizeiptr size, const void* data, GLenum usage),
           (target, size, data, usage))
PC_GL_FUNC(GLenum, glCheckFramebufferStatus, (GLenum target), (target))
PC_GL_FUNC(void, glCompileShader, (GLuint shader), (shader))
PC_GL_FUNC(GLuint, glCreateProgram, (void), ())
PC_GL_FUNC(GLuint, glCreateShader, (GLenum type), (type))
PC_GL_FUNC(void, glDeleteFramebuffers, (GLsizei n, const GLuint* framebuffers), (n, framebuffers))
PC_GL_FUNC(void, glDeleteProgram, (GLuint program), (program))
PC_GL_FUNC(void, glDeleteRenderbuffers, (GLsizei n, const GLuint* renderbuffers), (n, renderbuffers))
PC_GL_FUNC(void, glDeleteShader, (GLuint shader), (shader))
PC_GL_FUNC(void, glEnableVertexAttribArray, (GLuint index), (index))
PC_GL_FUNC(void, glFramebufferRenderbuffer,
           (GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer),
           (target, attachment, renderbuffertarget, renderbuffer))
PC_GL_FUNC(void, glFramebufferTexture2D,
           (GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level),
           (target, attachment, textarget, texture, level))
PC_GL_FUNC(void, glGenBuffers, (GLsizei n, GLuint* buffers), (n, buffers))
PC_GL_FUNC(void, glGenFramebuffers, (GLsizei n, GLuint* framebuffers), (n, framebuffers))
PC_GL_FUNC(void, glGenRenderbuffers, (GLsizei n, GLuint* renderbuffers), (n, renderbuffers))
PC_GL_FUNC(void, glGenSamplers, (GLsizei count, GLuint* samplers), (count, samplers))
PC_GL_FUNC(void, glGenVertexArrays, (GLsizei n, GLuint* arrays), (n, arrays))
PC_GL_FUNC(void, glGetProgramInfoLog,
           (GLuint program, GLsizei bufSize, GLsizei* length, GLchar* infoLog),
           (program, bufSize, length, infoLog))
PC_GL_FUNC(void, glGetProgramiv, (GLuint program, GLenum pname, GLint* params), (program, pname, params))
PC_GL_FUNC(void, glGetShaderInfoLog, (GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* infoLog),
           (shader, bufSize, length, infoLog))
PC_GL_FUNC(void, glGetShaderiv, (GLuint shader, GLenum pname, GLint* params), (shader, pname, params))
PC_GL_FUNC(GLint, glGetUniformLocation, (GLuint program, const GLchar* name), (program, name))
PC_GL_FUNC(void, glLinkProgram, (GLuint program), (program))
PC_GL_FUNC(void, glRenderbufferStorageMultisample,
           (GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height),
           (target, samples, internalformat, width, height))
PC_GL_FUNC(void, glSamplerParameterf, (GLuint sampler, GLenum pname, GLfloat param), (sampler, pname, param))
PC_GL_FUNC(void, glSamplerParameteri, (GLuint sampler, GLenum pname, GLint param), (sampler, pname, param))
PC_GL_FUNC(void, glShaderSource,
           (GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length),
           (shader, count, string, length))
PC_GL_FUNC(void, glUniform1i, (GLint location, GLint v0), (location, v0))
PC_GL_FUNC(void, glUniform2fv, (GLint location, GLsizei count, const GLfloat* value), (location, count, value))
PC_GL_FUNC(void, glUniform2i, (GLint location, GLint v0, GLint v1), (location, v0, v1))
PC_GL_FUNC(void, glUniform4fv, (GLint location, GLsizei count, const GLfloat* value), (location, count, value))
PC_GL_FUNC(void, glUniform4iv, (GLint location, GLsizei count, const GLint* value), (location, count, value))
PC_GL_FUNC(void, glUseProgram, (GLuint program), (program))
PC_GL_FUNC(void, glVertexAttribPointer,
           (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer),
           (index, size, type, normalized, stride, pointer))

#undef PC_GL_FUNC

} // namespace

void PCGXLoadGLFunctions() {
    int missing = 0;
#define PC_GL_LOAD(name)                                                                       \
    do {                                                                                       \
        pc_##name = reinterpret_cast<decltype(pc_##name)>(SDL_GL_GetProcAddress(#name));       \
        if (pc_##name == nullptr) {                                                            \
            std::fprintf(stderr, "VIInit: OpenGL entry point %s is missing\n", #name);         \
            missing++;                                                                         \
        }                                                                                      \
    } while (0)

    PC_GL_LOAD(glActiveTexture);
    PC_GL_LOAD(glAttachShader);
    PC_GL_LOAD(glBindBuffer);
    PC_GL_LOAD(glBindFramebuffer);
    PC_GL_LOAD(glBindRenderbuffer);
    PC_GL_LOAD(glBindSampler);
    PC_GL_LOAD(glBindVertexArray);
    PC_GL_LOAD(glBlendEquation);
    PC_GL_LOAD(glBlitFramebuffer);
    PC_GL_LOAD(glBufferData);
    PC_GL_LOAD(glCheckFramebufferStatus);
    PC_GL_LOAD(glCompileShader);
    PC_GL_LOAD(glCreateProgram);
    PC_GL_LOAD(glCreateShader);
    PC_GL_LOAD(glDeleteFramebuffers);
    PC_GL_LOAD(glDeleteProgram);
    PC_GL_LOAD(glDeleteRenderbuffers);
    PC_GL_LOAD(glDeleteShader);
    PC_GL_LOAD(glEnableVertexAttribArray);
    PC_GL_LOAD(glFramebufferRenderbuffer);
    PC_GL_LOAD(glFramebufferTexture2D);
    PC_GL_LOAD(glGenBuffers);
    PC_GL_LOAD(glGenFramebuffers);
    PC_GL_LOAD(glGenRenderbuffers);
    PC_GL_LOAD(glGenSamplers);
    PC_GL_LOAD(glGenVertexArrays);
    PC_GL_LOAD(glGetProgramInfoLog);
    PC_GL_LOAD(glGetProgramiv);
    PC_GL_LOAD(glGetShaderInfoLog);
    PC_GL_LOAD(glGetShaderiv);
    PC_GL_LOAD(glGetUniformLocation);
    PC_GL_LOAD(glLinkProgram);
    PC_GL_LOAD(glRenderbufferStorageMultisample);
    PC_GL_LOAD(glSamplerParameterf);
    PC_GL_LOAD(glSamplerParameteri);
    PC_GL_LOAD(glShaderSource);
    PC_GL_LOAD(glUniform1i);
    PC_GL_LOAD(glUniform2fv);
    PC_GL_LOAD(glUniform2i);
    PC_GL_LOAD(glUniform4fv);
    PC_GL_LOAD(glUniform4iv);
    PC_GL_LOAD(glUseProgram);
    PC_GL_LOAD(glVertexAttribPointer);

#undef PC_GL_LOAD
    (void)missing;
}

#else

void PCGXLoadGLFunctions() {}

#endif /* _WIN32 */
