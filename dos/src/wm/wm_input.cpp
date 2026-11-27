// Input routing: popups first, then captured widgets, then the window under the pointer. Frame
// parts (title, caption buttons, resize border) are handled here; client events go to the window.
#include <algorithm>
#include <cstdlib>

#include "wm.hpp"

namespace wm {

namespace {
using T = dge::Event::Type;

int cursor_for(Part p) {
    switch (p) {
    case Part::Left: case Part::Right: return 2;
    case Part::Top: case Part::Bottom: return 3;
    case Part::TopLeft: case Part::BottomRight: return 4;
    case Part::TopRight: case Part::BottomLeft: return 5;
    default: return 0;
    }
}

bool is_mouse(T t) { return t == T::MouseMove || t == T::MouseDown || t == T::MouseUp || t == T::Wheel; }
bool is_button(Part p) { return p == Part::Close || p == Part::Max || p == Part::Min; }
}  // namespace

void WindowManager::dispatch(const dge::Event& e) {
    if (e.type == T::Resize) { resize(e.x, e.y); return; }
    if (e.type == T::Expose) { damage_all(); return; }
    if (is_mouse(e.type)) {
        pointer_x = e.x; pointer_y = e.y;
        if (drag_) { drag_move(e); return; }
        if (popup_mouse(e)) return;
        for (auto& w : wins_)  // a widget holding capture gets every pointer event
            if (w->captured()) {
                Rect c = w->client();
                dge::Event le = e;
                le.x -= c.x;
                le.y -= c.y;
                w->mouse(le);
                return;
            }
        Window* w = window_at(e.x, e.y);
        Part p = w ? w->part_at(e.x, e.y) : Part::None;
        if (hover_win_ && (hover_win_ != w || p != Part::Client)) hover_win_->leave();
        hover_win_ = p == Part::Client ? w : nullptr;
        Part hp = is_button(p) ? p : Part::None;
        Window* hf = hp == Part::None ? nullptr : w;
        if (hp != hover_part_ || hf != hover_frame_) {
            if (hover_frame_) damage(hover_frame_->frame);
            if (hf) damage(hf->frame);
            hover_part_ = hp;
            hover_frame_ = hf;
        }
        cursor = cursor_for(p);
        if (!w) return;
        if (p == Part::Client) {
            if (e.type == T::MouseDown && !w->no_activate) activate(w);
            Rect c = w->client();
            dge::Event le = e;
            le.x -= c.x;
            le.y -= c.y;
            w->mouse(le);
        } else {
            frame_mouse(w, p, e);
        }
        return;
    }
    if (e.type == T::KeyDown && on_hotkey && on_hotkey(e)) return;
    if (!popups_.empty()) { popup_key(e); return; }
    if (e.type == T::KeyDown && active_) {  // built-in window keys
        bool alt = e.mods & dge::ModAlt, sup = e.mods & dge::ModSuper;
        if (alt && e.key == dge::Key::F4) { close(active_); return; }
        if (sup && e.key == dge::Key::Up) { snap(active_, State::Maximized); return; }
        if (sup && e.key == dge::Key::Down) {
            if (active_->state == State::Normal) minimize(active_);
            else restore(active_);
            return;
        }
        if (sup && e.key == dge::Key::Left) { snap(active_, State::SnapLeft); return; }
        if (sup && e.key == dge::Key::Right) { snap(active_, State::SnapRight); return; }
    }
    if (!active_) return;
    if (e.type == T::Text) active_->text(e);
    else if (e.type == T::KeyDown || e.type == T::KeyUp) active_->key(e);
}

void WindowManager::frame_mouse(Window* w, Part p, const dge::Event& e) {
    if (e.type != T::MouseDown) return;
    if (e.button == 3 && p == Part::Title) {
        activate(w);
        if (on_title_menu) on_title_menu(w, e.x, e.y);
        return;
    }
    if (e.button != 1) return;
    activate(w);
    if (p == Part::Title && e.clicks >= 2) {
        if (w->maximizable && w->resizable) toggle_maximize(w);
        return;
    }
    drag_ = w;
    drag_part_ = p;
    drag_x_ = e.x;
    drag_y_ = e.y;
    drag_start_ = w->frame;
    drag_moved_ = false;
    snap_preview_ = State::Normal;
    if (p == Part::Title) cursor = 1;
}

void WindowManager::drag_move(const dge::Event& e) {
    Window* w = drag_;
    int dx = e.x - drag_x_, dy = e.y - drag_y_;
    if (std::abs(dx) > 3 || std::abs(dy) > 3) drag_moved_ = true;
    if (e.type == T::MouseUp) {
        Part p = drag_part_;
        drag_ = nullptr;
        drag_part_ = Part::None;
        cursor = 0;
        if (is_button(p)) {
            if (w->part_at(e.x, e.y) != p) return;
            if (p == Part::Close) close(w);
            else if (p == Part::Max) toggle_maximize(w);
            else minimize(w);
        } else if (p == Part::Title && snap_preview_ != State::Normal) {
            State s = snap_preview_;
            snap_preview_ = State::Normal;
            damage_all();
            snap(w, s);
        }
        return;
    }
    if (e.type != T::MouseMove || is_button(drag_part_) || !drag_moved_) return;
    if (drag_part_ == Part::Title) {
        if (w->state != State::Normal) {  // pull a maximized/snapped window back to its normal size
            Rect r = w->restore;
            float fx = drag_start_.w > 0 ? float(drag_x_ - drag_start_.x) / drag_start_.w : 0.5f;
            r.x = e.x - int(r.w * fx);
            r.y = e.y - (drag_y_ - drag_start_.y);
            damage_all();
            w->state = State::Normal;
            w->frame = r;
            w->relayout();
            drag_start_ = r;
            drag_x_ = e.x;
            drag_y_ = e.y;
            changed();
            return;
        }
        Rect wa = work_area();
        int ny = std::clamp(drag_start_.y + dy, wa.y, std::max(wa.y, wa.b() - ui::theme().title_h));
        set_frame(w, {drag_start_.x + dx, ny, drag_start_.w, drag_start_.h});
        State prev = snap_preview_;
        snap_preview_ = !w->resizable ? State::Normal
                        : e.x <= 0 ? State::SnapLeft
                        : e.x >= w_ - 1 ? State::SnapRight
                        : e.y <= 0 ? State::Maximized : State::Normal;
        if (prev != snap_preview_) damage_all();
        return;
    }
    // Resize: move the dragged edges, keeping the opposite edges anchored.
    Rect r = drag_start_;
    bool l = drag_part_ == Part::Left || drag_part_ == Part::TopLeft || drag_part_ == Part::BottomLeft;
    bool rt = drag_part_ == Part::Right || drag_part_ == Part::TopRight || drag_part_ == Part::BottomRight;
    bool t = drag_part_ == Part::Top || drag_part_ == Part::TopLeft || drag_part_ == Part::TopRight;
    bool b = drag_part_ == Part::Bottom || drag_part_ == Part::BottomLeft || drag_part_ == Part::BottomRight;
    if (l) { int nw = std::max(w->min_w, r.w - dx); r.x = r.r() - nw; r.w = nw; }
    if (rt) r.w = std::max(w->min_w, r.w + dx);
    if (t) { int nh = std::max(w->min_h, r.h - dy); r.y = r.b() - nh; r.h = nh; }
    if (b) r.h = std::max(w->min_h, r.h + dy);
    set_frame(w, r);
}

}  // namespace wm
