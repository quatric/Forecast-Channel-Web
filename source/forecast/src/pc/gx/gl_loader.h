/**
 * Loading the OpenGL 2.0/3.3 entry points on Windows.
 *
 * opengl32.dll exports only OpenGL 1.1. The rasteriser needs the modern core
 * functions (shaders, framebuffer objects, vertex arrays, samplers), which the
 * driver exposes through wglGetProcAddress(). SDL wraps that lookup.
 *
 * PCGXLoadGLFunctions() must be called once the context is current; VIInit()
 * calls it right after SDL_GL_CreateContext(). On other platforms the modern
 * functions are exported by the GL library directly and this is a no-op.
 */

#ifndef PC_GL_LOADER_H
#define PC_GL_LOADER_H

void PCGXLoadGLFunctions();

#endif /* PC_GL_LOADER_H */
