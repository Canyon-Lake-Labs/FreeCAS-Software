#include "wm.hpp"

namespace wm {

using T = dge::Event::Type;

Window::Window(WindowManager& wm, int id, std::string title, WidgetPtr root, Rect frame)
    : id(id), title(std::move(title)), frame(frame), restore(frame), wm_(wm), root_(std::move(root)) {
    root_->set_host(this);
    relayout();
}

Window::~Window() { root_->set_host(nullptr); }

Rect Window::client() const { return wm_.client_of(*this); }
bool Window::active() const { return wm_.active_ == this; }

Part Window::part_at(int x, int y) const {
    if (!frame.contains(x, y)) return Part::None;
    if (frameless || client().contains(x, y)) {
        if (frameless || state != State::Normal || !resizable) return Part::Client;
    }
    for (Part p : {Part::Close, Part::Max, Part::Min})
        if (caption_rect(*this, p).contains(x, y)) return p;
    if (resizable && state == State::Normal) {
        const int g = std::max(5, ui::theme().border), c = 14;
        bool l = x < frame.x + g, r = x >= frame.r() - g, t = y < frame.y + g, b = y >= frame.b() - g;
        bool lc = x < frame.x + c, rc = x >= frame.r() - c, tc = y < frame.y + c, bc = y >= frame.b() - c;
        if ((t && lc) || (l && tc)) return Part::TopLeft;
        if ((t && rc) || (r && tc)) return Part::TopRight;
        if ((b && lc) || (l && bc)) return Part::BottomLeft;
        if ((b && rc) || (r && bc)) return Part::BottomRight;
        if (l) return Part::Left;
        if (r) return Part::Right;
        if (t) return Part::Top;
        if (b) return Part::Bottom;
    }
    return client().contains(x, y) ? Part::Client : Part::Title;
}

Rect caption_rect(const Window& w, Part p) {
    if (w.frameless) return {};
    const ui::Theme& t = ui::theme();
    const int top = w.state == State::Maximized ? 0 : 1, h = std::max(18, t.title_h - 9);
    const int right = w.frame.r() - (w.state == State::Maximized ? 0 : t.border);
    const int close_w = 44, btn_w = 30;
    if (p == Part::Close) return {right - close_w, w.frame.y + top, close_w, h};
    int x = right - close_w;
    if (w.maximizable) {
        x -= btn_w;
        if (p == Part::Max) return {x, w.frame.y + top, btn_w, h};
    }
    if (p == Part::Min && w.minimizable) return {x - btn_w, w.frame.y + top, btn_w, h};
    return {};
}

void Window::relayout() {
    Rect c = client();
    root_->rect = {0, 0, std::max(0, c.w), std::max(0, c.h)};
    root_->layout_tree();
    dirty_ = true;
    if (on_resize) on_resize();
}

bool Window::render() {
    if (!dirty_) return false;
    Rect c = client();
    if (surface_.w() != c.w || surface_.h() != c.h) surface_.resize(c.w, c.h);
    dge::Canvas cv(surface_);
    cv.clear(frameless ? dge::Color(0, 0, 0, 0) : ui::theme().window_bg);
    root_->paint_tree(cv);
    dirty_ = false;
    return true;
}

void Window::invalidate() {
    dirty_ = true;
    wm_.damage(wm_.visual_frame(*this));
}

void Window::set_focus(Widget* w) {
    Widget* old = focus();
    if (old == w) return;
    focus_ = w ? w->weak_from_this() : std::weak_ptr<Widget>();
    if (old) old->on_focus(false);
    if (w) w->on_focus(true);
}

void Window::capture(Widget* w) { capture_ = w ? w->weak_from_this() : std::weak_ptr<Widget>(); }
void Window::popup(WidgetPtr w, int sx, int sy) { wm_.popup(std::move(w), sx, sy, this, false); }
void Window::close_popup() { wm_.close_popups(); }
void Window::clipboard_set(const std::string& s) { wm_.clipboard = s; }
std::string Window::clipboard_get() { return wm_.clipboard; }

void Window::mouse(const dge::Event& e) { deliver_mouse(*root_, captured(), hover_, e); }

void Window::key(const dge::Event& e) {
    if (deliver_bubble(focus() ? focus() : root_.get(), e)) return;  // unfocused: the root sees keys
    if (e.type == T::KeyDown && e.key == dge::Key::Tab && !(e.mods & (dge::ModCtrl | dge::ModAlt))) {
        if (Widget* n = root_->next_focusable(focus(), e.mods & dge::ModShift)) set_focus(n);
    }
}

void Window::text(const dge::Event& e) { deliver_bubble(focus(), e); }
void Window::leave() { set_hover(nullptr); }

void Window::set_hover(Widget* w) {
    Widget* old = hover_.lock().get();
    if (old == w) return;
    hover_ = w ? w->weak_from_this() : std::weak_ptr<Widget>();
    if (old) old->on_hover(false);
    if (w) w->on_hover(true);
}

// ---- Delivery -----------------------------------------------------------------------------------

namespace {
dge::Event to_local(const Widget* w, dge::Event e) {
    for (const Widget* p = w; p; p = p->parent()) { e.x -= p->rect.x; e.y -= p->rect.y; }
    return e;
}
}  // namespace

bool deliver_mouse(Widget& root, Widget* capture, std::weak_ptr<Widget>& hover, const dge::Event& e) {
    if (capture) return capture->on_mouse(to_local(capture, e));
    Widget* target = root.hit(e.x - root.rect.x, e.y - root.rect.y);
    if (e.type == T::MouseMove) {
        Widget* old = hover.lock().get();
        if (old != target) {
            hover = target ? target->weak_from_this() : std::weak_ptr<Widget>();
            if (old) old->on_hover(false);
            if (target) target->on_hover(true);
        }
    }
    if (e.type == T::MouseDown) {
        for (Widget* f = target; f; f = f->parent())
            if (f->focusable) { f->take_focus(); break; }
    }
    for (Widget* w = target; w; w = w->parent()) {
        auto keep = w->shared_from_this();  // a handler may remove itself from the tree
        if (w->on_mouse(to_local(w, e))) return true;
    }
    return false;
}

bool deliver_bubble(Widget* from, const dge::Event& e) {
    for (Widget* w = from; w; w = w->parent()) {
        auto keep = w->shared_from_this();
        if (e.type == T::Text ? w->on_text(e) : w->on_key(e)) return true;
    }
    return false;
}

}  // namespace wm
