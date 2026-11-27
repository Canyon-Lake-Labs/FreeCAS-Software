// Canvas: polygons, shadows, image blits and text.
#include <map>
#include <tuple>

#include "canvas.hpp"

namespace dge {

void Canvas::fill_polygon(const std::vector<Vec2>& in, Color c) {
    if (in.size() < 3 || c.a == 0) return;
    stats_.calls++;
    Vec2 o{float(ox()), float(oy())};
    std::vector<Vec2> pts;
    pts.reserve(in.size());
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto p : in) {
        p = p + o;
        pts.push_back(p);
        x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y);
    }
    Rect bb = bounds_of_poly(x0, y0, x1, y1).intersect(dev_clip());
    if (bb.empty()) return;
    // Scanline with 4 vertical subsamples per pixel; horizontal coverage is exact per span edge.
    const int SS = 4;
    std::vector<float> acc(size_t(bb.w) + 1);
    std::vector<std::pair<float, int>> xs;
    uint32_t p = c.premul();
    for (int y = bb.y; y < bb.b(); y++) {
        std::fill(acc.begin(), acc.end(), 0.0f);
        for (int s = 0; s < SS; s++) {
            float sy = y + (s + 0.5f) / SS;
            xs.clear();
            for (size_t i = 0; i < pts.size(); i++) {
                Vec2 a = pts[i], b = pts[(i + 1) % pts.size()];
                if ((a.y <= sy && b.y > sy) || (b.y <= sy && a.y > sy)) {
                    float t = (sy - a.y) / (b.y - a.y);
                    xs.push_back({a.x + t * (b.x - a.x), b.y > a.y ? 1 : -1});
                }
            }
            std::sort(xs.begin(), xs.end());
            int wind = 0;
            for (size_t i = 0; i + 1 < xs.size(); i++) {
                wind += xs[i].second;
                if (wind == 0) continue;
                float xa = std::clamp(xs[i].first - bb.x, 0.0f, float(bb.w));
                float xb = std::clamp(xs[i + 1].first - bb.x, 0.0f, float(bb.w));
                if (xb <= xa) continue;
                int ia = int(xa), ib = int(xb);
                if (ia == ib) { acc[size_t(ia)] += (xb - xa) / SS; continue; }
                acc[size_t(ia)] += (ia + 1 - xa) / SS;
                for (int k = ia + 1; k < ib; k++) acc[size_t(k)] += 1.0f / SS;
                if (ib < bb.w) acc[size_t(ib)] += (xb - ib) / SS;
            }
        }
        for (int x = 0; x < bb.w; x++) {
            float cv = std::min(acc[size_t(x)], 1.0f);
            if (cv > 0.002f) plot(bb.x + x, y, p, op(cv >= 1 ? 255 : uint32_t(cv * 255 + 0.5f)));
        }
    }
}

Rect Canvas::bounds_of_poly(float x0, float y0, float x1, float y1) {
    int a = int(std::floor(x0)), b = int(std::floor(y0));
    return {a, b, int(std::ceil(x1)) - a + 1, int(std::ceil(y1)) - b + 1};
}

// Shadow masks are blurred once per (w, h, radius, blur) and reused; windows redraw them every frame.
void Canvas::shadow(RectF r, float radius, float blur, Color c, int dx, int dy) {
    if (c.a == 0 || r.w <= 0 || r.h <= 0) return;
    int b = std::max(1, int(blur));
    int w = int(r.w + 0.5f), h = int(r.h + 0.5f);
    using Key = std::tuple<int, int, int, int>;
    static std::map<Key, Image> cache;
    Key key{w, h, int(radius), b};
    auto it = cache.find(key);
    if (it == cache.end()) {
        if (cache.size() > 64) cache.clear();
        Image m(w + 4 * b, h + 4 * b, 0);
        Canvas mc(m);
        mc.fill_round_rect(RectF(float(2 * b), float(2 * b), float(w), float(h)), Corners(radius), Color(0, 0, 0, 255));
        m.blur(b);
        it = cache.emplace(key, std::move(m)).first;
    }
    const Image& m = it->second;
    // Tint the alpha mask with the shadow colour.
    int X = int(r.x) + dx - 2 * b + ox(), Y = int(r.y) + dy - 2 * b + oy();
    Rect d = Rect(X, Y, m.w(), m.h()).intersect(dev_clip());
    uint32_t col = c.premul();
    stats_.calls++;
    for (int y = d.y; y < d.b(); y++) {
        const uint32_t* s = m.row(y - Y);
        uint32_t* t = target_->row(y);
        for (int x = d.x; x < d.r(); x++) {
            uint32_t a = s[x - X] >> 24;
            if (a) t[x] = blend_over(t[x], scale_px(col, op(a)));
        }
    }
    stats_.pixels += uint64_t(std::max(0, d.w)) * std::max(0, d.h);
}

