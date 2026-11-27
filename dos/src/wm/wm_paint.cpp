// The compositor. Repaints only the damaged union rect: wallpaper, then windows back to front
// (shadow, frame, cached client surface), the snap preview and the popup stack.
#include <algorithm>

#include "wm.hpp"

namespace wm {

namespace {
const int kPad = 40;

// Maps a rect given in frame coordinates into the animated visual frame.
Rect map_rect(Rect r, const Rect& frame, const Rect& vf) {
    if (vf == frame) return r;
    float sx = frame.w ? float(vf.w) / frame.w : 1.0f, sy = frame.h ? float(vf.h) / frame.h : 1.0f;
    return {vf.x + int((r.x - frame.x) * sx), vf.y + int((r.y - frame.y) * sy), int(r.w * sx), int(r.h * sy)};
}

void caption_glyph(dge::Canvas& c, Part p, Rect r, dge::Color col, bool maximized) {
    float cx = r.x + r.w / 2.0f, cy = r.y + r.h / 2.0f;
    if (p == Part::Close) {
        c.line({cx - 4.5f, cy - 4.5f}, {cx + 4.5f, cy + 4.5f}, 1.6f, col);
        c.line({cx + 4.5f, cy - 4.5f}, {cx - 4.5f, cy + 4.5f}, 1.6f, col);
    } else if (p == Part::Min) {
        c.fill_rect({int(cx) - 5, int(cy) + 3, 10, 2}, col);
    } else if (!maximized) {
        c.stroke_rect({int(cx) - 5, int(cy) - 4, 10, 9}, col);
        c.hline(int(cx) - 5, int(cx) + 5, int(cy) - 3, col);
    } else {  // restore: two overlapping squares
        c.stroke_rect({int(cx) - 3, int(cy) - 5, 8, 7}, col);
        c.fill_rect({int(cx) - 6, int(cy) - 2, 8, 7}, dge::Color(0, 0, 0, 0));
        c.stroke_rect({int(cx) - 6, int(cy) - 2, 8, 7}, col);
    }
}
// Replaces the pixels under `s` with a blurred copy of themselves (screen coordinates).
void blur_behind(dge::Canvas& c, Rect s, int b, int sw, int sh) {
    Rect g = s.inset(-b).intersect({0, 0, sw, sh});
    if (g.empty()) return;
    Image back = c.grab(g);
    back.blur(b);
    c.blit(back, {s.x - g.x, s.y - g.y, s.w, s.h}, s.x, s.y);
}
}  // namespace

bool WindowManager::composite(Image& frame, std::vector<Rect>* out) {
    if (frame.w() != w_ || frame.h() != h_) { frame.resize(w_, h_); damage_all(); }
    for (auto& w : wins_) w->render();  // may add damage
    if (damage_.empty()) return false;
    const ui::Theme& t = ui::theme();
    // Glass frames blur what is beneath them, so a frame touched by damage must be redrawn whole
    // (otherwise the blur would sample stale pixels from the previous frame).
    Rect d = damage_;
    if (t.glass)
        for (bool grew = true; grew;) {
            grew = false;
            for (auto& w : wins_) {
                // Clip first: an off-screen margin would otherwise look like growth forever.
                Rect v = visual_frame(*w).inset(-kPad).intersect({0, 0, w_, h_});
                if (!w->frameless && v.intersect(d).w > 0 && v.unite(d) != d) { d = d.unite(v); grew = true; }
            }
        }
    damage_ = {};
    dge::Canvas c(frame);
    c.push_clip(d);
    if (!wallpaper_.empty()) {
        if (wallpaper_.w() != w_ || wallpaper_.h() != h_) {  // scale once, keep the scaled copy
            Image s(w_, h_);
            dge::Canvas sc(s);
            sc.blit_scaled(wallpaper_, {0, 0, w_, h_});
            wallpaper_ = std::move(s);
        }
        c.blit(wallpaper_, d, d.x, d.y);
    } else {
        c.fill_rect({0, 0, w_, h_}, dge::Gradient::vertical(t.desktop_top, t.desktop_bottom));
    }
    for (auto& w : wins_) paint_window(c, *w);
    if (drag_ && snap_preview_ != State::Normal) {
        Rect s = snap_rect(snap_preview_).inset(8);
        c.fill_round_rect(s, dge::Corners(float(t.radius)), t.accent.with_alpha(60));
        c.stroke_round_rect(s, dge::Corners(float(t.radius)), 2, t.accent.with_alpha(180));
    }
    for (auto& p : popups_) {
        if (t.shadows) c.shadow(p.w->rect, 4, 10, dge::Color(0, 0, 0, 90), 0, 3);
        p.w->paint_tree(c);
    }
    c.pop_clip();
    last_stats = c.stats();
    composites++;
    if (out) out->push_back(d);
    return true;
}

void WindowManager::paint_window(dge::Canvas& c, Window& w) {
    if (w.anim <= 0.0f) return;
    Rect vf = visual_frame(w);
    if (vf.empty() || vf.inset(-kPad).intersect(c.clip()).empty()) return;
    const ui::Theme& t = ui::theme();
    bool layered = w.anim < 1.0f;
    if (layered) c.push_layer(vf.inset(-kPad).intersect({0, 0, w_, h_}), w.anim);
    if (w.frameless) {
        if (w.glass_client && t.glass && !layered) blur_behind(c, vf, t.glass_blur, w_, h_);
        if (vf == w.frame) c.blit(w.surface(), vf.x, vf.y);
        else c.blit_scaled(w.surface(), vf);
    } else {
        bool max = w.state == State::Maximized;
        if (t.shadows && !max)
            c.shadow(vf, float(t.radius), t.shadow_blur, dge::Color(0, 0, 0, int(255 * t.shadow_alpha * (w.active() ? 1.0f : 0.6f))), 0, 5);
        paint_frame(c, w, vf);
        Rect cl = map_rect(w.client(), w.frame, vf);
        if (cl.w == w.surface().w() && cl.h == w.surface().h()) c.blit(w.surface(), cl.x, cl.y);
        else c.blit_scaled(w.surface(), cl);
    }
    if (layered) c.pop_layer();
}

void WindowManager::paint_frame(dge::Canvas& c, Window& w, Rect vf) {
    const ui::Theme& t = ui::theme();
    bool act = w.active(), max = w.state == State::Maximized;
    float rad = max ? 0.0f : float(t.radius);
    dge::Corners corners = dge::Corners::top(rad);
    corners.br = corners.bl = max ? 0.0f : 3.0f;
    dge::Color base = act ? t.frame_active : t.frame_inactive;
    if (t.glass) {
        // Blur the backdrop under the title strip and the three borders (not under the client).
        Rect cl = map_rect(w.client(), w.frame, vf);
        Rect strips[4] = {{vf.x, vf.y, vf.w, cl.y - vf.y}, {vf.x, cl.y, cl.x - vf.x, cl.h},
                          {cl.r(), cl.y, vf.r() - cl.r(), cl.h}, {vf.x, cl.b(), vf.w, vf.b() - cl.b()}};
        if (w.anim >= 1.0f)  // inside an animation layer the backdrop is not reachable
            for (Rect s : strips)
                if (!s.empty() && !s.intersect(c.clip()).empty()) blur_behind(c, s, t.glass_blur, w_, h_);
        c.fill_round_rect(vf, corners, base.with_alpha(int(255 * t.glass_alpha * (act ? 1.0f : 0.75f))));
        c.glass(vf, corners, base, act ? 0.8f : 0.4f);
    } else if (t.gradients) {
        c.fill_round_rect(vf, corners, dge::Gradient::vertical(base, base.with_alpha(230)));
    } else {
        c.fill_round_rect(vf, corners, base);
    }
    c.stroke_round_rect(vf, corners, 1, t.frame_border);
    if (vf != w.frame) return;  // no title text or buttons while animating
    // Title text, clipped to the space left of the caption buttons.
    Rect lb = caption_rect(w, Part::Min);
    if (lb.empty()) lb = caption_rect(w, Part::Max);
    if (lb.empty()) lb = caption_rect(w, Part::Close);
    int side = max ? 6 : t.border + 6;
    Rect tr{vf.x + side, vf.y, lb.x - 8 - (vf.x + side), t.title_h - (max ? 0 : 2)};
    dge::Color tc = act ? t.title_text : t.title_text_inactive;
    if (t.glass) {
        c.push_clip(tr);
        int ty = tr.y + (tr.h - ui::ui_font().line_height()) / 2;
        c.text_shadowed(w.title, tr.x + 4, ty, tc, act ? dge::Color(255, 255, 255, 170) : dge::Color(0, 0, 0, 0), ui::ui_font());
        c.pop_clip();
    } else {
        c.text_in(w.title, tr, tc, ui::ui_bold());
    }
    for (Part p : {Part::Min, Part::Max, Part::Close}) {
        Rect r = caption_rect(w, p);
        if (r.empty()) continue;
        bool hov = hover_frame_ == &w && hover_part_ == p;
        bool pressed = drag_ == &w && drag_part_ == p;
        if (hov || pressed) {
            dge::Color hc = p == Part::Close ? t.close_hover : t.caption_btn_hover;
            c.fill_round_rect(r, dge::Corners(3), pressed ? hc.with_alpha(200) : hc);
        }
        caption_glyph(c, p, r, (hov || pressed) && p == Part::Close ? dge::Color(255, 255, 255) : tc, max);
    }
}

}  // namespace wm
