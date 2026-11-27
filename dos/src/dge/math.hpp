// DGE math: vectors, matrices, rects, colors. Pixels are 32-bit premultiplied ARGB (0xAARRGGBB).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dge {

constexpr float PI = 3.14159265358979f;

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(Vec3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3& operator+=(Vec3 o) { x += o.x; y += o.y; z += o.z; return *this; }
    float dot(Vec3 o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 cross(Vec3 o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    float len() const { return std::sqrt(dot(*this)); }
    Vec3 norm() const { float l = len(); return l > 1e-8f ? *this * (1.0f / l) : Vec3{0, 0, 0}; }
};

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    Vec4() = default;
    Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    Vec4(Vec3 v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    Vec3 xyz() const { return {x, y, z}; }
    Vec4 operator+(Vec4 o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    Vec4 operator-(Vec4 o) const { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
    Vec4 operator*(float s) const { return {x * s, y * s, z * s, w * s}; }
};

// Column-major 4x4 matrix, m[col*4+row]; vectors are columns (M * v).
struct Mat4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float& at(int r, int c) { return m[c * 4 + r]; }
    float at(int r, int c) const { return m[c * 4 + r]; }
    Mat4 operator*(const Mat4& b) const {
        Mat4 o;
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++) {
                float s = 0;
                for (int k = 0; k < 4; k++) s += at(r, k) * b.at(k, c);
                o.at(r, c) = s;
            }
        return o;
    }
    Vec4 operator*(Vec4 v) const {
        return {at(0, 0) * v.x + at(0, 1) * v.y + at(0, 2) * v.z + at(0, 3) * v.w,
                at(1, 0) * v.x + at(1, 1) * v.y + at(1, 2) * v.z + at(1, 3) * v.w,
                at(2, 0) * v.x + at(2, 1) * v.y + at(2, 2) * v.z + at(2, 3) * v.w,
                at(3, 0) * v.x + at(3, 1) * v.y + at(3, 2) * v.z + at(3, 3) * v.w};
    }
    Vec3 point(Vec3 p) const { return (*this * Vec4(p, 1)).xyz(); }
    Vec3 dir(Vec3 d) const { return (*this * Vec4(d, 0)).xyz(); }
    static Mat4 translate(Vec3 t) { Mat4 o; o.at(0, 3) = t.x; o.at(1, 3) = t.y; o.at(2, 3) = t.z; return o; }
    static Mat4 scale(Vec3 s) { Mat4 o; o.at(0, 0) = s.x; o.at(1, 1) = s.y; o.at(2, 2) = s.z; return o; }
    static Mat4 rotate_y(float a) { Mat4 o; float c = std::cos(a), s = std::sin(a); o.at(0, 0) = c; o.at(0, 2) = s; o.at(2, 0) = -s; o.at(2, 2) = c; return o; }
    static Mat4 rotate_x(float a) { Mat4 o; float c = std::cos(a), s = std::sin(a); o.at(1, 1) = c; o.at(1, 2) = -s; o.at(2, 1) = s; o.at(2, 2) = c; return o; }
    static Mat4 rotate_z(float a) { Mat4 o; float c = std::cos(a), s = std::sin(a); o.at(0, 0) = c; o.at(0, 1) = -s; o.at(1, 0) = s; o.at(1, 1) = c; return o; }
    // Right-handed perspective, depth mapped to NDC z in [-1, 1].
    static Mat4 perspective(float fovy, float aspect, float zn, float zf) {
        Mat4 o;
        float f = 1.0f / std::tan(fovy / 2);
        o.at(0, 0) = f / aspect; o.at(1, 1) = f;
        o.at(2, 2) = (zf + zn) / (zn - zf); o.at(2, 3) = 2 * zf * zn / (zn - zf);
        o.at(3, 2) = -1; o.at(3, 3) = 0;
        return o;
    }
    static Mat4 ortho(float l, float r, float b, float t, float zn, float zf) {
        Mat4 o;
        o.at(0, 0) = 2 / (r - l); o.at(1, 1) = 2 / (t - b); o.at(2, 2) = -2 / (zf - zn);
        o.at(0, 3) = -(r + l) / (r - l); o.at(1, 3) = -(t + b) / (t - b); o.at(2, 3) = -(zf + zn) / (zf - zn);
        return o;
    }
    static Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up) {
        Vec3 f = (target - eye).norm(), s = f.cross(up).norm(), u = s.cross(f);
        Mat4 o;
        o.at(0, 0) = s.x; o.at(0, 1) = s.y; o.at(0, 2) = s.z;
        o.at(1, 0) = u.x; o.at(1, 1) = u.y; o.at(1, 2) = u.z;
        o.at(2, 0) = -f.x; o.at(2, 1) = -f.y; o.at(2, 2) = -f.z;
        o.at(0, 3) = -s.dot(eye); o.at(1, 3) = -u.dot(eye); o.at(2, 3) = f.dot(eye);
        return o;
    }
    // Inverse-transpose of the upper 3x3 for normals (assumes invertible).
    Mat4 normal_matrix() const;
};

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    Rect() = default;
    Rect(int x_, int y_, int w_, int h_) : x(x_), y(y_), w(w_), h(h_) {}
    int r() const { return x + w; }
    int b() const { return y + h; }
    bool empty() const { return w <= 0 || h <= 0; }
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    Rect intersect(const Rect& o) const {
        int nx = std::max(x, o.x), ny = std::max(y, o.y);
        int nr = std::min(r(), o.r()), nb = std::min(b(), o.b());
        return {nx, ny, std::max(0, nr - nx), std::max(0, nb - ny)};
    }
    Rect unite(const Rect& o) const {
        if (empty()) return o;
        if (o.empty()) return *this;
        int nx = std::min(x, o.x), ny = std::min(y, o.y);
        return {nx, ny, std::max(r(), o.r()) - nx, std::max(b(), o.b()) - ny};
    }
    Rect inset(int d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
    Rect offset(int dx, int dy) const { return {x + dx, y + dy, w, h}; }
    bool operator==(const Rect& o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
    bool operator!=(const Rect& o) const { return !(*this == o); }
};

// ---- Color --------------------------------------------------------------------------------
// Straight (non-premultiplied) RGBA used at API level; converted to premultiplied pixels.
struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 255;
    constexpr Color() = default;
    constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}
    static constexpr Color hex(uint32_t rgb, uint8_t a = 255) { return Color(uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb), a); }
    Color with_alpha(uint8_t na) const { return {r, g, b, na}; }
    Color alpha_mul(float f) const { return {r, g, b, uint8_t(std::clamp(a * f, 0.0f, 255.0f))}; }
    uint32_t premul() const {
        uint32_t A = a;
        return (A << 24) | (((r * A + 127) / 255) << 16) | (((g * A + 127) / 255) << 8) | ((b * A + 127) / 255);
    }
    static Color lerp(Color x, Color y, float t) {
        auto L = [t](uint8_t p, uint8_t q) { return uint8_t(std::clamp(p + (q - p) * t + 0.5f, 0.0f, 255.0f)); };
        return {L(x.r, y.r), L(x.g, y.g), L(x.b, y.b), L(x.a, y.a)};
    }
    Color lighten(float f) const { return lerp(*this, Color(255, 255, 255, a), f); }
    Color darken(float f) const { return lerp(*this, Color(0, 0, 0, a), f); }
    float luma() const { return (0.2126f * r + 0.7152f * g + 0.0722f * b) / 255.0f; }
    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
};

