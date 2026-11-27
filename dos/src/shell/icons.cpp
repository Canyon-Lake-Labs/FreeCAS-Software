// Procedural icons: each glyph is drawn in a 16-unit design box scaled to the target rect, so the
// same code serves 16px tray icons and 48px start menu tiles.
#include <cmath>

#include "shell.hpp"

namespace shell {

using dge::Corners;
using dge::Gradient;
using dge::RectF;
using dge::Vec2;

namespace {

struct Pen {
    Canvas& c;
    float x, y, s;  // origin and units-to-pixels scale
    Vec2 p(float u, float v) const { return {x + u * s, y + v * s}; }
    RectF r(float u, float v, float w, float h) const { return {x + u * s, y + v * s, w * s, h * s}; }
    float k(float v) const { return std::max(1.0f, v * s); }
    void tile(float u, float v, float w, float h, float rad, Color top, Color bot) const {
        c.fill_round_rect(r(u, v, w, h), Corners(rad * s), Gradient::vertical(top, bot));
        c.stroke_round_rect(r(u, v, w, h), Corners(rad * s), 1.0f, bot.darken(0.25f).with_alpha(200));
    }
    void ln(float u0, float v0, float u1, float v1, float w, Color col) const { c.line(p(u0, v0), p(u1, v1), k(w), col); }
};

const Color kWhite = Color(255, 255, 255);
const Color kInk = Color(40, 48, 60);

void folder(const Pen& P) {
    P.c.fill_round_rect(P.r(1, 3, 6, 3), Corners(P.s), Color::hex(0xd99a1e));
    P.tile(1, 4.5f, 14, 9.5f, 1.2f, Color::hex(0xffd65c), Color::hex(0xe8a524));
}

void gear(const Pen& P, Color col) {
    Vec2 c = P.p(8, 8);
    for (int i = 0; i < 8; ++i) {
        float a = i * 3.14159f / 4;
        P.c.line({c.x + std::cos(a) * 4 * P.s, c.y + std::sin(a) * 4 * P.s},
                 {c.x + std::cos(a) * 6.8f * P.s, c.y + std::sin(a) * 6.8f * P.s}, P.k(2.4f), col);
    }
    P.c.fill_circle(c, 5 * P.s, col);
    P.c.fill_circle(c, 2 * P.s, Color(255, 255, 255, 230));
}

void glyph(const Pen& P, const std::string& id) {
    if (id == "explorer" || id == "folder") return folder(P);
    if (id == "terminal") {
        P.tile(1, 2, 14, 12, 1.5f, Color::hex(0x3a4250), Color::hex(0x161a20));
        P.ln(3.5f, 6, 6, 8, 1.3f, Color::hex(0x7cf09a));
        P.ln(6, 8, 3.5f, 10, 1.3f, Color::hex(0x7cf09a));
        return P.ln(7.5f, 10.5f, 11.5f, 10.5f, 1.3f, kWhite);
    }
    if (id == "notepad" || id == "text") {
        P.tile(3, 1, 10, 14, 1, kWhite, Color::hex(0xdde4ee));
        for (int i = 0; i < 4; ++i) P.ln(5, 5 + i * 2.4f, 11, 5 + i * 2.4f, 0.8f, Color::hex(0x6d8bb5));
        return;
    }
    if (id == "settings" || id == "control") return gear(P, Color::hex(id == "control" ? 0x4a7bd0 : 0x6b7787));
    if (id == "taskmgr" || id == "sysinfo") {
        P.tile(1, 2, 14, 12, 1.5f, Color::hex(0x2c6fd6), Color::hex(0x1a428a));
        if (id == "sysinfo") {
            P.c.fill_circle(P.p(8, 5), 1.1f * P.s, kWhite);
            return P.ln(8, 7.5f, 8, 11.5f, 2, kWhite);
        }
        return P.c.polyline({P.p(3, 10), P.p(5.5f, 7), P.p(8, 9), P.p(10.5f, 4.5f), P.p(13, 6)}, P.k(1.3f), Color::hex(0x8ff0a4));
    }
    if (id == "paint") {
        P.c.fill_circle(P.p(8, 8), 6.8f * P.s, Color::hex(0xf2e2c4));
        const unsigned dots[] = {0xe04848, 0x3d8de0, 0x48b85c, 0xf0c030};
        for (int i = 0; i < 4; ++i) {
            float a = -2.4f + i * 0.9f;
            P.c.fill_circle(P.p(8 + std::cos(a) * 3.8f, 8 + std::sin(a) * 3.8f), 1.4f * P.s, Color::hex(dots[i]));
        }
        return P.c.fill_circle(P.p(9.5f, 11), 1.3f * P.s, Color::hex(0xbfae8f));
    }
    if (id == "calc") {
        P.tile(2.5f, 1, 11, 14, 1.5f, Color::hex(0x5a6678), Color::hex(0x333b47));
        P.c.fill_round_rect(P.r(4, 2.5f, 8, 3), Corners(0.5f * P.s), Color::hex(0xb8e0c0));
        for (int i = 0; i < 6; ++i)
            P.c.fill_round_rect(P.r(4 + (i % 3) * 2.8f, 7 + (i / 3) * 3, 2.2f, 2.2f), Corners(0.4f * P.s),
                                i == 5 ? Color::hex(0xf0a030) : Color::hex(0xdde3ea));
        return;
    }
    if (id == "media" || id == "music") {
        P.c.fill_circle(P.p(8, 8), 7 * P.s, Color::hex(0xe8622c));
        return P.c.fill_polygon({P.p(6.2f, 4.8f), P.p(11.5f, 8), P.p(6.2f, 11.2f)}, kWhite);
    }
    if (id == "image" || id == "imageview") {
        P.tile(1, 2.5f, 14, 11, 1, Color::hex(0x8fcaf5), Color::hex(0x4f97d6));
        P.c.fill_circle(P.p(11, 5.5f), 1.4f * P.s, Color::hex(0xfff1a0));
        return P.c.fill_polygon({P.p(1.5f, 13), P.p(6, 7), P.p(9, 10.5f), P.p(11, 8.5f), P.p(14.5f, 13)}, Color::hex(0x3d8a4a));
    }
    if (id == "archive") {
        P.tile(1.5f, 4, 13, 10, 1, Color::hex(0xc89a62), Color::hex(0x9a6e3c));
        P.c.fill_round_rect(P.r(1, 2.5f, 14, 2.5f), Corners(0.5f * P.s), Color::hex(0xb08250));
        return P.c.fill_round_rect(P.r(7, 2.5f, 2, 11.5f), Corners(0), Color::hex(0xe8d090));
    }
    if (id == "search") {
        P.c.stroke_circle(P.p(6.5f, 6.5f), 4.3f * P.s, P.k(1.8f), Color::hex(0x3a6fb8));
        return P.ln(9.8f, 9.8f, 14, 14, 2.4f, Color::hex(0x3a6fb8));
    }
    if (id == "help") {
        P.c.fill_circle(P.p(8, 8), 7 * P.s, Color::hex(0x2f8be0));
        P.c.arc(P.p(8, 6.3f), 2.4f * P.s, 3.4f, 7.6f, P.k(1.6f), kWhite);
        P.ln(8, 8.6f, 8, 10, 1.6f, kWhite);
        return P.c.fill_circle(P.p(8, 12), 1.0f * P.s, kWhite);
    }
    if (id == "appmgr" || id == "store") {
        if (id == "store") P.tile(1.5f, 4, 13, 10.5f, 1.5f, Color::hex(0x5cc6a8), Color::hex(0x24907a));
        if (id == "store") return P.c.arc(P.p(8, 4.5f), 2.6f * P.s, 3.14159f, 6.2832f, P.k(1.4f), Color::hex(0x24907a));
        for (int i = 0; i < 4; ++i)
            P.tile(1.5f + (i % 2) * 7, 1.5f + (i / 2) * 7, 6, 6, 1.2f, Color::hex(0x7aa8f0), Color::hex(0x3c6cc8));
        return;
    }
    // Generic application: a small window.
    P.tile(1, 2, 14, 12, 1.5f, Color::hex(0xf4f7fb), Color::hex(0xcfd8e4));
    P.c.fill_round_rect(P.r(1, 2, 14, 3), Corners::top(1.5f * P.s), Color::hex(0x4a7bd0));
    P.ln(3, 8, 13, 8, 0.8f, kInk.with_alpha(120));
    P.ln(3, 10.5f, 10, 10.5f, 0.8f, kInk.with_alpha(120));
}

}  // namespace

void draw_icon(Canvas& c, const std::string& id, Rect r) {
    float side = float(std::min(r.w, r.h));
    if (side <= 0) return;
    Pen P{c, r.x + (r.w - side) / 2, r.y + (r.h - side) / 2, side / 16.0f};
    glyph(P, id);
}

void draw_start_orb(Canvas& c, Rect r, bool hover, bool open) {
    const ui::Theme& t = ui::theme();
    Vec2 ctr(r.x + r.w / 2.0f, r.y + r.h / 2.0f);
    float rad = std::min(r.w, r.h) / 2.0f - 1;
    if (hover || open) c.fill_circle(ctr, rad + 3, t.start_orb_glow.with_alpha(open ? 150 : 100));
    Color base = open ? t.start_orb.darken(0.15f) : t.start_orb;
    c.fill_circle(ctr, rad, base.darken(0.35f));
    c.fill_circle(ctr, rad - 1.5f, base);
    // Glossy upper half: a lighter ellipse-ish cap.
    c.fill_round_rect(RectF(ctr.x - rad * 0.7f, ctr.y - rad + 2, rad * 1.4f, rad * 0.9f), Corners(rad * 0.45f),
                      Gradient::vertical(Color(255, 255, 255, 150), Color(255, 255, 255, 10)));
    // The mark: four rounded panes in a diamond, distinct from any vendor logo.
    float q = rad * 0.28f;
    for (int i = 0; i < 4; ++i) {
        float a = i * 3.14159f / 2 - 3.14159f / 2;
        Vec2 p(ctr.x + std::cos(a) * q * 1.25f, ctr.y + std::sin(a) * q * 1.25f);
        c.fill_circle(p, q * 0.75f, Color(255, 255, 255, 235));
    }
}

}  // namespace shell
