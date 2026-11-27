// DGE 3D: meshes, materials, scene, camera and the render-backend interface.
// The only backend is SoftwareBackend: a CPU rasterizer with C++ "shader" stages
// (vertex transform, per-pixel Blinn-Phong, shadow-map lookup). No GPU is used.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "image.hpp"

namespace dge {

struct Vertex {
    Vec3 pos, normal;
    Vec2 uv;
};

struct Material {
    std::string name = "default";
    Vec3 kd{0.8f, 0.8f, 0.8f};  // diffuse
    Vec3 ks{0.2f, 0.2f, 0.2f};  // specular
    Vec3 ke{0, 0, 0};           // emissive
    float shininess = 32;
    float opacity = 1;
    bool unlit = false;
    bool double_sided = false;
    std::shared_ptr<Image> texture;  // diffuse map (map_Kd), optional
};

struct SubMesh {
    uint32_t first = 0, count = 0;  // range in Mesh::idx (multiple of 3)
    int material = 0;
};

struct Bounds {
    Vec3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    bool valid() const { return lo.x <= hi.x; }
    void add(Vec3 p) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    Vec3 center() const { return (lo + hi) * 0.5f; }
    float radius() const { return (hi - lo).len() * 0.5f; }
};

struct Mesh {
    std::string name;
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    std::vector<SubMesh> parts;       // empty = whole mesh uses materials[0]
    std::vector<Material> materials;  // at least one after finalize()
    void finalize();                  // ensure a material and a part exist
    void compute_normals();           // smooth, area-weighted
    Bounds bounds() const;
    size_t triangles() const { return idx.size() / 3; }

    static Mesh cube(float size = 1);
    static Mesh sphere(float r = 0.5f, int seg = 24, int rings = 16);
    static Mesh plane(float size = 1, int tiles = 1);
    static Mesh torus(float R = 0.5f, float r = 0.18f, int seg = 32, int sides = 16);
};

struct Camera {
    Vec3 pos{0, 1.5f, 4}, target{0, 0, 0}, up{0, 1, 0};
    float fovy = 50 * PI / 180, znear = 0.05f, zfar = 200;
    bool orthographic = false;
    float ortho_h = 4;  // view height in world units when orthographic
    Mat4 view() const { return Mat4::look_at(pos, target, up); }
    Mat4 proj(float aspect) const;
    // Orbit around target: yaw/pitch in radians, distance in world units.
    void orbit(float yaw, float pitch, float dist);
    void frame(const Bounds& b);  // place target/distance to fit bounds
};

struct Light {
    enum class Type { Directional, Point } type = Type::Directional;
    Vec3 dir{-0.4f, -1.0f, -0.6f};  // directional: direction light travels
    Vec3 pos{2, 4, 2};              // point
    Vec3 color{1, 1, 1};
    float intensity = 1;
    float range = 20;  // point light falloff distance
    bool shadows = true;  // directional only
};

struct Node {
    std::string name;
    std::shared_ptr<Mesh> mesh;
    Mat4 transform;
    bool visible = true;
};

struct Scene {
    std::vector<Node> nodes;
    std::vector<Light> lights;
    Vec3 ambient{0.18f, 0.2f, 0.24f};
    Color sky_top{40, 70, 110}, sky_bottom{150, 180, 210};
    bool fog = false;
    float fog_start = 20, fog_end = 80;
    Bounds bounds() const;
};

// Color + depth. Depth stores NDC z in [-1, 1] (smaller is nearer).
struct RenderTarget {
    Image color;
    std::vector<float> depth;
    void resize(int w, int h) { color.resize(w, h); depth.assign(size_t(w) * h, 1.0f); }
    int w() const { return color.w(); }
    int h() const { return color.h(); }
};

struct RenderSettings {
    bool wireframe = false;   // overlay edges
    bool shadows = true;
    bool textures = true;
    bool backface_cull = true;
    bool lighting = true;
    int shadow_map = 1024;
    int supersample = 1;  // 1 or 2 (renders at 2x and area-downsamples)
    int threads = 0;      // 0 = hardware_concurrency, capped at 8
};

struct FrameStats {
    uint64_t tris_in = 0, tris_culled = 0, tris_clipped = 0, tris_drawn = 0;
    uint64_t fragments = 0, shadow_fragments = 0;
    double ms_total = 0, ms_shadow = 0, ms_raster = 0;
    int threads = 1;
};

class RenderBackend {
public:
    virtual ~RenderBackend() = default;
    virtual std::string name() const = 0;
    virtual bool hardware_accelerated() const = 0;
    virtual std::string description() const = 0;
    virtual void render(const Scene& s, const Camera& cam, RenderTarget& rt, const RenderSettings& rs, FrameStats& st) = 0;
};

class SoftwareBackend : public RenderBackend {
public:
    std::string name() const override { return "DGE Software Rasterizer"; }
    bool hardware_accelerated() const override { return false; }
    std::string description() const override;
    void render(const Scene& s, const Camera& cam, RenderTarget& rt, const RenderSettings& rs, FrameStats& st) override;
private:
    std::vector<float> shadow_;
    int shadow_size_ = 0;
    Mat4 shadow_vp_;
};

// Select a backend. Today this always returns SoftwareBackend; `why` explains the choice.
std::unique_ptr<RenderBackend> make_backend(std::string* why = nullptr);

// Rolling frame-time statistics for FPS overlays and the System Info app.
class PerfMonitor {
public:
    void frame(double ms);
    double fps() const;
    double avg_ms() const;
    double max_ms() const;
    const std::vector<float>& history() const { return hist_; }  // oldest first, up to 120
    uint64_t frames() const { return n_; }
private:
    std::vector<float> hist_;
    uint64_t n_ = 0;
};

// Wavefront OBJ (v/vt/vn/f, polygons fan-triangulated, negative indices, o/g/usemtl)
// with MTL (Kd/Ks/Ke/Ns/d/Tr/map_Kd). Textures load through load_image().
bool load_obj(const std::string& path, Mesh& out, std::string* err = nullptr);

}  // namespace dge