void Canvas::blit(const Image& src, int x, int y, float alpha) { blit(src, src.bounds(), x, y, alpha); }

void Canvas::blit(const Image& src, Rect sr, int x, int y, float alpha) {
    sr = sr.intersect(src.bounds());
    int X = x + ox(), Y = y + oy();
    Rect d = Rect(X, Y, sr.w, sr.h).intersect(dev_clip());
    if (d.empty()) return;
    stats_.blits++;
    uint32_t k = op(uint32_t(std::clamp(alpha, 0.0f, 1.0f) * 255 + 0.5f));
    for (int yy = d.y; yy < d.b(); yy++) {
        const uint32_t* s = src.row(sr.y + yy - Y) + sr.x + (d.x - X);
        uint32_t* t = target_->row(yy) + d.x;
        if (k == 255) for (int i = 0; i < d.w; i++) t[i] = blend_over(t[i], s[i]);
        else for (int i = 0; i < d.w; i++) t[i] = blend_over(t[i], scale_px(s[i], k));
    }
    stats_.pixels += uint64_t(d.w) * d.h;
}

void Canvas::blit_scaled(const Image& src, Rect dst, float alpha, bool smooth) {
    if (src.empty() || dst.empty()) return;
    if (dst.w == src.w() && dst.h == src.h()) { blit(src, dst.x, dst.y, alpha); return; }
    if (smooth && (dst.w < src.w() / 2 || dst.h < src.h() / 2)) {
        // Large downscales: area-average first so thumbnails don't alias.
        blit(src.scaled(dst.w, dst.h), dst.x, dst.y, alpha);
        return;
    }
    int X = dst.x + ox(), Y = dst.y + oy();
    Rect d = Rect(X, Y, dst.w, dst.h).intersect(dev_clip());
    if (d.empty()) return;
    stats_.blits++;
    uint32_t k = op(uint32_t(std::clamp(alpha, 0.0f, 1.0f) * 255 + 0.5f));
    for (int yy = d.y; yy < d.b(); yy++) {
        float v = (yy - Y + 0.5f) / dst.h;
        uint32_t* t = target_->row(yy);
        for (int xx = d.x; xx < d.r(); xx++) {
            float u = (xx - X + 0.5f) / dst.w;
            uint32_t s = smooth ? src.sample(u, v, false) : src.sample_nearest(u, v, false);
            t[xx] = blend_over(t[xx], k == 255 ? s : scale_px(s, k));
        }
    }
    stats_.pixels += uint64_t(d.w) * d.h;
}

void Canvas::blit_nine(const Image& src, Rect dst, int b) {
    int sw = src.w(), sh = src.h();
    b = std::min({b, sw / 2, sh / 2, dst.w / 2, dst.h / 2});
    if (b <= 0) { blit_scaled(src, dst); return; }
    int xs[4] = {0, b, sw - b, sw}, ys[4] = {0, b, sh - b, sh};
    int xd[4] = {dst.x, dst.x + b, dst.r() - b, dst.r()}, yd[4] = {dst.y, dst.y + b, dst.b() - b, dst.b()};
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) {
            Rect sr(xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j]);
            Rect dr(xd[i], yd[j], xd[i + 1] - xd[i], yd[j + 1] - yd[j]);
            if (sr.empty() || dr.empty()) continue;
            if (sr.w == dr.w && sr.h == dr.h) blit(src, sr, dr.x, dr.y);
            else blit_scaled(src.crop(sr), dr, 1.0f, true);
        }
}

