#include <cstdio>
#include <fstream>

#include "t.hpp"
#include "raster_internal.hpp"

using namespace dge;

static sw::PV pv(float x, float y) { sw::PV p; p.x = x; p.y = y; return p; }

static sw::Tri tri(sw::PV a, sw::PV b, sw::PV c) {
    sw::Tri t;
    t.v[0] = a; t.v[1] = b; t.v[2] = c;
    t.area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
    return t;
}

static Scene one_mesh(Mesh m, Vec3 kd = {1, 0, 0}) {
    Scene s;
    m.materials[0].kd = kd;
    s.nodes.push_back({"n", std::make_shared<Mesh>(m), Mat4(), true});
    s.lights.push_back(Light());
    return s;
}

static RenderSettings quick() { RenderSettings r; r.shadows = false; r.threads = 1; return r; }

TEST(dge3d_topleft_rule_covers_each_pixel_once) {
    // Two triangles sharing the diagonal of a 10x10 square.
    std::vector<int> hits(100, 0);
    auto count = [&](int x, int y, float, float, float, float) { hits[size_t(y * 10 + x)]++; };
    sw::raster(tri(pv(0, 0), pv(10, 0), pv(0, 10)), 10, 0, 10, count);
    sw::raster(tri(pv(10, 0), pv(10, 10), pv(0, 10)), 10, 0, 10, count);
    int bad = 0;
    for (int h : hits) bad += h != 1;
    CHECK_EQ(bad, 0);
}

TEST(dge3d_cube_draws_center_not_corner) {
    Scene s = one_mesh(Mesh::cube(1));
    Camera cam;
    RenderTarget rt;
    rt.resize(64, 48);
    FrameStats st;
    SoftwareBackend().render(s, cam, rt, quick(), st);
    uint32_t c = rt.color.get(32, 24), corner = rt.color.get(0, 0);
    CHECK(((c >> 16) & 255) > ((c >> 8) & 255) + 40);  // red cube
    CHECK(rt.depth[24 * 64 + 32] < 1.0f);
    CHECK_EQ(rt.depth[0], 1.0f);
    CHECK(((corner >> 16) & 255) < 100);  // sky
    CHECK_EQ(st.tris_in, uint64_t(12));
    CHECK(st.tris_culled >= 4);  // at least the faces pointing away
}

TEST(dge3d_backface_cull_and_double_sided) {
    Mesh m;  // one triangle facing -z, camera on +z: a back face
    m.verts = {{{0, 0, 0}, {0, 0, -1}, {}}, {{0, 1, 0}, {0, 0, -1}, {}}, {{1, 0, 0}, {0, 0, -1}, {}}};
    m.idx = {0, 1, 2};
    m.finalize();
    Camera cam;
    cam.pos = {0.3f, 0.3f, 3};
    cam.target = {0.3f, 0.3f, 0};
    RenderTarget rt;
    rt.resize(32, 32);
    FrameStats st;
    SoftwareBackend be;
    be.render(one_mesh(m), cam, rt, quick(), st);
    CHECK_EQ(st.tris_drawn, uint64_t(0));
    m.materials[0].double_sided = true;
    be.render(one_mesh(m), cam, rt, quick(), st);
    CHECK_EQ(st.tris_drawn, uint64_t(1));
    CHECK(st.fragments > 0);
}

TEST(dge3d_near_plane_clipping) {
    Scene s = one_mesh(Mesh::plane(40));
    Camera cam;
    cam.pos = {0, 0.5f, 0};
    cam.target = {0, 0, -3};
    cam.znear = 0.1f;
    RenderTarget rt;
    rt.resize(40, 30);
    FrameStats st;
    SoftwareBackend().render(s, cam, rt, quick(), st);
    CHECK(st.tris_clipped > 0);
    CHECK(rt.depth[29 * 40 + 20] < 1.0f);  // floor visible at the bottom of the view
    CHECK_EQ(rt.depth[0], 1.0f);           // sky at the top
}

