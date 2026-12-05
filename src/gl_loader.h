// Minimal OpenGL 3.3 core loader (only what this program uses),
// so no GLEW/GLAD installation is needed.
#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#ifdef _WIN32
#define GLCALL __stdcall
#else
#define GLCALL
#endif

using GLenum = unsigned int;  using GLuint = unsigned int;
using GLint = int;            using GLsizei = int;
using GLfloat = float;        using GLchar = char;
using GLboolean = unsigned char; using GLbitfield = unsigned int;
using GLsizeiptr = std::ptrdiff_t;

enum : GLenum {
    GL_FALSE = 0, GL_POINTS = 0x0000, GL_LINE_STRIP = 0x0003,
    GL_TRIANGLE_STRIP = 0x0005, GL_FRONT_AND_BACK = 0x0408,
    GL_TEXTURE_2D = 0x0DE1, GL_UNSIGNED_BYTE = 0x1401, GL_FLOAT = 0x1406,
    GL_RGBA = 0x1908, GL_LINE = 0x1B01, GL_FILL = 0x1B02,
    GL_LINEAR = 0x2601, GL_LINEAR_MIPMAP_LINEAR = 0x2703,
    GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_MIN_FILTER = 0x2801,
    GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803,
    GL_REPEAT = 0x2901, GL_CLAMP_TO_EDGE = 0x812F, GL_RGBA8 = 0x8058,
    GL_COLOR_BUFFER_BIT = 0x4000, GL_ARRAY_BUFFER = 0x8892,
    GL_STATIC_DRAW = 0x88E4, GL_FRAGMENT_SHADER = 0x8B30,
    GL_VERTEX_SHADER = 0x8B31, GL_COMPILE_STATUS = 0x8B81,
    GL_LINK_STATUS = 0x8B82, GL_BLEND = 0x0BE2, GL_SRC_ALPHA = 0x0302,
    GL_ONE_MINUS_SRC_ALPHA = 0x0303
};

#define GL_FUNCS(X) \
 X(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) \
 X(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
 X(void, Clear, (GLbitfield)) \
 X(void, Enable, (GLenum)) \
 X(void, BlendFunc, (GLenum, GLenum)) \
 X(void, PointSize, (GLfloat)) \
 X(void, PolygonMode, (GLenum, GLenum)) \
 X(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)) \
 X(void, DrawArrays, (GLenum, GLint, GLsizei)) \
 X(void, GenTextures, (GLsizei, GLuint*)) \
 X(void, BindTexture, (GLenum, GLuint)) \
 X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
 X(void, TexParameteri, (GLenum, GLenum, GLint)) \
 X(void, DeleteTextures, (GLsizei, const GLuint*)) \
 X(void, GenerateMipmap, (GLenum)) \
 X(void, GenVertexArrays, (GLsizei, GLuint*)) \
 X(void, BindVertexArray, (GLuint)) \
 X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) \
 X(void, GenBuffers, (GLsizei, GLuint*)) \
 X(void, BindBuffer, (GLenum, GLuint)) \
 X(void, BufferData, (GLenum, GLsizeiptr, const void*, GLenum)) \
 X(void, DeleteBuffers, (GLsizei, const GLuint*)) \
 X(void, EnableVertexAttribArray, (GLuint)) \
 X(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)) \
 X(GLuint, CreateShader, (GLenum)) \
 X(void, ShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*)) \
 X(void, CompileShader, (GLuint)) \
 X(void, GetShaderiv, (GLuint, GLenum, GLint*)) \
 X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) \
 X(void, DeleteShader, (GLuint)) \
 X(GLuint, CreateProgram, ()) \
 X(void, AttachShader, (GLuint, GLuint)) \
 X(void, LinkProgram, (GLuint)) \
 X(void, GetProgramiv, (GLuint, GLenum, GLint*)) \
 X(void, UseProgram, (GLuint)) \
 X(void, DeleteProgram, (GLuint)) \
 X(GLint, GetUniformLocation, (GLuint, const GLchar*)) \
 X(void, Uniform1i, (GLint, GLint)) \
 X(void, Uniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))

#define DECLARE(ret, name, args) inline ret (GLCALL *gl##name) args = nullptr;
GL_FUNCS(DECLARE)
#undef DECLARE

inline void loadGL() {
#define LOAD(ret, name, args) \
    gl##name = reinterpret_cast<ret (GLCALL *) args>(glfwGetProcAddress("gl" #name)); \
    if (!gl##name) throw std::runtime_error(std::string("Missing OpenGL function gl" #name));
    GL_FUNCS(LOAD)
#undef LOAD
}
