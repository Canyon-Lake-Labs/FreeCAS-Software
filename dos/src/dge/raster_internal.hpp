// Internal to the software backend: screen-space triangles and the edge-function rasterizer.
#pragma once
#include <vector>

#include "render3d.hpp"

namespace dge {
namespace sw {

// A projected vertex: screen position (pixels, y down), NDC depth, 1/w and world-space attributes.
struct PV {
    float x = 0, y = 0, z = 0, iw = 1;
    Vec3 world, n;
    Vec2 uv;
};

// Ready-to-raster triangle with positive (y-down) signed area.
struct Tri {
    PV v[3];
    float area = 0;
    const Material* m = nullptr;
    bool back = false;  // a back face drawn because the material is double-sided (or culling is off)
};

// Transform every visible node through `vp`, reject triangles outside the frustum, clip against
// the near plane (homogeneous Sutherland-Hodgman) and map to a W x H viewport.
// Front faces are counter-clockwise in world space; with `cull` set, back faces of
// single-sided materials are dropped. `st` may be null (shadow pass).
void build_tris(const Scene& s, const Mat4& vp, int W, int H, bool cull, std::vector<Tri>& out, FrameStats* st);

// Rasterize rows [y0, y1) of a triangle. Pixel centres sit at +0.5; shared edges follow the
// top-left rule so each pixel is covered exactly once. Calls frag(x, y, z, l0, l1, l2) with
// screen-space barycentrics; perspective correction is the caller's job (it has the 1/w values).
template <class F>
void raster(const Tri& t, int W, int y0, int y1, F&& frag) {
    const PV &a = t.v[0], &b = t.v[1], &c = t.v[2];
    float minx = std::min({a.x, b.x, c.x}), maxx = std::max({a.x, b.x, c.x});
    float miny = std::min({a.y, b.y, c.y}), maxy = std::max({a.y, b.y, c.y});
    int X0 = std::max(0, int(std::floor(minx))), X1 = std::min(W - 1, int(std::ceil(maxx)));
    int Y0 = std::max(y0, int(std::floor(miny))), Y1 = std::min(y1 - 1, int(std::ceil(maxy)));
    if (X0 > X1 || Y0 > Y1) return;
    auto E = [](const PV& p, const PV& q, float x, float y) { return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x); };
    auto TL = [](const PV& p, const PV& q) { float dx = q.x - p.x, dy = q.y - p.y; return dy < 0 || (dy == 0 && dx > 0); };
    const bool t0 = TL(b, c), t1 = TL(c, a), t2 = TL(a, b);
    const float sx0 = -(c.y - b.y), sx1 = -(a.y - c.y), sx2 = -(b.y - a.y);
    const float inv = 1.0f / t.area;
    for (int y = Y0; y <= Y1; y++) {
        float px = X0 + 0.5f, py = y + 0.5f;
        float w0 = E(b, c, px, py), w1 = E(c, a, px, py), w2 = E(a, b, px, py);
        for (int x = X0; x <= X1; x++, w0 += sx0, w1 += sx1, w2 += sx2) {
            if (!(w0 > 0 || (w0 == 0 && t0))) continue;
            if (!(w1 > 0 || (w1 == 0 && t1))) continue;
            if (!(w2 > 0 || (w2 == 0 && t2))) continue;
            float l0 = w0 * inv, l1 = w1 * inv, l2 = w2 * inv;
            frag(x, y, l0 * a.z + l1 * b.z + l2 * c.z, l0, l1, l2);
        }
    }
}

}  // namespace sw
}  // namespace dge
