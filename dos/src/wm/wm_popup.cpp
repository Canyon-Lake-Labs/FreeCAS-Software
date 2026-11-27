// The popup stack: menus, context menus, the start menu, dropdown lists and tooltips. Popups sit
// above every window, are positioned in screen coordinates and get all input while open.
#include <algorithm>

#include "wm.hpp"

namespace wm {

namespace {
using T = dge::Event::Type;

class PopupHost : public ui::Host {
public:
    PopupHost(WindowManager& wm, Window* owner, Widget* w) : wm_(wm), owner_(owner), w_(w) {}
    void invalidate() override { wm_.damage(w_->rect.inset(-24)); }
    void set_focus(Widget* w) override { focus_ = w ? w->weak_from_this() : std::weak_ptr<Widget>(); }
    Widget* focus() const override { return focus_.lock().get(); }
    void capture(Widget*) override {}  // a popup already receives every pointer event over it
    void popup(WidgetPtr w, int sx, int sy) override { wm_.popup(std::move(w), sx, sy, owner_, true); }
    void close_popup() override { wm_.close_popups(); }
    void clipboard_set(const std::string& s) override { wm_.clipboard = s; }
    std::string clipboard_get() override { return wm_.clipboard; }
    int screen_x() const override { return 0; }
    int screen_y() const override { return 0; }

private:
    WindowManager& wm_;
    Window* owner_;
    Widget* w_;
    std::weak_ptr<Widget> focus_;
};

const int kShadowPad = 24;  // popups cast a shadow this far outside their rect
}  // namespace

void WindowManager::popup(WidgetPtr w, int sx, int sy, Window* owner, bool from_popup) {
    if (!from_popup) close_popups();
    int pw = w->rect.w, ph = w->rect.h;
    if (pw <= 0 || ph <= 0) w->preferred(pw, ph);
    // Keep on screen: shift left/up rather than clipping.
    if (sx + pw > w_) sx = std::max(0, w_ - pw);
    if (sy + ph > h_) sy = std::max(0, h_ - ph);
    w->rect = {std::max(0, sx), std::max(0, sy), pw, ph};
    Popup p{w, owner, std::make_unique<PopupHost>(*this, owner, w.get()), {}};
    w->set_host(p.host.get());
    w->layout_tree();
    damage(w->rect.inset(-kShadowPad));
    popups_.push_back(std::move(p));
}

void WindowManager::close_popups() {
    if (popups_.empty()) return;
    auto old = std::move(popups_);  // destructors (Menu::on_closed) may call back into the WM
    popups_.clear();
    for (auto& p : old) {
        damage(p.w->rect.inset(-kShadowPad));
        p.w->set_host(nullptr);
    }
}

void WindowManager::close_popups_of(Window* owner) {
    for (auto& p : popups_)
        if (p.owner == owner) { close_popups(); return; }
}

bool WindowManager::popup_mouse(const dge::Event& e) {
    if (popups_.empty()) return false;
    int top = -1;
    for (int i = int(popups_.size()) - 1; i >= 0; i--)
        if (popups_[i].w->rect.contains(e.x, e.y)) { top = i; break; }
    if (e.type == T::MouseMove)  // clear hover on popups the pointer is not over
        for (int i = 0; i < int(popups_.size()); i++)
            if (i != top)
                if (auto h = popups_[i].hover.lock()) { popups_[i].hover.reset(); h->on_hover(false); }
    if (top < 0) {
        if (e.type == T::MouseDown || e.type == T::Wheel) { close_popups(); return true; }
        return e.type != T::MouseMove;  // moves fall through so windows keep hover feedback
    }
    // The handler may close the stack, so work on copies and write hover back if still open.
    WidgetPtr w = popups_[top].w;
    std::weak_ptr<Widget> hover = popups_[top].hover;
    deliver_mouse(*w, nullptr, hover, e);
    for (auto& p : popups_)
        if (p.w == w) p.hover = hover;
    return true;
}

void WindowManager::popup_key(const dge::Event& e) {
    if (popups_.empty()) return;
    WidgetPtr w = popups_.back().w;
    Widget* from = popups_.back().host->focus();
    if (!from) from = w.get();
    if (!deliver_bubble(from, e) && e.type == T::KeyDown && e.key == dge::Key::Escape) close_popups();
}

}  // namespace wm
