// Canvas state, rectangles and SDF-based shapes. Blits, text, polygons and shadows: canvas2.cpp.
#include "canvas.hpp"

namespace dge {

Color Gradient::at(float t) const {
    if (stops.empty()) return {};
    if (t <= stops.front().t) return stops.front().c;
    for (size_t i = 1; i < stops.size(); i++) {
        if (t <= stops[i].t) {
            float span = stops[i].t - stops[i - 1].t;
            return Color::lerp(stops[i - 1].c, stops[i].c, span > 0 ? (t - stops[i - 1].t) / span : 1);
        }
    }
    return stops.back().c;
}

Canvas::Canvas(Image& target) : target_(&target), root_(&target) {}

void Canvas::push_clip(Rect r) { clips_.push_back(r.offset(ox(), oy()).intersect(dev_clip())); }
void Canvas::pop_clip() { if (!clips_.empty()) clips_.pop_back(); }
Rect Canvas::clip() const { return dev_clip().offset(-ox(), -oy()); }
void Canvas::push_offset(int dx, int dy) { offsets_.push_back(Vec2(float(ox() + dx), float(oy() + dy))); }
void Canvas::pop_offset() { if (!offsets_.empty()) offsets_.pop_back(); }

void Canvas::restore() {
    if (saved_.empty()) return;
    Saved s = saved_.back();
    saved_.pop_back();
    if (clips_.size() > s.clips) clips_.resize(s.clips);
    if (offsets_.size() > s.offsets) offsets_.resize(s.offsets);
    opacity_ = s.opacity;
}

void Canvas::push_layer(Rect bounds, float alpha) {
    Rect d = bounds.offset(ox(), oy()).intersect(dev_clip());
    auto L = std::make_unique<Layer>();
    L->img.resize(std::max(1, d.w), std::max(1, d.h), 0);
    L->bounds = d;
    L->alpha = alpha;
    L->prev = target_;
    L->clips = clips_;
    L->offs = offsets_;
    Vec2 o(float(ox() - d.x), float(oy() - d.y));
    target_ = &L->img;
    clips_.clear();
    if (d.empty()) clips_.push_back(Rect(0, 0, 0, 0));
    offsets_.assign(1, o);
    layers_.push_back(std::move(L));
}

void Canvas::pop_layer() {
    if (layers_.empty()) return;
    std::unique_ptr<Layer> L = std::move(layers_.back());
    layers_.pop_back();
    target_ = L->prev;
    clips_ = L->clips;
    offsets_ = L->offs;
    if (L->bounds.empty()) return;
    uint32_t k = op(uint32_t(std::clamp(L->alpha, 0.0f, 1.0f) * 255 + 0.5f));
    for (int y = 0; y < L->bounds.h; y++) {
        const uint32_t* s = L->img.row(y);
        uint32_t* d = target_->row(L->bounds.y + y) + L->bounds.x;
        for (int x = 0; x < L->bounds.w; x++) d[x] = blend_over(d[x], scale_px(s[x], k));
    }
    stats_.pixels += uint64_t(L->bounds.w) * L->bounds.h;
}

void Canvas::plot(int x, int y, uint32_t px, uint32_t cov) {
    uint32_t& d = target_->row(y)[x];
    d = blend_over(d, scale_px(px, cov));
    stats_.pixels++;
}

template <class Cov, class Col, class Span>
void Canvas::raster(Rect bounds, Cov cov, Col col, Span span) {
    stats_.calls++;
    Rect b = bounds.intersect(dev_clip());
    if (b.empty()) return;
    uint32_t full = op(255);
    for (int y = b.y; y < b.b(); y++) {
        int sa = 0, sb = 0;
        span(y, sa, sb);
        sa = std::max(sa, b.x);
        sb = std::min(sb, b.r());
        if (sb <= sa) sa = sb = b.r();
        for (int x = b.x; x < b.r(); x++) {
            if (x == sa) {
                for (; x < sb; x++) plot(x, y, col(x, y), full);
                if (x >= b.r()) break;
            }
            float c = cov(x + 0.5f, y + 0.5f);
            if (c <= 0.002f) continue;
            uint32_t k = c >= 1 ? 255 : uint32_t(c * 255 + 0.5f);
            plot(x, y, col(x, y), op(k));
        }
    }
}

void Canvas::coverage_mask(Rect dev, const std::vector<float>& mask, uint32_t px) {
    stats_.calls++;
    Rect b = dev.intersect(dev_clip());
    for (int y = b.y; y < b.b(); y++)
        for (int x = b.x; x < b.r(); x++) {
            float c = mask[size_t(y - dev.y) * dev.w + (x - dev.x)];
            if (c > 0.002f) plot(x, y, px, op(c >= 1 ? 255 : uint32_t(c * 255 + 0.5f)));
        }
}

static auto no_span = [](int, int&, int&) {};

void Canvas::clear(Color c) {
    Rect b = dev_clip();
    uint32_t p = c.premul();
    for (int y = b.y; y < b.b(); y++) std::fill(target_->row(y) + b.x, target_->row(y) + b.r(), p);
    stats_.pixels += uint64_t(b.w) * b.h;
}

void Canvas::fill_rect(Rect r, Color c) {
    stats_.calls++;
    Rect b = r.offset(ox(), oy()).intersect(dev_clip());
    if (b.empty() || c.a == 0) return;
    uint32_t p = scale_px(c.premul(), op(255));
    for (int y = b.y; y < b.b(); y++) {
        uint32_t* row = target_->row(y);
        if ((p >> 24) == 255) std::fill(row + b.x, row + b.r(), p);
        else for (int x = b.x; x < b.r(); x++) row[x] = blend_over(row[x], p);
    }
    stats_.pixels += uint64_t(b.w) * b.h;
}

void Canvas::fill_rect(Rect r, const Gradient& g) {
    Rect d = r.offset(ox(), oy());
    int n = g.horizontal ? d.w : d.h;
    if (n <= 0) return;
    std::vector<uint32_t> lut{}; lut.resize(size_t(n));
    for (int i = 0; i < n; i++) lut[size_t(i)] = g.at(n > 1 ? float(i) / (n - 1) : 0).premul();
    raster(d, [](float, float) { return 1.0f; },
           [&](int x, int y) { return lut[size_t(g.horizontal ? x - d.x : y - d.y)]; },
           [&](int, int& a, int& b) { a = d.x; b = d.r(); });
}

void Canvas::hline(int x0, int x1, int y, Color c) { if (x1 < x0) std::swap(x0, x1); fill_rect({x0, y, x1 - x0 + 1, 1}, c); }
void Canvas::vline(int x, int y0, int y1, Color c) { if (y1 < y0) std::swap(y0, y1); fill_rect({x, y0, 1, y1 - y0 + 1}, c); }

void Canvas::stroke_rect(Rect r, Color c, int wd) {
    fill_rect({r.x, r.y, r.w, wd}, c);
    fill_rect({r.x, r.b() - wd, r.w, wd}, c);
    fill_rect({r.x, r.y + wd, wd, r.h - 2 * wd}, c);
    fill_rect({r.r() - wd, r.y + wd, wd, r.h - 2 * wd}, c);
}

// Signed distance from point to a rounded rectangle (negative inside).
static float rr_sdf(float px, float py, const RectF& r, const Corners& c) {
    float hx = r.w * 0.5f, hy = r.h * 0.5f;
    float dx = px - (r.x + hx), dy = py - (r.y + hy);
    float rad = dx < 0 ? (dy < 0 ? c.tl : c.bl) : (dy < 0 ? c.tr : c.br);
    rad = std::clamp(rad, 0.0f, std::min(hx, hy));
    float qx = std::fabs(dx) - hx + rad, qy = std::fabs(dy) - hy + rad;
    float mx = std::max(qx, 0.0f), my = std::max(qy, 0.0f);
    return std::sqrt(mx * mx + my * my) + std::min(std::max(qx, qy), 0.0f) - rad;
}

static Rect bounds_of(const RectF& r, float pad) {
    int x0 = int(std::floor(r.x - pad)), y0 = int(std::floor(r.y - pad));
    int x1 = int(std::ceil(r.x + r.w + pad)), y1 = int(std::ceil(r.y + r.h + pad));
    return {x0, y0, x1 - x0, y1 - y0};
}

// Conservative fully-covered run of row y for a rounded rect.
static void rr_span(const RectF& r, const Corners& c, int y, int& a, int& b) {
    float py = y + 0.5f, R = std::max({c.tl, c.tr, c.br, c.bl, 0.0f});
    if (py - r.y < 0.5f || r.y + r.h - py < 0.5f) return;
    float inset = (py - r.y >= R + 0.5f && r.y + r.h - py >= R + 0.5f) ? 0.0f : R;
    a = int(std::ceil(r.x + inset));
    b = int(std::floor(r.x + r.w - inset - 1)) + 1;
}

void Canvas::fill_round_rect(RectF r, Corners rad, Color c) {
    if (c.a == 0 || r.w <= 0 || r.h <= 0) return;
    r.x += ox(); r.y += oy();
    uint32_t p = c.premul();
    raster(bounds_of(r, 1), [&](float x, float y) { return 0.5f - rr_sdf(x, y, r, rad); },
           [p](int, int) { return p; }, [&](int y, int& a, int& b) { rr_span(r, rad, y, a, b); });
}

void Canvas::fill_round_rect(RectF r, Corners rad, const Gradient& g) {
    if (r.w <= 0 || r.h <= 0) return;
    r.x += ox(); r.y += oy();
    Rect bb = bounds_of(r, 1);
    int n = g.horizontal ? bb.w : bb.h;
    std::vector<uint32_t> lut(size_t(std::max(1, n)));
    float len = g.horizontal ? r.w : r.h, start = g.horizontal ? r.x : r.y;
    for (int i = 0; i < n; i++) {
        float pos = (g.horizontal ? bb.x : bb.y) + i + 0.5f;
        lut[size_t(i)] = g.at(len > 1 ? std::clamp((pos - start) / len, 0.0f, 1.0f) : 0).premul();
    }
    raster(bb, [&](float x, float y) { return 0.5f - rr_sdf(x, y, r, rad); },
           [&](int x, int y) { return lut[size_t(g.horizontal ? x - bb.x : y - bb.y)]; },
           [&](int y, int& a, int& b) { rr_span(r, rad, y, a, b); });
}

void Canvas::stroke_round_rect(RectF r, Corners rad, float wd, Color c) {
    if (c.a == 0 || wd <= 0) return;
    r.x += ox(); r.y += oy();
    // Stroke lies inside the rect: centre line inset by wd/2.
    RectF m(r.x + wd / 2, r.y + wd / 2, r.w - wd, r.h - wd);
    Corners mr(std::max(0.0f, rad.tl - wd / 2), std::max(0.0f, rad.tr - wd / 2),
               std::max(0.0f, rad.br - wd / 2), std::max(0.0f, rad.bl - wd / 2));
    uint32_t p = c.premul();
    raster(bounds_of(r, 1), [&](float x, float y) { return 0.5f - (std::fabs(rr_sdf(x, y, m, mr)) - wd / 2); },
           [p](int, int) { return p; }, no_span);
}

static float seg_dist(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a, ap = p - a;
    float l2 = ab.x * ab.x + ab.y * ab.y;
    float t = l2 > 0 ? std::clamp((ap.x * ab.x + ap.y * ab.y) / l2, 0.0f, 1.0f) : 0;
    Vec2 q = a + ab * t - p;
    return std::sqrt(q.x * q.x + q.y * q.y);
}

static Rect seg_bounds(Vec2 a, Vec2 b, float pad) {
    RectF r(std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(a.x - b.x), std::fabs(a.y - b.y));
    return bounds_of(r, pad);
}

void Canvas::line(Vec2 a, Vec2 b, float wd, Color c) {
    Vec2 o{float(ox()), float(oy())};
    a = a + o; b = b + o;
    float hw = std::max(0.5f, wd / 2);
    uint32_t p = c.premul();
    raster(seg_bounds(a, b, hw + 1), [&](float x, float y) { return hw + 0.5f - seg_dist({x, y}, a, b); },
           [p](int, int) { return p; }, no_span);
}

void Canvas::polyline(const std::vector<Vec2>& pts, float wd, Color c) {
    if (pts.size() < 2) { if (pts.size() == 1) fill_circle(pts[0], wd / 2, c); return; }
    Vec2 o{float(ox()), float(oy())};
    float hw = std::max(0.5f, wd / 2);
    Rect all;
    for (size_t i = 1; i < pts.size(); i++) all = all.unite(seg_bounds(pts[i - 1] + o, pts[i] + o, hw + 1));
    all = all.intersect(dev_clip());
    if (all.empty()) return;
    // Max-coverage mask so overlapping segments/joins do not double-blend.
    std::vector<float> mask(size_t(all.w) * all.h, 0.0f);
    for (size_t i = 1; i < pts.size(); i++) {
        Vec2 a = pts[i - 1] + o, b = pts[i] + o;
        Rect sb = seg_bounds(a, b, hw + 1).intersect(all);
        for (int y = sb.y; y < sb.b(); y++)
            for (int x = sb.x; x < sb.r(); x++) {
                float cv = std::clamp(hw + 0.5f - seg_dist({x + 0.5f, y + 0.5f}, a, b), 0.0f, 1.0f);
                float& m = mask[size_t(y - all.y) * all.w + (x - all.x)];
                m = std::max(m, cv);
            }
    }
    coverage_mask(all, mask, c.premul());
}

void Canvas::fill_circle(Vec2 ctr, float r, Color c) {
    ctr = ctr + Vec2(float(ox()), float(oy()));
    uint32_t p = c.premul();
    raster(bounds_of(RectF(ctr.x - r, ctr.y - r, 2 * r, 2 * r), 1),
           [&](float x, float y) { return r + 0.5f - std::hypot(x - ctr.x, y - ctr.y); },
           [p](int, int) { return p; }, no_span);
}

void Canvas::stroke_circle(Vec2 ctr, float r, float wd, Color c) {
    ctr = ctr + Vec2(float(ox()), float(oy()));
    uint32_t p = c.premul();
    raster(bounds_of(RectF(ctr.x - r, ctr.y - r, 2 * r, 2 * r), wd + 1),
           [&](float x, float y) { return 0.5f - (std::fabs(std::hypot(x - ctr.x, y - ctr.y) - r) - wd / 2); },
           [p](int, int) { return p; }, no_span);
}

// Arc from angle a0 to a1 (radians, 0 = +x, clockwise in screen space) with round caps.
void Canvas::arc(Vec2 ctr, float r, float a0, float a1, float wd, Color c) {
    ctr = ctr + Vec2(float(ox()), float(oy()));
    if (a1 < a0) std::swap(a0, a1);
    float sweep = std::min(a1 - a0, 2 * PI);
    Vec2 e0(ctr.x + r * std::cos(a0), ctr.y + r * std::sin(a0));
    Vec2 e1(ctr.x + r * std::cos(a0 + sweep), ctr.y + r * std::sin(a0 + sweep));
    float hw = wd / 2;
    uint32_t p = c.premul();
    raster(bounds_of(RectF(ctr.x - r, ctr.y - r, 2 * r, 2 * r), wd + 1),
           [&](float x, float y) {
               float ang = std::atan2(y - ctr.y, x - ctr.x) - a0;
               ang = std::fmod(ang, 2 * PI);
               if (ang < 0) ang += 2 * PI;
               float d;
               if (ang <= sweep) d = std::fabs(std::hypot(x - ctr.x, y - ctr.y) - r);
               else d = std::min(std::hypot(x - e0.x, y - e0.y), std::hypot(x - e1.x, y - e1.y));
               return 0.5f - (d - hw);
           },
           [p](int, int) { return p; }, no_span);
}

void Canvas::glass(RectF r, Corners rad, Color tint, float strength) {
    fill_round_rect(r, rad, tint);
    // Upper gloss band (the "wet" highlight of glass frames), fading downward.
    uint8_t top = uint8_t(std::clamp(strength * 110.0f, 0.0f, 255.0f));
    uint8_t mid = uint8_t(std::clamp(strength * 30.0f, 0.0f, 255.0f));
    Gradient g = Gradient::vertical(Color(255, 255, 255, top), Color(255, 255, 255, mid));
    g.add(1.0f, Color(255, 255, 255, 0));
    g.stops[1].t = 0.48f;
    fill_round_rect(r, rad, g);
    stroke_round_rect(RectF(r.x + 1, r.y + 1, r.w - 2, r.h - 2),
                      Corners(std::max(0.0f, rad.tl - 1), std::max(0.0f, rad.tr - 1), std::max(0.0f, rad.br - 1), std::max(0.0f, rad.bl - 1)),
                      1, Color(255, 255, 255, uint8_t(std::clamp(strength * 90.0f, 0.0f, 255.0f))));
    stroke_round_rect(r, rad, 1, Color(0, 0, 0, uint8_t(std::clamp(strength * 120.0f, 0.0f, 255.0f))));
}

}  // namespace dge
