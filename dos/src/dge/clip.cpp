// Software backend, vertex stage: transform, frustum rejection, near-plane clipping, viewport mapping.
#include "raster_internal.hpp"

namespace dge {
namespace sw {

namespace {

struct CV {
    Vec4 c;  // clip space
    Vec3 world, n;
    Vec2 uv;
};

CV lerp(const CV& a, const CV& b, float t) {
    return {a.c + (b.c - a.c) * t, a.world + (b.world - a.world) * t, a.n + (b.n - a.n) * t, a.uv + (b.uv - a.uv) * t};
}

// Outcode bits for the six planes |x|,|y|,|z| <= w.
int outcode(const Vec4& c) {
    int o = 0;
    if (c.x < -c.w) o |= 1;
    if (c.x > c.w) o |= 2;
    if (c.y < -c.w) o |= 4;
    if (c.y > c.w) o |= 8;
    if (c.z < -c.w) o |= 16;
    if (c.z > c.w) o |= 32;
    return o;
}

PV project(const CV& v, int W, int H) {
    PV p;
    p.iw = 1.0f / v.c.w;
    float nx = v.c.x * p.iw, ny = v.c.y * p.iw;
    p.x = (nx * 0.5f + 0.5f) * W;
    p.y = (1 - (ny * 0.5f + 0.5f)) * H;
    p.z = v.c.z * p.iw;
    p.world = v.world;
    p.n = v.n;
    p.uv = v.uv;
    return p;
}

}  // namespace

void build_tris(const Scene& s, const Mat4& vp, int W, int H, bool cull, std::vector<Tri>& out, FrameStats* st) {
    out.clear();
    for (auto& node : s.nodes) {
        if (!node.visible || !node.mesh) continue;
        const Mesh& mesh = *node.mesh;
        Mat4 mvp = vp * node.transform, nm = node.transform.normal_matrix();
        std::vector<CV> xv(mesh.verts.size());
        for (size_t i = 0; i < mesh.verts.size(); i++) {
            const Vertex& v = mesh.verts[i];
            xv[i] = {mvp * Vec4(v.pos, 1), node.transform.point(v.pos), nm.dir(v.normal), v.uv};
        }
        static const Material fallback;
        for (auto& part : mesh.parts) {
            const Material* mat = mesh.materials.empty() ? &fallback : &mesh.materials[size_t(part.material)];
            uint32_t end = std::min<uint32_t>(part.first + part.count, uint32_t(mesh.idx.size()));
            for (uint32_t i = part.first; i + 2 < end; i += 3) {
                if (st) st->tris_in++;
                const CV* tv[3] = {&xv[mesh.idx[i]], &xv[mesh.idx[i + 1]], &xv[mesh.idx[i + 2]]};
                int o0 = outcode(tv[0]->c), o1 = outcode(tv[1]->c), o2 = outcode(tv[2]->c);
                if (o0 & o1 & o2) { if (st) st->tris_culled++; continue; }
                // Near plane z + w >= 0. After clipping every vertex has w > 0 for a perspective
                // projection with znear > 0, so the divide below is safe.
                CV poly[4];
                int n = 0;
                if ((o0 | o1 | o2) & 16) {
                    if (st) st->tris_clipped++;
                    for (int k = 0; k < 3; k++) {
                        const CV &a = *tv[k], &b = *tv[(k + 1) % 3];
                        float da = a.c.z + a.c.w, db = b.c.z + b.c.w;
                        if (da >= 0) poly[n++] = a;
                        if ((da >= 0) != (db >= 0)) poly[n++] = lerp(a, b, da / (da - db));
                    }
                    if (n < 3) { if (st) st->tris_culled++; continue; }
                } else {
                    poly[0] = *tv[0]; poly[1] = *tv[1]; poly[2] = *tv[2];
                    n = 3;
                }
                for (int k = 1; k + 1 < n; k++) {
                    Tri t;
                    t.v[0] = project(poly[0], W, H);
                    t.v[1] = project(poly[k], W, H);
                    t.v[2] = project(poly[k + 1], W, H);
                    t.m = mat;
                    float area = (t.v[1].x - t.v[0].x) * (t.v[2].y - t.v[0].y) - (t.v[2].x - t.v[0].x) * (t.v[1].y - t.v[0].y);
                    if (std::abs(area) < 1e-9f) { if (st) st->tris_culled++; continue; }
                    // Counter-clockwise in world space becomes clockwise on a y-down screen: area < 0 is a front face.
                    if (area > 0) {
                        if (cull && !mat->double_sided) { if (st) st->tris_culled++; continue; }
                        t.back = true;
                    } else {
                        std::swap(t.v[1], t.v[2]);
                        area = -area;
                    }
                    t.area = area;
                    out.push_back(t);
                }
            }
        }
    }
}

}  // namespace sw
}  // namespace dge
