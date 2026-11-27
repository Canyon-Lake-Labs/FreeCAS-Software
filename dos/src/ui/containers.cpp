#include "lists.hpp"

#include <algorithm>

namespace ui {

using dge::RectF;
using T = Event::Type;

// ---- TabBar -------------------------------------------------------------------------------------

int TabBar::tab_w(int i) const { return ui_font().measure(tabs[i]) + 28 + (closable ? 18 : 0); }

int TabBar::tab_x(int i) const {
    int x = 4;
    for (int k = 0; k < i; k++) x += tab_w(k) + 2;
    return x;
}

void TabBar::paint(Canvas& c) {
    const Theme& t = theme();
    c.hline(0, rect.w, rect.h - 1, t.separator);
    for (int i = 0; i < int(tabs.size()); i++) {
        int x = tab_x(i), w = tab_w(i);
        bool cur = i == current;
        RectF r(float(x), cur ? 2.0f : 4.0f, float(w), float(rect.h - (cur ? 1 : 4)));
        dge::Corners rad{float(std::min(t.radius, 6)), float(std::min(t.radius, 6)), 0, 0};
        if (cur) c.fill_round_rect(r, rad, t.window_bg);
        else if (i == hover_tab_) c.fill_round_rect(r, rad, t.button_hover_top);
        if (cur) {
            c.stroke_round_rect(r, rad, 1, t.separator);
            c.fill_rect({x + 1, rect.h - 1, w - 2, 1}, t.window_bg);  // open bottom edge
            c.fill_rect({x + 6, 2, w - 12, 2}, t.accent);
        }
        Rect tr{x + 14, int(r.y), w - 28 - (closable ? 18 : 0), int(r.h)};
        c.text_in(tabs[i], tr, cur ? t.text : t.text_dim, cur ? ui_bold() : ui_font(), dge::Align::Center);
        if (closable) {
            float cx = float(x + w - 16), cy = r.y + r.h / 2;
            c.line({cx - 3.5f, cy - 3.5f}, {cx + 3.5f, cy + 3.5f}, 1.2f, t.text_dim);
            c.line({cx + 3.5f, cy - 3.5f}, {cx - 3.5f, cy + 3.5f}, 1.2f, t.text_dim);
        }
    }
}

bool TabBar::on_mouse(const Event& e) {
    int over = -1;
    for (int i = 0; i < int(tabs.size()); i++)
        if (e.x >= tab_x(i) && e.x < tab_x(i) + tab_w(i)) over = i;
    if (e.type == T::MouseMove && over != hover_tab_) { hover_tab_ = over; invalidate(); return true; }
    if (e.type == T::Wheel && !tabs.empty()) {
        int n = std::clamp(current - e.wheel, 0, int(tabs.size()) - 1);
        if (n != current) { current = n; invalidate(); if (on_change) on_change(n); }
        return true;
    }
    if (e.type != T::MouseDown || over < 0) return false;
    bool on_x = closable && e.x >= tab_x(over) + tab_w(over) - 24;
    if ((on_x && e.button == 1) || e.button == 2) {
        if (on_close) on_close(over);
    } else if (over != current) {
        current = over;
        invalidate();
        if (on_change) on_change(over);
    }
    return true;
}

// ---- Splitter -----------------------------------------------------------------------------------

Splitter::Splitter(WidgetPtr a, WidgetPtr b, bool vertical, int pos) : vertical(vertical), pos(pos) {
    add_child(std::move(a));
    add_child(std::move(b));
}

void Splitter::layout() {
    if (children_.size() < 2) return;
    const int total = vertical ? rect.h : rect.w, bar = 5;
    pos = std::clamp(pos, std::min(min_size, total / 2), std::max(total - bar - min_size, total / 2));
    if (vertical) {
        children_[0]->rect = {0, 0, rect.w, pos};
        children_[1]->rect = {0, pos + bar, rect.w, rect.h - pos - bar};
    } else {
        children_[0]->rect = {0, 0, pos, rect.h};
        children_[1]->rect = {pos + bar, 0, rect.w - pos - bar, rect.h};
    }
}

void Splitter::paint(Canvas& c) {
    const Theme& t = theme();
    Rect bar = vertical ? Rect{0, pos, rect.w, 5} : Rect{pos, 0, 5, rect.h};
    c.fill_rect(bar, drag_ || hover_ ? t.selection.with_alpha(120) : t.panel_bg);
    if (vertical) c.hline(0, rect.w, pos + 2, t.separator);
    else c.vline(pos + 2, 0, rect.h, t.separator);
}

// Only the bar itself reaches the splitter: everywhere else hit() returns a pane.
bool Splitter::on_mouse(const Event& e) {
    int along = vertical ? e.y : e.x;
    if (e.type == T::MouseDown && e.button == 1) {
        drag_ = true;
        if (Host* h = host()) h->capture(this);
        return true;
    }
    if (e.type == T::MouseMove && drag_) {
        pos = along - 2;
        layout();
        for (auto& ch : children_) ch->layout_tree();
        invalidate();
        return true;
    }
    if (e.type == T::MouseUp && drag_) {
        drag_ = false;
        if (Host* h = host()) h->capture(nullptr);
        invalidate();
        return true;
    }
    return false;
}

// ---- ScrollView ---------------------------------------------------------------------------------

ScrollView::ScrollView(WidgetPtr content) : content_(std::move(content)) {
    add_child(content_);
    vbar_ = add<ScrollBar>(true);
    vbar_->on_scroll = [this](int p) {
        content_->rect.y = -p;
        invalidate();
    };
}

void ScrollView::layout() {
    int w, h;
    content_->preferred(w, h);
    vbar_->total = h;
    vbar_->page = rect.h;
    vbar_->visible = vbar_->needed();
    int cw = rect.w - (vbar_->visible ? 12 : 0);
    content_->rect = {0, -vbar_->pos, cw, std::max(h, rect.h)};
    vbar_->rect = {rect.w - 12, 0, 12, rect.h};
    vbar_->set_pos(vbar_->pos);
    content_->rect.y = -vbar_->pos;
}

void ScrollView::scroll_to(int y) { vbar_->set_pos(y); }

bool ScrollView::on_mouse(const Event& e) {
    if (e.type == T::Wheel) return vbar_->on_mouse(e);
    return false;
}

}  // namespace ui
