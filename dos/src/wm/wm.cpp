#include "wm.hpp"

#include <algorithm>

namespace wm {

WindowManager::WindowManager(int w, int h) : w_(w), h_(h) { damage_all(); }

WindowManager::~WindowManager() {
    close_popups();
    wins_.clear();
}

void WindowManager::resize(int w, int h) {
    w_ = w;
    h_ = h;
    for (auto& win : wins_) {
        if (win->state == State::Maximized || win->state == State::SnapLeft || win->state == State::SnapRight)
            win->frame = snap_rect(win->state);
        win->relayout();
    }
    damage_all();
}

Rect WindowManager::client_of(const Window& w) const {
    const Rect& f = w.frame;
    if (w.frameless) return f;
    const ui::Theme& t = ui::theme();
    int side = w.state == State::Maximized ? 0 : t.border;
    return {f.x + side, f.y + t.title_h, f.w - 2 * side, f.h - t.title_h - side};
}

Rect WindowManager::visual_frame(const Window& w) const {
    // Open/close: scale from 92% about the centre. Minimize: shrink toward the taskbar.
    float a = std::clamp(w.anim, 0.0f, 1.0f);
    if (a >= 1.0f) return w.frame;
    float s = w.state == State::Minimized ? 0.3f + 0.7f * a : 0.92f + 0.08f * a;
    int nw = int(w.frame.w * s), nh = int(w.frame.h * s);
    int cx = w.frame.x + w.frame.w / 2, cy = w.frame.y + w.frame.h / 2;
    if (w.state == State::Minimized) cy = int(cy + (h_ - cy) * (1.0f - a));
    return {cx - nw / 2, cy - nh / 2, nw, nh};
}

Rect WindowManager::snap_rect(State s) const {
    Rect wa = work_area();
    if (s == State::SnapLeft) return {wa.x, wa.y, wa.w / 2, wa.h};
    if (s == State::SnapRight) return {wa.x + wa.w / 2, wa.y, wa.w - wa.w / 2, wa.h};
    return wa;
}

Window* WindowManager::create(std::string title, WidgetPtr root, int cw, int ch, int x, int y) {
    const ui::Theme& t = ui::theme();
    int fw = cw + 2 * t.border, fh = ch + t.title_h + t.border;
    Rect wa = work_area();
    if (x < 0 || y < 0) {
        x = 60 + cascade_ * 28;
        y = 40 + cascade_ * 28;
        cascade_ = (cascade_ + 1) % 8;
        if (x + fw > wa.r()) x = std::max(0, wa.r() - fw);
        if (y + fh > wa.b()) y = std::max(0, wa.b() - fh);
    }
    auto win = std::make_unique<Window>(*this, next_id_++, std::move(title), std::move(root), Rect{x, y, fw, fh});
    win->anim = t.animations ? 0.0f : 1.0f;
    Window* p = win.get();
    wins_.push_back(std::move(win));
    raise(p);
    activate(p);
    damage(visual_frame(*p).inset(-40));
    changed();
    return p;
}

Window* WindowManager::create_surface(WidgetPtr root, Rect frame, Layer layer) {
    auto win = std::make_unique<Window>(*this, next_id_++, "", std::move(root), frame);
    Window* p = win.get();
    p->frameless = true;
    p->layer = layer;
    p->skip_taskbar = p->no_activate = true;
    p->resizable = p->minimizable = p->maximizable = false;
    p->min_w = p->min_h = 1;
    p->anim = 1.0f;
    p->relayout();
    wins_.push_back(std::move(win));
    raise(p);
    changed();
    return p;
}

void WindowManager::close(Window* w) {
    if (!w || w->closing) return;
    if (w->on_close && !w->on_close()) return;
    close_popups_of(w);
    if (!ui::theme().animations) { destroy(w); return; }
    w->closing = true;
    w->anim_to = 0.0f;
    if (active_ == w) active_ = nullptr;
}

void WindowManager::destroy(Window* w) {
    close_popups_of(w);
    damage(visual_frame(*w).inset(-40));
    if (active_ == w) active_ = nullptr;
    if (hover_win_ == w) hover_win_ = nullptr;
    if (hover_frame_ == w) hover_frame_ = nullptr;
    if (drag_ == w) drag_ = nullptr;
    auto it = std::find_if(wins_.begin(), wins_.end(), [&](auto& p) { return p.get() == w; });
    if (it == wins_.end()) return;
    auto keep = std::move(*it);  // removed from the list before its destructor runs
    wins_.erase(it);
    if (auto fn = std::move(keep->on_destroy)) fn();
    if (!active_)  // activate the topmost remaining normal window
        for (auto r = wins_.rbegin(); r != wins_.rend(); ++r)
            if ((*r)->layer == Layer::Normal && (*r)->state != State::Minimized && !(*r)->closing) { activate(r->get()); break; }
    changed();
}

void WindowManager::raise(Window* w) {
    auto it = std::find_if(wins_.begin(), wins_.end(), [&](auto& p) { return p.get() == w; });
    if (it == wins_.end()) return;
    auto p = std::move(*it);
    wins_.erase(it);
    // Insert after the last window of the same or a lower layer.
    auto pos = std::find_if(wins_.begin(), wins_.end(), [&](auto& o) { return o->layer > w->layer; });
    wins_.insert(pos, std::move(p));
    damage(visual_frame(*w).inset(-40));
}

void WindowManager::activate(Window* w) {
    if (w && (w->no_activate || w->closing)) { raise(w); return; }
    if (w == active_) { if (w) raise(w); return; }
    Window* old = active_;
    active_ = w;
    if (old) old->invalidate();
    if (w) {
        if (w->state == State::Minimized) restore(w);
        raise(w);
        w->invalidate();
    }
    changed();
}

Window* WindowManager::find(int id) const {
    for (auto& w : wins_) if (w->id == id) return w.get();
    return nullptr;
}

void WindowManager::changed() {
    if (on_windows_changed) on_windows_changed();
}

}  // namespace wm
