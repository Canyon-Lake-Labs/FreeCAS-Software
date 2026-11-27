#include "theme.hpp"

#include <algorithm>

namespace ui {

namespace {

using C = Color;
C H(uint32_t rgb, uint8_t a = 255) { return C::hex(rgb, a); }

// DOS Aero: jade-and-ink glass, the default. Inspired by Longhorn's "Jade" era rather than a copy of
// any shipped Windows palette: deep teal sky, translucent green-blue frames, warm amber accent orb.
Theme aero() {
    Theme t;
    t.id = "aero"; t.name = "DOS Aero";
    t.desktop_top = H(0x0b3b4a); t.desktop_bottom = H(0x0f6b64);
    t.window_bg = H(0xf6f8f8); t.panel_bg = H(0xe8eeee); t.input_bg = H(0xffffff); t.input_border = H(0x9fb4b6);
    t.separator = H(0xd0dada);
    t.text = H(0x15232a); t.text_dim = H(0x5a6b70); t.text_disabled = H(0xa3afb2); t.text_on_accent = H(0xffffff);
    t.link = H(0x0a6f8a);
    t.accent = H(0x138a8a); t.accent_hover = H(0x1aa3a0); t.accent_pressed = H(0x0d6b6b);
    t.selection = H(0x2aa3a0, 70); t.selection_text = H(0x0b2a2e); t.focus_ring = H(0x1aa3a0);
    t.frame_active = H(0x1d6f78, 150); t.frame_inactive = H(0x7f9ea2, 110); t.frame_border = H(0x0b2d33, 200);
    t.title_text = H(0xffffff); t.title_text_inactive = H(0xe4eeee, 200);
    t.caption_btn = H(0xffffff, 40); t.caption_btn_hover = H(0xffffff, 90); t.close_hover = H(0xc8402e);
    t.button_top = H(0xfdfefe); t.button_bottom = H(0xdfe8e8); t.button_hover_top = H(0xeefbfa);
    t.button_hover_bottom = H(0xbfe6e2); t.button_border = H(0x8aa4a6); t.button_pressed = H(0xa9d6d1);
    t.taskbar = H(0x08222a, 175); t.taskbar_text = H(0xf1f7f7); t.start_orb = H(0x16958f); t.start_orb_glow = H(0xf0b24a);
    t.menu_bg = H(0x0d3038, 200); t.menu_left = H(0xffffff, 245); t.menu_right = H(0x10383f, 150);
    t.tooltip_bg = H(0xfbfdfd, 245); t.tooltip_text = H(0x15232a);
    t.ok = H(0x2e9b54); t.warn = H(0xd69a1c); t.error = H(0xc8402e); t.info = H(0x1f7fb0);
    return t;
}

Theme light() {
    Theme t = aero();
    t.id = "light"; t.name = "Light";
    t.glass = false;  // opaque frames, keeps shadows and animations
    t.desktop_top = H(0xbcd3e6); t.desktop_bottom = H(0xe9eff5);
    t.accent = H(0x2f6fd6); t.accent_hover = H(0x4a86e8); t.accent_pressed = H(0x2558ad);
    t.selection = H(0x4a86e8, 60); t.selection_text = H(0x0c1d36); t.focus_ring = H(0x4a86e8); t.link = H(0x2558ad);
    t.frame_active = H(0xf3f6fa); t.frame_inactive = H(0xe5e9ee); t.frame_border = H(0xa8b4c2);
    t.title_text = H(0x1a2533); t.title_text_inactive = H(0x7b8696);
    t.caption_btn = H(0x000000, 0); t.caption_btn_hover = H(0x000000, 28);
    t.button_hover_top = H(0xf2f7ff); t.button_hover_bottom = H(0xd8e6fb); t.button_pressed = H(0xbcd3f6);
    t.button_border = H(0x9aa8b8);
    t.taskbar = H(0xf1f4f8, 235); t.taskbar_text = H(0x1a2533); t.start_orb = H(0x2f6fd6); t.start_orb_glow = H(0x9cc4ff);
    t.menu_bg = H(0xf6f8fb, 245); t.menu_left = H(0xffffff); t.menu_right = H(0xe7edf5);
    return t;
}

Theme dark() {
    Theme t = aero();
    t.id = "dark"; t.name = "Dark";
    t.desktop_top = H(0x0d1117); t.desktop_bottom = H(0x1c2733);
    t.window_bg = H(0x1e232a); t.panel_bg = H(0x262c34); t.input_bg = H(0x14181d); t.input_border = H(0x3c4652);
    t.separator = H(0x343c46);
    t.text = H(0xe6ebf0); t.text_dim = H(0x9aa6b2); t.text_disabled = H(0x5c6672); t.link = H(0x5cc8e0);
    t.accent = H(0x2bb3c8); t.accent_hover = H(0x48c8db); t.accent_pressed = H(0x1d8a9b);
    t.selection = H(0x2bb3c8, 80); t.selection_text = H(0xffffff); t.focus_ring = H(0x48c8db);
    t.frame_active = H(0x232a33, 200); t.frame_inactive = H(0x2b3038, 170); t.frame_border = H(0x000000, 200);
    t.button_top = H(0x343c46); t.button_bottom = H(0x2a3139); t.button_hover_top = H(0x3e4854);
    t.button_hover_bottom = H(0x343e4a); t.button_border = H(0x4a5562); t.button_pressed = H(0x1d8a9b);
    t.taskbar = H(0x0b0e12, 210); t.start_orb = H(0x2bb3c8); t.start_orb_glow = H(0x9ef0ff);
    t.menu_bg = H(0x14181d, 225); t.menu_left = H(0x1e232a, 245); t.menu_right = H(0x0f1216, 190);
    t.tooltip_bg = H(0x2b3139, 245); t.tooltip_text = H(0xe6ebf0);
    return t;
}

// Classic: flat slate panels, square corners, no translucency or animation (the low-cost theme).
Theme classic() {
    Theme t = light();
    t.id = "classic"; t.name = "Classic";
    t.glass = t.shadows = t.animations = t.gradients = false;
    t.radius = 0; t.border = 4; t.title_h = 26;
    t.desktop_top = t.desktop_bottom = H(0x3a5a6e);
    t.window_bg = t.panel_bg = H(0xdfe3e6);
    t.accent = H(0x2d5670); t.accent_hover = H(0x3d6c88); t.accent_pressed = H(0x1f3f53);
    t.frame_active = H(0x2d5670); t.frame_inactive = H(0x7f8f99); t.frame_border = H(0x1b2a33);
    t.title_text = H(0xffffff); t.title_text_inactive = H(0xdfe3e6);
    t.caption_btn = H(0xdfe3e6); t.caption_btn_hover = H(0xffffff);
    t.button_top = t.button_bottom = H(0xe9ecee); t.button_hover_top = t.button_hover_bottom = H(0xf6f7f8);
    t.taskbar = H(0xcfd5d9); t.start_orb = H(0x2d5670); t.start_orb_glow = H(0x2d5670);
    t.menu_bg = t.menu_left = t.menu_right = H(0xeef0f2);
    return t;
}

// High contrast: WCAG-style black background, white text, yellow focus/selection, no effects.
Theme contrast() {
    Theme t = classic();
    t.id = "contrast"; t.name = "High Contrast";
    t.border = 3; t.font_px = 14; t.row_h = 26; t.button_h = 30;
    t.desktop_top = t.desktop_bottom = H(0x000000);
    t.window_bg = t.panel_bg = t.input_bg = H(0x000000); t.input_border = H(0xffffff); t.separator = H(0xffffff);
    t.text = H(0xffffff); t.text_dim = H(0xffffff); t.text_disabled = H(0x3ff23f); t.link = H(0xffff00);
    t.text_on_accent = H(0x000000);
    t.accent = t.accent_hover = H(0x1aebff); t.accent_pressed = H(0xffff00);
    t.selection = H(0x1aebff); t.selection_text = H(0x000000); t.focus_ring = H(0xffff00);
    t.frame_active = H(0x1aebff); t.frame_inactive = H(0x000000); t.frame_border = H(0xffffff);
    t.title_text = H(0x000000); t.title_text_inactive = H(0xffffff);
    t.caption_btn = H(0x000000); t.caption_btn_hover = H(0xffff00); t.close_hover = H(0xffff00);
    t.button_top = t.button_bottom = H(0x000000); t.button_hover_top = t.button_hover_bottom = H(0x202020);
    t.button_border = H(0xffffff); t.button_pressed = H(0x1aebff);
    t.taskbar = H(0x000000); t.taskbar_text = H(0xffffff); t.start_orb = H(0x000000); t.start_orb_glow = H(0xffff00);
    t.menu_bg = t.menu_left = t.menu_right = H(0x000000);
    t.tooltip_bg = H(0x000000); t.tooltip_text = H(0xffffff);
    t.ok = H(0x3ff23f); t.warn = H(0xffff00); t.error = H(0xff6060); t.info = H(0x1aebff);
    return t;
}

size_t g_current = 0;
unsigned g_gen = 1;

}  // namespace

const std::vector<Theme>& builtin_themes() {
    static const std::vector<Theme> all = {aero(), light(), dark(), classic(), contrast()};
    return all;
}

const Theme* find_theme(const std::string& id) {
    for (auto& t : builtin_themes())
        if (t.id == id) return &t;
    return nullptr;
}

const Theme& theme() { return builtin_themes()[g_current]; }
unsigned theme_generation() { return g_gen; }

bool set_theme(const std::string& id) {
    auto& all = builtin_themes();
    for (size_t i = 0; i < all.size(); i++)
        if (all[i].id == id) {
            if (i != g_current) { g_current = i; g_gen++; }
            return true;
        }
    return false;
}

void draw_button_face(dge::Canvas& c, dge::Rect r, bool hover, bool pressed, bool focused, bool enabled) {
    const Theme& t = theme();
    float rad = float(std::min(t.radius, 4));
    dge::RectF f(r);
    if (pressed && enabled) c.fill_round_rect(f, rad, t.button_pressed);
    else if (t.gradients) c.fill_round_rect(f, rad, dge::Gradient::vertical(hover && enabled ? t.button_hover_top : t.button_top,
                                                                             hover && enabled ? t.button_hover_bottom : t.button_bottom));
    else c.fill_round_rect(f, rad, hover && enabled ? t.button_hover_top : t.button_top);
    c.stroke_round_rect(f, rad, 1, hover && enabled ? t.accent : t.button_border);
    if (focused) draw_focus(c, r);
}

void draw_input_face(dge::Canvas& c, dge::Rect r, bool focused, bool enabled) {
    const Theme& t = theme();
    float rad = float(std::min(t.radius, 3));
    c.fill_round_rect(dge::RectF(r), rad, enabled ? t.input_bg : t.panel_bg);
    c.stroke_round_rect(dge::RectF(r), rad, focused ? 2.0f : 1.0f, focused ? t.focus_ring : t.input_border);
}

void draw_panel(dge::Canvas& c, dge::Rect r, bool raised) {
    const Theme& t = theme();
    c.fill_rect(r, raised ? t.panel_bg : t.window_bg);
    c.stroke_rect(r, t.separator);
}

void draw_focus(dge::Canvas& c, dge::Rect r) {
    const Theme& t = theme();
    c.stroke_round_rect(dge::RectF(r.inset(-2)), float(std::min(t.radius, 4) + 2), 1.5f, t.focus_ring.with_alpha(200));
}

}  // namespace ui
