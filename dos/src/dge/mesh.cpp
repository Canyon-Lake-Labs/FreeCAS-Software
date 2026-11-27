// Meshes, primitives, camera helpers, perf monitor and backend selection.
#include <thread>

#include "render3d.hpp"

namespace dge {

void Mesh::finalize() {
    if (materials.empty()) materials.push_back(Material());
    if (parts.empty()) parts.push_back({0, uint32_t(idx.size()), 0});
    for (auto& p : parts) p.material = std::clamp(p.material, 0, int(materials.size()) - 1);
}

void Mesh::compute_normals() {
    for (auto& v : verts) v.normal = {0, 0, 0};
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        Vertex &a = verts[idx[i]], &b = verts[idx[i + 1]], &c = verts[idx[i + 2]];
        Vec3 n = (b.pos - a.pos).cross(c.pos - a.pos);  // length = 2 * area, so larger faces weigh more
        a.normal += n; b.normal += n; c.normal += n;
    }
    for (auto& v : verts) v.normal = v.normal.norm();
}

Bounds Mesh::bounds() const {
    Bounds b;
    for (auto& v : verts) b.add(v.pos);
    return b;
}

static void quad(Mesh& m, Vec3 o, Vec3 u, Vec3 v, Vec3 n, float tu = 1, float tv = 1) {
    uint32_t base = uint32_t(m.verts.size());
    m.verts.push_back({o, n, {0, tv}});
    m.verts.push_back({o + u, n, {tu, tv}});
    m.verts.push_back({o + u + v, n, {tu, 0}});
    m.verts.push_back({o + v, n, {0, 0}});
    for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) m.idx.push_back(base + k);
}

Mesh Mesh::cube(float s) {
    Mesh m;
    m.name = "cube";
    float h = s / 2;
    quad(m, {-h, -h, h}, {s, 0, 0}, {0, s, 0}, {0, 0, 1});     // +z
    quad(m, {h, -h, -h}, {-s, 0, 0}, {0, s, 0}, {0, 0, -1});   // -z
    quad(m, {h, -h, h}, {0, 0, -s}, {0, s, 0}, {1, 0, 0});     // +x
    quad(m, {-h, -h, -h}, {0, 0, s}, {0, s, 0}, {-1, 0, 0});   // -x
    quad(m, {-h, h, h}, {s, 0, 0}, {0, 0, -s}, {0, 1, 0});     // +y
    quad(m, {-h, -h, -h}, {s, 0, 0}, {0, 0, s}, {0, -1, 0});   // -y
    m.finalize();
    return m;
}

Mesh Mesh::sphere(float r, int seg, int rings) {
    Mesh m;
    m.name = "sphere";
    for (int j = 0; j <= rings; j++) {
        float t = float(j) / rings, th = t * PI;
        for (int i = 0; i <= seg; i++) {
            float u = float(i) / seg, ph = u * 2 * PI;
            Vec3 n{std::sin(th) * std::cos(ph), std::cos(th), -std::sin(th) * std::sin(ph)};
            m.verts.push_back({n * r, n, {u, t}});
        }
    }
    for (int j = 0; j < rings; j++)
        for (int i = 0; i < seg; i++) {
            uint32_t a = uint32_t(j * (seg + 1) + i), b = a + 1, c = a + uint32_t(seg + 1), d = c + 1;
            if (j > 0) { m.idx.push_back(a); m.idx.push_back(c); m.idx.push_back(b); }
            if (j < rings - 1) { m.idx.push_back(b); m.idx.push_back(c); m.idx.push_back(d); }
        }
    m.finalize();
    return m;
}

Mesh Mesh::plane(float s, int tiles) {
    Mesh m;
    m.name = "plane";
    float h = s / 2;
    quad(m, {-h, 0, h}, {s, 0, 0}, {0, 0, -s}, {0, 1, 0}, float(tiles), float(tiles));
    m.finalize();
    return m;
}

