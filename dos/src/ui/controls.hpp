// Basic controls: labels, buttons, check/radio boxes, single-line text input, sliders, scroll bars
// and progress bars. All paint through theme() so switching themes restyles every app at once.
#pragma once
#include "widget.hpp"

namespace ui {

class Label : public Widget {
public:
    explicit Label(std::string t = {}, bool bold = false) : text(std::move(t)), bold_(bold) {}
    std::string text;
    dge::Align align = dge::Align::Left;
    bool wrap = false, dim = false;
    Color color{0, 0, 0, 0};  // alpha 0 = theme text
    void size_hint(int& w, int& h) const override;
    void paint(Canvas& c) override;

private:
    bool bold_;
};

class Button : public Widget {
public:
    explicit Button(std::string t = {}, std::function<void()> click = {}) : text(std::move(t)), on_click(std::move(click)) {
        focusable = true;
    }
    std::string text;
    std::function<void()> on_click;
    std::function<void(Canvas&, Rect)> icon;  // optional glyph painter, drawn left of text
    bool flat = false;     // toolbar style: no face until hovered
    bool primary = false;  // accent-filled default button
    bool toggled = false;  // latched look for toolbar toggles
    void size_hint(int& w, int& h) const override;
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;

private:
    bool pressed_ = false;
};

// Check box, or radio button when `group` is set (checking one unchecks its siblings in that group).
class CheckBox : public Widget {
public:
    explicit CheckBox(std::string t = {}, bool on = false, int group = 0) : text(std::move(t)), checked(on), group(group) {
        focusable = true;
    }
    std::string text;
    bool checked;
    int group;
    std::function<void(bool)> on_change;
    void set_checked(bool v);
    void size_hint(int& w, int& h) const override;
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;
};

// Single-line editor with selection, clipboard, undo of the last edit and optional password masking.
class TextBox : public Widget {
public:
    explicit TextBox(std::string t = {}) : text_(std::move(t)) { focusable = true; caret_ = anchor_ = text_.size(); }
    const std::string& text() const { return text_; }
    void set_text(const std::string& t);
    std::string placeholder;
    bool password = false, read_only = false;
    std::function<void(const std::string&)> on_change, on_enter;
    void select_all() { anchor_ = 0; caret_ = text_.size(); invalidate(); }
    size_t caret() const { return caret_; }
    void size_hint(int& w, int& h) const override;
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;
    bool on_text(const Event& e) override;
    void on_focus(bool in) override;
    void tick(double now_ms) override;

private:
    std::string shown() const;
    void insert(const std::string& s);
    bool erase_selection();
    void changed();
    std::string text_, undo_;
    size_t caret_ = 0, anchor_ = 0;
    int scroll_ = 0;
    bool blink_on_ = true, dragging_ = false;
    double blink_t_ = 0;
};

class ProgressBar : public Widget {
public:
    double value = 0, max = 100;
    bool indeterminate = false;
    Color color{0, 0, 0, 0};  // alpha 0 = accent
    void size_hint(int& w, int& h) const override { w = 120; h = 14; }
    void paint(Canvas& c) override;
    void tick(double now_ms) override;

private:
    double phase_ = 0;
};

class Slider : public Widget {
public:
    Slider(double lo = 0, double hi = 100, double v = 0) : lo(lo), hi(hi), value(v) { focusable = true; }
    double lo, hi, value, step = 1;
    std::function<void(double)> on_change;
    void set_value(double v);
    void size_hint(int& w, int& h) const override { w = 140; h = 22; }
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;
    bool on_key(const Event& e) override;

private:
    bool drag_ = false;
};

// Scroll bar model + view. `page` is the visible extent, `total` the content extent.
class ScrollBar : public Widget {
public:
    explicit ScrollBar(bool vertical = true) : vertical(vertical) {}
    bool vertical;
    int total = 0, page = 0, pos = 0, line = 20;
    std::function<void(int)> on_scroll;
    int max_pos() const { return std::max(0, total - page); }
    void set_pos(int p);
    bool needed() const { return total > page; }
    void size_hint(int& w, int& h) const override { w = h = 12; }
    void paint(Canvas& c) override;
    bool on_mouse(const Event& e) override;

private:
    Rect thumb() const;
    int drag_off_ = -1;
};

}  // namespace ui