TEST(dge3d_depth_test_independent_of_order) {
    for (int order = 0; order < 2; order++) {
        Scene s;
        auto near_q = std::make_shared<Mesh>(Mesh::cube(1)), far_q = std::make_shared<Mesh>(Mesh::cube(2));
        near_q->materials[0].kd = {1, 0, 0};
        far_q->materials[0].kd = {0, 0, 1};
        Node a{"near", near_q, Mat4::translate({0, 0, 1}), true}, b{"far", far_q, Mat4::translate({0, 0, -2}), true};
        if (order) { s.nodes = {a, b}; } else { s.nodes = {b, a}; }
        s.lights.push_back(Light());
        Camera cam;
        cam.pos = {0, 0, 5};
        RenderTarget rt;
        rt.resize(32, 32);
        FrameStats st;
        SoftwareBackend().render(s, cam, rt, quick(), st);
        uint32_t p = rt.color.get(16, 16);
        CHECK(((p >> 16) & 255) > (p & 255));
    }
}

TEST(dge3d_shadow_darkens_floor_under_cube) {
    Scene s;
    s.nodes.push_back({"floor", std::make_shared<Mesh>(Mesh::plane(8)), Mat4(), true});
    s.nodes.push_back({"box", std::make_shared<Mesh>(Mesh::cube(1)), Mat4::translate({0, 1.5f, 0}), true});
    Light sun;
    sun.dir = {0, -1, 0.001f};
    s.lights.push_back(sun);
    Camera cam;
    cam.pos = {0, 6, 6};
    RenderTarget rt;
    rt.resize(96, 96);
    RenderSettings rs = quick();
    rs.shadows = true;
    rs.shadow_map = 512;
    FrameStats st;
    SoftwareBackend().render(s, cam, rt, rs, st);
    CHECK(st.shadow_fragments > 0);
    Mat4 vp = cam.proj(1) * cam.view();
    auto lum = [&](Vec3 w) {
        Vec4 c = vp * Vec4(w, 1);
        int x = int((c.x / c.w * 0.5f + 0.5f) * 96), y = int((1 - (c.y / c.w * 0.5f + 0.5f)) * 96);
        uint32_t p = rt.color.get(x, y);
        return int((p >> 16) & 255) + int((p >> 8) & 255) + int(p & 255);
    };
    // Floor point just in front of the cube (hidden from the light) vs. one well away from it.
    CHECK(lum({0, 0, 0.3f}) < lum({2.5f, 0, 2.5f}) - 60);
}

TEST(dge3d_threads_and_supersample_consistent) {
    Scene s = one_mesh(Mesh::torus());
    Camera cam;
    RenderTarget a, b, c;
    a.resize(80, 60); b.resize(80, 60); c.resize(80, 60);
    RenderSettings r1 = quick(), r4 = quick(), ss = quick();
    r4.threads = 4;
    ss.supersample = 2;
    FrameStats st;
    SoftwareBackend be;
    be.render(s, cam, a, r1, st);
    be.render(s, cam, b, r4, st);
    CHECK(a.color.bytes() == b.color.bytes());
    be.render(s, cam, c, ss, st);
    CHECK_EQ(c.w(), 80);
    CHECK(c.depth[30 * 80 + 40] < 1.0f || a.depth[30 * 80 + 40] == 1.0f);
}

TEST(dge3d_obj_loader) {
    const std::string dir = "/tmp/dge_obj_test_";
    std::ofstream(dir + "m.mtl") << "newmtl Red\nKd 1 0 0\nNs 64\nd 0.5\n";
    std::ofstream(dir + "m.obj") << "# quad\nmtllib dge_obj_test_m.mtl\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
                                    "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl Red\nf -4/1 -3/2 -2/3 -1/4\n";
    Mesh m;
    std::string err;
    CHECK(load_obj(dir + "m.obj", m, &err));
    CHECK_EQ(m.triangles(), size_t(2));
    CHECK_EQ(m.verts.size(), size_t(4));
    CHECK_EQ(m.parts.size(), size_t(1));
    const Material& mt = m.materials[size_t(m.parts[0].material)];
    CHECK_EQ(mt.name, std::string("Red"));
    CHECK_NEAR(mt.kd.x, 1, 1e-6);
    CHECK_NEAR(mt.opacity, 0.5, 1e-6);
    CHECK_NEAR(m.verts[0].uv.y, 1, 1e-6);       // vt v flipped to image rows
    CHECK_NEAR(m.verts[0].normal.z, 1, 1e-5);   // computed: CCW quad faces +z
    CHECK(!load_obj(dir + "missing.obj", m, &err));
    std::ofstream(dir + "bad.obj") << "v 0 0 0\nf 1 2 3\n";
    CHECK(!load_obj(dir + "bad.obj", m, &err));
    for (const char* f : {"m.mtl", "m.obj", "bad.obj"}) std::remove((dir + f).c_str());
}
