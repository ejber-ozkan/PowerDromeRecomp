#pragma once
#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <GL/gl.h>
    #ifndef APIENTRY
        #define APIENTRY __stdcall
    #endif
#elif defined(__APPLE__)
    #include <OpenGL/gl3.h>
    #ifndef APIENTRY
        #define APIENTRY
    #endif
#else
    #include <GL/gl.h>
    #ifndef APIENTRY
        #define APIENTRY
    #endif
#endif

// Core OpenGL 3.3 constants not in legacy Windows <GL/gl.h>
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER                   0x8892
#define GL_ELEMENT_ARRAY_BUFFER           0x8893
#define GL_STATIC_DRAW                    0x88E4
#define GL_DYNAMIC_DRAW                   0x88E8
#define GL_FRAGMENT_SHADER                0x8B30
#define GL_VERTEX_SHADER                  0x8B31
#define GL_COMPILE_STATUS                 0x8B81
#define GL_LINK_STATUS                    0x8B82
#define GL_INFO_LOG_LENGTH                0x8B84
#define GL_TEXTURE0                       0x84C0
#define GL_TEXTURE1                       0x84C1
#define GL_TEXTURE2                       0x84C2
#define GL_CLAMP_TO_EDGE                  0x812F
#define GL_FRAMEBUFFER                    0x8D40
#define GL_RENDERBUFFER                   0x8D41
#define GL_COLOR_ATTACHMENT0              0x8CE0
#define GL_DEPTH_ATTACHMENT               0x8D00
#define GL_DEPTH_COMPONENT24              0x81A6
#define GL_FRAMEBUFFER_COMPLETE           0x8CD5
#define GL_RGBA16F                        0x881A
#define GL_SRGB8_ALPHA8                   0x8C43
#define GL_MULTISAMPLE                    0x809D
#endif

#if !defined(GL_VERSION_2_0) && !defined(__APPLE__)
typedef char GLchar;
#endif
#if !defined(GL_VERSION_1_5) && !defined(__APPLE__)
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;
#endif

