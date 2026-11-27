#include "controls.hpp"

#include <cmath>

namespace ui {

using dge::Align;
using dge::RectF;
using dge::Vec2;
using T = Event::Type;

namespace {
bool activate_key(const Event& e) { return e.key == Key::Enter || e.key == Key::Space; }
}  // namespace

// ---- Label --------------------------------------------------------------------------------------

void Label::size_hint(int& w, int& h) const {
    dge::Font& f = bold_ ? ui_bold() : ui_font();
    if (wrap && rect.w > 0) {
        w = rect.w;
        h = int(f.wrap(text, rect.w).size()) * f.line_height();
    } else {
        w = f.measure(text);
        h = f.line_height() + 2;
    }
}

void Label::paint(Canvas& c) {
    const Theme& t = theme();
    dge::Font& f = bold_ ? ui_bold() : ui_font();
    Color col = color.a ? color : (dim ? t.text_dim : t.text);
    if (!enabled) col = t.text_disabled;
    Rect r{0, 0, rect.w, rect.h};
    if (wrap) c.text_wrapped(text, r, col, f, align);
    else c.text_in(text, r, col, f, align);
}

// ---- Button -------------------------------------------------------------------------------------

void Button::size_hint(int& w, int& h) const {
    const Theme& t = theme();
    w = ui_font().measure(text) + (text.empty() ? 0 : 24) + (icon ? 20 : 0);
    if (text.empty()) w = std::max(w, t.button_h);
    else w = std::max(w, 72);
    h = t.button_h;
}

void Button::paint(Canvas& c) {
    const Theme& t = theme();
    Rect r{0, 0, rect.w, rect.h};
    bool down = pressed_ && hover_;
    if (primary && !down) {
        c.fill_round_rect(RectF(r), float(std::min(t.radius, 4)), hover_ ? t.accent_hover : t.accent);
        if (has_focus()) draw_focus(c, r);
    } else if (flat && !hover_ && !toggled && !has_focus()) {
        // flat buttons are invisible until hovered
    } else if (flat && toggled && !hover_) {
        c.fill_round_rect(RectF(r), float(std::min(t.radius, 4)), t.selection);
    } else {
        draw_button_face(c, r, hover_, down || toggled, has_focus() && !flat, enabled);
    }
    Color tc = !enabled ? t.text_disabled : (primary && !down ? t.text_on_accent : t.text);
    int tw = ui_font().measure(text), iw = icon ? (text.empty() ? 16 : 20) : 0;
    int x = (rect.w - tw - iw) / 2;
    if (icon) {
        icon(c, {x, (rect.h - 16) / 2, 16, 16});
        x += iw;
    }
    if (!text.empty()) c.text_in(text, {x, 0, rect.w - x, rect.h}, tc, ui_font(), Align::Left);
}

bool Button::on_mouse(const Event& e) {
    if (e.button > 1) return false;
    if (e.type == T::MouseDown) {
        pressed_ = true;
        if (focusable) take_focus();
        if (Host* h = host()) h->capture(this);
        invalidate();
        return true;
    }
    if (e.type == T::MouseUp && pressed_) {
        pressed_ = false;
        if (Host* h = host()) h->capture(nullptr);
        invalidate();
        if (Rect(0, 0, rect.w, rect.h).contains(e.x, e.y) && on_click) on_click();
        return true;
    }
    return false;
}

bool Button::on_key(const Event& e) {
    if (e.type == T::KeyDown && activate_key(e)) {
        if (on_click) on_click();
        return true;
    }
    return false;
}

// ---- CheckBox / radio ---------------------------------------------------------------------------

void CheckBox::set_checked(bool v) {
    if (group && v && parent_) {
        for (auto& s : parent_->children())
            if (auto* cb = dynamic_cast<CheckBox*>(s.get()); cb && cb != this && cb->group == group && cb->checked) {
                cb->checked = false;
                if (cb->on_change) cb->on_change(false);
            }
    }
    if (checked == v) return;
    checked = v;
    invalidate();
    if (on_change) on_change(v);
}

void CheckBox::size_hint(int& w, int& h) const {
    w = 22 + ui_font().measure(text);
    h = std::max(18, ui_font().line_height() + 4);
}

void CheckBox::paint(Canvas& c) {
    const Theme& t = theme();
    int cy = rect.h / 2;
    RectF box(1, float(cy - 7), 14, 14);
    if (group) {
        c.fill_circle({8, float(cy)}, 7, enabled ? t.input_bg : t.panel_bg);
        c.stroke_circle({8, float(cy)}, 7, 1, hover_ ? t.accent : t.input_border);
        if (checked) c.fill_circle({8, float(cy)}, 3.5f, t.accent);
    } else {
        c.fill_round_rect(box, 2, checked ? t.accent : (enabled ? t.input_bg : t.panel_bg));
        c.stroke_round_rect(box, 2, 1, checked ? t.accent_pressed : (hover_ ? t.accent : t.input_border));
        if (checked) c.polyline({{4.5f, float(cy)}, {7.0f, float(cy + 3)}, {12.0f, float(cy - 3)}}, 2, t.text_on_accent);
    }
    c.text_in(text, {22, 0, rect.w - 22, rect.h}, enabled ? t.text : t.text_disabled, ui_font());
    if (has_focus()) draw_focus(c, {0, cy - 8, 16, 16});
}

bool CheckBox::on_mouse(const Event& e) {
    if (e.type == T::MouseDown && e.button == 1) {
        take_focus();
        set_checked(group ? true : !checked);
        return true;
    }
    return false;
}

bool CheckBox::on_key(const Event& e) {
    if (e.type == T::KeyDown && e.key == Key::Space) {
        set_checked(group ? true : !checked);
        return true;
    }
    return false;
}

// ---- ProgressBar --------------------------------------------------------------------------------

void ProgressBar::paint(Canvas& c) {
    const Theme& t = theme();
    RectF r(0, 0, float(rect.w), float(rect.h));
    float rad = float(std::min(t.radius, rect.h / 2));
    c.fill_round_rect(r, rad, t.input_bg);
    Color col = color.a ? color : t.accent;
    if (indeterminate) {
        float seg = rect.w * 0.3f, x = float(std::fmod(phase_, 1.0)) * (rect.w + seg) - seg;
        c.push_clip({0, 0, rect.w, rect.h});
        c.fill_round_rect({x, 0, seg, r.h}, rad, col);
        c.pop_clip();
    } else if (max > 0) {
        float w = float(std::clamp(value / max, 0.0, 1.0)) * r.w;
        if (w > 0) {
            if (t.gradients) c.fill_round_rect({0, 0, w, r.h}, rad, dge::Gradient::vertical(col.lighten(0.25f), col.darken(0.1f)));
            else c.fill_round_rect({0, 0, w, r.h}, rad, col);
        }
    }
    c.stroke_round_rect(r, rad, 1, t.input_border);
}

void ProgressBar::tick(double now_ms) {
    if (!indeterminate) return;
    phase_ = now_ms / 1400.0;
    invalidate();
}

// ---- Slider -------------------------------------------------------------------------------------

void Slider::set_value(double v) {
    if (step > 0) v = lo + std::round((v - lo) / step) * step;
    v = std::clamp(v, std::min(lo, hi), std::max(lo, hi));
    if (v == value) return;
    value = v;
    invalidate();
    if (on_change) on_change(v);
}

void Slider::paint(Canvas& c) {
    const Theme& t = theme();
    int cy = rect.h / 2;
    float span = float(rect.w - 16), f = hi != lo ? float((value - lo) / (hi - lo)) : 0.0f, x = 8 + f * span;
    c.fill_round_rect({8, float(cy - 2), span, 4}, 2, t.input_border);
    c.fill_round_rect({8, float(cy - 2), x - 8, 4}, 2, t.accent);
    c.fill_circle({x, float(cy)}, 7, drag_ || hover_ ? t.accent_hover : t.button_top);
    c.stroke_circle({x, float(cy)}, 7, 1, t.accent);
    if (has_focus()) draw_focus(c, {int(x) - 8, cy - 8, 16, 16});
}

bool Slider::on_mouse(const Event& e) {
    auto to_value = [&](int px) { return lo + (hi - lo) * std::clamp((px - 8) / double(std::max(1, rect.w - 16)), 0.0, 1.0); };
    if (e.type == T::MouseDown && e.button == 1) {
        drag_ = true;
        take_focus();
        if (Host* h = host()) h->capture(this);
        set_value(to_value(e.x));
        return true;
    }
    if (e.type == T::MouseMove && drag_) { set_value(to_value(e.x)); return true; }
    if (e.type == T::MouseUp && drag_) {
        drag_ = false;
        if (Host* h = host()) h->capture(nullptr);
        invalidate();
        return true;
    }
    if (e.type == T::Wheel) { set_value(value + e.wheel * (step > 0 ? step : (hi - lo) / 20)); return true; }
    return false;
}

bool Slider::on_key(const Event& e) {
    if (e.type != T::KeyDown) return false;
    double s = step > 0 ? step : (hi - lo) / 20;
    switch (e.key) {
        case Key::Left: case Key::Down: set_value(value - s); return true;
        case Key::Right: case Key::Up: set_value(value + s); return true;
        case Key::PageDown: set_value(value - s * 10); return true;
        case Key::PageUp: set_value(value + s * 10); return true;
        case Key::Home: set_value(lo); return true;
        case Key::End: set_value(hi); return true;
        default: return false;
    }
}

// ---- ScrollBar ----------------------------------------------------------------------------------

void ScrollBar::set_pos(int p) {
    p = std::clamp(p, 0, max_pos());
    if (p == pos) return;
    pos = p;
    invalidate();
    if (on_scroll) on_scroll(p);
}

Rect ScrollBar::thumb() const {
    int len = vertical ? rect.h : rect.w;
    if (total <= 0 || page >= total) return vertical ? Rect{0, 0, rect.w, len} : Rect{0, 0, len, rect.h};
    int tl = std::max(18, int(int64_t(len) * page / total));
    int off = max_pos() ? int(int64_t(len - tl) * pos / max_pos()) : 0;
    return vertical ? Rect{0, off, rect.w, tl} : Rect{off, 0, tl, rect.h};
}

void ScrollBar::paint(Canvas& c) {
    if (!needed()) return;
    const Theme& t = theme();
    c.fill_rect({0, 0, rect.w, rect.h}, t.panel_bg.with_alpha(160));
    Rect th = thumb().inset(2);
    Color col = drag_off_ >= 0 ? t.accent : (hover_ ? t.text_dim : t.input_border);
    c.fill_round_rect(RectF(th), float(std::min(th.w, th.h)) / 2, col);
}

bool ScrollBar::on_mouse(const Event& e) {
    int along = vertical ? e.y : e.x;
    Rect th = thumb();
    int t0 = vertical ? th.y : th.x, tl = vertical ? th.h : th.w, len = vertical ? rect.h : rect.w;
    if (e.type == T::MouseDown && e.button == 1) {
        if (along >= t0 && along < t0 + tl) {
            drag_off_ = along - t0;
            if (Host* h = host()) h->capture(this);
        } else {
            set_pos(pos + (along < t0 ? -page : page));  // click in track = page jump
        }
        invalidate();
        return true;
    }
    if (e.type == T::MouseMove && drag_off_ >= 0) {
        int room = len - tl;
        if (room > 0) set_pos(int(int64_t(along - drag_off_) * max_pos() / room));
        return true;
    }
    if (e.type == T::MouseUp && drag_off_ >= 0) {
        drag_off_ = -1;
        if (Host* h = host()) h->capture(nullptr);
        invalidate();
        return true;
    }
    if (e.type == T::Wheel) { set_pos(pos - e.wheel * line * 3); return true; }
    return false;
}

}  // namespace ui