Mesh Mesh::torus(float R, float r, int seg, int sides) {
    Mesh m;
    m.name = "torus";
    for (int j = 0; j <= seg; j++) {
        float u = float(j) / seg, a = u * 2 * PI;
        Vec3 c{std::cos(a) * R, 0, std::sin(a) * R};
        for (int i = 0; i <= sides; i++) {
            float v = float(i) / sides, b = v * 2 * PI;
            Vec3 n{std::cos(a) * std::cos(b), std::sin(b), std::sin(a) * std::cos(b)};
            m.verts.push_back({c + n * r, n, {u, v}});
        }
    }
    for (int j = 0; j < seg; j++)
        for (int i = 0; i < sides; i++) {
            uint32_t a = uint32_t(j * (sides + 1) + i), b = a + uint32_t(sides + 1);
            for (uint32_t k : {a, a + 1, b, b, a + 1, b + 1}) m.idx.push_back(k);
        }
    m.finalize();
    return m;
}

Mat4 Camera::proj(float aspect) const {
    if (!orthographic) return Mat4::perspective(fovy, aspect, znear, zfar);
    float hh = ortho_h / 2, hw = hh * aspect;
    return Mat4::ortho(-hw, hw, -hh, hh, znear, zfar);
}

void Camera::orbit(float yaw, float pitch, float dist) {
    pitch = std::clamp(pitch, -1.5f, 1.5f);
    pos = target + Vec3{std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)} * dist;
}

void Camera::frame(const Bounds& b) {
    if (!b.valid()) return;
    target = b.center();
    float r = std::max(b.radius(), 0.01f);
    float dist = r / std::sin(fovy / 2) * 1.1f;
    Vec3 d = (pos - target).norm();
    if (d.len() < 0.5f) d = {0, 0.3f, 1};
    pos = target + d.norm() * dist;
    znear = std::max(0.001f, dist - r * 2) * 0.5f;
    zfar = dist + r * 4;
    ortho_h = r * 2.2f;
}

Bounds Scene::bounds() const {
    Bounds b;
    for (auto& n : nodes) {
        if (!n.visible || !n.mesh) continue;
        Bounds mb = n.mesh->bounds();
        if (!mb.valid()) continue;
        for (int k = 0; k < 8; k++)
            b.add(n.transform.point({k & 1 ? mb.hi.x : mb.lo.x, k & 2 ? mb.hi.y : mb.lo.y, k & 4 ? mb.hi.z : mb.lo.z}));
    }
    return b;
}

std::string SoftwareBackend::description() const {
    unsigned n = std::thread::hardware_concurrency();
    return "CPU rasterizer: perspective-correct, z-buffered, Blinn-Phong per pixel, PCF shadow maps; "
           "up to " + std::to_string(std::min(8u, std::max(1u, n))) + " threads. No GPU acceleration.";
}

std::unique_ptr<RenderBackend> make_backend(std::string* why) {
    // A GPU backend would need an OpenGL/Vulkan context. The X server we run under (Xvfb behind VNC)
    // offers no hardware device, so we never pretend: software is the real and only path.
    if (why) *why = "Software backend selected: no GPU backend is compiled in, and the display (Xvfb/VNC) has no hardware device.";
    return std::make_unique<SoftwareBackend>();
}

void PerfMonitor::frame(double ms) {
    n_++;
    hist_.push_back(float(ms));
    if (hist_.size() > 120) hist_.erase(hist_.begin());
}

double PerfMonitor::avg_ms() const {
    if (hist_.empty()) return 0;
    double s = 0;
    for (float v : hist_) s += v;
    return s / hist_.size();
}

double PerfMonitor::fps() const { double a = avg_ms(); return a > 0 ? 1000.0 / a : 0; }

double PerfMonitor::max_ms() const {
    float m = 0;
    for (float v : hist_) m = std::max(m, v);
    return m;
}

}  // namespace dge
