// Textured geometry extruded along a Catmull-Rom spline (C++17, OpenGL 3.3).
// Usage: SplineExtrude <points.txt> <texture.png|jpg> <width>
//                      [--segments N] [--screenshot out.png] [--wireframe]
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

#include "gl_loader.h"
#include "spline.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace {

struct Settings {
    float width = 0.0f;
    int segments = 20;
    bool texture = true, wireframe = false, line = false, points = true;
    bool dirty = true, save = false;
};

// One "x,y" (or "x y") pair per line. Blank lines and # comments are ignored.
std::vector<Vec2> loadPoints(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open points file: " + path);
    std::vector<Vec2> points;
    std::string text;
    for (int number = 1; std::getline(file, text); ++number) {
        if (number == 1 && text.rfind("\xEF\xBB\xBF", 0) == 0) text.erase(0, 3);
        text = text.substr(0, text.find('#'));
        if (text.find_first_not_of(" \t\r") == std::string::npos) continue;
        for (char& c : text) if (c == ',') c = ' ';
        std::istringstream in(text);
        Vec2 p;
        std::string extra;
        if (!(in >> p.x >> p.y) || (in >> extra))
            throw std::runtime_error("Bad point on line " + std::to_string(number) +
                                     " (expected x,y)");
        // Repeated neighbours would give a zero tangent.
        if (points.empty() || length(p - points.back()) > 1e-6f) points.push_back(p);
    }
    if (points.size() < 2) throw std::runtime_error("Need at least 2 distinct points");
    return points;
}

GLuint loadTexture(const std::string& path, float& aspect) {
    int w, h, channels;
    stbi_set_flip_vertically_on_load(1);  // OpenGL's origin is bottom-left
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &channels, 4);
    if (!data) throw std::runtime_error("Cannot load texture: " + path);
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);         // tile along
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);  // once across
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    aspect = float(w) / float(h);
    return id;
}

GLuint compile(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof log, nullptr, log);
        throw std::runtime_error(std::string("Shader error: ") + log);
    }
    return shader;
}

GLuint createProgram() {
    const char* vs = R"(#version 330 core
layout(location = 0) in vec2 aPos;   // already in clip space
layout(location = 1) in vec2 aUV;
out vec2 uv;
void main() { uv = aUV; gl_Position = vec4(aPos, 0.0, 1.0); })";
    const char* fs = R"(#version 330 core
in vec2 uv;
out vec4 color;
uniform sampler2D tex;
uniform vec4 tint;
uniform int useTexture;
void main() { color = useTexture == 1 ? texture(tex, uv) : tint; })";
    GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    GLuint program = glCreateProgram();
    glAttachShader(program, v);
    glAttachShader(program, f);
    glLinkProgram(program);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) throw std::runtime_error("Shader link failed");
    return program;
}

struct Mesh {
    GLuint vao = 0, vbo = 0;
    GLsizei count = 0;
    void create() {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<const void*>(sizeof(Vec2)));
    }
    void upload(const std::vector<Vertex>& v) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertex), v.data(), GL_STATIC_DRAW);
        count = GLsizei(v.size());
    }
    void draw(GLenum mode) const {
        glBindVertexArray(vao);
        glDrawArrays(mode, 0, count);
    }
    void destroy() {
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    }
};

// Maps world coordinates to clip space: centred, uniform scale, 10% margin.
void fitToWindow(std::vector<Vertex>& a, std::vector<Vertex>& b,
                 std::vector<Vertex>& c, int w, int h) {
    Vec2 lo = a[0].pos, hi = a[0].pos;
    for (auto* list : {&a, &b, &c})
        for (const Vertex& v : *list) {
            lo = {std::min(lo.x, v.pos.x), std::min(lo.y, v.pos.y)};
            hi = {std::max(hi.x, v.pos.x), std::max(hi.y, v.pos.y)};
        }
    Vec2 centre = (lo + hi) * 0.5f, size = hi - lo;
    float scale = 0.9f * std::min(w / std::max(size.x, 1e-6f),
                                  h / std::max(size.y, 1e-6f));  // pixels per unit
    for (auto* list : {&a, &b, &c})
        for (Vertex& v : *list) {
            Vec2 d = (v.pos - centre) * scale;
            v.pos = {2.0f * d.x / w, 2.0f * d.y / h};
        }
}

