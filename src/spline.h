// Catmull-Rom spline evaluation and ribbon (extruded strip) generation.
// No OpenGL in here: this is pure geometry.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

struct Vec2 { float x, y; };
inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, float s) { return {a.x * s, a.y * s}; }
inline float length(Vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }

struct Vertex { Vec2 pos; Vec2 uv; };
struct Sample { Vec2 pos; Vec2 tangent; };

// Uniform Catmull-Rom: the curve runs from p1 to p2 for t in [0,1].
inline Sample catmullRom(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float t) {
    Vec2 a = p1 * 2.0f;
    Vec2 b = p2 - p0;
    Vec2 c = p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3;
    Vec2 d = p1 * 3.0f - p0 - p2 * 3.0f + p3;
    return {(a + b * t + c * (t * t) + d * (t * t * t)) * 0.5f,   // position
            (b + c * (2.0f * t) + d * (3.0f * t * t)) * 0.5f};    // derivative
}

// Samples the whole spline. It passes through every control point.
// The missing neighbours at both ends are made by mirroring (2*P0 - P1).
inline std::vector<Sample> sampleSpline(const std::vector<Vec2>& p, int segments) {
    std::vector<Sample> out;
    const std::size_t n = p.size();
    if (n < 2 || segments < 1) return out;
    for (std::size_t i = 0; i + 1 < n; ++i) {
        Vec2 p0 = i > 0 ? p[i - 1] : p[0] * 2.0f - p[1];
        Vec2 p3 = i + 2 < n ? p[i + 2] : p[n - 1] * 2.0f - p[n - 2];
        // Skip t=0 after the first span so shared points are not duplicated.
        for (int s = (i == 0 ? 0 : 1); s <= segments; ++s)
            out.push_back(catmullRom(p0, p[i], p[i + 1], p3, float(s) / segments));
    }
    return out;
}

// Offsets each sample by +/- width/2 along its normal.
// Result is ordered left,right,left,right... for GL_TRIANGLE_STRIP.
// u follows arc length so the texture is not stretched; v goes across.
inline std::vector<Vertex> buildRibbon(const std::vector<Sample>& s, float width,
                                       float textureAspect) {
    std::vector<Vertex> out;
    out.reserve(s.size() * 2);
    float dist = 0.0f;
    Vec2 normal{0.0f, 1.0f};
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (i > 0) dist += length(s[i].pos - s[i - 1].pos);
        float len = length(s[i].tangent);
        if (len > 1e-6f)  // keep the previous normal if the tangent vanishes
            normal = {-s[i].tangent.y / len, s[i].tangent.x / len};
        float u = dist / (width * textureAspect);
        Vec2 offset = normal * (width * 0.5f);
        out.push_back({s[i].pos + offset, {u, 1.0f}});
        out.push_back({s[i].pos - offset, {u, 0.0f}});
    }
    return out;
}
