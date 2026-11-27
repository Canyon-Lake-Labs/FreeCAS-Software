#include "t.hpp"
#include "canvas.hpp"

using namespace dge;

static uint8_t A(uint32_t p) { return uint8_t(p >> 24); }
static uint8_t R(uint32_t p) { return uint8_t(p >> 16); }

TEST(dge_color_premul_roundtrip) {
    Color c(200, 100, 50, 128);
    Color u = unpremul(c.premul());
    CHECK(std::abs(int(u.r) - 200) <= 2);
    CHECK(std::abs(int(u.g) - 100) <= 2);
    CHECK_EQ(int(u.a), 128);
}

TEST(dge_fill_rect_clip_offset) {
    Image img(20, 20, 0);
    Canvas c(img);
    c.push_offset(5, 5);
    c.push_clip({0, 0, 4, 4});
    c.fill_rect({-10, -10, 100, 100}, Color(255, 0, 0));
    c.pop_clip();
    c.pop_offset();
    CHECK_EQ(int(A(img.get(5, 5))), 255);
    CHECK_EQ(int(A(img.get(8, 8))), 255);
    CHECK_EQ(int(A(img.get(9, 9))), 0);
    CHECK_EQ(int(A(img.get(4, 4))), 0);
}

TEST(dge_round_rect_antialiased_corner) {
    Image img(40, 40, 0);
    Canvas c(img);
    c.fill_round_rect(RectF(0, 0, 40, 40), Corners(10), Color(0, 0, 0));
    CHECK_EQ(int(A(img.get(20, 20))), 255);
    CHECK_EQ(int(A(img.get(0, 0))), 0);
    uint8_t edge = A(img.get(2, 3));  // on the corner arc: partial coverage
    CHECK(edge > 0 && edge < 255);
}

TEST(dge_circle_area) {
    Image img(64, 64, 0);
    Canvas c(img);
    c.fill_circle({32, 32}, 20, Color(255, 255, 255));
    double sum = 0;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) sum += A(img.get(x, y)) / 255.0;
    CHECK_NEAR(sum, 3.14159 * 400, 15);
}

TEST(dge_polygon_triangle_area) {
    Image img(64, 64, 0);
    Canvas c(img);
    c.fill_polygon({{0, 0}, {60, 0}, {0, 60}}, Color(0, 255, 0));
    double sum = 0;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) sum += A(img.get(x, y)) / 255.0;
    CHECK_NEAR(sum, 1800, 30);
}

TEST(dge_layer_alpha) {
    Image img(10, 10, Color(0, 0, 0).premul());
    Canvas c(img);
    c.push_layer({0, 0, 10, 10}, 0.5f);
    c.fill_rect({0, 0, 10, 10}, Color(255, 0, 0));
    c.pop_layer();
    CHECK(std::abs(int(R(img.get(5, 5))) - 128) <= 2);
}

TEST(dge_gradient_endpoints) {
    Gradient g = Gradient::vertical(Color(0, 0, 0), Color(255, 255, 255));
    CHECK_EQ(int(g.at(0).r), 0);
    CHECK_EQ(int(g.at(1).r), 255);
    CHECK(std::abs(int(g.at(0.5f).r) - 128) <= 1);
}

TEST(dge_shadow_soft) {
    Image img(80, 80, 0);
    Canvas c(img);
    c.shadow(RectF(20, 20, 40, 40), 4, 6, Color(0, 0, 0, 200));
    CHECK(A(img.get(40, 40)) > 150);
    uint8_t mid = A(img.get(16, 40));
    CHECK(mid > 0 && mid < 150);
    CHECK_EQ(int(A(img.get(0, 0))), 0);
}

TEST(dge_text_renders_and_measures) {
    auto f = Font::ui(14);
    CHECK(f->ok());
    Image img(200, 30, 0);
    Canvas c(img);
    int w = c.text("Hello DOS", 2, 2, Color(255, 255, 255), *f);
    CHECK(w > 40 && w < 120);
    CHECK_EQ(w, f->measure("Hello DOS"));
    int lit = 0;
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < 200; x++) lit += A(img.get(x, y)) > 0;
    CHECK(lit > 50);
    CHECK(c.stats().glyphs >= 8);
}

TEST(dge_text_elide_wrap) {
    auto f = Font::ui(12);
    std::string e = f->elide("A fairly long window title that will not fit", 80);
    CHECK(f->measure(e) <= 80);
    CHECK(e.size() >= 3 && e.substr(e.size() - 3) == "\xE2\x80\xA6");
    auto lines = f->wrap("one two three four five six seven", 60);
    CHECK(lines.size() >= 3);
    for (auto& l : lines) CHECK(f->measure(l) <= 60);
}

TEST(dge_png_roundtrip) {
    Image img(8, 4, 0);
    Canvas c(img);
    c.fill_rect({0, 0, 4, 4}, Color(10, 200, 30, 255));
    c.fill_rect({4, 0, 4, 4}, Color(255, 0, 0, 128));
    std::string path = "/tmp/dge_rt.png";
    CHECK(save_png(path, img));
    Image back;
    CHECK(load_image(path, back));
    CHECK_EQ(back.w(), 8);
    CHECK_EQ(back.get(1, 1), img.get(1, 1));
    CHECK(std::abs(int(A(back.get(6, 1))) - 128) <= 1);
}

TEST(dge_blur_preserves_mass) {
    Image img(32, 32, 0);
    for (int y = 12; y < 20; y++)
        for (int x = 12; x < 20; x++) img.set(x, y, Color(255, 255, 255).premul());
    img.blur(3);
    double sum = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) sum += A(img.get(x, y));
    CHECK_NEAR(sum, 64 * 255, 64 * 255 * 0.05);
    CHECK(A(img.get(10, 16)) > 0);
}
