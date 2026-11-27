// Software backend, pixel stages: shadow map, per-pixel Blinn-Phong "CPU shaders", wireframe, supersampling.
#include <atomic>
#include <chrono>
#include <thread>

#include "raster_internal.hpp"

namespace dge {

using namespace sw;

namespace {

double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

// Split rows [0, H) into horizontal bands, one per thread. Bands never overlap, so no locking.
template <class F>
void parallel_bands(int H, int n, F&& f) {
    if (n <= 1 || H < 64) { f(0, H, 0); return; }
    std::vector<std::thread> th;
    int step = (H + n - 1) / n;
    for (int i = 0; i < n; i++) {
        int y0 = i * step, y1 = std::min(H, y0 + step);
        if (y0 >= y1) break;
        th.emplace_back([&f, y0, y1, i] { f(y0, y1, i); });
    }
    for (auto& t : th) t.join();
}

Vec3 straight(uint32_t p) {
    float a = float(p >> 24);
    if (a <= 0) return {0, 0, 0};
    return {float((p >> 16) & 255) / a, float((p >> 8) & 255) / a, float(p & 255) / a};
}

uint32_t pack(Vec3 c, float alpha) {
    auto Q = [alpha](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * alpha * 255 + 0.5f); };
    uint32_t A = uint32_t(std::clamp(alpha, 0.0f, 1.0f) * 255 + 0.5f);
    return (A << 24) | (Q(c.x) << 16) | (Q(c.y) << 8) | Q(c.z);
}

Vec3 to_vec(Color c) { return {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f}; }

}  // namespace