namespace pdgl {

bool loadGL();

#if !defined(__APPLE__)
#define PDGL_LIST(X) \
    X(void,   GenVertexArrays,          (GLsizei n, GLuint* arrays)) \
    X(void,   DeleteVertexArrays,       (GLsizei n, const GLuint* arrays)) \
    X(void,   BindVertexArray,          (GLuint array)) \
    X(void,   GenBuffers,               (GLsizei n, GLuint* buffers)) \
    X(void,   DeleteBuffers,            (GLsizei n, const GLuint* buffers)) \
    X(void,   BindBuffer,               (GLenum target, GLuint buffer)) \
    X(void,   BufferData,               (GLenum target, GLsizeiptr size, const void* data, GLenum usage)) \
    X(void,   BufferSubData,            (GLenum target, GLintptr offset, GLsizeiptr size, const void* data)) \
    X(void,   EnableVertexAttribArray,  (GLuint index)) \
    X(void,   VertexAttribPointer,      (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer)) \
    X(GLuint, CreateShader,             (GLenum type)) \
    X(void,   DeleteShader,             (GLuint shader)) \
    X(void,   ShaderSource,             (GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length)) \
    X(void,   CompileShader,            (GLuint shader)) \
    X(void,   GetShaderiv,              (GLuint shader, GLenum pname, GLint* params)) \
    X(void,   GetShaderInfoLog,         (GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* infoLog)) \
    X(GLuint, CreateProgram,            (void)) \
    X(void,   DeleteProgram,            (GLuint program)) \
    X(void,   AttachShader,             (GLuint program, GLuint shader)) \
    X(void,   LinkProgram,              (GLuint program)) \
    X(void,   GetProgramiv,             (GLuint program, GLenum pname, GLint* params)) \
    X(void,   GetProgramInfoLog,        (GLuint program, GLsizei bufSize, GLsizei* length, GLchar* infoLog)) \
    X(void,   UseProgram,               (GLuint program)) \
    X(GLint,  GetUniformLocation,       (GLuint program, const GLchar* name)) \
    X(void,   Uniform1i,                (GLint loc, GLint v0)) \
    X(void,   Uniform1f,                (GLint loc, GLfloat v0)) \
    X(void,   Uniform2f,                (GLint loc, GLfloat v0, GLfloat v1)) \
    X(void,   Uniform3f,                (GLint loc, GLfloat v0, GLfloat v1, GLfloat v2)) \
    X(void,   Uniform4f,                (GLint loc, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3)) \
    X(void,   UniformMatrix4fv,         (GLint loc, GLsizei count, GLboolean transpose, const GLfloat* value)) \
    X(void,   ActiveTexture,            (GLenum texture)) \
    X(void,   GenFramebuffers,          (GLsizei n, GLuint* framebuffers)) \
    X(void,   DeleteFramebuffers,       (GLsizei n, const GLuint* framebuffers)) \
    X(void,   BindFramebuffer,          (GLenum target, GLuint framebuffer)) \
    X(void,   FramebufferTexture2D,     (GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level)) \
    X(GLenum, CheckFramebufferStatus,   (GLenum target)) \
    X(void,   GenRenderbuffers,         (GLsizei n, GLuint* renderbuffers)) \
    X(void,   DeleteRenderbuffers,      (GLsizei n, const GLuint* renderbuffers)) \
    X(void,   BindRenderbuffer,         (GLenum target, GLuint renderbuffer)) \
    X(void,   RenderbufferStorage,      (GLenum target, GLenum internalformat, GLsizei width, GLsizei height)) \
    X(void,   FramebufferRenderbuffer,  (GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer))

#define PDGL_DECL(ret, name, args) \
    typedef ret (APIENTRY *PFN_gl##name) args; \
    extern PFN_gl##name pfn_gl##name;
PDGL_LIST(PDGL_DECL)
#undef PDGL_DECL

#define glGenVertexArrays         ::pdgl::pfn_glGenVertexArrays
#define glDeleteVertexArrays      ::pdgl::pfn_glDeleteVertexArrays
#define glBindVertexArray         ::pdgl::pfn_glBindVertexArray
#define glGenBuffers              ::pdgl::pfn_glGenBuffers
#define glDeleteBuffers           ::pdgl::pfn_glDeleteBuffers
#define glBindBuffer              ::pdgl::pfn_glBindBuffer
#define glBufferData              ::pdgl::pfn_glBufferData
#define glBufferSubData           ::pdgl::pfn_glBufferSubData
#define glEnableVertexAttribArray ::pdgl::pfn_glEnableVertexAttribArray
#define glVertexAttribPointer     ::pdgl::pfn_glVertexAttribPointer
#define glCreateShader            ::pdgl::pfn_glCreateShader
#define glDeleteShader            ::pdgl::pfn_glDeleteShader
#define glShaderSource            ::pdgl::pfn_glShaderSource
#define glCompileShader           ::pdgl::pfn_glCompileShader
#define glGetShaderiv             ::pdgl::pfn_glGetShaderiv
#define glGetShaderInfoLog        ::pdgl::pfn_glGetShaderInfoLog
#define glCreateProgram           ::pdgl::pfn_glCreateProgram
#define glDeleteProgram           ::pdgl::pfn_glDeleteProgram
#define glAttachShader            ::pdgl::pfn_glAttachShader
#define glLinkProgram             ::pdgl::pfn_glLinkProgram
#define glGetProgramiv            ::pdgl::pfn_glGetProgramiv
#define glGetProgramInfoLog       ::pdgl::pfn_glGetProgramInfoLog
#define glUseProgram              ::pdgl::pfn_glUseProgram
#define glGetUniformLocation      ::pdgl::pfn_glGetUniformLocation
#define glUniform1i               ::pdgl::pfn_glUniform1i
#define glUniform1f               ::pdgl::pfn_glUniform1f
#define glUniform2f               ::pdgl::pfn_glUniform2f
#define glUniform3f               ::pdgl::pfn_glUniform3f
#define glUniform4f               ::pdgl::pfn_glUniform4f
#define glUniformMatrix4fv        ::pdgl::pfn_glUniformMatrix4fv
#define glActiveTexture           ::pdgl::pfn_glActiveTexture
#define glGenFramebuffers         ::pdgl::pfn_glGenFramebuffers
#define glDeleteFramebuffers      ::pdgl::pfn_glDeleteFramebuffers
#define glBindFramebuffer         ::pdgl::pfn_glBindFramebuffer
#define glFramebufferTexture2D    ::pdgl::pfn_glFramebufferTexture2D
#define glCheckFramebufferStatus  ::pdgl::pfn_glCheckFramebufferStatus
#define glGenRenderbuffers        ::pdgl::pfn_glGenRenderbuffers
#define glDeleteRenderbuffers     ::pdgl::pfn_glDeleteRenderbuffers
#define glBindRenderbuffer        ::pdgl::pfn_glBindRenderbuffer
#define glRenderbufferStorage     ::pdgl::pfn_glRenderbufferStorage
#define glFramebufferRenderbuffer ::pdgl::pfn_glFramebufferRenderbuffer
#endif

} // namespace pdgl
