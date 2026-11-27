// Window state changes (minimize, maximize, snap, move/resize), damage tracking and animation.
#include <algorithm>

#include "wm.hpp"

namespace wm {

namespace {
const int kPad = 40;  // shadow extent around a window frame
const double kAnimMs = 160.0;
}  // namespace

void WindowManager::damage(Rect r) { damage_ = damage_.unite(r.intersect({0, 0, w_, h_})); }

void WindowManager::set_wallpaper(Image img) {
    wallpaper_ = std::move(img);
    damage_all();
}

Window* WindowManager::window_at(int x, int y) const {
    for (auto it = wins_.rbegin(); it != wins_.rend(); ++it) {
        const Window& w = **it;
        if (w.state == State::Minimized || w.closing) continue;
        if (w.frame.contains(x, y)) return it->get();
    }
    return nullptr;
}

void WindowManager::minimize(Window* w) {
    if (!w || !w->minimizable || w->state == State::Minimized) return;
    close_popups_of(w);
    damage(visual_frame(*w).inset(-kPad));
    w->before_min = w->state;
    w->state = State::Minimized;
    w->anim_to = 0.0f;
    if (!ui::theme().animations) w->anim = 0.0f;
    if (active_ == w) {
        active_ = nullptr;
        w->invalidate();
        for (auto r = wins_.rbegin(); r != wins_.rend(); ++r) {
            Window* o = r->get();
            if (o->layer == Layer::Normal && o->state != State::Minimized && !o->closing && !o->no_activate) { activate(o); break; }
        }
    }
    changed();
}

void WindowManager::restore(Window* w) {
    if (!w) return;
    damage(visual_frame(*w).inset(-kPad));
    if (w->state == State::Minimized) {
        w->state = w->before_min;
        w->anim_to = 1.0f;
        if (!ui::theme().animations) w->anim = 1.0f;
        activate(w);
    } else if (w->state != State::Normal) {
        w->state = State::Normal;
        w->frame = w->restore;
        w->relayout();
    }
    damage(visual_frame(*w).inset(-kPad));
    changed();
}

void WindowManager::toggle_maximize(Window* w) {
    if (!w || !w->maximizable) return;
    if (w->state == State::Maximized) restore(w);
    else snap(w, State::Maximized);
}

void WindowManager::snap(Window* w, State s) {
    if (!w || !w->resizable || w->state == State::Minimized) return;
    if (s != State::Maximized && s != State::SnapLeft && s != State::SnapRight) return;
    damage(w->frame.inset(-kPad));
    if (w->state == State::Normal) w->restore = w->frame;
    w->state = s;
    w->frame = snap_rect(s);
    w->relayout();
    damage(w->frame.inset(-kPad));
    changed();
}

void WindowManager::set_frame(Window* w, Rect r) {
    if (!w) return;
    r.w = std::max(r.w, w->min_w);
    r.h = std::max(r.h, w->min_h);
    if (r == w->frame) return;
    damage(w->frame.inset(-kPad));
    bool resized = r.w != w->frame.w || r.h != w->frame.h;
    w->frame = r;
    if (w->state == State::Normal) w->restore = r;
    if (resized) w->relayout();
    damage(r.inset(-kPad));
}

bool WindowManager::tick(double now_ms) {
    double dt = now_ > 0 ? std::clamp(now_ms - now_, 0.0, 100.0) : 16.0;
    now_ = now_ms;
    std::vector<std::function<void()>> calls;
    calls.swap(posted_);  // calls may post again; those run next tick
    for (auto& fn : calls) fn();
    if (theme_gen_ != ui::theme_generation()) {  // metrics may have changed: relayout everything
        theme_gen_ = ui::theme_generation();
        for (auto& w : wins_) {
            if (w->state != State::Normal && w->state != State::Minimized) w->frame = snap_rect(w->state);
            w->relayout();
        }
        for (auto& p : popups_) p.w->invalidate();
        damage_all();
    }
    bool moving = false;
    std::vector<Window*> done;
    for (auto& w : wins_) {
        w->root()->tick_tree(now_ms);
        if (w->closing && w->anim <= 0.0f) { done.push_back(w.get()); continue; }  // closed before it finished opening
        if (w->anim == w->anim_to) continue;
        moving = true;
        float step = float(dt / kAnimMs);
        w->anim = w->anim < w->anim_to ? std::min(w->anim_to, w->anim + step) : std::max(w->anim_to, w->anim - step);
        if (w->closing && w->anim <= 0.0f) done.push_back(w.get());
    }
    for (auto& p : popups_) p.w->tick_tree(now_ms);
    if (moving) damage_all();
    for (Window* w : done) destroy(w);
    return moving;
}

}  // namespace wm
