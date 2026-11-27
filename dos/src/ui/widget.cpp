#include "widget.hpp"

#include <algorithm>

namespace ui {

void Widget::add_child(WidgetPtr w) {
    if (!w) return;
    if (w->parent_) w->parent_->remove_child(w.get());
    w->parent_ = this;
    children_.push_back(std::move(w));
    invalidate();
}

void Widget::remove_child(Widget* w) {
    auto it = std::find_if(children_.begin(), children_.end(), [w](const WidgetPtr& p) { return p.get() == w; });
    if (it == children_.end()) return;
    if (Host* h = host()) {
        // Never leave the host pointing at a widget that is about to disappear.
        for (Widget* f = h->focus(); f; f = f->parent_)
            if (f == w) { h->set_focus(nullptr); break; }
        h->capture(nullptr);
    }
    (*it)->parent_ = nullptr;
    children_.erase(it);
    invalidate();
}

void Widget::clear_children() {
    while (!children_.empty()) remove_child(children_.back().get());
}

Host* Widget::host() const {
    for (const Widget* w = this; w; w = w->parent_)
        if (w->host_) return w->host_;
    return nullptr;
}

Rect Widget::screen_rect() const {
    int x = 0, y = 0;
    for (const Widget* w = this; w; w = w->parent_) { x += w->rect.x; y += w->rect.y; }
    Host* h = host();
    if (h) { x += h->screen_x(); y += h->screen_y(); }
    return {x, y, rect.w, rect.h};
}

void Widget::preferred(int& w, int& h) const {
    size_hint(w, h);
    if (pref_w) w = pref_w;
    if (pref_h) h = pref_h;
}

void Widget::paint_tree(Canvas& c) {
    if (!visible || rect.empty()) return;
    c.push_offset(rect.x, rect.y);
    c.push_clip({0, 0, rect.w, rect.h});
    if (!c.clip().empty()) {
        float op = c.opacity();
        if (!enabled) c.set_opacity(op * 0.55f);
        paint(c);
        for (auto& ch : children_) ch->paint_tree(c);
        paint_over(c);
        c.set_opacity(op);
    }
    c.pop_clip();
    c.pop_offset();
}

void Widget::layout_tree() {
    layout();
    for (auto& ch : children_) ch->layout_tree();
}

Widget* Widget::hit(int x, int y) {
    if (!visible || !Rect(0, 0, rect.w, rect.h).contains(x, y)) return nullptr;
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        Widget* c = it->get();
        if (Widget* h = c->hit(x - c->rect.x, y - c->rect.y)) return h;
    }
    return enabled ? this : nullptr;
}

void Widget::tick_tree(double now_ms) {
    if (!visible) return;
    tick(now_ms);
    for (auto& ch : children_) ch->tick_tree(now_ms);
}

Widget* Widget::next_focusable(Widget* from, bool backward) {
    std::vector<Widget*> order;
    std::function<void(Widget*)> walk = [&](Widget* w) {
        if (!w->visible || !w->enabled) return;
        if (w->focusable) order.push_back(w);
        for (auto& c : w->children_) walk(c.get());
    };
    walk(this);
    if (order.empty()) return nullptr;
    auto it = std::find(order.begin(), order.end(), from);
    if (it == order.end()) return backward ? order.back() : order.front();
    size_t i = size_t(it - order.begin()), n = order.size();
    return order[backward ? (i + n - 1) % n : (i + 1) % n];
}

// ---- Box ----------------------------------------------------------------------------------------

void Box::size_hint(int& w, int& h) const {
    int main = 0, cross = 0, n = 0;
    for (auto& c : children_) {
        if (!c->visible) continue;
        int cw, chh;
        c->preferred(cw, chh);
        main += vertical_ ? chh : cw;
        cross = std::max(cross, vertical_ ? cw : chh);
        n++;
    }
    main += std::max(0, n - 1) * spacing_ + 2 * margin_;
    cross += 2 * margin_;
    w = vertical_ ? cross : main;
    h = vertical_ ? main : cross;
}

void Box::layout() {
    std::vector<Widget*> vis;
    for (auto& c : children_)
        if (c->visible) vis.push_back(c.get());
    if (vis.empty()) return;
    const int avail_main = (vertical_ ? rect.h : rect.w) - 2 * margin_ - int(vis.size() - 1) * spacing_;
    const int cross = (vertical_ ? rect.w : rect.h) - 2 * margin_;
    int fixed = 0, stretch_sum = 0;
    std::vector<int> sizes(vis.size());
    for (size_t i = 0; i < vis.size(); i++) {
        int w, h;
        vis[i]->preferred(w, h);
        sizes[i] = vertical_ ? h : w;
        if (vis[i]->stretch > 0) stretch_sum += vis[i]->stretch;
        else fixed += sizes[i];
    }
    int extra = std::max(0, avail_main - fixed), pos = margin_, given = 0, k = 0;
    for (size_t i = 0; i < vis.size(); i++) {
        int s = sizes[i];
        if (vis[i]->stretch > 0) {
            k += vis[i]->stretch;
            int target = stretch_sum ? extra * k / stretch_sum : 0;  // cumulative: no rounding drift
            s = target - given;
            given = target;
        }
        vis[i]->rect = vertical_ ? Rect{margin_, pos, cross, s} : Rect{pos, margin_, s, cross};
        pos += s + spacing_;
    }
}

// ---- Fonts --------------------------------------------------------------------------------------

namespace {
struct FontCache {
    unsigned gen = 0;
    std::shared_ptr<dge::Font> ui, bold, mono;
    void refresh() {
        if (gen == theme_generation() && ui) return;
        int px = theme().font_px;
        ui = dge::Font::ui(px);
        bold = dge::Font::bold(px);
        mono = dge::Font::mono(px + 1);
        gen = theme_generation();
    }
} g_fonts;
}  // namespace

dge::Font& ui_font() { g_fonts.refresh(); return *g_fonts.ui; }
dge::Font& ui_bold() { g_fonts.refresh(); return *g_fonts.bold; }
dge::Font& mono_font() { g_fonts.refresh(); return *g_fonts.mono; }

}  // namespace ui