void saveScreenshot(const std::string& path, int w, int h) {
    std::vector<unsigned char> pixels(std::size_t(w) * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    for (std::size_t i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
    stbi_flip_vertically_on_write(1);
    if (!stbi_write_png(path.c_str(), w, h, 4, pixels.data(), w * 4))
        throw std::runtime_error("Cannot write screenshot: " + path);
    std::cout << "Saved " << path << "\n";
}

void onKey(GLFWwindow* window, int key, int, int action, int) {
    if (action == GLFW_RELEASE) return;
    auto& s = *static_cast<Settings*>(glfwGetWindowUserPointer(window));
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, 1);
    if (key == GLFW_KEY_W) s.wireframe = !s.wireframe;
    if (key == GLFW_KEY_T) s.texture = !s.texture;
    if (key == GLFW_KEY_L) s.line = !s.line;
    if (key == GLFW_KEY_P) s.points = !s.points;
    if (key == GLFW_KEY_S) s.save = true;
    if (key == GLFW_KEY_UP) { s.width *= 1.1f; s.dirty = true; }
    if (key == GLFW_KEY_DOWN) { s.width /= 1.1f; s.dirty = true; }
    if (key == GLFW_KEY_RIGHT) { s.segments = std::min(s.segments + 1, 200); s.dirty = true; }
    if (key == GLFW_KEY_LEFT) { s.segments = std::max(s.segments - 1, 1); s.dirty = true; }
}

void run(int argc, char** argv) {
    if (argc < 4)
        throw std::runtime_error("Usage: SplineExtrude <points.txt> <texture> <width> "
                                 "[--segments N] [--screenshot out.png] [--wireframe]");
    Settings s;
    char* end = nullptr;
    s.width = std::strtof(argv[3], &end);
    if (*end != '\0' || !std::isfinite(s.width) || s.width <= 0.0f)
        throw std::runtime_error("Width must be a positive number");
    std::string shot;
    for (int i = 4; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--wireframe") s.wireframe = s.line = true;
        else if (arg == "--segments" && i + 1 < argc)
            s.segments = std::max(1, std::min(200, std::atoi(argv[++i])));
        else if (arg == "--screenshot" && i + 1 < argc) shot = argv[++i];
        else throw std::runtime_error("Unknown option: " + arg);
    }
    const std::vector<Vec2> control = loadPoints(argv[1]);

    if (!glfwInit()) throw std::runtime_error("GLFW initialisation failed");
    struct Terminate { ~Terminate() { glfwTerminate(); } } terminate;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, 1);  // required on macOS
    glfwWindowHint(GLFW_SAMPLES, 4);                // anti-aliasing
    GLFWwindow* window = glfwCreateWindow(1280, 800, "Catmull-Rom Extrusion", nullptr, nullptr);
    if (!window) throw std::runtime_error("Cannot create an OpenGL 3.3 window");
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glfwSetWindowUserPointer(window, &s);
    glfwSetKeyCallback(window, onKey);
    loadGL();

    float aspect = 1.0f;
    GLuint texture = loadTexture(argv[2], aspect);
    GLuint program = createProgram();
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "tex"), 0);
    const GLint tint = glGetUniformLocation(program, "tint");
    const GLint useTexture = glGetUniformLocation(program, "useTexture");
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    Mesh ribbon, line, points;
    ribbon.create(); line.create(); points.create();
    int lastW = 0, lastH = 0;

    while (!glfwWindowShouldClose(window)) {
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (w == 0 || h == 0) { glfwWaitEvents(); continue; }  // minimised

        if (s.dirty || w != lastW || h != lastH) {  // rebuild only when needed
            auto samples = sampleSpline(control, s.segments);
            auto strip = buildRibbon(samples, s.width, aspect);
            std::vector<Vertex> centre, dots;
            for (const Sample& p : samples) centre.push_back({p.pos, {0, 0}});
            for (Vec2 p : control) dots.push_back({p, {0, 0}});
            fitToWindow(strip, centre, dots, w, h);
            ribbon.upload(strip); line.upload(centre); points.upload(dots);
            s.dirty = false; lastW = w; lastH = h;
        }

        glViewport(0, 0, w, h);
        glClearColor(0.22f, 0.22f, 0.22f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        if (s.texture) {
            glUniform1i(useTexture, 1);
            ribbon.draw(GL_TRIANGLE_STRIP);
        }
        glUniform1i(useTexture, 0);
        if (s.wireframe) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glUniform4f(tint, 0.62f, 0.6f, 0.95f, 1.0f);
            ribbon.draw(GL_TRIANGLE_STRIP);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }
        if (s.line) {
            glUniform4f(tint, 1.0f, 1.0f, 1.0f, 1.0f);
            line.draw(GL_LINE_STRIP);
        }
        if (s.points) {
            glPointSize(8.0f);
            glUniform4f(tint, 1.0f, 0.2f, 0.2f, 1.0f);
            points.draw(GL_POINTS);
        }

        if (!shot.empty()) { saveScreenshot(shot, w, h); break; }
        if (s.save) { saveScreenshot("screenshot.png", w, h); s.save = false; }
        glfwSwapBuffers(window);
        glfwWaitEvents();  // static scene: sleep until input arrives
    }

    ribbon.destroy(); line.destroy(); points.destroy();
    glDeleteTextures(1, &texture);
    glDeleteProgram(program);
}

}  // namespace

int main(int argc, char** argv) {
    try {
        run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
