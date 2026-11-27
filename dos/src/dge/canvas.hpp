// DGE 2D canvas: immediate-mode drawing into an Image with clip/offset/layer stacks.
// All shape edges are anti-aliased by analytic coverage (signed distance), not supersampling.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "font.hpp"
#include "image.hpp"

namespace dge {

struct RectF {
    float x = 0, y = 0, w = 0, h = 0;
    RectF() = default;
    RectF(float x_, float y_, float w_, float h_) : x(x_), y(y_), w(w_), h(h_) {}
    RectF(const Rect& r) : x(float(r.x)), y(float(r.y)), w(float(r.w)), h(float(r.h)) {}
};

// Per-corner radii: top-left, top-right, bottom-right, bottom-left.
struct Corners {
    float tl = 0, tr = 0, br = 0, bl = 0;
    Corners() = default;
    Corners(float r) : tl(r), tr(r), br(r), bl(r) {}
    Corners(float a, float b, float c, float d) : tl(a), tr(b), br(c), bl(d) {}
    static Corners top(float r) { return {r, r, 0, 0}; }
    static Corners bottom(float r) { return {0, 0, r, r}; }
};

struct Gradient {
    // Linear gradient with up to 8 stops; angle: 0 = top->bottom, 90 = left->right.
    struct Stop { float t; Color c; };
    std::vector<Stop> stops;
    bool horizontal = false;
    static Gradient vertical(Color a, Color b) { Gradient g; g.stops = {{0, a}, {1, b}}; return g; }
    static Gradient horiz(Color a, Color b) { Gradient g; g.stops = {{0, a}, {1, b}}; g.horizontal = true; return g; }
    Gradient& add(float t, Color c) { stops.push_back({t, c}); return *this; }
    Color at(float t) const;
};

enum class Align { Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };

struct DrawStats {
    uint64_t pixels = 0, calls = 0, glyphs = 0, blits = 0;
    void reset() { *this = DrawStats(); }
};

class Canvas {
public:
    explicit Canvas(Image& target);
    Image& target() { return *target_; }
    int w() const { return target_->w(); }
    int h() const { return target_->h(); }

    // Coordinate and clip state. Clip rects are given in current (offset) coordinates.
    void push_clip(Rect r);
    void pop_clip();
    Rect clip() const;  // in current coordinates
    void push_offset(int dx, int dy);
    void pop_offset();
    void save() { saved_.push_back({clips_.size(), offsets_.size(), opacity_}); }
    void restore();
    void set_opacity(float a) { opacity_ = std::clamp(a, 0.0f, 1.0f); }
    float opacity() const { return opacity_; }
    // Layer: subsequent drawing goes to an offscreen image composited with alpha on pop.
    void push_layer(Rect bounds, float alpha);
    void pop_layer();

    void clear(Color c);
    void fill_rect(Rect r, Color c);
    void fill_rect(Rect r, const Gradient& g);
    void fill_round_rect(RectF r, Corners rad, Color c);
    void fill_round_rect(RectF r, Corners rad, const Gradient& g);
    void stroke_round_rect(RectF r, Corners rad, float width, Color c);
    void stroke_rect(Rect r, Color c, int width = 1);
    void hline(int x0, int x1, int y, Color c);
    void vline(int x, int y0, int y1, Color c);
    void line(Vec2 a, Vec2 b, float width, Color c);
    void fill_circle(Vec2 c, float r, Color col);
    void stroke_circle(Vec2 c, float r, float width, Color col);
    void fill_polygon(const std::vector<Vec2>& pts, Color c);  // non-zero, AA by 4x vertical subsamples
    void polyline(const std::vector<Vec2>& pts, float width, Color c);
    void arc(Vec2 c, float r, float a0, float a1, float width, Color col);
    // Soft drop shadow for a rounded rect, cached per size/radius/blur.
    void shadow(RectF r, float radius, float blur, Color c, int dx = 0, int dy = 0);
    // Glow/inner highlight helpers for glass surfaces.
    void glass(RectF r, Corners rad, Color tint, float strength);

    void blit(const Image& src, int x, int y, float alpha = 1.0f);
    void blit(const Image& src, Rect src_r, int x, int y, float alpha = 1.0f);
    void blit_scaled(const Image& src, Rect dst, float alpha = 1.0f, bool smooth = true);
    // Draw `src` stretched as a 9-slice with border `b`.
    void blit_nine(const Image& src, Rect dst, int b);
    // Copy a region of the target into an image (for blur-behind / thumbnails).
    Image grab(Rect r) const;

    // Text. Baseline y = top + ascent.
    int text(const std::string& s, int x, int y, Color c, Font& f);
    void text_in(const std::string& s, Rect r, Color c, Font& f, Align a = Align::Left, VAlign v = VAlign::Middle, bool elide = true);
    int text_wrapped(const std::string& s, Rect r, Color c, Font& f, Align a = Align::Left);
    void text_shadowed(const std::string& s, int x, int y, Color c, Color glow, Font& f);

    DrawStats& stats() { return stats_; }

private:
    struct Saved { size_t clips, offsets; float opacity; };
    struct Layer { Image img; Rect bounds; float alpha; Image* prev; std::vector<Rect> clips; std::vector<Vec2> offs; };
    Image* target_;
    Image* root_;
    std::vector<Rect> clips_;    // absolute device rects
    std::vector<Vec2> offsets_;  // cumulative
    std::vector<Saved> saved_;
    std::vector<std::unique_ptr<Layer>> layers_;
    float opacity_ = 1.0f;
    DrawStats stats_;
    int ox() const { return offsets_.empty() ? 0 : int(offsets_.back().x); }
    int oy() const { return offsets_.empty() ? 0 : int(offsets_.back().y); }
    Rect dev_clip() const { return clips_.empty() ? target_->bounds() : clips_.back().intersect(target_->bounds()); }
    // Coverage-based span fill, coverage function evaluated per pixel in device coordinates.
    // span(y, a, b) may report a run [a, b) of row y that is known fully covered (fast path).
    template <class Cov, class Col, class Span> void raster(Rect bounds, Cov cov, Col col, Span span);
    void coverage_mask(Rect dev, const std::vector<float>& mask, uint32_t premul_px);
    void plot(int x, int y, uint32_t premul_px, uint32_t cov);
    static Rect bounds_of_poly(float x0, float y0, float x1, float y1);
    uint32_t op(uint32_t k) const { return opacity_ >= 1.0f ? k : uint32_t(k * opacity_ + 0.5f); }
};

}  // namespace dge