void SoftwareBackend::render(const Scene& s, const Camera& cam, RenderTarget& rt, const RenderSettings& rs, FrameStats& st) {
    const double t_start = now_ms();
    st = FrameStats();
    const int W = rt.w(), H = rt.h();
    if (W <= 0 || H <= 0) return;

    if (rs.supersample >= 2) {
        // Render at 2x and area-average down: simple, exact 4-sample ordered-grid AA.
        RenderTarget hi;
        hi.resize(W * 2, H * 2);
        RenderSettings r1 = rs;
        r1.supersample = 1;
        render(s, cam, hi, r1, st);
        rt.color = hi.color.scaled(W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const float* d = &hi.depth[size_t(2 * y) * (2 * W) + 2 * x];
                rt.depth[size_t(y) * W + x] = std::min({d[0], d[1], d[2 * W], d[2 * W + 1]});
            }
        st.ms_total = now_ms() - t_start;
        return;
    }

    unsigned hc = std::thread::hardware_concurrency();
    int nth = rs.threads > 0 ? rs.threads : int(std::min(8u, std::max(1u, hc)));
    st.threads = nth;

    // Clear: vertical sky gradient, depth = far.
    Vec3 top = to_vec(s.sky_top), bot = to_vec(s.sky_bottom);
    for (int y = 0; y < H; y++) {
        uint32_t p = pack(top + (bot - top) * (float(y) / std::max(1, H - 1)), 1);
        std::fill(rt.color.row(y), rt.color.row(y) + W, p);
    }
    std::fill(rt.depth.begin(), rt.depth.end(), 1.0f);

    // ---- Shadow pass (first shadow-casting directional light) --------------------------------
    const Light* sl = nullptr;
    if (rs.shadows && rs.lighting)
        for (auto& l : s.lights)
            if (l.type == Light::Type::Directional && l.shadows) { sl = &l; break; }
    std::vector<Tri> tris;
    if (sl) {
        double t0 = now_ms();
        Bounds b = s.bounds();
        Vec3 c = b.valid() ? b.center() : Vec3{0, 0, 0};
        float r = b.valid() ? std::max(b.radius(), 0.01f) : 1.0f;
        Vec3 d = sl->dir.norm();
        if (d.len() < 0.5f) d = {0, -1, 0};
        Vec3 up = std::abs(d.y) > 0.99f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
        shadow_vp_ = Mat4::ortho(-r, r, -r, r, 0.01f, r * 4) * Mat4::look_at(c - d * (r * 2), c, up);
        shadow_size_ = std::clamp(rs.shadow_map, 64, 4096);
        const int S = shadow_size_;
        shadow_.assign(size_t(S) * S, 1.0f);
        build_tris(s, shadow_vp_, S, S, false, tris, nullptr);
        std::atomic<uint64_t> frags{0};
        parallel_bands(S, nth, [&](int y0, int y1, int) {
            uint64_t n = 0;
            for (auto& t : tris)
                raster(t, S, y0, y1, [&](int x, int y, float z, float, float, float) {
                    float& dz = shadow_[size_t(y) * S + x];
                    if (z < dz) dz = z;
                    n++;
                });
            frags += n;
        });
        st.shadow_fragments = frags;
        st.ms_shadow = now_ms() - t0;
    }
    const int S = shadow_size_;
    auto shadow_at = [&](Vec3 world, float ndl) {
        Vec4 p = shadow_vp_ * Vec4(world, 1);
        float u = (p.x * 0.5f + 0.5f) * S, v = (1 - (p.y * 0.5f + 0.5f)) * S;
        float bias = 0.002f + 0.008f * (1 - ndl);
        int ix = int(u), iy = int(v), lit = 0, n = 0;
        for (int dy = -1; dy <= 1; dy++)  // 3x3 percentage-closer filter
            for (int dx = -1; dx <= 1; dx++) {
                int x = ix + dx, y = iy + dy;
                n++;
                if (x < 0 || y < 0 || x >= S || y >= S || p.z - bias <= shadow_[size_t(y) * S + x]) lit++;
            }
        return float(lit) / n;
    };

    // ---- Main pass ---------------------------------------------------------------------------
    double t1 = now_ms();
    Mat4 vp = cam.proj(float(W) / H) * cam.view();
    build_tris(s, vp, W, H, rs.backface_cull, tris, &st);
    st.tris_drawn = tris.size();
    Vec3 fogc = bot;

    auto shade = [&](const Tri& t, Vec3 world, Vec3 n, Vec2 uv) -> Vec3 {
        const Material& m = *t.m;
        Vec3 base = m.kd;
        if (rs.textures && m.texture && !m.texture->empty()) base = base * straight(m.texture->sample(uv.x, uv.y, true));
        if (m.unlit || !rs.lighting) return base + m.ke;
        Vec3 N = n.norm();
        if (t.back) N = -N;
        Vec3 V = (cam.pos - world).norm();
        Vec3 col = s.ambient * base * (0.75f + 0.25f * N.y);  // hemispheric: sky above, ground below
        for (auto& l : s.lights) {
            Vec3 L;
            float att = l.intensity;
            if (l.type == Light::Type::Directional) {
                L = (-l.dir).norm();
            } else {
                Vec3 d = l.pos - world;
                float dist = d.len();
                L = d.norm();
                float k = std::max(0.0f, 1 - dist / std::max(l.range, 0.001f));
                att *= k * k;
            }
            float ndl = N.dot(L);
            if (ndl <= 0 || att <= 0) continue;
            if (&l == sl) att *= shadow_at(world, ndl);
            Vec3 H = (L + V).norm();
            float spec = std::pow(std::max(0.0f, N.dot(H)), m.shininess);
            col += (base * ndl + m.ks * spec) * l.color * att;
        }
        col += m.ke;
        if (s.fog && s.fog_end > s.fog_start) {
            float f = std::clamp(((cam.pos - world).len() - s.fog_start) / (s.fog_end - s.fog_start), 0.0f, 1.0f);
            col = col + (fogc - col) * f;
        }
        return col;
    };

    std::atomic<uint64_t> frags{0};
    parallel_bands(H, nth, [&](int y0, int y1, int) {
        uint64_t n = 0;
        for (auto& t : tris) {
            const PV &a = t.v[0], &b = t.v[1], &c = t.v[2];
            raster(t, W, y0, y1, [&](int x, int y, float z, float l0, float l1, float l2) {
                size_t i = size_t(y) * W + x;
                if (z > 1 || z >= rt.depth[i]) return;
                float q0 = l0 * a.iw, q1 = l1 * b.iw, q2 = l2 * c.iw, k = 1.0f / (q0 + q1 + q2);
                q0 *= k; q1 *= k; q2 *= k;
                Vec3 world = a.world * q0 + b.world * q1 + c.world * q2;
                Vec3 nrm = a.n * q0 + b.n * q1 + c.n * q2;
                Vec2 uv = a.uv * q0 + b.uv * q1 + c.uv * q2;
                uint32_t px = pack(shade(t, world, nrm, uv), t.m->opacity);
                uint32_t* dst = rt.color.data() + i;
                *dst = t.m->opacity >= 1 ? px : blend_over(*dst, px);  // translucent: unsorted, writes depth
                rt.depth[i] = z;
                n++;
            });
        }
        frags += n;
    });
    st.fragments = frags;

    // ---- Wireframe overlay (depth-tested so hidden edges stay hidden) ------------------------
    if (rs.wireframe) {
        const uint32_t wc = Color(230, 240, 255, 200).premul();
        for (auto& t : tris)
            for (int e = 0; e < 3; e++) {
                const PV &p = t.v[e], &q = t.v[(e + 1) % 3];
                int steps = int(std::max(std::abs(q.x - p.x), std::abs(q.y - p.y))) + 1;
                for (int k = 0; k <= steps; k++) {
                    float f = float(k) / steps;
                    int x = int(p.x + (q.x - p.x) * f), y = int(p.y + (q.y - p.y) * f);
                    if (x < 0 || y < 0 || x >= W || y >= H) continue;
                    size_t i = size_t(y) * W + x;
                    if (p.z + (q.z - p.z) * f <= rt.depth[i] + 0.002f) rt.color.data()[i] = blend_over(rt.color.data()[i], wc);
                }
            }
    }
    st.ms_raster = now_ms() - t1;
    st.ms_total = now_ms() - t_start;
}

}  // namespace dge
