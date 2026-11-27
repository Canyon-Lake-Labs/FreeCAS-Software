// Themes: one struct of colors, metrics and effect switches that every widget, window frame and
// shell surface reads. Five built-ins; the active one is stored in the registry as
// HKCU\Desktop\Theme and can be swapped at runtime (everything repaints on the next frame).
#pragma once
#include <string>
#include <vector>

#include "canvas.hpp"

namespace ui {

using dge::Color;

struct Theme {
    std::string id, name;

    // Surfaces
    Color desktop_top, desktop_bottom;   // wallpaper gradient when no image is set
    Color window_bg, panel_bg, input_bg, input_border, separator;
    Color text, text_dim, text_disabled, text_on_accent, link;
    Color accent, accent_hover, accent_pressed, selection, selection_text, focus_ring;

    // Window frames. `frame_glass` = translucent tinted frame over a blurred backdrop.
    Color frame_active, frame_inactive, frame_border, title_text, title_text_inactive;
    Color caption_btn, caption_btn_hover, close_hover;

    // Buttons
    Color button_top, button_bottom, button_hover_top, button_hover_bottom, button_border, button_pressed;

    // Shell
    Color taskbar, taskbar_text, start_orb, start_orb_glow, menu_bg, menu_left, menu_right, tooltip_bg, tooltip_text;

    // Status colors used by apps (meters, logs, toasts)
    Color ok, warn, error, info;

    // Metrics
    int title_h = 30, border = 6, radius = 8, button_h = 26, row_h = 22, taskbar_h = 40, font_px = 12;

    // Effects. Off in Classic / High Contrast so they also act as the "performance" themes.
    bool glass = true, shadows = true, animations = true, gradients = true;
    float glass_alpha = 0.55f;  // frame opacity over the blurred backdrop
    int glass_blur = 10;        // backdrop blur radius in px
    float shadow_blur = 18, shadow_alpha = 0.45f;
};

// Built-in themes, in menu order: aero, light, dark, classic, contrast.
const std::vector<Theme>& builtin_themes();
const Theme* find_theme(const std::string& id);

// The process-wide current theme. set_theme() bumps theme_generation() so caches can invalidate.
const Theme& theme();
bool set_theme(const std::string& id);
unsigned theme_generation();

// Shared drawing helpers so every app paints controls the same way.
void draw_button_face(dge::Canvas& c, dge::Rect r, bool hover, bool pressed, bool focused, bool enabled = true);
void draw_input_face(dge::Canvas& c, dge::Rect r, bool focused, bool enabled = true);
void draw_panel(dge::Canvas& c, dge::Rect r, bool raised = true);
void draw_focus(dge::Canvas& c, dge::Rect r);

}  // namespace ui