Image Canvas::grab(Rect r) const { return target_->crop(r.offset(ox(), oy())); }

int Canvas::text(const std::string& s, int x, int y, Color c, Font& f) {
    if (c.a == 0) return f.measure(s);
    stats_.calls++;
    Rect clip = dev_clip();
    float pen = float(x + ox());
    int base = y + oy() + f.ascent();
    uint32_t p = c.premul();
    uint32_t prev = 0;
    size_t i = 0;
    while (i < s.size()) {
        uint32_t cp = utf8_next(s, i);
        if (cp == '\n') break;
        if (cp == '\t') { pen += f.glyph(' ').advance * 4; prev = 0; continue; }
        pen += f.kerning(prev, cp);
        prev = cp;
        const Glyph& g = f.glyph(cp);
        int gx = int(std::floor(pen + 0.5f)) + g.left, gy = base - g.top;
        Rect gr = Rect(gx, gy, g.w, g.h).intersect(clip);
        if (!gr.empty()) {
            stats_.glyphs++;
            for (int yy = gr.y; yy < gr.b(); yy++) {
                const uint8_t* cov = g.cov.data() + size_t(yy - gy) * g.w;
                for (int xx = gr.x; xx < gr.r(); xx++) {
                    uint32_t a = cov[xx - gx];
                    if (a) plot(xx, yy, p, op(a));
                }
            }
        }
        pen += g.advance;
        if (pen > clip.r() + 64) break;  // rest of the string is invisible
    }
    return int(pen + 0.5f) - (x + ox());
}

void Canvas::text_in(const std::string& s, Rect r, Color c, Font& f, Align a, VAlign v, bool elide) {
    std::string t = elide ? f.elide(s, r.w) : s;
    int tw = f.measure(t), lh = f.ascent() + f.descent();
    int x = a == Align::Left ? r.x : a == Align::Center ? r.x + (r.w - tw) / 2 : r.r() - tw;
    int y = v == VAlign::Top ? r.y : v == VAlign::Middle ? r.y + (r.h - lh) / 2 : r.b() - lh;
    push_clip(r);
    text(t, x, y, c, f);
    pop_clip();
}

int Canvas::text_wrapped(const std::string& s, Rect r, Color c, Font& f, Align a) {
    auto lines = f.wrap(s, r.w);
    int y = r.y;
    push_clip(r);
    for (auto& ln : lines) {
        if (y > r.b()) break;
        int tw = f.measure(ln);
        int x = a == Align::Left ? r.x : a == Align::Center ? r.x + (r.w - tw) / 2 : r.r() - tw;
        text(ln, x, y, c, f);
        y += f.line_height();
    }
    pop_clip();
    return int(lines.size()) * f.line_height();
}

// Text over glass: a soft glow halo behind the glyphs keeps titles readable on any wallpaper.
void Canvas::text_shadowed(const std::string& s, int x, int y, Color c, Color glow, Font& f) {
    if (glow.a) {
        int tw = f.measure(s), lh = f.line_height();
        const int pad = 6;
        Image halo(tw + 2 * pad, lh + 2 * pad, 0);
        Canvas hc(halo);
        hc.text(s, pad, pad, Color(glow.r, glow.g, glow.b, 255), f);
        halo.blur(2);
        // Boost the blurred alpha so the halo is visible but soft.
        for (int yy = 0; yy < halo.h(); yy++) {
            uint32_t* row = halo.row(yy);
            for (int xx = 0; xx < halo.w(); xx++) row[xx] = scale_px(row[xx], std::min<uint32_t>(255, glow.a * 2));
        }
        blit(halo, x - pad, y - pad);
    }
    text(s, x, y, c, f);
}

}  // namespace dge