// Premultiplied source-over: dst = src + dst*(1-srcA).
inline uint32_t blend_over(uint32_t dst, uint32_t src) {
    uint32_t sa = src >> 24;
    if (sa == 255) return src;
    if (sa == 0) return dst;
    uint32_t ia = 255 - sa;
    uint32_t rb = ((dst & 0x00FF00FF) * ia + 0x00800080) >> 8 & 0x00FF00FF;
    uint32_t ag = ((dst >> 8) & 0x00FF00FF) * ia + 0x00800080;
    ag = ag & 0xFF00FF00;
    return src + (rb | ag);
}
// Scale a premultiplied pixel by coverage/alpha 0..255.
inline uint32_t scale_px(uint32_t p, uint32_t k) {
    if (k >= 255) return p;
    uint32_t rb = ((p & 0x00FF00FF) * k + 0x00800080) >> 8 & 0x00FF00FF;
    uint32_t ag = (((p >> 8) & 0x00FF00FF) * k + 0x00800080) & 0xFF00FF00;
    return rb | ag;
}
inline uint32_t lerp_px(uint32_t a, uint32_t b, uint32_t t) { return scale_px(a, 255 - t) + scale_px(b, t); }
inline Color unpremul(uint32_t p) {
    uint32_t a = p >> 24;
    if (a == 0) return {0, 0, 0, 0};
    auto U = [a](uint32_t c) { return uint8_t(std::min<uint32_t>(255, (c * 255 + a / 2) / a)); };
    return {U((p >> 16) & 255), U((p >> 8) & 255), U(p & 255), uint8_t(a)};
}

}  // namespace dge
